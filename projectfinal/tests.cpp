// ============================================================================
// tests.cpp
// ----------------------------------------------------------------------------
// Test suite for the sketching project. Covers:
//
//   1. Hashing:
//        - same (item, seed) gives the same result every time (determinism)
//        - different seeds decorrelate (independence sanity check)
//        - column indices stay in [0, width)
//
//   2. StreamGenerator:
//        - Uniform: approximately uniform distribution over n items
//        - Zipfian: top-1 item dominates as alpha increases
//        - ground-truth counts are exact
//
//   3. CountMinSketch:
//        - estimate >= true count (one-sided error)
//        - on very skewed streams, heavy hitters are recovered accurately
//
//   4. CountSketch:
//        - median of the d row-estimates gives the true count within a
//          small error, even in presence of many collisions
//        - estimator is roughly unbiased (no systematic over/under)
//
//   5. TopKHeap:
//        - tracks the correct K heaviest items on a synthetic stream
//        - evicts correctly when capacity is full
//        - repeated offers (duplicate items) don't duplicate slots
//
//   6. SketchWithTopK (integration):
//        - after a stream is fed in, topK() matches the true top-K
//          within an acceptable Jaccard similarity.
//
// No external test framework is used; we hand-roll a tiny ASSERT.
// This keeps the project self-contained (zero dependencies).
// ============================================================================

#include "BaseSketch.h"
#include "CountMinSketch.h"
#include "CountSketch.h"
#include "TopKHeap.h"
#include "SketchWithTopK.h"
#include "StreamGenerators.h"
#include <iomanip>  // Required for std::setw
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include <cmath>
#include <unordered_set>
#include <algorithm>

// ---- tiny test harness ---------------------------------------------------
static int tests_run = 0;
static int tests_failed = 0;

#define ASSERT(cond, msg) do {                                                 \
    ++tests_run;                                                               \
    if (!(cond)) {                                                             \
        ++tests_failed;                                                        \
        std::cerr << "  [FAIL] " << __FUNCTION__ << " line " << __LINE__       \
                  << ": " << msg << "\n";                                      \
    }                                                                          \
} while (0)

#define SECTION(name) std::cout << "\n== " << name << " ==\n";

// ============================================================================
// 1. Hashing
// ============================================================================
// We test the hash via a tiny probe sketch because the helpers are
// protected. This keeps things realistic -- we test what the sketches
// actually use.
namespace {
class HashProbe : public BaseSketch {
public:
    HashProbe(int w, int d) : BaseSketch(w, d) {}
    void update(int) override {}
    int  query(int) override { return 0; }
    uint32_t hash_idx(int item, int seed) const { return hash(item, seed); }
    static uint32_t raw(int item, int seed) { return raw_hash(item, seed); }
};
}

