// English draughts rules: board, move generation and move application.
//
// Board: 8x8, 32 playable dark squares. Standard numbering 1..32 (internally 0..31).
//   Row 0 is the top (Black's back rank), row 7 the bottom (White's back rank).
//   Dark squares are those where (row + col) is odd.
//   Black starts on 1..12, White on 21..32, White moves first.
//
// Rules implemented (English / American checkers):
//   * Men move one square diagonally forward; they capture diagonally in any
//     direction (backward captures are allowed).
//   * Kings move one square diagonally in any direction. They capture the same way
//     as men: jump an adjacent enemy piece onto the empty square directly beyond it.
//     There are no flying kings in English draughts.
//   * Capturing is compulsory, and a capture sequence must be continued while
//     possible. If several sequences exist, the one taking the most pieces must
//     be played.
//   * A piece that is captured stays on the board until the move is finished, so
//     it blocks other jumps and cannot be jumped twice.
//   * A man is promoted only if its move ends on the far rank. Passing over the
//     far rank during a capture does not promote it.
//   * A side with no legal move loses.

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace draughts {

enum class Color : uint8_t { White, Black };
enum class Piece : uint8_t { Empty, WhiteMan, WhiteKing, BlackMan, BlackKing };

constexpr int kSquares = 32;

struct Move {
    int from = -1;            // internal square index 0..31
    std::vector<int> path;    // landing squares in order; path.back() is the destination
    uint32_t captured = 0;    // bit i set means square i was captured

    int to() const { return path.back(); }
    int captures() const;     // number of pieces taken
};

// Square helpers. Internal index i corresponds to standard number i + 1.
int         square_row(int i);
int         square_col(int i);
int         square_index(int row, int col);   // -1 if off the board or a light square
std::string move_notation(const Move& m);     // "22-18" for a step, "22x15x8" for captures

class Position {
public:
    Position();                 // empty board, White to move
    static Position start();    // standard starting position, White to move

    Piece at(int i) const { return sq_[i]; }
    void put(int i, Piece p) { sq_[i] = p; }

    Color to_move() const { return turn_; }
    void set_to_move(Color c) { turn_ = c; }

    // All legal moves for the side to move. Empty means the side to move has lost.
    std::vector<Move> legal_moves() const;

    // Applies a move returned by legal_moves() and passes the turn.
    void apply(const Move& m);

    int  count(Color c) const;  // number of pieces (men and kings) of colour c
    std::string diagram() const;

private:
    std::array<Piece, kSquares> sq_{};
    Color turn_ = Color::White;
};

bool is_king(Piece p);
Color owner(Piece p);  // requires p != Piece::Empty

// Finds the legal move that matches `text`: "22-18", "22x15", "22x15x8", or
// "22x8" when only the start and end square are needed to identify it.
// Returns false and sets `error` if no legal move matches or the text is ambiguous.
bool parse_move(const Position& pos, const std::string& text, Move& out, std::string& error);

} // namespace draughts
