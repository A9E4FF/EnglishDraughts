// Computer opponent for English draughts: iterative deepening negamax with
// alpha-beta pruning and a simple evaluation (material, advancement, king centre).
//
// Scores are in centipawns (100 per man) from the side to move's point of view.
// A mate, or a loss by having no legal move, scores kMateScore minus the ply.

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <vector>

#include "board.hpp"

namespace draughts {

constexpr int kMateScore = 9900;   // shown as 99.00 men

struct SearchLimits {
    int depth = 0;          // 0: no depth limit
    uint64_t nodes = 0;     // 0: no node limit
    double seconds = 0.0;   // 0: no time limit
};

// Shared between the search and whoever controls it (the Hub reader thread).
struct SearchControl {
    std::atomic<bool> stop{false};       // ends the search as soon as possible
    std::atomic<bool> pondering{false};  // while true the clock does not run yet
};

struct SearchInfo {
    int depth = 0;
    int score = 0;
    uint64_t nodes = 0;
    double seconds = 0.0;
    std::vector<Move> pv;
};

using InfoCallback = std::function<void(const SearchInfo&)>;

struct SearchResult {
    bool has_move = false;      // false if the side to move has no legal move
    Move best;
    bool has_answer = false;    // the expected reply, for pondering
    Move answer;
    int score = 0;
    int depth = 0;              // last completed depth
    uint64_t nodes = 0;
    double seconds = 0.0;
    std::vector<Move> pv;
};

// Static evaluation from the point of view of the side to move.
int evaluate(const Position& pos);

// Searches the position within `limits`, reporting each completed depth through `on_info`.
SearchResult search(const Position& pos, const SearchLimits& limits, SearchControl& control,
                    const InfoCallback& on_info);

} // namespace draughts