static void test_hash_determinism() {
    HashProbe p(1024, 5);
    for (int item : {0, 1, 42, 99999, -7, 2'000'000'000}) {
        for (int seed = 0; seed < 5; ++seed) {
            uint32_t a = p.hash_idx(item, seed);
            uint32_t b = p.hash_idx(item, seed);
            ASSERT(a == b, "hash not deterministic for item=" << item);
            ASSERT(a < 1024u, "hash index out of range");
        }
    }
}

static void test_hash_independence() {
    // Crude independence check: for a batch of items, the Pearson-ish
    // correlation between hash(seed=0) and hash(seed=1) should be near 0.
    const int N = 5000;
    double m0 = 0, m1 = 0;
    std::vector<uint32_t> h0(N), h1(N);
    for (int i = 0; i < N; ++i) {
        h0[i] = HashProbe::raw(i, 0);
        h1[i] = HashProbe::raw(i, 1);
        m0 += h0[i]; m1 += h1[i];
    }
    m0 /= N; m1 /= N;
    double cov = 0, v0 = 0, v1 = 0;
    for (int i = 0; i < N; ++i) {
        double d0 = h0[i] - m0, d1 = h1[i] - m1;
        cov += d0 * d1; v0 += d0 * d0; v1 += d1 * d1;
    }
    double corr = cov / std::sqrt(v0 * v1);
    std::cout << "    -> Hash correlation (seed 0 vs 1): " << corr << "\n";
    ASSERT(std::fabs(corr) < 0.05, "hash correlation too high: " << corr);
}

// ============================================================================
// 2. StreamGenerator
// ============================================================================
static void test_generator_uniform() {
    StreamGenerator gen(100);
    auto stream = gen.generate_uniform(10000);
    ASSERT(stream.size() == 10000u, "wrong uniform stream length");

    auto truth = gen.get_ground_truth(stream);
    // With 10k events over 100 items, each should be roughly 100.
    // Allow generous bounds to avoid flakiness.
    for (int i = 0; i < 100; ++i) {
        ASSERT(truth[i] > 40 && truth[i] < 180,
               "uniform bucket " << i << " off: " << truth[i]);
    }
}

static void test_generator_zipfian() {
    StreamGenerator gen(100);
    auto stream = gen.generate_zipfian(10000, 1.5); // heavy skew
    auto truth  = gen.get_ground_truth(stream);

    // Item 0 (rank 1) should be overwhelmingly dominant.
    int top_id   = -1;
    int top_freq = 0;
    for (auto& [id, c] : truth) if (c > top_freq) { top_freq = c; top_id = id; }
    ASSERT(top_id == 0, "zipfian top should be rank 0, got " << top_id);
    ASSERT(top_freq > 2000, "zipfian top too weak: " << top_freq);
}

static void test_generator_ground_truth_exact() {
    StreamGenerator gen(10);
    auto stream = gen.generate_uniform(500);
    auto truth  = gen.get_ground_truth(stream);
    long long sum = 0;
    for (auto& [id, c] : truth) sum += c;
    ASSERT(sum == 500, "ground truth sum mismatch: " << sum);
}

// ============================================================================
// 3. Count-Min Sketch
// ============================================================================
static void test_cms_one_sided_error() {
    StreamGenerator gen(1000);
    auto stream = gen.generate_zipfian(50000, 1.2);
    auto truth  = gen.get_ground_truth(stream);

    CountMinSketch cms(512, 5);
    for (int x : stream) cms.update(x);

    // Every estimate must be >= the true count. No exceptions.
    int violations = 0;
    for (auto& [id, c] : truth) {
        if (cms.query(id) < c) ++violations;
    }
    ASSERT(violations == 0, "CMS one-sided error violated " << violations << " times");
}

static void test_cms_heavy_hitter_accuracy() {
    StreamGenerator gen(1000);
    auto stream = gen.generate_zipfian(50000, 1.2);
    auto truth  = gen.get_ground_truth(stream);

    CountMinSketch cms(2048, 5); // generous budget
    for (int x : stream) cms.update(x);

    // For the true top-1 item, relative error should be small.
    int top_id = -1, top_c = 0;
    for (auto& [id, c] : truth) if (c > top_c) { top_c = c; top_id = id; }

    int est = cms.query(top_id);
    double rel_err = (est - top_c) / static_cast<double>(top_c);
    ASSERT(rel_err >= 0.0, "CMS gave under-estimate (impossible!)");
    ASSERT(rel_err < 0.10, "CMS top-1 rel error too high: " << rel_err);
}

// ============================================================================
// 4. Count-Sketch
// ============================================================================
static void test_cs_unbiased_top_items() {
    StreamGenerator gen(1000);
    auto stream = gen.generate_zipfian(100000, 1.3);
    auto truth  = gen.get_ground_truth(stream);

    CountSketch cs(2048, 9); // use odd depth so median is a single element
    for (int x : stream) cs.update(x);

    // For the top 5 heavy hitters, |estimate - truth| / truth should be small.
    std::vector<std::pair<int,int>> ranked;
    for (auto& [id, c] : truth) ranked.push_back({c, id});
    std::sort(ranked.begin(), ranked.end(), std::greater<>());

    for (int i = 0; i < 5; ++i) {
        int id = ranked[i].second;
        int c  = ranked[i].first;
        int est = cs.query(id);
        double rel = std::fabs(est - c) / static_cast<double>(c);
        std::cout << "    -> CS Rank " << (i+1) << " (ID " << id << ") | True: " << c 
                  << " | Est: " << est << " | Error: " << (rel * 100.0) << "%\n";
        ASSERT(rel < 0.15,
               "CS top-" << (i+1) << " rel error " << rel << " (item " << id
               << ", true=" << c << ", est=" << est << ")");
    }
}

// ============================================================================
// 5. TopKHeap
// ============================================================================
static void test_topk_basic() {
    TopKHeap h(3);
    h.offer(1, 10);
    h.offer(2, 20);
    h.offer(3, 30);
    ASSERT(h.size() == 3, "expected 3 items");

    // Now compete with a new heavy item: should evict id=1 (est=10).
    h.offer(4, 25);
    ASSERT(h.size() == 3, "still 3 after eviction");
    ASSERT(!h.contains(1), "id 1 should have been evicted");
    ASSERT(h.contains(4), "id 4 should have been inserted");

    // A weak item should be rejected.
    h.offer(5, 5);
    ASSERT(!h.contains(5), "id 5 was too weak; should not be in heap");
}

static void test_topk_duplicate_updates() {
    TopKHeap h(2);
    h.offer(1, 10);
    h.offer(1, 50); // same id, bigger estimate
    ASSERT(h.size() == 1, "duplicate item must not create a new slot");
    auto top = h.topK();
    ASSERT(top[0].second == 1 && top[0].first == 50, "estimate should update");
}

static void test_topk_correctness_on_stream() {
    // Feed a bunch of items, each "offered" with its true count.
    // The heap should end up matching the true top-K.
    const int K = 10;
    std::vector<std::pair<int,int>> data = {
        {1, 100}, {2, 95}, {3, 90}, {4, 85}, {5, 80},
        {6, 75}, {7, 70}, {8, 65}, {9, 60}, {10, 55},
        {11, 50}, {12, 45}, {13, 40}
    };
    TopKHeap h(K);
    for (auto& [id, c] : data) h.offer(id, c);

    auto top = h.topK();
    ASSERT(static_cast<int>(top.size()) == K, "expected K entries");
    std::unordered_set<int> got;
    for (auto& [f, id] : top) got.insert(id);
    for (int id = 1; id <= K; ++id) {
        ASSERT(got.count(id) == 1, "expected id " << id << " in top-" << K);
    }
}

// ============================================================================
// 6. Integration: SketchWithTopK
// ============================================================================
static double jaccard(const std::unordered_set<int>& a,
                      const std::unordered_set<int>& b) {
    if (a.empty() && b.empty()) return 1.0;
    int inter = 0;
    for (int x : a) if (b.count(x)) ++inter;
    int uni = static_cast<int>(a.size() + b.size()) - inter;
    return uni == 0 ? 1.0 : static_cast<double>(inter) / uni;
}

static void test_integration_cms_topk() {
    const int K = 10;
    StreamGenerator gen(2000);
    auto stream = gen.generate_zipfian(200000, 1.2);
    auto truth  = gen.get_ground_truth(stream);

    SketchWithTopK cms(std::make_unique<CountMinSketch>(4096, 5), K);
    for (int x : stream) cms.insert(x);

    // True top-K
    std::vector<std::pair<int,int>> ranked;
    for (auto& [id, c] : truth) ranked.push_back({c, id});
    std::sort(ranked.begin(), ranked.end(), std::greater<>());
    std::unordered_set<int> trueTopK;
    for (int i = 0; i < K && i < static_cast<int>(ranked.size()); ++i)
        trueTopK.insert(ranked[i].second);

    // Heap's top-K
    std::unordered_set<int> heapTopK;
    for (auto& [f, id] : cms.topK()) heapTopK.insert(id);

    double j = jaccard(trueTopK, heapTopK);
    std::cout << "    -> Jaccard Similarity Score: " << j << " (Target: >= 0.8)\n";
    ASSERT(j >= 0.8, "CMS+TopK Jaccard too low: " << j);
}

static void test_integration_cs_topk() {
    const int K = 10;
    StreamGenerator gen(2000);
    auto stream = gen.generate_zipfian(200000, 1.2);
    auto truth  = gen.get_ground_truth(stream);

    SketchWithTopK cs(std::make_unique<CountSketch>(4096, 9), K);
    for (int x : stream) cs.insert(x);

    std::vector<std::pair<int,int>> ranked;
    for (auto& [id, c] : truth) ranked.push_back({c, id});
    std::sort(ranked.begin(), ranked.end(), std::greater<>());
    std::unordered_set<int> trueTopK;
    for (int i = 0; i < K && i < static_cast<int>(ranked.size()); ++i)
        trueTopK.insert(ranked[i].second);

    std::unordered_set<int> heapTopK;
    for (auto& [f, id] : cs.topK()) heapTopK.insert(id);

    double j = jaccard(trueTopK, heapTopK);
    ASSERT(j >= 0.8, "CS+TopK Jaccard too low: " << j);
}
// Helper function to find the actual top-K items from the ground truth map
static std::vector<int> trueTopK(std::unordered_map<int, int>& truth, int k) {
    std::vector<std::pair<int, int>> ranked;
    for (auto& [id, c] : truth) {
        ranked.push_back({c, id});
    }
    // Sort by count descending
    std::sort(ranked.begin(), ranked.end(), std::greater<>());
    
    std::vector<int> top;
    for (int i = 0; i < k && i < (int)ranked.size(); ++i) {
        top.push_back(ranked[i].second);
    }
    return top;
}
static void test_accuracy_vs_memory_analysis() {
    std::cout << "\n== ANALYSIS: Memory (Width) vs. Accuracy Sweep ==\n";
    std::cout << std::setw(10) << "Width" << " | " << std::setw(12) << "CMS AvgErr" << " | " << std::setw(12) << "CS AvgErr" << "\n";
    std::cout << "-----------------------------------------------------\n";

    std::vector<int> widths = {256, 512, 1024, 2048, 4096, 8192};
    StreamGenerator gen(2000); // 2000 unique items
    auto stream = gen.generate_zipfian(100000, 1.2); // Skewed data
    auto truth = gen.get_ground_truth(stream);

    for (int w : widths) {
        CountMinSketch cms(w, 5);
        CountSketch cs(w, 5);
        for (int x : stream) { cms.update(x); cs.update(x); }

        double cms_total_err = 0, cs_total_err = 0;
        int count = 0;
        
        // Analyze only the top 50 heavy hitters
        auto top_ids = trueTopK(truth, 50); 
        for (int id : top_ids) {
            double actual = truth[id];
            cms_total_err += std::abs(cms.query(id) - actual) / actual;
            cs_total_err += std::abs(cs.query(id) - actual) / actual;
            count++;
        }

        std::cout << std::setw(10) << w 
                  << " | " << std::setw(11) << (cms_total_err/count)*100 << "%"
                  << " | " << std::setw(11) << (cs_total_err/count)*100 << "%\n";
    }
}
static void test_skew_sensitivity_analysis() {
    std::cout << "\n== ANALYSIS: Data Skew (Zipf Alpha) vs. Error ==\n";
    std::cout << std::setw(10) << "Skew (z)" << " | " << std::setw(12) << "CMS Error" << " | " << std::setw(12) << "CS Error" << "\n";
    std::cout << "----------------------------------------------------\n";

    std::vector<double> skews = {0.0, 0.5, 1.0, 1.5, 2.0};
    int W = 1024, D = 5;

    for (double z : skews) {
        StreamGenerator gen(1000);
        auto stream = (z == 0) ? gen.generate_uniform(50000) : gen.generate_zipfian(50000, z);
        auto truth = gen.get_ground_truth(stream);

        CountMinSketch cms(W, D);
        CountSketch cs(W, D);
        for (int x : stream) { cms.update(x); cs.update(x); }

        // Evaluation on the #1 Heavy Hitter
        int top_id = -1, top_c = 0;
        for (auto& [id, c] : truth) if (c > top_c) { top_c = c; top_id = id; }

        double cms_err = (std::abs(cms.query(top_id) - top_c) / (double)top_c) * 100;
        double cs_err = (std::abs(cs.query(top_id) - top_c) / (double)top_c) * 100;

        std::cout << std::setw(10) << z << " | " << std::setw(11) << cms_err << "% | " << std::setw(11) << cs_err << "%\n";
    }
}
// ============================================================================
// Driver
// ============================================================================
int run_tests() {
    std::cout << "Running sketch project test suite\n";

    SECTION("Hash");
    test_hash_determinism();
    test_hash_independence();

    SECTION("StreamGenerator");
    test_generator_uniform();
    test_generator_zipfian();
    test_generator_ground_truth_exact();

    SECTION("CountMinSketch");
    test_cms_one_sided_error();
    test_cms_heavy_hitter_accuracy();

    SECTION("CountSketch");
    test_cs_unbiased_top_items();

    SECTION("TopKHeap");
    test_topk_basic();
    test_topk_duplicate_updates();
    test_topk_correctness_on_stream();

    SECTION("Integration: Sketch + TopK");
    test_integration_cms_topk();
    test_integration_cs_topk();
 
    SECTION("Analysis & Evaluation");
    test_accuracy_vs_memory_analysis();
    test_skew_sensitivity_analysis();


    std::cout << "\n---\n";
    std::cout << "Tests run: " << tests_run
              << "  | Failed: " << tests_failed << "\n";
    return tests_failed == 0 ? 0 : 1;
}

