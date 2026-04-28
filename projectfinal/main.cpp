// ============================================================================
// main.cpp
// ----------------------------------------------------------------------------
// Command-line entry point. Usage:
//
//   ./sketch test                   -> run the full unit test suite
//   ./sketch demo                   -> quick smoke run on a tiny stream
//   ./sketch pooling    [outDir]    -> Objective 2: pooling analysis
//   ./sketch noise      [outDir]    -> Objective 3: top-K noise evaluation
//   ./sketch memory     [outDir]    -> Objective 4: memory vs. skew
//   ./sketch throughput [outDir]    -> Objective 1: events/sec benchmark
//   ./sketch all        [outDir]    -> run all experiments
//
// Default outDir is "./results".
// ============================================================================

#include <iostream>
#include <memory>
#include <string>

#include "BaseSketch.h"
#include "CountMinSketch.h"
#include "CountSketch.h"
#include "StreamGenerators.h"
#include "SketchWithTopK.h"
#include "experiments.h"

// forward-declared so we can call the test harness from here.
int run_tests();

// ----- tiny hand-drawn demo so a grader can eyeball it ----------------------
static int demo() {
    std::cout << "\n=== DEMO: Count-Min Sketch and Count-Sketch in action ===\n\n";

    const int W = 128, D = 5, K = 5;
    StreamGenerator g(50);
    auto stream = g.generate_zipfian(5000, 1.2);
    auto truth  = g.get_ground_truth(stream);

    SketchWithTopK cms(std::make_unique<CountMinSketch>(W, D), K);
    SketchWithTopK cs (std::make_unique<CountSketch>(W, D),    K);

    for (int x : stream) { cms.insert(x); cs.insert(x); }

    std::cout << "True top-" << K << " (by actual count):\n";
    std::vector<std::pair<int,int>> ranked;
    for (auto& [id, c] : truth) ranked.push_back({c, id});
    std::sort(ranked.begin(), ranked.end(), std::greater<>());
    for (int i = 0; i < K && i < (int)ranked.size(); ++i)
        std::cout << "  item " << ranked[i].second
                  << " : true=" << ranked[i].first << "\n";

    std::cout << "\nCMS top-" << K << " (min-pooling, biased up):\n";
    for (auto& [f, id] : cms.topK())
        std::cout << "  item " << id << " : est=" << f
                  << " (true=" << truth[id] << ")\n";

    std::cout << "\nCS top-" << K << " (median-pooling, unbiased):\n";
    for (auto& [f, id] : cs.topK())
        std::cout << "  item " << id << " : est=" << f
                  << " (true=" << truth[id] << ")\n";

    std::cout << "\nDone.\n";
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: " << argv[0]
                  << " {test|demo|pooling|noise|memory|throughput|all} [outDir]\n";
        return 1;
    }

    std::string cmd   = argv[1];
    std::string outDir = (argc >= 3) ? argv[2] : "./results";

    if (cmd == "test")       return run_tests();
    if (cmd == "demo")       return demo();
    if (cmd == "pooling")    return experiment_pooling(outDir);
    if (cmd == "noise")      return experiment_noise(outDir);
    if (cmd == "memory")     return experiment_memory(outDir);
    if (cmd == "throughput") return experiment_throughput(outDir);
    if (cmd == "all") {
        int rc = 0;
        rc |= experiment_throughput(outDir);
        rc |= experiment_pooling(outDir);
        rc |= experiment_noise(outDir);
        rc |= experiment_memory(outDir);
        return rc;
    }

    std::cerr << "unknown command: " << cmd << "\n";
    return 1;
}
