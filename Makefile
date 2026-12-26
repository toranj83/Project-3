CXX := g++
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Wpedantic -pthread
SRC := $(wildcard src/*.cpp)

minijudge: $(SRC) $(wildcard src/*.hpp)
	$(CXX) $(CXXFLAGS) $(SRC) -o $@

test: minijudge
	python3 tests/check.py

clean:
	rm -f minijudge

.PHONY: test clean
