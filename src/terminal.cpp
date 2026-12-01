// Text mode (the default when the program is started without arguments).
// Commands and output follow FrisianDraughts' Scan 3.1 text mode.

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "engine.hpp"
#include "game.hpp"
#include "modes.hpp"
#include "notation.hpp"

namespace draughts {

namespace {

constexpr uint64_t kDefaultNodes = 1000000000000ULL;  // 1E12, as in Scan
constexpr double kDefaultTime = 5.0;                  // seconds per move

class Terminal {
public:
    Terminal() {
        computer_[static_cast<int>(Color::White)] = false;
        computer_[static_cast<int>(Color::Black)] = true;
    }

    void run() {
        game_.init(Position::start());
        new_game(Position::start());
        while (true) {
            const bool computer = computer_[idx(game_.turn())];
            Move mv;

            if (computer && !game_.is_end()) {
                SearchLimits limits;
                limits.depth = depth_;
                limits.nodes = nodes_;
                limits.seconds = time_;
                SearchControl control;
                const Position root = game_.pos();
                SearchResult r = search(root, limits, control,
                                        [&root](const SearchInfo& info) { print_info(root, info); });
                std::cout << '\n';  // Scan prints a blank line after the search output
                mv = r.best;
            } else {
                if (!user_move(mv)) continue;  // a command, or nothing to play
            }

            const std::string text = move_to_text(game_.pos(), mv);
            game_.add_move(mv);
            std::cout << board_display(game_.pos());

            if (computer) {
                std::cout << "I play " << text << '\n';
                std::cout << std::endl;
            }
        }
    }

private:
    static int idx(Color c) { return static_cast<int>(c); }
    static Color opp(Color c) { return c == Color::White ? Color::Black : Color::White; }

    // The first seven moves of a line in text notation, as Scan shows them.
    static std::string pv_text(Position pos, const std::vector<Move>& pv) {
        std::string s;
        for (size_t k = 0; k < pv.size() && k < 7; ++k) {
            if (k != 0) s += " ";
            s += move_to_text(pos, pv[k]);
            pos.apply(pv[k]);
        }
        return s;
    }

    // One line of search progress, in Scan's terminal layout.
    static void print_info(const Position& root, const SearchInfo& info) {
        const double speed = info.seconds > 0.0 ? info.nodes / info.seconds : 0.0;
        std::printf("%2d/%4.1f%+7.2f%11llu%7.2f%5.1f  %s\n", info.depth,
                    static_cast<double>(info.depth), info.score / 100.0,
                    static_cast<unsigned long long>(info.nodes), info.seconds, speed / 1e6,
                    pv_text(root, info.pv).c_str());
        std::fflush(stdout);
    }

    void new_game(const Position& start) {
        const bool opp_computer = computer_[idx(opp(game_.turn()))];
        game_.init(start);
        std::cout << board_display(game_.pos());
        computer_[idx(game_.turn())] = false;
        computer_[idx(opp(game_.turn()))] = opp_computer;
    }

    void go_to(int ply) {
        if (ply >= 0 && ply <= game_.size() && ply != game_.ply()) {
            const bool opp_computer = computer_[idx(opp(game_.turn()))];
            game_.go_to(ply);
            std::cout << board_display(game_.pos());
            computer_[idx(game_.turn())] = false;
            computer_[idx(opp(game_.turn()))] = opp_computer;
        }
    }

    void disp_game() {
        Position pos = game_.start_pos();
        for (int i = 0; i < game_.ply(); ++i) {
            const Move& mv = game_.move(i);
            if (i != 0) std::cout << " ";
            std::cout << move_to_text(pos, mv);
            // Advance the position for the next move's notation.
            Position next = pos;
            next.apply(mv);
            pos = next;
        }
        std::cout << '\n';
        std::cout << std::endl;
    }

