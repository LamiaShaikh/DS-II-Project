#ifndef COUNTMINSKETCH_H
#define COUNTMINSKETCH_H

#include "BaseSketch.h"
#include <algorithm>
#include <climits>

class CountMinSketch : public BaseSketch {
public:
    CountMinSketch(int w, int d);
    void update(int item) override;
    int query(int item) override;
};

#endif