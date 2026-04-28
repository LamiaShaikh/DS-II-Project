#include "CountSketch.h"

// ============================================================================
// CountSketch (Charikar, Chen, Farach-Colton 2002)
// ----------------------------------------------------------------------------
// Count-Sketch uses TWO independent hash families per row:
//   * h_i : item -> column index in [0, width)
//   * s_i : item -> sign in {-1, +1}
//
// update(x):
//     for i in [0, depth):
//         table[i][h_i(x)] += s_i(x)
//
// query(x):
//     for i in [0, depth):
//         est_i = table[i][h_i(x)] * s_i(x)
//     return median(est_i)
//
// Because the signs are +/-1 with equal probability, collisions from
// other items add a zero-mean noise term. Taking the median across the
// d rows cancels out much of this noise, giving an UNBIASED estimator
// with higher variance than Count-Min (which is biased but has lower
// variance because it only ever over-counts).
// ============================================================================

CountSketch::CountSketch(int w, int d) : BaseSketch(w, d) {}

// ----------------------------------------------------------------------------
// get_sign: the sign hash s_i for row `seed`.
//
// We call raw_hash() (the UN-modded 32-bit mixer from BaseSketch) and
// then take the low bit. This keeps s_i statistically independent of
// h_i, which is essential for the unbiasedness proof of Count-Sketch.
//
// Bug that used to be here:
//     `hash(item, seed + 1001) % 2`
// hash() already does `% width`, so `% 2` on top of it couples the sign
// to `width`. Using raw_hash() fixes that.
// ----------------------------------------------------------------------------
int CountSketch::get_sign(int item, int seed) const {
    // Use a well-separated seed offset so s_i is uncorrelated with h_i
    // even though both are derived from the same mixer.
    uint32_t s = raw_hash(item, seed + 1001);
    return (s & 1u) ? +1 : -1;
}

// ----------------------------------------------------------------------------
// update: add +/-1 to exactly one bucket in each of the d rows.
// ----------------------------------------------------------------------------
void CountSketch::update(int item) {
    for (int i = 0; i < depth; ++i) {
        uint32_t idx = hash(item, i);
        table[i][idx] += get_sign(item, i);
    }
}

// ----------------------------------------------------------------------------
// query: read each row's bucket, multiply back by the sign (so that the
// item's own contribution adds up coherently and collisions stay random),
// then take the median via nth_element for an O(d) average-case query.
// ----------------------------------------------------------------------------
int CountSketch::query(int item) {
    std::vector<int> estimates(depth);
    for (int i = 0; i < depth; ++i) {
        uint32_t idx = hash(item, i);
        estimates[i] = table[i][idx] * get_sign(item, i);
    }

    // Median-of-d pooling. nth_element is O(d) average, which is optimal
    // here -- a full sort would be O(d log d).
    std::nth_element(estimates.begin(),
                     estimates.begin() + depth / 2,
                     estimates.end());
    return estimates[depth / 2];
}
