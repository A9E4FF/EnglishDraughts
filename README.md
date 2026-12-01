# EnglishDraughts

English (American) draughts in C++. The first milestone is the rules core, with
a command line interface and computer opponent to follow.

## Status

- `src/board.hpp`, `src/board.cpp`: board, move generation and move application
  for English draughts, with standard 1 to 32 numbering.
- `tests/rules_test.cpp`: rules tests and random playouts.
- `docs/AUDIT_FRISIAN.md`: audit of the FrisianDraughts base repository.

## Build and test

    make test

Requires a C++17 compiler (g++ or clang++).

## Notation

Squares are numbered 1 to 32 as in standard English draughts. Black starts on
1 to 12, White on 21 to 32, and White moves first. A step is written `22-18`, a
capture `22x15` or, for several jumps, `22x15x6`.

## Licence

GPL-3.0, see `LICENSE`.

## Windows executable

`draughts.exe` in the repository root is a Windows console build, statically linked.
It was cross-compiled on Linux with MinGW-w64 (`make windows`). It has not been run on Windows.
Run it from a console with `draughts.exe --you white --depth 6`.
