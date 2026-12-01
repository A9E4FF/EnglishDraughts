// Tests for the English draughts rules core. Squares below use standard numbers 1..32.

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "board.hpp"
#include "notation.hpp"

using namespace draughts;

namespace {

int failures = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

using Pieces = std::initializer_list<std::pair<int, Piece>>;

// Builds a position from standard square numbers.
Position make(Pieces pieces, Color turn) {
    Position p;
    for (const auto& [sq, pc] : pieces) p.put(sq - 1, pc);
    p.set_to_move(turn);
    return p;
}

// Sorted text notation of every legal move in the position.
std::vector<std::string> notations(const Position& pos) {
    std::vector<std::string> out;
    for (const Move& m : pos.legal_moves()) out.push_back(move_to_text(pos, m));
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<std::string> sorted(std::vector<std::string> v) {
    std::sort(v.begin(), v.end());
    return v;
}

void test_start_position() {
    Position p = Position::start();
    CHECK(p.count(Color::White) == 12);
    CHECK(p.count(Color::Black) == 12);
    CHECK(notations(p) == sorted({"21-17", "22-17", "22-18", "23-18", "23-19", "24-19", "24-20"}));
}

void test_capture_is_forced() {
    // White can capture 22x15 and could also play the quiet move 24-20.
    Position p = make({{22, Piece::WhiteMan}, {24, Piece::WhiteMan}, {18, Piece::BlackMan}},
                      Color::White);
    CHECK(notations(p) == sorted({"22x15"}));
}

void test_men_capture_backward() {
    // White man on 15 jumps the black man on 18 backwards, landing on 22.
    Position p = make({{15, Piece::WhiteMan}, {18, Piece::BlackMan}}, Color::White);
    CHECK(notations(p) == sorted({"15x22"}));
}

void test_man_promotes_on_last_rank() {
    Position p = make({{5, Piece::WhiteMan}, {32, Piece::BlackMan}}, Color::White);
    auto moves = p.legal_moves();
    CHECK(notations(p) == sorted({"5-1"}));
    p.apply(moves[0]);
    CHECK(p.at(0) == Piece::WhiteKing);
    CHECK(p.to_move() == Color::Black);
}

void test_king_steps_one_square() {
    // A king on 29 (bottom-left corner) has one diagonal neighbour, 25.
    Position p = make({{29, Piece::WhiteKing}}, Color::White);
    CHECK(notations(p) == sorted({"29-25"}));
}

void test_king_captures_adjacent_piece_only() {
    // King on 22 jumps the adjacent man on 18 and lands on 15.
    Position p = make({{22, Piece::WhiteKing}, {18, Piece::BlackMan}}, Color::White);
    CHECK(notations(p) == sorted({"22x15"}));
}

void test_king_cannot_capture_from_distance() {
    // The man on 18 is three squares away from the king on 29 along the diagonal,
    // so there is no capture (English kings do not fly).
    Position p = make({{29, Piece::WhiteKing}, {18, Piece::BlackMan}}, Color::White);
    for (const std::string& n : notations(p)) {
        CHECK(n.find('x') == std::string::npos);
    }
}

void test_king_capture_blocked_when_landing_occupied() {
    // Square 15 is occupied, so the king on 22 cannot jump 18 at all.
    Position p = make({{22, Piece::WhiteKing}, {18, Piece::BlackMan}, {15, Piece::BlackMan}},
                      Color::White);
    for (const std::string& n : notations(p)) {
        CHECK(n.find('x') == std::string::npos);
    }
}

void test_king_captures_backward() {
    // King on 15 jumps the black man on 18 backwards onto 22.
    Position p = make({{15, Piece::WhiteKing}, {18, Piece::BlackMan}}, Color::White);
    CHECK(notations(p) == sorted({"15x22"}));
}

void test_max_capture_rule() {
    // White 22 can jump 18 and then 10 (22x15x6). White 14 can take only one
    // piece (14x7 over 10, or 14x23 over 18). The two-piece sequence must be played.
    // Scan's notation names only the start and end, since that is enough here.
    Position p = make({{22, Piece::WhiteMan},
                       {14, Piece::WhiteMan},
                       {18, Piece::BlackMan},
                       {10, Piece::BlackMan}},
                      Color::White);
    CHECK(notations(p) == sorted({"22x6"}));
    for (const Move& m : p.legal_moves()) CHECK(m.captures() == 2);
}

void test_captured_pieces_removed_after_move() {
    // White 22 takes 18 and 10 in one move. Both are removed when the move ends.
    Position p = make({{22, Piece::WhiteMan},
                       {14, Piece::WhiteMan},
                       {18, Piece::BlackMan},
                       {10, Piece::BlackMan}},
                      Color::White);
    for (const Move& m : p.legal_moves()) {
        if (move_to_text(p, m) == "22x6") {
            p.apply(m);
            break;
        }
    }
    CHECK(p.count(Color::Black) == 0);
    CHECK(p.count(Color::White) == 2);
}

// Plays random games and checks invariants after every move.
void test_random_playouts() {
    std::mt19937 rng(12345);
    for (int game = 0; game < 300; ++game) {
        Position p = Position::start();
        for (int ply = 0; ply < 400; ++ply) {
            auto moves = p.legal_moves();
            if (moves.empty()) break;

            const Color mover = p.to_move();
            const Color other = (mover == Color::White) ? Color::Black : Color::White;
            const int before_other = p.count(other);
            const int before_mover = p.count(mover);

            bool any_capture = false;
            for (const Move& m : moves) any_capture = any_capture || m.captures() > 0;
            if (any_capture) {
                for (const Move& m : moves) CHECK(m.captures() > 0);  // captures are compulsory
            }

            const Move& m = moves[rng() % moves.size()];
            p.apply(m);

            CHECK(p.count(other) == before_other - m.captures());
            CHECK(p.count(mover) == before_mover);
        }
    }
}

} // namespace

int main() {
    test_start_position();
    test_capture_is_forced();
    test_men_capture_backward();
    test_man_promotes_on_last_rank();
    test_king_steps_one_square();
    test_king_captures_adjacent_piece_only();
    test_king_cannot_capture_from_distance();
    test_king_capture_blocked_when_landing_occupied();
    test_king_captures_backward();
    test_max_capture_rule();
    test_captured_pieces_removed_after_move();
    test_random_playouts();

    if (failures == 0) {
        std::printf("all rules tests passed\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", failures);
    return 1;
}
