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
// Men and kings capture the same way: jump an adjacent enemy piece in any of the
// four diagonal directions, landing on the empty square directly beyond it.
void extend_captures(const std::array<Piece, kSquares>& b, Color me, int at,
                     Move& m, std::vector<Move>& out) {
    auto captured = [&m](int sq) { return (m.captured & (1u << sq)) != 0; };

    // Each candidate is (captured square, landing square).
    std::vector<std::pair<int, int>> steps;

    for (int d = 0; d < 4; ++d) {
        int mid = square_index(square_row(at) + kDr[d], square_col(at) + kDc[d]);
        if (mid < 0 || !is_enemy(b[mid], me) || captured(mid)) continue;
        int land = square_index(square_row(mid) + kDr[d], square_col(mid) + kDc[d]);
        if (land < 0 || b[land] != Piece::Empty) continue;
        steps.emplace_back(mid, land);
    }

    if (steps.empty()) {
        if (m.captured != 0) out.push_back(m);  // leaf: no further capture possible
        return;
    }

    for (const auto& [mid, land] : steps) {
        m.path.push_back(land);
        m.captured |= 1u << mid;
        extend_captures(b, me, land, m, out);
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
        extend_captures(b, me, i, m, captures);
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
            // A king steps one square diagonally in any direction.
            for (int d = 0; d < 4; ++d) {
                int j = square_index(square_row(i) + kDr[d], square_col(i) + kDc[d]);
                if (j >= 0 && sq_[j] == Piece::Empty) {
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
    // Each cell is three characters. Empty dark squares show their number, so the
    // player can read off the notation. Pieces: w/W white man/king, b/B black man/king.
    std::ostringstream os;
    for (int r = 0; r < 8; ++r) {
        for (int c = 0; c < 8; ++c) {
            int i = square_index(r, c);
            if (i < 0) {
                os << "   ";
                continue;
            }
            char ch = 0;
            switch (sq_[i]) {
                case Piece::Empty:     break;
                case Piece::WhiteMan:  ch = 'w'; break;
                case Piece::WhiteKing: ch = 'W'; break;
                case Piece::BlackMan:  ch = 'b'; break;
                case Piece::BlackKing: ch = 'B'; break;
            }
            if (ch != 0) {
                os << ' ' << ch << ' ';
            } else {
                std::string n = std::to_string(i + 1);
                os << (n.size() == 1 ? " " : "") << n << ' ';
            }
        }
        os << '\n';
    }
    return os.str();
}

bool parse_move(const Position& pos, const std::string& text, Move& out, std::string& error) {
    // Collect the numbers in the text; any other character separates them.
    std::vector<int> nums;
    int cur = -1;
    for (char ch : text) {
        if (ch >= '0' && ch <= '9') {
            cur = (cur < 0 ? 0 : cur) * 10 + (ch - '0');
        } else if (cur >= 0) {
            nums.push_back(cur);
            cur = -1;
        }
    }
    if (cur >= 0) nums.push_back(cur);

    if (nums.size() < 2) {
        error = "A move needs a start and an end square, for example 22-18 or 22x15.";
        return false;
    }
    for (int n : nums) {
        if (n < 1 || n > kSquares) {
            error = "Square numbers run from 1 to 32.";
            return false;
        }
    }

    const int from = nums.front() - 1;
    const int to = nums.back() - 1;
    std::vector<Move> matches;
    for (const Move& m : pos.legal_moves()) {
        if (m.from != from || m.to() != to) continue;
        if (nums.size() > 2) {
            // A full capture path must match every square in the text.
            if (m.path.size() + 1 != nums.size()) continue;
            bool same = true;
            for (size_t k = 0; k < m.path.size(); ++k) {
                same = same && m.path[k] == nums[k + 1] - 1;
            }
            if (!same) continue;
        }
        matches.push_back(m);
    }

    if (matches.empty()) {
        error = "That is not a legal move here. Type 'moves' to see the legal moves.";
        return false;
    }
    if (matches.size() > 1) {
        error = "That move is ambiguous; give every square of the capture, for example 22x15x8.";
        return false;
    }
    out = matches.front();
    return true;
}

} // namespace draughts
