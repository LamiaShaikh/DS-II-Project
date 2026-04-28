#ifndef COUNTSKETCH_H
#define COUNTSKETCH_H

#include "BaseSketch.h"
#include <vector>
#include <algorithm>

// ============================================================================
// CountSketch: an unbiased sketch using signed +/-1 increments and median
// pooling. See CountSketch.cpp for the full discussion.
// ============================================================================
class CountSketch : public BaseSketch {
private:
    // Sign hash s_i : item -> {-1, +1}. Independent of the column hash h_i.
    int get_sign(int item, int seed) const;

public:
    CountSketch(int w, int d);

    void update(int item) override;
    int  query(int item)  override;
};

#endif
