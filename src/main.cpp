// Command line English draughts: you play one side against the computer.
//
//   draughts [--you white|black] [--depth N]
//
// Moves are typed in standard notation, for example 22-18 or 22x15 (or 22x15x8 for
// a multi-jump). Type "moves" to list the legal moves, "help" for commands, and
// "quit" to stop.

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "board.hpp"
#include "engine.hpp"

using namespace draughts;

namespace {

const char* side_name(Color c) { return c == Color::White ? "White" : "Black"; }

std::string trim(const std::string& s) {
    size_t b = 0;
    size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string lower(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

void print_help() {
    std::printf(
        "Type a move such as 22-18 (step) or 22x15 (capture; 22x15x8 for two jumps).\n"
        "Commands:\n"
        "  moves   list the legal moves\n"
        "  help    show this text\n"
        "  quit    leave the game\n");
}

void print_moves(const std::vector<Move>& moves) {
    std::printf("Legal moves:");
    for (const Move& m : moves) std::printf(" %s", move_notation(m).c_str());
    std::printf("\n");
}

void print_status(const Position& pos) {
    std::printf("\n%s", pos.diagram().c_str());
    std::printf("White: %d   Black: %d   To move: %s\n",
                pos.count(Color::White), pos.count(Color::Black), side_name(pos.to_move()));
}

} // namespace

int main(int argc, char** argv) {
    Color human = Color::White;
    int depth = 6;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--you" && i + 1 < argc) {
            std::string side = lower(argv[++i]);
            if (side == "white") human = Color::White;
            else if (side == "black") human = Color::Black;
            else {
                std::fprintf(stderr, "--you must be white or black\n");
                return 2;
            }
        } else if (arg == "--depth" && i + 1 < argc) {
            depth = std::atoi(argv[++i]);
            if (depth < 1) depth = 1;
        } else {
            std::fprintf(stderr, "usage: draughts [--you white|black] [--depth N]\n");
            return 2;
        }
    }

    Position pos = Position::start();
    std::printf("English draughts. You play %s, the computer plays %s, search depth %d.\n",
                side_name(human), side_name(human == Color::White ? Color::Black : Color::White),
                depth);
    print_help();

    while (true) {
        print_status(pos);

        if (pos.legal_moves().empty()) {
            std::printf("%s has no legal moves and loses. ", side_name(pos.to_move()));
            std::printf("%s wins.\n",
                        side_name(pos.to_move() == Color::White ? Color::Black : Color::White));
            return 0;
        }

        if (pos.to_move() == human) {
            std::printf("Your move: ");
            std::fflush(stdout);
            std::string line;
            if (!std::getline(std::cin, line)) {
                std::printf("\n");
                return 0;
            }
            const std::string input = lower(trim(line));
            if (input.empty()) continue;
            if (input == "quit" || input == "q") return 0;
            if (input == "help") {
                print_help();
                continue;
            }
            if (input == "moves") {
                print_moves(pos.legal_moves());
                continue;
            }

            Move m;
            std::string error;
            if (!parse_move(pos, input, m, error)) {
                std::printf("%s\n", error.c_str());
                continue;
            }
            pos.apply(m);
        } else {
            SearchResult r = search(pos, depth);
            std::printf("Computer plays %s  (score %d, %llu positions searched)\n",
                        move_notation(r.best).c_str(), r.score,
                        static_cast<unsigned long long>(r.nodes));
            pos.apply(r.best);
        }
    }
}
