#include "engine.hpp"

#include <algorithm>
#include <chrono>
#include <limits>

namespace draughts {

namespace {

constexpr int kManValue = 100;
constexpr int kKingValue = 160;
constexpr int kAdvanceBonus = 2;   // per row of advancement for a man
constexpr int kCentreBonus = 6;    // for a king on the central squares
constexpr int kInfinity = std::numeric_limits<int>::max() / 4;
constexpr int kMaxDepth = 100;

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

using Clock = std::chrono::steady_clock;

class Searcher {
public:
    Searcher(const SearchLimits& limits, SearchControl& control)
        : limits_(limits), control_(control) {}

    uint64_t nodes() const { return nodes_; }
    bool aborted() const { return aborted_; }

    double seconds() const {
        if (!started_) return 0.0;
        return std::chrono::duration<double>(Clock::now() - start_).count();
    }

    // Negamax with alpha-beta. Fills `pv` with the best line found from this position.
    int negamax(const Position& pos, int depth, int ply, int alpha, int beta, std::vector<Move>& pv) {
        pv.clear();
        ++nodes_;
        if ((nodes_ & 1023u) == 0) poll();
        if (aborted_) return 0;

        const auto moves = pos.legal_moves();
        if (moves.empty()) return -kMateScore + ply;  // no move: this side has lost
        if (depth == 0) return evaluate(pos);

        int best = -kInfinity;
        std::vector<Move> child;
        for (const Move& m : moves) {
            Position next = pos;
            next.apply(m);
            int score = -negamax(next, depth - 1, ply + 1, -beta, -alpha, child);
            if (aborted_) return 0;
            if (score > best) {
                best = score;
                pv.clear();
                pv.push_back(m);
                pv.insert(pv.end(), child.begin(), child.end());
            }
            alpha = std::max(alpha, score);
            if (alpha >= beta) break;
        }
        return best;
    }

    // Checks the stop flag, the clock and the node limit. Called every 1024 nodes.
    void poll() {
        if (!started_ && !control_.pondering.load()) {
            started_ = true;
            start_ = Clock::now();
        }
        if (control_.stop.load()) aborted_ = true;
        if (started_ && limits_.seconds > 0.0 && seconds() >= limits_.seconds) aborted_ = true;
        if (limits_.nodes > 0 && nodes_ >= limits_.nodes) aborted_ = true;
    }

    void start_clock() {
        if (!started_ && !control_.pondering.load()) {
            started_ = true;
            start_ = Clock::now();
        }
    }

private:
    const SearchLimits& limits_;
    SearchControl& control_;
    uint64_t nodes_ = 0;
    bool aborted_ = false;
    bool started_ = false;
    Clock::time_point start_;
};

} // namespace

int evaluate(const Position& pos) {
    const Color me = pos.to_move();
    const Color other = (me == Color::White) ? Color::Black : Color::White;
    return side_score(pos, me) - side_score(pos, other);
}

SearchResult search(const Position& pos, const SearchLimits& limits, SearchControl& control,
                    const InfoCallback& on_info) {
    SearchResult result;
    const auto root_moves = pos.legal_moves();
    if (root_moves.empty()) return result;  // has_move stays false

    Searcher searcher(limits, control);
    searcher.start_clock();

    // Results of the last depth that finished without being interrupted.
    bool have_result = false;
    int last_depth = 0;
    std::vector<Move> best_pv;
    int best_score = 0;

    // The root moves in the order to search them; the previous best move goes first.
    std::vector<Move> order = root_moves;

    const int max_depth = (limits.depth > 0) ? std::min(limits.depth, kMaxDepth) : kMaxDepth;
    for (int depth = 1; depth <= max_depth; ++depth) {
        int alpha = -kInfinity;
        const int beta = kInfinity;
        int iter_score = 0;
        std::vector<Move> iter_pv;
        bool first = true;
        std::vector<Move> child;

        for (const Move& m : order) {
            Position next = pos;
            next.apply(m);
            int score = -searcher.negamax(next, depth - 1, 1, -beta, -alpha, child);
            if (searcher.aborted()) break;
            if (first || score > iter_score) {
                first = false;
                iter_score = score;
                iter_pv.clear();
                iter_pv.push_back(m);
                iter_pv.insert(iter_pv.end(), child.begin(), child.end());
            }
            alpha = std::max(alpha, score);
        }

        if (searcher.aborted()) break;  // keep the last finished depth

        have_result = true;
        best_score = iter_score;
        best_pv = iter_pv;
        // Search the best move of this depth first next time.
        order.erase(std::remove_if(order.begin(), order.end(),
                                   [&](const Move& m) { return m.from == best_pv[0].from &&
                                                        m.path == best_pv[0].path; }),
                    order.end());
        order.insert(order.begin(), best_pv[0]);
        last_depth = depth;

        SearchInfo info;
        info.depth = depth;
        info.score = best_score;
        info.nodes = searcher.nodes();
        info.seconds = searcher.seconds();
        info.pv = best_pv;
        if (on_info) on_info(info);
    }

    result.has_move = true;
    if (have_result) {
        result.best = best_pv[0];
        result.pv = best_pv;
        result.depth = last_depth;
        result.score = best_score;
    } else {
        result.best = root_moves.front();   // interrupted before depth 1 finished
        result.pv = {result.best};
        result.score = 0;
    }
    if (result.pv.size() >= 2) {
        result.has_answer = true;
        result.answer = result.pv[1];
    }
    result.nodes = searcher.nodes();
    result.seconds = searcher.seconds();
    return result;
}

} // namespace draughts
