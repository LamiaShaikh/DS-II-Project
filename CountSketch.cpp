#include "CountSketch.h"

CountSketch::CountSketch(int w, int d) : BaseSketch(w, d) {}

int CountSketch::get_sign(int item, int seed) {
    // We use a different seed offset for the sign hash to ensure independence
    uint32_t s = hash(item, seed + 1001); 
    return (s % 2 == 0) ? 1 : -1;
}

void CountSketch::update(int item) {
    for (int i = 0; i < depth; ++i) {
        uint32_t idx = hash(item, i);
        table[i][idx] += get_sign(item, i); // Unbiased increment/decrement
    }
}

int CountSketch::query(int item) {
    std::vector<int> estimates(depth);
    for (int i = 0; i < depth; ++i) {
        uint32_t idx = hash(item, i);
        estimates[i] = table[i][idx] * get_sign(item, i);
    }

    // Objective 2: Median-pooling logic
    // We use nth_element to find the median in O(d) time
    std::nth_element(estimates.begin(), estimates.begin() + depth / 2, estimates.end());
    return estimates[depth / 2];
}