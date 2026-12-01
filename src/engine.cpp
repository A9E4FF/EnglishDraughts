#include "engine.hpp"

#include <algorithm>
#include <limits>

namespace draughts {

namespace {

constexpr int kManValue = 100;
constexpr int kKingValue = 160;
constexpr int kAdvanceBonus = 2;   // per row of advancement for a man
constexpr int kCentreBonus = 6;    // for a king on the central squares
constexpr int kInfinity = std::numeric_limits<int>::max() / 4;

bool is_centre(int i) {
    int r = square_row(i);
    int c = square_col(i);
    return r >= 2 && r <= 5 && c >= 2 && c <= 5;
}

// Score of one side's pieces, from that side's point of view.
int side_score(const Position& pos, Color side) {
    int total = 0;
    for (int i = 0; i < kSquares; ++i) {
        Piece p = pos.at(i);
        if (p == Piece::Empty || owner(p) != side) continue;
        if (is_king(p)) {
            total += kKingValue;
            if (is_centre(i)) total += kCentreBonus;
        } else {
            total += kManValue;
            // White men move towards row 0, Black men towards row 7.
            int progress = (side == Color::White) ? (7 - square_row(i)) : square_row(i);
            total += kAdvanceBonus * progress;
        }
    }
    return total;
}

struct Searcher {
    uint64_t nodes = 0;

    // Negamax with alpha-beta. Returns the score for the side to move in `pos`.
    int negamax(const Position& pos, int depth, int ply, int alpha, int beta) {
        ++nodes;
        const auto moves = pos.legal_moves();
        if (moves.empty()) return -kMateScore + ply;  // no move: this side has lost
        if (depth == 0) return evaluate(pos);

        int best = -kInfinity;
        for (const Move& m : moves) {
            Position child = pos;
            child.apply(m);
            int score = -negamax(child, depth - 1, ply + 1, -beta, -alpha);
            best = std::max(best, score);
            alpha = std::max(alpha, score);
            if (alpha >= beta) break;
        }
        return best;
    }
};

} // namespace

int evaluate(const Position& pos) {
    const Color me = pos.to_move();
    const Color other = (me == Color::White) ? Color::Black : Color::White;
    return side_score(pos, me) - side_score(pos, other);
}

SearchResult search(const Position& pos, int depth) {
    if (depth < 1) depth = 1;

    SearchResult result;
    const auto moves = pos.legal_moves();
    if (moves.empty()) return result;  // has_move stays false

    Searcher s;
    int alpha = -kInfinity;
    const int beta = kInfinity;
    for (const Move& m : moves) {
        Position child = pos;
        child.apply(m);
        int score = -s.negamax(child, depth - 1, 1, -beta, -alpha);
        if (!result.has_move || score > result.score) {
            result.has_move = true;
            result.best = m;
            result.score = score;
        }
        alpha = std::max(alpha, score);
    }
    result.nodes = s.nodes;
    return result;
}

} // namespace draughts
