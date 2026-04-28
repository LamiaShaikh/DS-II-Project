// ============================================================================
// experiments.cpp
// ----------------------------------------------------------------------------
// Implements the four experiments described in the project proposal.
//
//  Objective 1: Throughput benchmark (experiment_throughput)
//               --- confirms single-pass performance for CMS and CS with the
//                   integrated Top-K heap.
//
//  Objective 2: Pooling Analysis (experiment_pooling)
//               --- Min-pooling bias (CMS) vs Median-pooling variance (CS)
//                   across Zipfian z-parameter sweeps.
//
//  Objective 3: Noise Evaluation (experiment_noise)
//               --- Precision@K and rank-agreement (Kendall-tau-like) of the
//                   top-K heap for both sketches as z varies.
//
//  Objective 4: Memory Efficiency vs Data Skew (experiment_memory)
//               --- for each z, report the memory footprint (total counters)
//                   required to keep heavy-hitter error under a fixed target.
//
// Every experiment writes its results to a CSV inside `outDir/` so the
// Python plotting script can render them without any further parsing.
// ============================================================================

#include "experiments.h"
#include "BaseSketch.h"
#include "CountMinSketch.h"
#include "CountSketch.h"
#include "StreamGenerators.h"
#include "SketchWithTopK.h"
#include "TopKHeap.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;


static void ensureDir(const std::string& path) {
    fs::create_directories(path);
}

// Sort items by true frequency descending and return the top-K item ids.
static std::vector<int> trueTopK(const std::unordered_map<int,int>& truth,
                                 int K) {
    std::vector<std::pair<int,int>> ranked; 
    ranked.reserve(truth.size());
    for (auto& [id, c] : truth) ranked.push_back({c, id});
    std::sort(ranked.begin(), ranked.end(),
              [](auto& a, auto& b) {
                  if (a.first != b.first) return a.first > b.first;
                  return a.second < b.second;
              });
    std::vector<int> ids;
    for (int i = 0; i < K && i < static_cast<int>(ranked.size()); ++i)
        ids.push_back(ranked[i].second);
    return ids;
}

// Precision@K: fraction of the sketch-reported top-K that are actually
// in the true top-K.
static double precision_at_k(const std::vector<int>& got,
                             const std::vector<int>& truth) {
    if (got.empty()) return 0.0;
    std::unordered_set<int> truthSet(truth.begin(), truth.end());
    int hits = 0;
    for (int id : got) if (truthSet.count(id)) ++hits;
    return static_cast<double>(hits) / got.size();
}

// A simple rank-agreement measure: average position error of the items
// that appear in both lists. Lower is better. Returns 0 if lists are
// identically ordered, up to K-1 in the worst case.
static double rank_error(const std::vector<int>& got,
                         const std::vector<int>& truth) {
    std::unordered_map<int,int> truthRank;
    for (int i = 0; i < static_cast<int>(truth.size()); ++i)
        truthRank[truth[i]] = i;
    int totalErr = 0, counted = 0;
    for (int i = 0; i < static_cast<int>(got.size()); ++i) {
        auto it = truthRank.find(got[i]);
        if (it != truthRank.end()) {
            totalErr += std::abs(i - it->second);
            ++counted;
        }
    }
    return counted == 0 ? 0.0 : static_cast<double>(totalErr) / counted;
}

// ============================================================================
// Objective 1: Throughput
// ----------------------------------------------------------------------------
// We push a big uniform stream and a big Zipfian stream through each sketch,
// with the TopK heap enabled, and time the whole single pass. This validates
// that the implementation is truly single-pass and measures events/second.
// ============================================================================
int experiment_throughput(const std::string& outDir) {
    ensureDir(outDir);
    const int  N_UNIQUE = 10000;
    const int  STREAM   = 1'000'000;
    const int  W = 4096, D = 5, K = 50;

    StreamGenerator gen(N_UNIQUE);
    auto uni = gen.generate_uniform(STREAM);
    auto zipf = gen.generate_zipfian(STREAM, 1.2);

    std::ofstream out(outDir + "/throughput.csv");
    out << "sketch,distribution,events,seconds,events_per_sec\n";

    auto time_pass = [&](auto& s, const std::vector<int>& stream) {
        auto t0 = std::chrono::high_resolution_clock::now();
        for (int x : stream) s.insert(x);
        auto t1 = std::chrono::high_resolution_clock::now();
        return std::chrono::duration<double>(t1 - t0).count();
    };

    {
        SketchWithTopK cms(std::make_unique<CountMinSketch>(W, D), K);
        double t = time_pass(cms, uni);
        out << "CMS,uniform,"   << STREAM << "," << t << "," << (STREAM / t) << "\n";
    }
    {
        SketchWithTopK cms(std::make_unique<CountMinSketch>(W, D), K);
        double t = time_pass(cms, zipf);
        out << "CMS,zipf_1.2," << STREAM << "," << t << "," << (STREAM / t) << "\n";
    }
    {
        SketchWithTopK cs(std::make_unique<CountSketch>(W, D), K);
        double t = time_pass(cs, uni);
        out << "CS,uniform,"    << STREAM << "," << t << "," << (STREAM / t) << "\n";
    }
    {
        SketchWithTopK cs(std::make_unique<CountSketch>(W, D), K);
        double t = time_pass(cs, zipf);
        out << "CS,zipf_1.2,"  << STREAM << "," << t << "," << (STREAM / t) << "\n";
    }
    std::cout << "Wrote " << outDir << "/throughput.csv\n";
    return 0;
}

