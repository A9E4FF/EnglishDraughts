CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pedantic

CORE := src/board.cpp src/notation.cpp src/engine.cpp
CLI  := src/terminal.cpp src/hub.cpp src/main.cpp
ALL  := $(CORE) $(CLI)

all: draughts rules_test engine_test

draughts: $(ALL) src/*.hpp
	$(CXX) $(CXXFLAGS) -pthread -Isrc -o $@ $(ALL)

rules_test: tests/rules_test.cpp src/board.cpp src/board.hpp src/notation.cpp src/notation.hpp
	$(CXX) $(CXXFLAGS) -Isrc -o $@ tests/rules_test.cpp src/board.cpp src/notation.cpp

engine_test: tests/engine_test.cpp $(CORE) src/*.hpp
	$(CXX) $(CXXFLAGS) -pthread -Isrc -o $@ tests/engine_test.cpp $(CORE)

test: rules_test engine_test draughts
	./rules_test
	./engine_test
	printf 'moves\nquit\n' | ./draughts > /dev/null
	@echo "smoke test passed"

# Windows console build (MinGW-w64, statically linked so it runs without extra DLLs).
WIN_CXX ?= x86_64-w64-mingw32-g++-posix

windows: draughts.exe

draughts.exe: $(ALL) src/*.hpp
	$(WIN_CXX) $(CXXFLAGS) -static -static-libgcc -static-libstdc++ -pthread -Isrc -o $@ $(ALL)

clean:
	rm -f draughts draughts.exe rules_test engine_test

.PHONY: all test clean windows
