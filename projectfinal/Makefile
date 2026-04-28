# ============================================================================
# Makefile -- build the CS201 sketching project
#
# Targets:
#   make            -> builds `sketch` (default)
#   make release    -> optimized build (-O3)
#   make debug      -> debug build   (-O0 -g -fsanitize=address,undefined)
#   make test       -> builds and runs the test suite
#   make demo       -> builds and runs the small demo
#   make all_exp    -> runs every experiment and drops CSVs in ./results/
#   make plots      -> (requires python3 + matplotlib) produces PNGs
#   make clean      -> removes build artefacts
#
# Requires: g++ with -std=c++20 support (g++ 10+), GNU make.
# ============================================================================

CXX       ?= g++
CXXSTD     = -std=c++20
WARN       = -Wall -Wextra -Wpedantic
OPT       ?= -O2
CXXFLAGS   = $(CXXSTD) $(WARN) $(OPT)

SRC        = CountMinSketch.cpp CountSketch.cpp experiments.cpp tests.cpp main.cpp
OBJ        = $(SRC:.cpp=.o)
BIN        = sketch

.PHONY: all release debug test demo all_exp plots clean

all: $(BIN)

release: OPT = -O3 -DNDEBUG
release: clean $(BIN)

debug: OPT = -O0 -g -fsanitize=address,undefined
debug: clean $(BIN)

$(BIN): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: $(BIN)
	./$(BIN) test

demo: $(BIN)
	./$(BIN) demo

all_exp: $(BIN)
	mkdir -p results
	./$(BIN) all results

plots: all_exp
	python3 scripts/plot_results.py results plots

clean:
	rm -f $(OBJ) $(BIN)