// ============================================================================
// Objective 2: Pooling Analysis (Bias vs Variance)
// ----------------------------------------------------------------------------
// For each z in a sweep, we generate a Zipfian stream and compute for each
// sketch:
//   * mean_bias_topK   : average of (estimate - true) / true over top-K items.
//                         CMS should stay positive; CS should hover near 0.
//   * std_err_topK     : empirical standard deviation of (estimate - true)
//                         over REPS independent seeds. CS is expected to be
//                         higher than CMS.
// Memory budget is held fixed so the only thing varying is z and the method.
// ============================================================================
int experiment_pooling(const std::string& outDir) {
    ensureDir(outDir);
    const int  W = 1024, D = 5;
    const int  N_UNIQUE = 5000;
    const int  STREAM   = 100'000;
    const int  TOPK     = 20;
    const int  REPS     = 5;
    const std::vector<double> zs = {0.0, 0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 1.75};

    std::ofstream out(outDir + "/pooling.csv");
    out << "z,sketch,mean_bias,std_err,avg_rel_err\n";

    for (double z : zs) {
        std::cout << "  [pooling] z=" << z << "\n";

        // For "uniform" (z=0) we use generate_uniform; generate_zipfian
        // with alpha=0 would divide by n (fine) but this stays cleaner.
        auto makeStream = [&](int seedBump) {
            StreamGenerator g(N_UNIQUE + seedBump);
            return (z < 1e-9) ? g.generate_uniform(STREAM)
                              : g.generate_zipfian(STREAM, z);
        };

        std::vector<std::vector<int>> streams(REPS);
        std::vector<std::unordered_map<int,int>> truths(REPS);
        for (int r = 0; r < REPS; ++r) {
            streams[r] = makeStream(r);
            StreamGenerator tmp(N_UNIQUE);
            truths[r]  = tmp.get_ground_truth(streams[r]);
        }

        // ----- CMS -----
        {
            std::vector<double> relErrs;
            for (int r = 0; r < REPS; ++r) {
                CountMinSketch cms(W, D);
                for (int x : streams[r]) cms.update(x);
                auto top = trueTopK(truths[r], TOPK);
                for (int id : top) {
                    int c = truths[r][id];
                    if (c == 0) continue;
                    int est = cms.query(id);
                    relErrs.push_back((est - c) / static_cast<double>(c));
                }
            }
            double mean = 0;
            for (double v : relErrs) mean += v;
            mean /= relErrs.size();
            double var = 0;
            for (double v : relErrs) var += (v - mean) * (v - mean);
            var /= relErrs.size();
            double absmean = 0;
            for (double v : relErrs) absmean += std::fabs(v);
            absmean /= relErrs.size();
            out << z << ",CMS," << mean << "," << std::sqrt(var)
                << "," << absmean << "\n";
        }
        // ----- CS -----
        {
            std::vector<double> relErrs;
            for (int r = 0; r < REPS; ++r) {
                CountSketch cs(W, D);
                for (int x : streams[r]) cs.update(x);
                auto top = trueTopK(truths[r], TOPK);
                for (int id : top) {
                    int c = truths[r][id];
                    if (c == 0) continue;
                    int est = cs.query(id);
                    relErrs.push_back((est - c) / static_cast<double>(c));
                }
            }
            double mean = 0;
            for (double v : relErrs) mean += v;
            mean /= relErrs.size();
            double var = 0;
            for (double v : relErrs) var += (v - mean) * (v - mean);
            var /= relErrs.size();
            double absmean = 0;
            for (double v : relErrs) absmean += std::fabs(v);
            absmean /= relErrs.size();
            out << z << ",CS," << mean << "," << std::sqrt(var)
                << "," << absmean << "\n";
        }
    }

    std::cout << "Wrote " << outDir << "/pooling.csv\n";
    return 0;
}

