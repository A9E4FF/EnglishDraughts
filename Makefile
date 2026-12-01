CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pedantic

CORE := src/board.cpp src/engine.cpp

all: draughts rules_test engine_test

draughts: src/main.cpp $(CORE) src/board.hpp src/engine.hpp
	$(CXX) $(CXXFLAGS) -Isrc -o $@ src/main.cpp $(CORE)

rules_test: tests/rules_test.cpp src/board.cpp src/board.hpp
	$(CXX) $(CXXFLAGS) -Isrc -o $@ tests/rules_test.cpp src/board.cpp

engine_test: tests/engine_test.cpp $(CORE) src/board.hpp src/engine.hpp
	$(CXX) $(CXXFLAGS) -Isrc -o $@ tests/engine_test.cpp $(CORE)

test: rules_test engine_test draughts
	./rules_test
	./engine_test
	printf 'moves\nquit\n' | ./draughts --depth 2 > /dev/null
	@echo "smoke test passed"

clean:
	rm -f draughts rules_test engine_test

.PHONY: all test clean

# Windows console build (MinGW-w64, statically linked so it runs without extra DLLs).
WIN_CXX ?= x86_64-w64-mingw32-g++-posix

windows: draughts.exe

draughts.exe: src/main.cpp $(CORE) src/board.hpp src/engine.hpp
	$(WIN_CXX) $(CXXFLAGS) -static -static-libgcc -static-libstdc++ -Isrc -o $@ src/main.cpp $(CORE)

.PHONY: windows
