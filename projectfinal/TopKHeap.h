#ifndef TOPKHEAP_H
#define TOPKHEAP_H

#include <vector>
#include <unordered_map>
#include <algorithm>
#include <utility>

// ============================================================================
// TopKHeap
// ----------------------------------------------------------------------------
// A bounded "heavy hitters" tracker. Maintains at most K items with the
// largest estimated frequencies seen so far.
//
// The invariant:
//     * We store exactly min(K, distinct items ever offered) pairs.
//     * The ROOT of the heap has the SMALLEST estimate among the K we kept.
//       That's why it's a MIN-heap: when a new candidate arrives with a
//       bigger estimate than the root, we evict the root in O(log K).
//
// Why a min-heap (not max)?
//     We want to answer "is this item bigger than the weakest survivor?"
//     in O(1). A min-heap puts the weakest survivor on top.
//
// Implementation detail
//     std::priority_queue is a MAX-heap by default. We invert it into a
//     min-heap by using std::greater<> as the comparator. We also keep a
//     std::unordered_map<item_id, current_estimate> so we can tell
//     whether an item is already in the heap and avoid inserting
//     duplicates.
//
// "Stale estimate" caveat (documented for honesty):
//     When an item that's already in the heap sees its estimate grow,
//     we don't rebalance in-place -- we just update the map. The
//     priority_queue node keeps the old, smaller value. This is called
//     a "lazy" heap. When we finally extract the top-K, we scan the
//     map (source of truth) and produce the correctly-sorted list.
//     The only place the stale value matters is the root-comparison
//     shortcut, which is conservative: in the worst case we over-insert
//     and then trim at the end. This is exactly how DGIM/Metwally-style
//     heavy-hitter structures avoid the "decrease-key" cost on a binary
//     heap.
// ============================================================================

class TopKHeap {
public:
    // Pair = (estimated_frequency, item_id). We want the heap ordered by
    // frequency, so that's the first field.
    using Entry = std::pair<int, int>;

private:
    int K;

    // Source of truth for "what estimate do we currently believe for item x?"
    // Also tells us cheaply whether x is already tracked.
    std::unordered_map<int, int> inHeap;

    // The underlying min-heap, used only as a fast "who is the weakest
    // tracked item right now?" oracle. May contain stale (freq, id)
    // entries -- see the caveat above.
    std::vector<Entry> heap;

    // ---- Internal min-heap helpers (raw comparator semantics) ----
    // std::make_heap / push_heap / pop_heap default to max-heap with
    // operator<. We supply a comparator that reverses the ordering so
    // the SMALLEST frequency sits at the root.
    struct MinCmp {
        bool operator()(const Entry& a, const Entry& b) const {
            return a.first > b.first; // "a is 'less' if its freq is bigger"
        }
    };

public:
    explicit TopKHeap(int k) : K(k) {
        heap.reserve(static_cast<size_t>(k));
    }

    // ------------------------------------------------------------------
    // offer(item, newEstimate)
    //
    // Called on every stream update, right after the sketch has refreshed
    // its estimate for `item`. Semantics:
    //
    //     1. If item is already tracked, update its recorded estimate.
    //        (We also push a fresh (newEstimate, item) pair onto the heap
    //         so the root reflects current numbers when possible. Old
    //         stale entries are ignored at extraction time.)
    //
    //     2. Otherwise, if we have room (< K items tracked), insert.
    //
    //     3. Otherwise, compare against the current weakest tracked item.
    //        If newEstimate beats it, evict the weakest and insert the
    //        newcomer.
    // ------------------------------------------------------------------
    void offer(int item, int newEstimate) {
        auto it = inHeap.find(item);

        if (it != inHeap.end()) {
            // Case 1: already in the top-K. Just update the true estimate
            // in the map. Push a fresh node so root comparisons stay fresh;
            // stale duplicates will be skipped at topK() time.
            it->second = newEstimate;
            heap.push_back({newEstimate, item});
            std::push_heap(heap.begin(), heap.end(), MinCmp{});
            return;
        }

        if (static_cast<int>(inHeap.size()) < K) {
            // Case 2: we still have slots to fill.
            inHeap[item] = newEstimate;
            heap.push_back({newEstimate, item});
            std::push_heap(heap.begin(), heap.end(), MinCmp{});
            return;
        }

        // Case 3: heap is full. Drop stale roots until we find one whose
        // recorded estimate matches the map -- that's the current weakest
        // survivor we can trust.
        while (!heap.empty()) {
            const Entry& top = heap.front();
            auto mapIt = inHeap.find(top.second);
            if (mapIt != inHeap.end() && mapIt->second == top.first) {
                break; // root is fresh
            }
            // Root is stale (either the item was already evicted, or its
            // estimate has since grown). Discard and try again.
            std::pop_heap(heap.begin(), heap.end(), MinCmp{});
            heap.pop_back();
        }

        if (heap.empty()) {
            // All K slots turned out to be stale and got cleaned out.
            // Insert freely -- unusual but possible after many updates.
            inHeap[item] = newEstimate;
            heap.push_back({newEstimate, item});
            std::push_heap(heap.begin(), heap.end(), MinCmp{});
            return;
        }

        const Entry weakest = heap.front();
        if (newEstimate > weakest.first) {
            // Evict the weakest tracked item entirely.
            std::pop_heap(heap.begin(), heap.end(), MinCmp{});
            heap.pop_back();
            inHeap.erase(weakest.second);

            // Insert the newcomer.
            inHeap[item] = newEstimate;
            heap.push_back({newEstimate, item});
            std::push_heap(heap.begin(), heap.end(), MinCmp{});
        }
        // else: newcomer is not strong enough to join -- do nothing.
    }

    // ------------------------------------------------------------------
    // topK(): return (item, freq) pairs sorted by frequency DESCENDING.
    //
    // We build the answer from the map (source of truth), NOT from the
    // heap, which may contain stale entries. We sort at the very end so
    // the caller gets a ready-to-use ranked list.
    // ------------------------------------------------------------------
    std::vector<Entry> topK() const {
        std::vector<Entry> out;
        out.reserve(inHeap.size());
        for (const auto& [itemId, freq] : inHeap) {
            out.push_back({freq, itemId});
        }
        // Sort by frequency descending, breaking ties by item id for
        // determinism (makes experiment output reproducible).
        std::sort(out.begin(), out.end(),
                  [](const Entry& a, const Entry& b) {
                      if (a.first != b.first) return a.first > b.first;
                      return a.second < b.second;
                  });
        return out;
    }

    // Number of items currently tracked (<= K).
    int size() const { return static_cast<int>(inHeap.size()); }

    // Is this item currently among the tracked heavy hitters?
    bool contains(int item) const {
        return inHeap.find(item) != inHeap.end();
    }
};

#endif
