#include "notation.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace draughts {

namespace {

// Squares of a capture as a bit mask over the 32 squares (bit i = square i+1).
bool has_square(uint32_t mask, int sq) { return (mask >> sq) & 1u; }

// Splits a move text such as "28x19x23" or "32-28" into its numbers and separators.
// Returns false if the text is not in move notation.
bool tokenize_move(const std::string& text, int& from, bool& is_capture, int& to,
                   std::vector<int>& extra) {
    size_t i = 0;
    auto read_square = [&](int& out) {
        size_t start = i;
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) ++i;
        if (i == start || i - start > 2) return false;
        int value = std::atoi(text.substr(start, i - start).c_str());
        if (value < 1 || value > kSquares) return false;
        out = value - 1;
        return true;
    };

    if (!read_square(from)) return false;
    if (i >= text.size()) return false;
    if (text[i] == '-') {
        is_capture = false;
    } else if (text[i] == 'x') {
        is_capture = true;
    } else {
        return false;
    }
    ++i;
    if (!read_square(to)) return false;
    while (i < text.size()) {
        if (text[i] != 'x') return false;
        ++i;
        int sq = 0;
        if (!read_square(sq)) return false;
        extra.push_back(sq);
    }
    return true;
}

// Legal moves that match `from`, `to`, and the required captured squares.
std::vector<Move> candidates(const Position& pos, int from, int to, const std::vector<int>& captured,
                             bool exact_captures) {
    uint32_t want = 0;
    for (int sq : captured) want |= 1u << sq;

    std::vector<Move> out;
    for (const Move& m : pos.legal_moves()) {
        if (m.from != from || m.to() != to) continue;
        if (exact_captures ? (m.captured != want) : ((m.captured & want) != want)) continue;
        out.push_back(m);
    }
    return out;
}

} // namespace

std::string move_to_text(const Position& pos, const Move& m) {
    std::string s = std::to_string(m.from + 1);
    s += (m.captured != 0) ? "x" : "-";
    s += std::to_string(m.to() + 1);
    if (m.captured == 0) return s;

    // Keep only the captured squares that the other legal moves with the same
    // start and end do not share, as Scan does.
    uint32_t common = ~0u;
    for (const Move& other : pos.legal_moves()) {
        if (other.from == m.from && other.to() == m.to() && other.captured != 0) {
            common &= other.captured;
        }
    }
    for (int sq = 0; sq < kSquares; ++sq) {
        if (has_square(m.captured, sq) && !has_square(common, sq)) {
            s += "x" + std::to_string(sq + 1);
        }
    }
    return s;
}

std::string move_to_hub(const Move& m) {
    std::string s = std::to_string(m.from + 1);
    s += (m.captured != 0) ? "x" : "-";
    s += std::to_string(m.to() + 1);
    for (int sq = 0; sq < kSquares; ++sq) {
        if (has_square(m.captured, sq)) s += "x" + std::to_string(sq + 1);
    }
    return s;
}

ParseStatus move_from_text(const Position& pos, const std::string& text, Move& out) {
    int from = 0, to = 0;
    bool is_capture = false;
    std::vector<int> extra;
    if (!tokenize_move(text, from, is_capture, to, extra)) return ParseStatus::BadInput;

    if (!is_capture && extra.empty()) {
        // A quiet move: must be a legal move with no captures.
        for (const Move& m : candidates(pos, from, to, {}, true)) {
            out = m;
            return ParseStatus::Ok;
        }
        return ParseStatus::Illegal;
    }

    auto matches = candidates(pos, from, to, extra, false);
    if (matches.size() != 1) return ParseStatus::Illegal;  // none, or ambiguous
    out = matches.front();
    return ParseStatus::Ok;
}

ParseStatus move_from_hub(const Position& pos, const std::string& text, Move& out) {
    int from = 0, to = 0;
    bool is_capture = false;
    std::vector<int> extra;
    if (!tokenize_move(text, from, is_capture, to, extra)) return ParseStatus::BadInput;

    auto matches = candidates(pos, from, to, extra, true);
    if (matches.empty()) return ParseStatus::Illegal;
    out = matches.front();
    return ParseStatus::Ok;
}

