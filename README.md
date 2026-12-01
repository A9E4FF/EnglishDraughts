# EnglishDraughts

English (American) draughts in C++: a rules core, a computer opponent, and a
command line interface that matches the interface of FrisianDraughts' Scan 3.1
engine (text mode and the Hub protocol), except that the board is 8x8.

## Build and test

    make            # draughts, rules_test, engine_test
    make test       # runs the tests and a short scripted game
    make windows    # draughts.exe, Windows console build (MinGW-w64, static)

Requires a C++17 compiler (g++ or clang++).

## Running

    ./draughts              text mode: play in the terminal (as in Scan)
    ./draughts hub         Hub protocol on standard input and output (as in Scan "hub")

Text mode commands are the same as in Scan: `0`, `1`, `2` (who plays), `g` (computer
plays your side), `u`, `ua`, `r`, `ra` (undo and redo), `n` (new game), `b` (board),
`game`, `fen [<FEN>]`, `depth <n>`, `nodes <n>`, `time <seconds>`, `h` (help), `q` (quit).
Type a move, for example `22-18`, `22x15` or `22x6` (two jumps).
An empty line plays a forced move.

The Hub protocol is the one in Scan's `protocol.txt` (version 2): `hub`, `set-param`,
`init`, `pos`, `level`, `go think|ponder|analyze`, `ponder-hit`, `stop`, `new-game`,
`ping`, `quit`, with `info` and `done` replies.

## Notation

Squares are numbered 1 to 32, as in Scan's 10x10 numbering. Black starts on 1 to 12,
White on 21 to 32, and White moves first. Dark squares are the playable squares.

- A quiet move is written `22-18`.
- A capture is written `from x to`, and the captured squares are added only where
  needed to tell two moves apart: `22x15`, or `22x15x8` if a second move with the same
  start and end exists.
- In the Hub protocol every captured square is listed: `22x6x10x18`.

## Rules (`src/board.cpp`)

| Rule | Implemented |
|---|---|
| 8x8 board, 32 dark squares | yes |
| Men move one step diagonally forward | yes |
| Men capture diagonally, backward too, not sideways | yes |
| Kings move and capture one square at a time, in all four directions (no flying kings) | yes |
| Capture is compulsory | yes |
| Maximum-capture (majority) rule | yes |
| Captured pieces stay on the board until the move ends, and all are removed then | yes |
| Promotion only when the move ends on the far rank | yes |
| Side with no legal move loses | yes |

## Search (`src/engine.cpp`)

Iterative deepening negamax with alpha-beta pruning. The evaluation counts material
(man 100, king 160 centipawns), advancement and king centre. Scores are shown in men,
as Scan does (`0.02` is 2 centipawns). A mate or loss by having no moves scores
±99 men. Limits: depth, nodes and time, as in Scan. The default is 5 seconds per move.

## Differences from FrisianDraughts (Scan 3.1)

These parts of Scan are not in EnglishDraughts:

- **DXP mode** (`scan dxp`): not implemented. `./draughts dxp` prints usage.
- **Configuration file** `scan.ini`: not read. Options are set with the commands and
  `set-param`, as in Scan's text and Hub modes.
- **Opening book, endgame bitbases, transposition table, threads**: not in this engine.
  The `new-game` command is accepted and does nothing.
- **Hub parameters**: only `variant` (value `english`) is declared.
- **`info` lines** have no `mean-depth` field, and the terminal's mean-depth column
  shows the search depth. Scan averages the depth reached at the leaves.
- **Pattern evaluation and self-training**: planned for later.

## Hub protocol notes

- A reader thread takes lines from standard input. It answers `ping` at once, and
  `stop` and `ponder-hit` also take effect while a search runs, including when they
  follow a `go` that has not started yet.
- `level time=... moves=... inc=...` uses a simple policy: the remaining time divided by
  the moves to go (30 if unknown), plus the increment. The protocol does not define this.

## Licence

GPL-3.0, see `LICENSE`.

## Windows executable

`draughts.exe` in the repository root is a Windows console build, statically linked.
It was cross-compiled on Linux with MinGW-w64 (`make windows`). It has not been run on
Windows.
