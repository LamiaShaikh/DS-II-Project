#include "experiments.h"
#include "CountMinSketch.h"
#include "CountSketch.h"
#include "StreamGenerators.h"
#include <iostream>
#include <fstream>
#include <chrono>
#include <cmath>

// Helper to calculate Mean Relative Error (MRE) for Top-K items
double calculate_mre(BaseSketch* sketch, const std::unordered_map<int, int>& truth, int k) {
    double total_error = 0;
    int count = 0;
    // We analyze the top k most frequent items from ground truth
    for (auto const& [id, freq] : truth) {
        if (count >= k) break;
        int estimate = sketch->query(id);
        total_error += (double)std::abs(estimate - freq) / freq;
        count++;
    }
    return total_error / k;
}

// Objective 4: Simplified Memory Efficiency vs Data Skew
int experiment_memory(const std::string& outDir) {
    std::ofstream outFile(outDir + "/memory_efficiency.csv");
    outFile << "Skew,Algorithm,PredictedWidth,Depth,TotalCounters\n";

    // Target Accuracy: 1% error (epsilon) and 99% confidence (delta)
    const double eps = 0.01;
    const double delta = 0.01;
    const double e_constant = 2.71828; // Euler's number

    // Test across different Zipfian skews
    std::vector<double> skews = {0.25, 0.5, 1.0, 1.5, 2.0};

    // Calculate fixed dimensions for all tests
    int d = static_cast<int>(std::ceil(std::log(1.0 / delta))); // ln(1/delta)
    int w_cms = static_cast<int>(std::ceil(e_constant / eps));  // e/eps

    for (double z : skews) {
        std::cout << "  Calculating memory for skew z=" << z << "..." << std::endl;

        // Formula for Count-Sketch: Size decreases as skew increases (z > 0.5)
        int w_cs;
        if (z <= 0.5) {
            w_cs = w_cms; // Use standard size for uniform/low skew
        } else {
            // Theoretical scaling: (1/eps)^(1/z)
            double raw_cs_width = std::pow(1.0 / eps, 1.0 / z);
            w_cs = static_cast<int>(std::ceil(std::max(2.0, raw_cs_width)));
        }

        // Record how many total counters (memory cells) each algorithm needs
        outFile << z << ",CMS," << w_cms << "," << d << "," << (w_cms * d) << "\n";
        outFile << z << ",CS," << w_cs << "," << d << "," << (w_cs * d) << "\n";
    }

    return 0;
}

int experiment_pooling(const std::string& outDir) {
    std::ofstream outFile(outDir + "/pooling_analysis.csv");
    outFile << "Skew,Algorithm,Estimate,TrueFreq,Bias\n";
    
    StreamGenerator gen(2000);
    auto stream = gen.generate_zipfian(500000, 1.1);
    auto truth = gen.get_ground_truth(stream);

    CountMinSketch cms(1000, 5);
    CountSketch cs(1000, 5);

    for (int x : stream) {
        cms.update(x);
        cs.update(x);
    }

    for (int i = 0; i < 20; ++i) { // Sample top items
        int true_f = truth[i];
        outFile << 1.1 << ",CMS," << cms.query(i) << "," << true_f << "," << (cms.query(i) - true_f) << "\n";
        outFile << 1.1 << ",CS," << cs.query(i) << "," << true_f << "," << (cs.query(i) - true_f) << "\n";
    }
    return 0;
}

int experiment_throughput(const std::string& outDir) {
    // Basic implementation for single-pass performance
    StreamGenerator gen(10000);
    auto stream = gen.generate_uniform(1000000);
    CountMinSketch cms(2000, 5);

    auto start = std::chrono::high_resolution_clock::now();
    for (int x : stream) cms.update(x);
    auto end = std::chrono::high_resolution_clock::now();

    std::ofstream outFile(outDir + "/throughput.txt");
    outFile << "Items/sec: " << 1000000.0 / std::chrono::duration<double>(end - start).count() << "\n";
    return 0;
}

// Objective 3: Noise Evaluation (Including Uniform Test)
int experiment_noise(const std::string& outDir) {
    std::ofstream outFile(outDir + "/noise_evaluation.csv");
    outFile << "Distribution,Algorithm,AvgRelativeError\n";

    StreamGenerator gen(5000);
    int total_elements = 1000000;
    
    std::vector<std::pair<std::string, std::vector<int>>> scenarios = {
        {"Zipfian_1.5", gen.generate_zipfian(total_elements, 1.5)},
        {"Uniform", gen.generate_uniform(total_elements)}
    };

    for (auto& scenario : scenarios) {
        CountMinSketch cms(500, 5); // Low width to induce heavy noise
        CountSketch cs(500, 5);
        
        for (int x : scenario.second) {
            cms.update(x);
            cs.update(x);
        }

        auto truth = gen.get_ground_truth(scenario.second);
        
        // Calculate average error across all unique items to measure background noise impact
        double cms_err = 0, cs_err = 0;
        for(auto const& [id, freq] : truth) {
            cms_err += (double)std::abs(cms.query(id) - freq) / freq;
            cs_err += (double)std::abs(cs.query(id) - freq) / freq;
        }

        outFile << scenario.first << ",CMS," << (cms_err / truth.size()) << "\n";
        outFile << scenario.first << ",CS," << (cs_err / truth.size()) << "\n";
    }
    return 0;
}