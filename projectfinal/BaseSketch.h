#ifndef BASESKETCH_H
#define BASESKETCH_H

#include <vector>
#include <cstdint>

// ============================================================================
// BaseSketch
// ----------------------------------------------------------------------------
// Abstract base class for both Count-Min Sketch (CMS) and Count-Sketch (CS).
//
// Both sketches share the same underlying machinery:
//   * A 2D table of counters with `depth` rows and `width` columns.
//     Each row is indexed by an independent hash function.
//   * A hashing scheme that produces d-independent column indices,
//     one per row.
//
// What differs between CMS and CS is:
//   * HOW update() writes into those cells (plain +1 vs signed +/-1).
//   * HOW query()  reads them back (min-pool vs median-pool).
//
// Design note on hashing
// ----------------------
// We keep two hash helpers:
//   * raw_hash(item, seed) -> a full 32-bit pseudo-random value.
//                             Good for sign hashes, bucket derivation,
//                             anything that should NOT be modulo-coupled
//                             to `width`.
//   * hash(item, seed)     -> raw_hash(item, seed) % width.
//                             Used to map an item into a column index.
//
// The previous version of this file used a single `hash()` that returned
// `raw % width`, and Count-Sketch then took `hash() % 2` to derive its
// sign. That made the sign statistically tied to `width` (e.g. when width
// is even, even-indexed buckets always mapped to the same sign), which
// breaks the independence assumption of Count-Sketch. Splitting the
// helpers fixes this cleanly.
// ============================================================================
class BaseSketch {
protected:
    int width;   // number of columns / buckets per row (w in the paper)
    int depth;   // number of hash functions / rows    (d in the paper)

    // The 2D counter matrix. Integers are fine for our experiments;
    // signed is important for Count-Sketch where values can go negative.
    std::vector<std::vector<int>> table;

    // ------------------------------------------------------------------
    // raw_hash: produces a 32-bit mixed value for a given (item, seed).
    // This is the MurmurHash3 finalizer (fmix32) applied to `seed XOR item`.
    // It is cheap, has very good avalanche properties, and combined with
    // different seeds gives us the d independent hash functions we need.
    // ------------------------------------------------------------------
    static uint32_t raw_hash(int item, int seed) {
        uint32_t h = static_cast<uint32_t>(seed) ^ static_cast<uint32_t>(item);
        h ^= h >> 16;
        h *= 0x85ebca6bU;
        h ^= h >> 13;
        h *= 0xc2b2ae35U;
        h ^= h >> 16;
        return h;
    }

    // ------------------------------------------------------------------
    // hash: maps (item, seed) to a column index in [0, width).
    // Used by every row to pick which bucket to touch.
    // ------------------------------------------------------------------
    uint32_t hash(int item, int seed) const {
        return raw_hash(item, seed) % static_cast<uint32_t>(width);
    }

public:
    BaseSketch(int w, int d)
        : width(w), depth(d), table(d, std::vector<int>(w, 0)) {}

    virtual ~BaseSketch() {}

    // Pure virtual: subclasses define their own update/query semantics.
    virtual void update(int item) = 0;
    virtual int  query(int item)  = 0;

    // Accessors ---------------------------------------------------------
    int getWidth() const { return width; }
    int getDepth() const { return depth; }

    // Total counters in the sketch. Used for memory-efficiency analysis
    // (Objective 4). Memory in bytes is roughly totalCounters * sizeof(int).
    long long totalCounters() const {
        return static_cast<long long>(width) * static_cast<long long>(depth);
    }
};

#endif