// ============================================================================
// Objective 3: Noise Evaluation (Top-K integrity)
// ----------------------------------------------------------------------------
// Use the integrated SketchWithTopK to extract the sketch's top-K live. Then
// compare against the true top-K by:
//   * Precision@K: set overlap
//   * rank_error : average positional displacement of shared items
// across a sweep of z values. Both sketches use the same dimensions.
// ============================================================================
int experiment_noise(const std::string& outDir) {
    ensureDir(outDir);
    const int  W = 1024, D = 5, K = 20;
    const int  N_UNIQUE = 5000;
    const int  STREAM   = 200'000;
    const std::vector<double> zs = {0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0};

    std::ofstream out(outDir + "/noise.csv");
    out << "z,sketch,precision_at_k,rank_error\n";

    for (double z : zs) {
        std::cout << "  [noise] z=" << z << "\n";
        StreamGenerator g(N_UNIQUE);
        auto stream = g.generate_zipfian(STREAM, z);
        auto truth  = g.get_ground_truth(stream);
        auto goldTopK = trueTopK(truth, K);

        auto runOne = [&](std::unique_ptr<BaseSketch> s, const char* name) {
            SketchWithTopK w(std::move(s), K);
            for (int x : stream) w.insert(x);
            std::vector<int> got;
            for (auto& [f, id] : w.topK()) got.push_back(id);
            double p = precision_at_k(got, goldTopK);
            double r = rank_error(got, goldTopK);
            out << z << "," << name << "," << p << "," << r << "\n";
        };

        runOne(std::make_unique<CountMinSketch>(W, D), "CMS");
        runOne(std::make_unique<CountSketch>(W, D),    "CS");
    }
    std::cout << "Wrote " << outDir << "/noise.csv\n";
    return 0;
}

// ============================================================================
// Objective 4: Memory Efficiency vs Data Skew
// ----------------------------------------------------------------------------
// We sweep z. For each z we compute, via the theoretical formulas from the
// papers, the (w, d) dimensions needed for each sketch to achieve target
// accuracy (epsilon, delta) on the heavy-hitter problem.
//
//   CMS (Cormode-Muthukrishnan):
//       w = ceil(e / eps), d = ceil(ln(1/delta))
//   CS  (Charikar-Chen-Farach-Colton):
//       Under Zipfian with parameter z > 0.5, the width scales as
//       O((1/eps)^(1/z))  -- hence CS shrinks with more skew.
//       We use a standard expression from the literature:
//           w_CS(z, eps) = ceil( max(2, (1.0/eps)^(1/z) ) )  for z > 0.5
//           w_CS(z, eps) = ceil(e / eps)                     for z <= 0.5
//       d_CS = ceil(ln(1/delta))
//
// For each z we write:
//   * w_cms, d_cms, counters_cms   (constant across z)
//   * w_cs,  d_cs,  counters_cs    (decreases as z grows past 0.5)
//
// The experiment also empirically verifies the predicted accuracy on a
// real stream, so we can contrast "theoretical counters required" vs
// "observed average relative error" at those dimensions.
// ============================================================================
int experiment_memory(const std::string& outDir) {
    ensureDir(outDir);
    const double eps   = 0.01;
    const double delta = 0.01;
    const int  N_UNIQUE = 5000;
    const int  STREAM   = 100'000;
    const int  TOPK     = 20;
    const std::vector<double> zs = {0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0};

    std::ofstream out(outDir + "/memory.csv");
    out << "z,sketch,w,d,counters,avg_rel_err\n";

    const double e = std::exp(1.0);
    const int d_any = static_cast<int>(std::ceil(std::log(1.0 / delta)));

    for (double z : zs) {
        std::cout << "  [memory] z=" << z << "\n";

        // --- Theoretical dimensions ---
        int w_cms = static_cast<int>(std::ceil(e / eps));

        int w_cs;
        if (z <= 0.5) {
            w_cs = static_cast<int>(std::ceil(e / eps));
        } else {
            double raw = std::pow(1.0 / eps, 1.0 / z);
            w_cs = static_cast<int>(std::ceil(std::max(2.0, raw)));
        }

        // --- Build the streams and measure empirical top-K error ---
        StreamGenerator g(N_UNIQUE);
        auto stream = g.generate_zipfian(STREAM, z);
        auto truth  = g.get_ground_truth(stream);
        auto top    = trueTopK(truth, TOPK);

        auto measure = [&](BaseSketch& s) {
            for (int x : stream) s.update(x);
            double acc = 0; int n = 0;
            for (int id : top) {
                int c = truth[id];
                if (c == 0) continue;
                int est = s.query(id);
                acc += std::fabs(est - c) / static_cast<double>(c);
                ++n;
            }
            return n == 0 ? 0.0 : acc / n;
        };

        {
            CountMinSketch cms(w_cms, d_any);
            double err = measure(cms);
            out << z << ",CMS," << w_cms << "," << d_any << ","
                << (static_cast<long long>(w_cms) * d_any) << "," << err << "\n";
        }
        {
            CountSketch cs(w_cs, d_any);
            double err = measure(cs);
            out << z << ",CS," << w_cs << "," << d_any << ","
                << (static_cast<long long>(w_cs) * d_any) << "," << err << "\n";
        }
    }
    std::cout << "Wrote " << outDir << "/memory.csv\n";
    return 0;
}
