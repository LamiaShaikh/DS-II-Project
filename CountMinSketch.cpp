#include "CountMinSketch.h"

CountMinSketch::CountMinSketch(int w, int d) : BaseSketch(w, d) {}

void CountMinSketch::update(int item) {
    for (int i = 0; i < depth; ++i) {
        uint32_t idx = hash(item, i);
        table[i][idx]++; // Basic increment logic
    }
}

int CountMinSketch::query(int item) {
    int estimate = INT_MAX;
    for (int i = 0; i < depth; ++i) {
        uint32_t idx = hash(item, i);
        // Objective 2: Min-pooling logic
        estimate = std::min(estimate, table[i][idx]);
    }
    return estimate;
}