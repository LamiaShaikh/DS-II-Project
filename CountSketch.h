#ifndef COUNTSKETCH_H
#define COUNTSKETCH_H

#include "BaseSketch.h"
#include <vector>
#include <algorithm>

class CountSketch : public BaseSketch {
private:
    int get_sign(int item, int seed);
public:
    CountSketch(int w, int d);
    void update(int item) override;
    int query(int item) override;
};

#endif