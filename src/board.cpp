#include "board.hpp"

#include <algorithm>
#include <sstream>

namespace draughts {

namespace {

constexpr int kDr[4] = {-1, -1, +1, +1};
constexpr int kDc[4] = {-1, +1, -1, +1};

bool is_enemy(Piece p, Color me) {
    return p != Piece::Empty && owner(p) != me;
}

// Depth-first search for capture sequences of one piece. `b` is the board with the
// moving piece already removed; captured pieces stay on it as blockers.
void extend_captures(const std::array<Piece, kSquares>& b, Color me, bool king,
                     int at, Move& m, std::vector<Move>& out) {
    auto captured = [&m](int sq) { return (m.captured & (1u << sq)) != 0; };

    // Each candidate is (captured square, landing square).
    std::vector<std::pair<int, int>> steps;

    for (int d = 0; d < 4; ++d) {
        if (!king) {
            int mid = square_index(square_row(at) + kDr[d], square_col(at) + kDc[d]);
            if (mid < 0 || !is_enemy(b[mid], me) || captured(mid)) continue;
            int land = square_index(square_row(mid) + kDr[d], square_col(mid) + kDc[d]);
            if (land < 0 || b[land] != Piece::Empty) continue;
            steps.emplace_back(mid, land);
        } else {
            // Slide over empty squares to the first occupied one.
            int r = square_row(at) + kDr[d];
            int c = square_col(at) + kDc[d];
            int idx = square_index(r, c);
            while (idx >= 0 && b[idx] == Piece::Empty) {
                r += kDr[d];
                c += kDc[d];
                idx = square_index(r, c);
            }
            if (idx < 0 || !is_enemy(b[idx], me) || captured(idx)) continue;
            // Any empty square directly beyond the enemy piece is a landing square.
            int r2 = square_row(idx) + kDr[d];
            int c2 = square_col(idx) + kDc[d];
            for (int land = square_index(r2, c2); land >= 0 && b[land] == Piece::Empty;
                 land = square_index(r2 += kDr[d], c2 += kDc[d])) {
                steps.emplace_back(idx, land);
            }
        }
    }

    if (steps.empty()) {
        if (m.captured != 0) out.push_back(m);  // leaf: no further capture possible
        return;
    }

    for (const auto& [mid, land] : steps) {
        m.path.push_back(land);
        m.captured |= 1u << mid;
        extend_captures(b, me, king, land, m, out);
        m.captured &= ~(1u << mid);
        m.path.pop_back();
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Square and move helpers
// ---------------------------------------------------------------------------

int Move::captures() const {
    int n = 0;
    for (uint32_t c = captured; c != 0; c &= c - 1) ++n;
    return n;
}

int square_row(int i) { return i / 4; }

int square_col(int i) { return 2 * (i % 4) + ((i / 4) % 2 == 0 ? 1 : 0); }

int square_index(int row, int col) {
    if (row < 0 || row > 7 || col < 0 || col > 7) return -1;
    if ((row + col) % 2 == 0) return -1;  // light square
    return row * 4 + col / 2;
}

std::string move_notation(const Move& m) {
    std::ostringstream os;
    os << (m.from + 1);
    os << (m.captures() > 0 ? 'x' : '-');
    for (size_t k = 0; k < m.path.size(); ++k) {
        if (k > 0) os << 'x';
        os << (m.path[k] + 1);
    }
    return os.str();
}

// ---------------------------------------------------------------------------
// Helpers on pieces
// ---------------------------------------------------------------------------

bool is_king(Piece p) { return p == Piece::WhiteKing || p == Piece::BlackKing; }

Color owner(Piece p) {
    return (p == Piece::WhiteMan || p == Piece::WhiteKing) ? Color::White : Color::Black;
}

// ---------------------------------------------------------------------------
// Position
// ---------------------------------------------------------------------------

Position::Position() = default;

Position Position::start() {
    Position p;
    for (int i = 0; i < 12; ++i) p.sq_[i] = Piece::BlackMan;
    for (int i = 20; i < 32; ++i) p.sq_[i] = Piece::WhiteMan;
    return p;
}

std::vector<Move> Position::legal_moves() const {
    const Color me = turn_;

    // Captures first: they are compulsory.
    std::vector<Move> captures;
    for (int i = 0; i < kSquares; ++i) {
        Piece p = sq_[i];
        if (p == Piece::Empty || owner(p) != me) continue;
        auto b = sq_;
        b[i] = Piece::Empty;  // the moving piece leaves its square
        Move m;
        m.from = i;
        extend_captures(b, me, is_king(p), i, m, captures);
    }

    if (!captures.empty()) {
        size_t most = 0;
        for (const Move& m : captures) most = std::max(most, static_cast<size_t>(m.captures()));
        captures.erase(std::remove_if(captures.begin(), captures.end(),
                                      [most](const Move& m) {
                                          return static_cast<size_t>(m.captures()) < most;
                                      }),
                       captures.end());
        return captures;
    }

    // No captures: quiet moves.
    std::vector<Move> quiet;
    for (int i = 0; i < kSquares; ++i) {
        Piece p = sq_[i];
        if (p == Piece::Empty || owner(p) != me) continue;
        if (is_king(p)) {
            for (int d = 0; d < 4; ++d) {
                int r = square_row(i) + kDr[d];
                int c = square_col(i) + kDc[d];
                for (int j = square_index(r, c); j >= 0 && sq_[j] == Piece::Empty;
                     j = square_index(r += kDr[d], c += kDc[d])) {
                    Move m;
                    m.from = i;
                    m.path = {j};
                    quiet.push_back(m);
                }
            }
        } else {
            int dr = (me == Color::White) ? -1 : +1;  // forward for each side
            for (int dc : {-1, +1}) {
                int j = square_index(square_row(i) + dr, square_col(i) + dc);
                if (j >= 0 && sq_[j] == Piece::Empty) {
                    Move m;
                    m.from = i;
                    m.path = {j};
                    quiet.push_back(m);
                }
            }
        }
    }
    return quiet;
}

void Position::apply(const Move& m) {
    Piece p = sq_[m.from];
    sq_[m.from] = Piece::Empty;
    for (int i = 0; i < kSquares; ++i) {
        if (m.captured & (1u << i)) sq_[i] = Piece::Empty;
    }
    const int dest = m.to();
    // Promotion is decided only by where the move ends.
    if (p == Piece::WhiteMan && square_row(dest) == 0) p = Piece::WhiteKing;
    if (p == Piece::BlackMan && square_row(dest) == 7) p = Piece::BlackKing;
    sq_[dest] = p;
    turn_ = (turn_ == Color::White) ? Color::Black : Color::White;
}

int Position::count(Color c) const {
    int n = 0;
    for (Piece p : sq_) {
        if (p != Piece::Empty && owner(p) == c) ++n;
    }
    return n;
}

std::string Position::diagram() const {
    std::ostringstream os;
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            int i = square_index(r, c);
            if (i < 0) {
                os << "  ";
                continue;
            }
            char ch = '.';
            switch (sq_[i]) {
                case Piece::Empty:     ch = '.'; break;
                case Piece::WhiteMan:  ch = 'w'; break;
                case Piece::WhiteKing: ch = 'W'; break;
                case Piece::BlackMan:  ch = 'b'; break;
                case Piece::BlackKing: ch = 'B'; break;
            }
            os << ch << ' ';
        }
        os << '\n';
    }
    return os.str();
}

} // namespace draughts
