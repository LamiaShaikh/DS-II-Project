#ifndef TOPKTRACKER_H
#define TOPKTRACKER_H

#include "BaseSketch.h"
#include <vector>
#include <queue>
#include <unordered_map>

struct HeapNode {
    int item_id;
    int frequency;

    // Min-heap: smallest frequency stays at the top
    bool operator>(const HeapNode& other) const {
        return frequency > other.frequency;
    }
};

class TopKTracker {
private:
    BaseSketch* sketch;
    int k;
    
    // Stores the current Top-K elements
    std::priority_queue<HeapNode, std::vector<HeapNode>, std::greater<HeapNode>> minHeap;
    
    // Quick lookup: item_id -> current_estimated_frequency
    std::unordered_map<int, int> topItems;

public:
    TopKTracker(BaseSketch* s, int k_val) : sketch(s), k(k_val) {}

    void process(int item) {
        // 1. Update the sketch
        sketch->update(item);
        
        // 2. Get the new frequency estimate
        int estimate = sketch->query(item);

        // 3. Heap Logic
        if (topItems.count(item)) {
            // Already in Top-K, update its estimate
            topItems[item] = estimate;
            refreshHeap();
        } else if (topItems.size() < k) {
            // Heap not full, just add it
            topItems[item] = estimate;
            refreshHeap();
        } else if (estimate > minHeap.top().frequency) {
            // New heavy hitter found: remove smallest, add new one
            topItems.erase(minHeap.top().item_id);
            topItems[item] = estimate;
            refreshHeap();
        }
    }

    void refreshHeap() {
        // Rebuild heap from map (Efficient for small k)
        std::priority_queue<HeapNode, std::vector<HeapNode>, std::greater<HeapNode>> newHeap;
        for (auto const& [id, freq] : topItems) {
            newHeap.push({id, freq});
        }
        minHeap = std::move(newHeap);
    }

    std::unordered_map<int, int> getResults() { return topItems;}
};

#endif