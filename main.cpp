#include <iostream>
#include "experiments.h"

int main() {
    // Use the current directory instead of creating a new "results" folder
    std::string outDir = "."; 

    std::cout << "   Sketch Analysis Experimental Suite      " << std::endl;


    // 1. Throughput & Sanity (Objective 1)
    std::cout << "\n[1/4] Running Throughput Benchmarks..." << std::endl;
    if (experiment_throughput(outDir) == 0) {
        std::cout << " throughput.txt" << std::endl;
    }

    // 2. Pooling Analysis: Min vs Median (Objective 2)
    std::cout << "[2/4] Running Pooling Analysis (Bias vs Variance)..." << std::endl;
    if (experiment_pooling(outDir) == 0) {
        std::cout << "pooling_analysis.csv" << std::endl;
    }

    // 3. Noise Evaluation: Top-K Integrity (Objective 3)
    std::cout << "[3/4] Running Noise Evaluation..." << std::endl;
    if (experiment_noise(outDir) == 0) {
        std::cout << "noise_evaluation.csv" << std::endl;
    }

    // 4. Memory Efficiency vs Data Skew (Objective 4)
    std::cout << "[4/4] Running Memory Efficiency Sweep..." << std::endl;
    if (experiment_memory(outDir) == 0) {
        std::cout << "memory_efficiency.csv" << std::endl;
    }

    std::cout << "All experiments complete" << std::endl;
   

    return 0;
}