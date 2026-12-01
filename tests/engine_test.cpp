// Tests for move parsing and the computer search. Squares use standard numbers 1..32.

#include <cstdio>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "board.hpp"
#include "engine.hpp"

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

Position make(Pieces pieces, Color turn) {
    Position p;
    for (const auto& [sq, pc] : pieces) p.put(sq - 1, pc);
    p.set_to_move(turn);
    return p;
}

bool is_legal(const Position& pos, const Move& m) {
    for (const Move& legal : pos.legal_moves()) {
        if (legal.from == m.from && legal.path == m.path && legal.captured == m.captured) return true;
    }
    return false;
}

void test_search_returns_legal_move_from_start() {
    Position p = Position::start();
    SearchResult r = search(p, 3);
    CHECK(r.has_move);
    CHECK(is_legal(p, r.best));
    CHECK(r.nodes > 0);
}

void test_search_finds_winning_capture() {
    // White man on 14 must take 10 (14x7), and that leaves Black with no pieces.
    Position p = make({{14, Piece::WhiteMan}, {10, Piece::BlackMan}}, Color::White);
    SearchResult r = search(p, 4);
    CHECK(r.has_move);
    CHECK(move_notation(r.best) == "14x7");
    CHECK(r.score > kMateScore / 2);
}

void test_search_reports_no_move_when_side_has_lost() {
    Position p = make({{1, Piece::WhiteMan}}, Color::Black);  // Black has no pieces
    SearchResult r = search(p, 3);
    CHECK(!r.has_move);
}

void test_parse_step_and_capture() {
    Position p = make({{22, Piece::WhiteMan}, {24, Piece::WhiteMan}, {18, Piece::BlackMan}},
                      Color::White);
    Move m;
    std::string err;
    CHECK(parse_move(p, "22x15", m, err));
    CHECK(move_notation(m) == "22x15");

    CHECK(!parse_move(p, "24-20", m, err));  // a capture is available, so quiet moves are not legal
    CHECK(!err.empty());
    CHECK(!parse_move(p, "24-19", m, err));  // not a legal move at all
}

void test_parse_multi_capture_and_shorthand() {
    // White 22 can play 22x15x6 (two jumps). The shorthand 22x6 also identifies it.
    Position p = make({{22, Piece::WhiteMan},
                       {14, Piece::WhiteMan},
                       {18, Piece::BlackMan},
                       {10, Piece::BlackMan}},
                      Color::White);
    Move m;
    std::string err;
    CHECK(parse_move(p, "22x15x6", m, err));
    CHECK(move_notation(m) == "22x15x6");
    CHECK(parse_move(p, "22x6", m, err));
    CHECK(move_notation(m) == "22x15x6");
    CHECK(!parse_move(p, "22x15", m, err));  // stops short of the required second jump
}

} // namespace

int main() {
    test_search_returns_legal_move_from_start();
    test_search_finds_winning_capture();
    test_search_reports_no_move_when_side_has_lost();
    test_parse_step_and_capture();
    test_parse_multi_capture_and_shorthand();

    if (failures == 0) {
        std::printf("all engine tests passed\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", failures);
    return 1;
}
