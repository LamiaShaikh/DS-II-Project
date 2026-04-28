#include "CountMinSketch.h"

// ============================================================================
// CountMinSketch -- implementation
// ----------------------------------------------------------------------------
// update(x):
//     for i in [0, depth):
//         table[i][h_i(x)] += 1
//
// query(x):
//     for i in [0, depth):
//         est_i = table[i][h_i(x)]
//     return min(est_i)
//
// Why min? Every bucket contains the true count of x plus collisions
// from OTHER items. All of those "other" contributions are
// non-negative (all updates are +1). So every row's bucket is an
// over-estimate, and the tightest over-estimate is the minimum --
// giving us the classic one-sided error bound.
// ============================================================================

CountMinSketch::CountMinSketch(int w, int d) : BaseSketch(w, d) {}

void CountMinSketch::update(int item) {
    for (int i = 0; i < depth; ++i) {
        uint32_t idx = hash(item, i);
        table[i][idx]++;
    }
}

int CountMinSketch::query(int item) {
    int estimate = INT_MAX;
    for (int i = 0; i < depth; ++i) {
        uint32_t idx = hash(item, i);
        // Min-pooling: the tightest over-estimate across d rows.
        estimate = std::min(estimate, table[i][idx]);
    }
    return estimate;
}
