#ifndef EXPERIMENTS_H
#define EXPERIMENTS_H

#include <string>

// Each experiment runs self-contained and writes its CSV output into
// the directory passed in `outDir`. Returns 0 on success.

// Objective 2: Pooling Analysis (Bias vs Variance across data skews)
//   Sweeps Zipfian z-parameter, measures CMS bias and CS variance for
//   heavy hitters.
int experiment_pooling(const std::string& outDir);

// Objective 3: Noise Evaluation (Top-K Integrity under sketch noise)
//   Measures Precision@K and Kendall-tau rank agreement for both sketches.
int experiment_noise(const std::string& outDir);

// Objective 4: Memory Efficiency vs Data Skew
//   For each z, reports how big each sketch needs to be to hit a target
//   accuracy (epsilon, delta). CS shrinks with skew; CMS is independent of it.
int experiment_memory(const std::string& outDir);

// Objective 1 sanity + performance: single-pass throughput benchmark.
int experiment_throughput(const std::string& outDir);

#endif