    // Reads one line and handles any command. Returns true if a move was made ready in `mv`.
    bool user_move(Move& mv) {
        std::cout << "> " << std::flush;

        std::string line;
        if (!std::getline(std::cin, line)) std::exit(EXIT_SUCCESS);  // end of input

        std::cout << std::endl;

        std::stringstream ss(line);
        std::string command;
        ss >> command;

        if (command.empty() && !game_.is_end()) {  // forced move?
            auto moves = game_.pos().legal_moves();
            if (moves.size() == 1) {
                mv = moves.front();
                return true;
            }
        } else if (command == "0") {
            computer_[idx(Color::White)] = false;
            computer_[idx(Color::Black)] = false;
        } else if (command == "1") {
            computer_[idx(game_.turn())] = false;
            computer_[idx(opp(game_.turn()))] = true;
        } else if (command == "2") {
            computer_[idx(Color::White)] = true;
            computer_[idx(Color::Black)] = true;
        } else if (command == "b") {
            std::cout << board_display(game_.pos());
        } else if (command == "depth") {
            std::string arg;
            ss >> arg;
            depth_ = std::atoi(arg.c_str());
        } else if (command == "fen") {
            std::string arg;
            ss >> arg;
            if (arg.empty()) {
                std::cout << pos_to_fen(game_.pos()) << '\n';
                std::cout << std::endl;
            } else {
                Position p;
                if (pos_from_fen(arg, p)) {
                    new_game(p);
                } else {
                    std::cout << "bad FEN\n";
                    std::cout << std::endl;
                }
            }
        } else if (command == "g") {
            computer_[idx(game_.turn())] = true;
            computer_[idx(opp(game_.turn()))] = false;
        } else if (command == "game") {
            disp_game();
        } else if (command == "h") {
            std::cout << "(0) human players\n";
            std::cout << "(1) human vs. computer\n";
            std::cout << "(2) computer players\n";
            std::cout << "(b)oard\n";
            std::cout << "(g)o\n";
            std::cout << "(h)elp\n";
            std::cout << "(n)ew game\n";
            std::cout << "(q)uit\n";
            std::cout << "(r)edo\n";
            std::cout << "(r)edo (a)ll\n";
            std::cout << "(u)ndo\n";
            std::cout << "(u)ndo (a)ll\n";
            std::cout << '\n';
            std::cout << "depth <n>\n";
            std::cout << "fen [<FEN>]\n";
            std::cout << "game\n";
            std::cout << "nodes <n>\n";
            std::cout << "time <seconds per move>\n";
            std::cout << std::endl;
        } else if (command == "n") {
            new_game(Position::start());
        } else if (command == "nodes") {
            std::string arg;
            ss >> arg;
            nodes_ = std::strtoull(arg.c_str(), nullptr, 10);
        } else if (command == "q") {
            std::exit(EXIT_SUCCESS);
        } else if (command == "r") {
            go_to(game_.ply() + 1);
        } else if (command == "ra") {
            go_to(game_.size());
        } else if (command == "time") {
            std::string arg;
            ss >> arg;
            time_ = std::strtod(arg.c_str(), nullptr);
        } else if (command == "u") {
            go_to(game_.ply() - 1);
        } else if (command == "ua") {
            go_to(0);
        } else if (!game_.is_end()) {
            switch (move_from_text(game_.pos(), command, mv)) {
                case ParseStatus::Ok:
                    return true;
                case ParseStatus::Illegal:
                    std::cout << "illegal move\n";
                    std::cout << std::endl;
                    break;
                case ParseStatus::BadInput:
                    std::cout << "???\n";
                    std::cout << std::endl;
                    break;
            }
        }
        return false;
    }

    Game game_;
    bool computer_[2] = {false, false};
    int depth_ = 0;             // 0: no depth limit
    uint64_t nodes_ = kDefaultNodes;
    double time_ = kDefaultTime;
};

} // namespace

int run_terminal() {
    std::cout << std::endl;
    std::cout << "done\n";
    std::cout << std::endl;

    Terminal terminal;
    terminal.run();
    return EXIT_SUCCESS;
}

} // namespace draughts
