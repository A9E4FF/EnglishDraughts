// Computer opponent for English draughts: fixed-depth negamax with alpha-beta
// pruning and a simple evaluation (material, advancement, king centre).
//
// Pattern-based evaluation and self-training are not part of this version.

#pragma once

#include <cstdint>

#include "board.hpp"

namespace draughts {

struct SearchResult {
    bool has_move = false;   // false if the side to move has no legal move
    Move best;               // the chosen move (valid when has_move)
    int score = 0;           // in centipawns, from the side to move's view
    uint64_t nodes = 0;      // positions searched
};

// Score for a win or loss by no legal move. Larger than any material score.
constexpr int kMateScore = 100000;

// Static evaluation from the point of view of the side to move.
int evaluate(const Position& pos);

// Searches `depth` plies (at least 1) and returns the best move for the side to move.
SearchResult search(const Position& pos, int depth);

} // namespace draughts
