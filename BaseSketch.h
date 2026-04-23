#ifndef BASESKETCH_H
#define BASESKETCH_H

#include <vector>
#include <cstdint>

class BaseSketch {
protected:
    int width;
    int depth;
    // The core 2D structure
    std::vector<std::vector<int>> table;

    // Standard MurmurHash3-based seeding logic
    // Used by all child classes to ensure d-independent hash functions
// Add this helper for raw 32-bit values
uint32_t raw_hash(int item, int seed) {
    uint32_t h = seed ^ item;
    h ^= h >> 16;
    h *= 0x85ebca6b;
    h ^= h >> 13;
    h *= 0xc2b2ae35;
    h ^= h >> 16;
    return h; // No % width here
}

uint32_t hash(int item, int seed) {
    return raw_hash(item, seed) % width;
}

public:
    BaseSketch(int w, int d) : width(w), depth(d), table(d, std::vector<int>(w, 0)) {}
    virtual ~BaseSketch() {}

    // Pure virtual functions to be implemented by CMS and CS
    virtual void update(int item) = 0;
    virtual int query(int item) = 0;

    int getWidth() const { return width; }
    int getDepth() const { return depth; }
};

#endif