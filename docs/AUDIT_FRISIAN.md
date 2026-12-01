# Audit: FrisianDraughts as a base for English draughts

Read-only audit of `A9E4FF/FrisianDraughts` (Scan 3.1 engine, Frisian variant).
Files read: `scan/src/common.hpp`, `gen.cpp`, `bit.cpp`, `pos.cpp`, `var.hpp`,
`bb_index.cpp`, `hash.cpp`, `nnet.cpp`, `scan.ini`, `README.md`, `RELEASE_NOTES_v0.1.md`,
`UPSTREAM.md`, `tools/difftest.cpp`.

## Conclusion

Do not port the Scan code to 8x8. The rules are different, the board geometry is
hard-wired to 10x10, and the data (evaluation network, opening book, endgame
databases) is trained for Frisian. The English rules core is therefore written from
scratch in `src/board.cpp`, using a simple 32-square array. The FrisianDraughts
repository is kept as a reference for the search and command line ideas, and for
its testing approach.

## Findings

1. **Board geometry is hard-wired to 10x10.** `common.hpp` defines `File_Size` and
   `Rank_Size` as 10, `Dense_Size` as 50, and `Square_Size` as 63 for a "13x10 board".
   `Bit`'s constructor asserts a fixed 50-square mask (`0x7DF3EF9F7CFBE7DF`). The
   step increments `I1=6`, `J1=7` and `K1`, `L1` assume a padded 10-wide layout. A
   bitboard port to 8x8 means redoing the masks, increments and square mapping.
   That is high effort and high risk.
2. **Frisian-only rules are in the move generator.** `gen.cpp` contains:
   - the "wolf" rule (a king may not keep moving after three quiet moves by the same king),
   - men capturing sideways (orthogonal captures via `K1`/`L1`, under `var::Frisian`).
   English men capture only diagonally, so this code has no use here.
3. **Promotion rank is hard-wired.** `gen_promotions` uses `Rank_Size - 2`.
4. **The evaluation is trained for Frisian.** `data/eval_frisian.net` uses 9 windows
   of 4x4 squares over the 50-square board. `book_frisian` and the endgame database
   code (`bb_*`, with `wolf` indexing) are Frisian only. All of these would need to be
   replaced or retrained for English draughts.
5. **Hashing and endgame keys include the wolf** (`hash.cpp`, `bb_index.cpp`), so they
   also need changes.
6. **Reusable ideas.** The engine skeleton (search, transposition table, Hub
   protocol) is generic. `tools/difftest.cpp` is a useful model: it compares the engine
   against an independent array-based reference through perft and random playouts.
   The English rules core in this repository follows that idea, with its own tests.
7. **Licence.** Scan is GPL-3.0 (`UPSTREAM.md`). Code copied or adapted from it would
   carry GPL-3.0 obligations. This repository was started without a licence file, and
   the English core was written from the rules rather than from Scan's sources. The
   licence for this repository still needs an owner decision before any Scan code is
   added.

## English rules implemented (`src/board.cpp`)

| Rule | Implemented |
|---|---|
| 8x8 board, 32 dark squares, standard numbering 1..32 | yes |
| Men move one step diagonally forward | yes |
| Men capture diagonally, backward too, not sideways | yes |
| Kings move and capture one square at a time, in all four directions (no flying kings) | yes |
| Capture is compulsory | yes |
| Maximum-capture rule | yes |
| Captured pieces stay on the board until the move ends (block, and cannot be jumped twice) | yes |
| Promotion only when the move ends on the far rank | yes |
| Side with no legal move loses | yes (`legal_moves()` returns empty) |

Not yet covered by tests: a man that passes the promotion rank during a capture and
keeps capturing (it must not promote), and a king that changes direction mid-capture.
The random playouts exercise both implicitly, but there is no direct test.

## Verification status

- `make test` passes: start position (7 legal moves), forced capture, backward man
  capture, promotion, king steps and captures, blocked king capture, maximum-capture
  rule, and 300 random games checking invariants after every move.
- Perft counts have **not** been checked against an external reference table yet.
  That is the next verification step.
