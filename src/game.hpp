// A game: a start position, the moves played, and the current place in them
// (so that undo and redo work). Playing a new move discards the moves that could be redone.

#pragma once

#include <vector>

#include "board.hpp"

namespace draughts {

class Game {
public:
    Game() : hist_{Position::start()} {}

    void init(const Position& start) {
        hist_.assign(1, start);
        moves_.clear();
        ply_ = 0;
    }

    const Position& start_pos() const { return hist_.front(); }
    const Position& pos() const { return hist_[ply_]; }
    Color turn() const { return pos().to_move(); }
    bool is_end() const { return pos().legal_moves().empty(); }

    int ply() const { return ply_; }
    int size() const { return static_cast<int>(moves_.size()); }
    const Move& move(int i) const { return moves_[i]; }

    void add_move(const Move& m) {
        moves_.resize(ply_);
        hist_.resize(ply_ + 1);
        moves_.push_back(m);
        Position next = pos();
        next.apply(m);
        hist_.push_back(next);
        ++ply_;
    }

    void go_to(int ply) { ply_ = ply; }

private:
    std::vector<Position> hist_;  // hist_[i] is the position after i moves
    std::vector<Move> moves_;
    int ply_ = 0;
};

} // namespace draughts
