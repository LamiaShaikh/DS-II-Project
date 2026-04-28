# CS201 Data Structures II -- Sketching Project

**Comparative Analysis and Implementation of Sketching Algorithms for
Frequent Item Detection in Data Streams**

Group 6 -- Emaan Asad, Lamia Munir Shaikh, Muhammad Basim Hussain
Instructor: Sir Mobeen Movania

---

## What this project does

It implements two probabilistic sketch data structures from scratch in
C++20 -- **Count-Min Sketch (CMS)** and **Count-Sketch (CS)** -- and
compares them experimentally on four questions posed by the proposal:

| Objective | Question | Where it lives |
|-----------|----------|----------------|
| 1 | Can each sketch be built single-pass with an integrated Top-K heap? | `SketchWithTopK.h`, `experiment_throughput` |
| 2 | How does min-pooling (biased) compare to median-pooling (unbiased) across data skews? | `experiment_pooling` |
| 3 | How much "sketch noise" from low-frequency items corrupts the Top-K ranking? | `experiment_noise` |
| 4 | How does the memory footprint scale with data skew for each sketch? | `experiment_memory` |

---

## File map

```
.
├── BaseSketch.h         -- abstract base class, hash family, 2D table
├── CountMinSketch.{h,cpp}  -- +1 updates, min-pool query
├── CountSketch.{h,cpp}     -- +/-1 signed updates, median-pool query
├── TopKHeap.h           -- bounded min-heap for heavy-hitter tracking
├── SketchWithTopK.h     -- glues a sketch to the Top-K heap
├── StreamGenerators.h   -- Uniform and Zipfian stream generators
├── experiments.{h,cpp}  -- the four experiment drivers
├── tests.cpp            -- unit tests (hand-rolled; no external deps)
├── main.cpp             -- CLI dispatcher
├── Makefile
├── scripts/
│   └── plot_results.py  -- turns CSVs into PNG plots
├── results/             -- experiment CSVs (generated)
└── plots/               -- plot PNGs (generated)
```

---

## Build

Requires `g++` with `-std=c++20` support (g++ 10 or newer), GNU make.

```bash
make              # optimized-ish build (-O2)
make release      # fully optimized (-O3 -DNDEBUG)
make debug        # -O0 -g with AddressSanitizer + UBSan
```

The binary is called `sketch`.

---

## Run

```bash
./sketch test                   # run the full unit test suite
./sketch demo                   # quick smoke run on a tiny stream
./sketch pooling    [outDir]    # Objective 2
./sketch noise      [outDir]    # Objective 3
./sketch memory     [outDir]    # Objective 4
./sketch throughput [outDir]    # Objective 1
./sketch all        [outDir]    # run every experiment
```

Default `outDir` is `./results`. Each experiment drops one CSV there.

Generate the plots:

```bash
make plots           # runs all experiments, then plot_results.py
```

PNGs land in `./plots/`.

---

## What changed from the starter code

The starter had the four core files (`BaseSketch.h`,
`CountMinSketch.{h,cpp}`, `CountSketch.{h,cpp}`, `StreamGenerators.h`)
and nothing else -- no `main`, no way to compile, no tests, and no
experiments. Added:

1. **Fixed a real bug** in `CountSketch::get_sign`. The old version was
   `hash(item, seed+1001) % 2`, where `hash()` already does `% width`.
   Taking `% 2` on top of a value that was already modded by `width`
   couples the sign to `width`, breaking the independence between
   column hash and sign hash that Count-Sketch's unbiasedness proof
   depends on. Fixed by splitting the hash into `raw_hash()` (full
   32-bit mixer) and `hash()` (mod-width). `get_sign` now uses
   `raw_hash`.

2. **Added the Top-K Min-Heap** (`TopKHeap.h`) -- the proposal
   explicitly required it in Objective 1 and it wasn't there.

3. **Added `SketchWithTopK`** which wires the sketch + heap into a
   single integrated data structure.

4. **Added a 193-case test suite** (`tests.cpp`) covering hashing,
   stream generators, both sketches, the heap, and end-to-end
   integration. Also verifies CMS's one-sided-error property and
   CS's near-unbiasedness on real streams.

5. **Added the four experiment drivers** (`experiments.cpp`) that
   directly correspond to Objectives 1-4.

6. **Added `main.cpp`** + **`Makefile`** + **plot script** + **README**
   so the project actually builds, runs, and produces deliverables.

Tested with AddressSanitizer + UBSan -- clean.

---

## Expected results vs observed

The proposal's "Expected Outcomes" section predicted:

- **CMS consistently over-estimates** -> confirmed. `mean_bias > 0`
  everywhere in `pooling.csv`.
- **CS is unbiased, higher variance** -> confirmed. `mean_bias ~ 0`,
  `std_err >= CMS std_err` at low z.
- **CMS memory independent of skew** -> confirmed. CMS counters fixed
  at `ceil(e/eps) * ceil(ln(1/delta)) = 272 * 5 = 1360` across all z.
- **CS memory shrinks with skew (for z > 0.5)** -> confirmed. CS
  counters drop from 2325 at z=0.75 to 50 at z=2.0.
- **Under high skew, both sketches nail the Top-K** -> confirmed.
  Precision@K reaches 1.0 for both at z >= 1.

The one interesting wrinkle: at very high z (>= 1.75) the CS memory
formula predicts such a tiny sketch (70 counters, 50 counters) that
collision noise starts dominating for the long tail, pushing its
average relative error on top-K back up. This is exactly the
"asymptotically smaller but fragile at small sizes" story the Charikar
et al. paper warns about, and is a nice illustration of why both
sketches have a place.