std::string side_name(Color c) { return c == Color::White ? "white" : "black"; }

std::string board_display(const Position& pos) {
    std::ostringstream os;
    for (int r = 0; r < 8; ++r) {
        // Pieces, two characters per column.
        for (int c = 0; c < 8; ++c) {
            int i = square_index(r, c);
            if (i < 0) {
                os << "  ";
                continue;
            }
            switch (pos.at(i)) {
                case Piece::WhiteMan:  os << "O "; break;
                case Piece::BlackMan:  os << "* "; break;
                case Piece::WhiteKing: os << "@ "; break;
                case Piece::BlackKing: os << "# "; break;
                case Piece::Empty:     os << "- "; break;
            }
        }
        os << "  ";
        // Square numbers, two digits per dark square.
        for (int c = 0; c < 8; ++c) {
            int i = square_index(r, c);
            if (i < 0) {
                os << "  ";
            } else {
                if (i + 1 < 10) os << '0';
                os << (i + 1);
            }
        }
        os << '\n';
    }
    os << '\n';

    Color atk = pos.to_move();
    Color def = (atk == Color::White) ? Color::Black : Color::White;
    if (pos.legal_moves().empty()) {
        os << side_name(def) << " wins #";
    } else {
        os << side_name(atk) << " to play";
    }
    os << '\n';
    return os.str();
}

// ---------------------------------------------------------------------------
// FEN
// ---------------------------------------------------------------------------

namespace {

// Writes one side's pieces in Scan's run format: "K" for kings, ranges as "a-b" (or "a,b").
std::string side_pieces(const Position& pos, Color side) {
    std::string s;
    auto piece_of = [&](int sq) -> Piece { return pos.at(sq); };

    int sq = 0;
    while (sq < kSquares) {
        Piece p = piece_of(sq);
        bool mine = p != Piece::Empty && owner(p) == side;
        if (!mine) {
            ++sq;
            continue;
        }
        // Extend the run while the next square holds the same piece type.
        int end = sq;
        while (end + 1 < kSquares && piece_of(end + 1) == p) ++end;

        if (!s.empty()) s += ",";
        bool king = is_king(p);
        int len = end - sq + 1;
        if (king) s += "K";
        s += std::to_string(sq + 1);
        if (len == 2) {
            s += ",";
            if (king) s += "K";
            s += std::to_string(end + 1);
        } else if (len >= 3) {
            s += "-" + std::to_string(end + 1);
        }
        sq = end + 1;
    }
    return s;
}

// Parses "K1,2,K5-8" style lists into a piece mask per kind. Returns false if invalid.
bool parse_side_pieces(const std::string& text, uint32_t& men, uint32_t& kings) {
    std::istringstream items(text);
    std::string item;
    while (std::getline(items, item, ',')) {
        if (item.empty()) return false;
        bool king = false;
        size_t i = 0;
        if (item[i] == 'K') {
            king = true;
            ++i;
        }
        auto read_number = [&](int& out) {
            size_t start = i;
            while (i < item.size() && std::isdigit(static_cast<unsigned char>(item[i]))) ++i;
            if (i == start) return false;
            out = std::atoi(item.substr(start, i - start).c_str());
            return out >= 1 && out <= kSquares;
        };
        int from = 0, to = 0;
        if (!read_number(from)) return false;
        to = from;
        if (i < item.size()) {
            if (item[i] != '-') return false;
            ++i;
            if (!read_number(to)) return false;
            if (to < from) return false;
        }
        if (i != item.size()) return false;
        for (int sq = from; sq <= to; ++sq) {
            uint32_t bit = 1u << (sq - 1);
            if ((men | kings) & bit) return false;  // a square may hold only one piece
            if (king) kings |= bit; else men |= bit;
        }
    }
    return true;
}

// Builds a position from piece masks, applying the same checks as Scan.
bool build_position(Color turn, uint32_t wm, uint32_t bm, uint32_t wk, uint32_t bk, Position& out) {
    const uint32_t white_row0 = 0x0Fu;                // squares 1..4 (top row, promotion rank for white men)
    const uint32_t black_row7 = 0xF0000000u;          // squares 29..32 (black men promote there)
    if (wm & white_row0) return false;               // a white man cannot stand on its promotion rank
    if (bm & black_row7) return false;

    uint32_t white = wm | wk;
    uint32_t black = bm | bk;
    uint32_t other = (turn == Color::White) ? black : white;
    if (other == 0) return false;  // the side not to move must have pieces

    Position p;
    for (int sq = 0; sq < kSquares; ++sq) {
        uint32_t bit = 1u << sq;
        Piece pc = Piece::Empty;
        if (wm & bit) pc = Piece::WhiteMan;
        else if (bm & bit) pc = Piece::BlackMan;
        else if (wk & bit) pc = Piece::WhiteKing;
        else if (bk & bit) pc = Piece::BlackKing;
        p.put(sq, pc);
    }
    p.set_to_move(turn);
    out = p;
    return true;
}

} // namespace

