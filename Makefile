CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pedantic

all: rules_test

rules_test: tests/rules_test.cpp src/board.cpp src/board.hpp
	$(CXX) $(CXXFLAGS) -Isrc -o $@ tests/rules_test.cpp src/board.cpp

test: rules_test
	./rules_test

clean:
	rm -f rules_test

.PHONY: all test clean
