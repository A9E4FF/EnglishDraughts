// Text formats used by the command line and the Hub protocol. They follow
// FrisianDraughts' Scan 3.1 conventions, adapted to the 8x8 board.
//
//   Text move:  "32-28" (quiet), "28x19" (capture). A capture lists the captured
//               squares only when they are needed to tell two moves apart: "28x19x23".
//   Hub move:   "28x19x23": from, "x" (capture) or "-", to, then every captured square.
//   Position:   Hub: one side character ('W' or 'B') then one character per square in
//               standard order (32 characters): w b W B e (white man, black man,
//               white king, black king, empty).
//               FEN: "W:W21,22,K23-25:B1-12" (side to move, then the white and black pieces).

#pragma once

#include <string>

#include "board.hpp"

namespace draughts {

// Text notation as the terminal prints it, given the position the move is played from.
std::string move_to_text(const Position& pos, const Move& m);

// Hub notation, always listing every captured square.
std::string move_to_hub(const Move& m);

enum class ParseStatus { Ok, BadInput, Illegal };

// Reads a text move (as typed in the terminal) and matches it to a legal move.
// BadInput: the text is not in move notation. Illegal: it matches no legal move or is ambiguous.
ParseStatus move_from_text(const Position& pos, const std::string& text, Move& out);

// Reads a Hub move and matches it to a legal move. Illegal means it is not a legal move.
ParseStatus move_from_hub(const Position& pos, const std::string& text, Move& out);

// The board display used by the terminal, followed by the side to move or the result.
std::string board_display(const Position& pos);

std::string pos_to_fen(const Position& pos);
bool        pos_from_fen(const std::string& text, Position& out);  // false if invalid

std::string pos_to_hub(const Position& pos);
bool        pos_from_hub(const std::string& text, Position& out);  // false if invalid

std::string side_name(Color c);  // "white" or "black"

} // namespace draughts