std::string pos_to_fen(const Position& pos) {
    std::string s = (pos.to_move() == Color::White) ? "W" : "B";
    s += ":W" + side_pieces(pos, Color::White);
    s += ":B" + side_pieces(pos, Color::Black);
    return s;
}

bool pos_from_fen(const std::string& text, Position& out) {
    // Split into sections separated by ':' : turn, then the white and black lists.
    std::vector<std::string> parts;
    std::istringstream ss(text);
    std::string part;
    while (std::getline(ss, part, ':')) parts.push_back(part);
    if (parts.size() != 3) return false;

    Color turn;
    if (parts[0] == "W") turn = Color::White;
    else if (parts[0] == "B") turn = Color::Black;
    else return false;

    uint32_t wm = 0, wk = 0, bm = 0, bk = 0;
    for (size_t k = 1; k < parts.size(); ++k) {
        const std::string& sec = parts[k];
        if (sec.empty()) return false;
        if (sec[0] == 'W') {
            if (!parse_side_pieces(sec.substr(1), wm, wk)) return false;
        } else if (sec[0] == 'B') {
            if (!parse_side_pieces(sec.substr(1), bm, bk)) return false;
        } else {
            return false;
        }
    }
    // The white and black lists must not share a square.
    if ((wm | wk) & (bm | bk)) return false;
    return build_position(turn, wm, bm, wk, bk, out);
}

std::string pos_to_hub(const Position& pos) {
    std::string s = (pos.to_move() == Color::White) ? "W" : "B";
    for (int sq = 0; sq < kSquares; ++sq) {
        switch (pos.at(sq)) {
            case Piece::WhiteMan:  s += 'w'; break;
            case Piece::BlackMan:  s += 'b'; break;
            case Piece::WhiteKing: s += 'W'; break;
            case Piece::BlackKing: s += 'B'; break;
            case Piece::Empty:     s += 'e'; break;
        }
    }
    return s;
}

bool pos_from_hub(const std::string& text, Position& out) {
    if (text.size() != kSquares + 1) return false;
    Color turn;
    if (text[0] == 'W') turn = Color::White;
    else if (text[0] == 'B') turn = Color::Black;
    else return false;

    uint32_t wm = 0, bm = 0, wk = 0, bk = 0;
    for (int sq = 0; sq < kSquares; ++sq) {
        uint32_t bit = 1u << sq;
        switch (text[sq + 1]) {
            case 'w': wm |= bit; break;
            case 'b': bm |= bit; break;
            case 'W': wk |= bit; break;
            case 'B': bk |= bit; break;
            case 'e': break;
            default: return false;
        }
    }
    return build_position(turn, wm, bm, wk, bk, out);
}

} // namespace draughts
