#ifndef SKETCHWITHTOPK_H
#define SKETCHWITHTOPK_H

#include "BaseSketch.h"
#include "TopKHeap.h"
#include <memory>

// ============================================================================
// SketchWithTopK
// ----------------------------------------------------------------------------
// Combines a BaseSketch (CMS or CS) with a TopKHeap so that the K heaviest
// hitters are maintained continuously as the stream is consumed.
//
// Proposal reference:
//   Objective 1: "high-performance, single-pass implementations of the
//                 Count-Min Sketch (CMS) and Count Sketch (CS) data
//                 structures, each integrated with a Top-K Min-Heap
//                 for real-time tracking."
//
// API
// ---
//   insert(x):   do one sketch update, then re-query the sketch for x
//                and offer the fresh estimate to the heap.
//   query(x):    direct sketch query (for individual-item error analysis).
//   topK():      snapshot the heap's current ranking.
//
// Why re-query after every update?
//   For CMS the post-update estimate of x is always >= pre-update by 1,
//   but the "correct" top-K value is the current estimate, so we just
//   ask the sketch. For CS the estimate can even go DOWN (because other
//   items may have pushed through cells with opposing signs) -- so the
//   re-query is genuinely necessary there.
// ============================================================================

class SketchWithTopK {
private:
    std::unique_ptr<BaseSketch> sketch;
    TopKHeap heap;

public:
    // Takes OWNERSHIP of the sketch. Caller constructs the sketch with
    // whatever dimensions it wants and hands it over:
    //     SketchWithTopK cms(std::make_unique<CountMinSketch>(w,d), K);
    SketchWithTopK(std::unique_ptr<BaseSketch> s, int K)
        : sketch(std::move(s)), heap(K) {}

    // ------------------------------------------------------------------
    // Stream-facing API: called once per arriving item.
    // ------------------------------------------------------------------
    void insert(int item) {
        sketch->update(item);
        int est = sketch->query(item);
        heap.offer(item, est);
    }

    // Direct probe into the sketch, bypassing the heap. Used by error
    // experiments that want to measure raw sketch accuracy.
    int query(int item) { return sketch->query(item); }

    // Snapshot the heap's current top-K (freq, item) pairs, sorted
    // descending by frequency.
    std::vector<TopKHeap::Entry> topK() const { return heap.topK(); }

    // Pass-through accessors for experiment drivers.
    int      width()           const { return sketch->getWidth(); }
    int      depth()           const { return sketch->getDepth(); }
    long long totalCounters()  const { return sketch->totalCounters(); }
};

#endif
