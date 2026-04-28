#ifndef COUNTMINSKETCH_H
#define COUNTMINSKETCH_H

#include "BaseSketch.h"
#include <algorithm>
#include <climits>

// ============================================================================
// CountMinSketch (Cormode & Muthukrishnan 2005)
//
// Uses d independent hash functions. On update(x), increments one cell per
// row. On query(x), returns the MINIMUM over the d cells that x hashes to.
// This gives a ONE-SIDED error: estimates are always >= true count.
// ============================================================================
class CountMinSketch : public BaseSketch {
public:
    CountMinSketch(int w, int d);

    void update(int item) override;
    int  query(int item)  override;
};

#endif
