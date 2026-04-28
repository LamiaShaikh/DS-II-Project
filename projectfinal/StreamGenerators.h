#ifndef STREAMGENERATORS_H
#define STREAMGENERATORS_H

#include <vector>
#include <random>
#include <cmath>
#include <unordered_map>

class StreamGenerator {
private:
    int n_unique;
    std::mt19937 gen;

public:
    StreamGenerator(int unique_items) : n_unique(unique_items), gen(42) {}

    // Uniform Distribution: Every item has 1/N chance
    std::vector<int> generate_uniform(int size) {
        std::vector<int> stream;
        std::uniform_int_distribution<> dis(0, n_unique - 1);
        for (int i = 0; i < size; ++i) {
            stream.push_back(dis(gen));
        }
        return stream;
    }

    // Zipfian Distribution: Few items are very frequent
    // alpha (z-parameter) controls the skewness
    std::vector<int> generate_zipfian(int size, double alpha) {
        std::vector<int> stream;
        std::vector<double> probabilities;
        double zeta = 0.0;
        
        // Calculate Generalized Harmonic Number
        for (int i = 1; i <= n_unique; ++i) {
            zeta += 1.0 / std::pow(i, alpha);
        }

        // Build CDF
        std::vector<double> cdf;
        double sum = 0.0;
        for (int i = 1; i <= n_unique; ++i) {
            sum += (1.0 / std::pow(i, alpha)) / zeta;
            cdf.push_back(sum);
        }

        std::uniform_real_distribution<> dis(0.0, 1.0);
        for (int i = 0; i < size; ++i) {
            double r = dis(gen);
            // Use binary search to find the item in the CDF
            auto it = std::lower_bound(cdf.begin(), cdf.end(), r);
            stream.push_back(std::distance(cdf.begin(), it));
        }
        return stream;
    }

    // Utility to get Ground Truth
    std::unordered_map<int, int> get_ground_truth(const std::vector<int>& stream) {
        std::unordered_map<int, int> counts;
        for (int x : stream) counts[x]++;
        return counts;
    }
};

#endif