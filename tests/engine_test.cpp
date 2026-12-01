// Tests for move notation, the Hub position format and the computer search.
// Squares use standard numbers 1..32.

#include <cstdio>
#include <initializer_list>
#include <string>
#include <utility>

#include "board.hpp"
#include "engine.hpp"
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

Position make(Pieces pieces, Color turn) {
    Position p;
    for (const auto& [sq, pc] : pieces) p.put(sq - 1, pc);
    p.set_to_move(turn);
    return p;
}

SearchResult run_search(const Position& p, int depth) {
    SearchLimits limits;
    limits.depth = depth;
    SearchControl control;
    return search(p, limits, control, nullptr);
}

bool is_legal(const Position& pos, const Move& m) {
    for (const Move& legal : pos.legal_moves()) {
        if (legal.from == m.from && legal.path == m.path && legal.captured == m.captured) return true;
    }
    return false;
}

void test_search_returns_legal_move_from_start() {
    Position p = Position::start();
    SearchResult r = run_search(p, 3);
    CHECK(r.has_move);
    CHECK(is_legal(p, r.best));
    CHECK(r.nodes > 0);
    CHECK(r.depth == 3);
}

void test_search_finds_winning_capture() {
    // White man on 14 must take 10 (14x7), and that leaves Black with no pieces.
    Position p = make({{14, Piece::WhiteMan}, {10, Piece::BlackMan}}, Color::White);
    SearchResult r = run_search(p, 4);
    CHECK(r.has_move);
    CHECK(move_to_text(p, r.best) == "14x7");
    CHECK(r.score > kMateScore / 2);
}

void test_search_reports_no_move_when_side_has_lost() {
    Position p = make({{1, Piece::WhiteMan}}, Color::Black);  // Black has no pieces
    SearchResult r = run_search(p, 3);
    CHECK(!r.has_move);
}

void test_search_reports_each_depth() {
    Position p = Position::start();
    SearchLimits limits;
    limits.depth = 3;
    SearchControl control;
    int reported = 0;
    search(p, limits, control, [&reported](const SearchInfo& info) {
        CHECK(info.depth == reported + 1);
        ++reported;
    });
    CHECK(reported == 3);
}

void test_text_parse_step_and_capture() {
    Position p = make({{22, Piece::WhiteMan}, {24, Piece::WhiteMan}, {18, Piece::BlackMan}},
                      Color::White);
    Move m;
    CHECK(move_from_text(p, "22x15", m) == ParseStatus::Ok);
    CHECK(move_to_text(p, m) == "22x15");

    // A capture is available, so the quiet move 24-20 is not legal.
    CHECK(move_from_text(p, "24-20", m) == ParseStatus::Illegal);
    CHECK(move_from_text(p, "24-19", m) == ParseStatus::Illegal);
    CHECK(move_from_text(p, "hello", m) == ParseStatus::BadInput);
}

void test_text_multi_capture_and_shorthand() {
    // White 22 can play 22x15x6 (two jumps). The text "22x6" names it uniquely.
    Position p = make({{22, Piece::WhiteMan},
                       {14, Piece::WhiteMan},
                       {18, Piece::BlackMan},
                       {10, Piece::BlackMan}},
                      Color::White);
    Move m;
    CHECK(move_from_text(p, "22x6", m) == ParseStatus::Ok);
    CHECK(move_to_text(p, m) == "22x6");
    CHECK(move_to_hub(m) == "22x6x10x18");  // captured squares in ascending order
    CHECK(move_from_text(p, "22x6x10x18", m) == ParseStatus::Ok);
    CHECK(move_from_text(p, "22x15", m) == ParseStatus::Illegal);  // stops short of the second jump
}

void test_hub_move_round_trip() {
    Position p = Position::start();
    Move m;
    CHECK(move_from_hub(p, "21-17", m) == ParseStatus::Ok);
    CHECK(move_to_hub(m) == "21-17");
    CHECK(move_from_hub(p, "21-18", m) == ParseStatus::Illegal);
    CHECK(move_from_hub(p, "21?17", m) == ParseStatus::BadInput);
}

void test_fen_round_trip() {
    Position start = Position::start();
    CHECK(pos_to_fen(start) == "W:W21-32:B1-12");

    Position p;
    CHECK(pos_from_fen(pos_to_fen(start), p));
    CHECK(pos_to_fen(p) == "W:W21-32:B1-12");

    Position kings;
    CHECK(pos_from_fen("B:WK5,K9:B12,K30", kings));
    CHECK(kings.at(4) == Piece::WhiteKing);
    CHECK(kings.at(29) == Piece::BlackKing);
    CHECK(pos_to_fen(kings) == "B:WK5,K9:B12,K30");

    CHECK(!pos_from_fen("W:W1:B", p));       // nothing on the other side
    CHECK(!pos_from_fen("X:W21:B1", p));     // bad side to move
    CHECK(!pos_from_fen("W:W33:B1", p));     // square out of range
}

void test_hub_position_round_trip() {
    Position start = Position::start();
    std::string text = pos_to_hub(start);
    CHECK(text.size() == 33);
    CHECK(text.substr(0, 1) == "W");
    CHECK(text.substr(1, 12) == "bbbbbbbbbbbb");

    Position p;
    CHECK(pos_from_hub(text, p));
    CHECK(pos_to_hub(p) == text);
    CHECK(!pos_from_hub("W" + std::string(31, 'e'), p));  // wrong length
}

} // namespace

int main() {
    test_search_returns_legal_move_from_start();
    test_search_finds_winning_capture();
    test_search_reports_no_move_when_side_has_lost();
    test_search_reports_each_depth();
    test_text_parse_step_and_capture();
    test_text_multi_capture_and_shorthand();
    test_hub_move_round_trip();
    test_fen_round_trip();
    test_hub_position_round_trip();

    if (failures == 0) {
        std::printf("all engine tests passed\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", failures);
    return 1;
}
