// Hub mode: the Hub protocol version 2 of FrisianDraughts' Scan 3.1 (see protocol.txt).
// Lines have the form "<command> <name>=<value> ...". Values may be quoted with "".
//
// A reader thread takes lines from standard input. It answers "ping" and handles
// "stop" and "ponder-hit" at once, so they also work during a search. Other
// commands wait in a queue for the main loop.

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <condition_variable>
#include <deque>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "engine.hpp"
#include "game.hpp"
#include "modes.hpp"
#include "notation.hpp"

namespace draughts {

namespace {

constexpr double kDefaultTime = 5.0;

struct BadInput : std::runtime_error {
    BadInput() : std::runtime_error("bad input") {}
};

// ---------------------------------------------------------------------------
// Output
// ---------------------------------------------------------------------------

std::mutex g_output_mutex;

// A number with a fixed number of decimals, as Scan writes it.
std::string fixed(double x, int decimals) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", decimals, x);
    return buf;
}

void write_line(const std::string& line) {
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::cout << line << std::endl;
}

bool is_id_char(char c) {
    return !std::iscntrl(static_cast<unsigned char>(c)) && !std::isspace(static_cast<unsigned char>(c)) &&
           c != '=' && c != '"';
}

bool is_name(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (!is_id_char(c)) return false;
    }
    return true;
}

std::string hub_value(const std::string& v) {
    return is_name(v) ? v : "\"" + v + "\"";
}

void add_pair(std::string& line, const std::string& name, const std::string& value) {
    line += " " + name + "=" + hub_value(value);
}

void error(const std::string& message) {
    write_line("error message=" + hub_value(message));
}

// ---------------------------------------------------------------------------
// Input parsing (a port of Scan's hub::Scanner)
// ---------------------------------------------------------------------------

struct Pair {
    std::string name;
    std::string value;
};

class Scanner {
public:
    explicit Scanner(const std::string& s) : s_(s) {}

    bool eos() {
        skip_blank();
        return at_end();
    }

    std::string get_command() { return get_name(); }

    Pair get_pair() {
        Pair p;
        p.name = get_name();
        skip_blank();
        if (peek() == '=') {
            ++pos_;
            p.value = get_value();
        }
        return p;
    }

private:
    bool at_end() const { return pos_ >= s_.size(); }
    char peek() const { return at_end() ? '\0' : s_[pos_]; }

    void skip_blank() {
        while (!at_end() && std::isspace(static_cast<unsigned char>(s_[pos_]))) ++pos_;
    }

    std::string get_name() {
        skip_blank();
        std::string name;
        while (!at_end() && is_id_char(s_[pos_])) name += s_[pos_++];
        if (name.empty()) throw BadInput();
        return name;
    }

    std::string get_value() {
        skip_blank();
        if (peek() == '"') {
            ++pos_;
            std::string value;
            while (peek() != '"') {
                if (at_end()) throw BadInput();  // missing closing quote
                value += s_[pos_++];
            }
            ++pos_;
            return value;
        }
        return get_name();
    }

    const std::string& s_;
    size_t pos_ = 0;
};

// ---------------------------------------------------------------------------
// Reader thread and shared search state
// ---------------------------------------------------------------------------

SearchControl g_control;

// Guarded by g_search_mutex. A "go" that is queued but not yet started counts as a search,
// so a "stop" sent right after it still applies to that search.
std::mutex g_search_mutex;
bool g_searching = false;      // a search is running
bool g_go_pending = false;     // a "go" is queued and has not started yet
bool g_ponder_hit = false;     // "ponder-hit" arrived for the current or next search

class LineReader {
public:
    void start() {
        std::thread([this] { loop(); }).detach();
    }

    // Blocks until a line is queued. Returns false at the end of input.
    bool next(std::string& line) {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return !queue_.empty() || eof_; });
        if (queue_.empty()) return false;
        line = queue_.front();
        queue_.pop_front();
        return true;
    }

private:
    void loop() {
        std::string line;
        while (std::getline(std::cin, line)) {
            std::string command;
            try {
                command = Scanner(line).get_command();
            } catch (const BadInput&) {
                command.clear();
            }

            if (command == "ping") {
                write_line("pong");
            } else if (command == "stop") {
                std::lock_guard<std::mutex> lock(g_search_mutex);
                if (g_searching || g_go_pending) g_control.stop = true;
            } else if (command == "ponder-hit") {
                std::lock_guard<std::mutex> lock(g_search_mutex);
                if (g_searching || g_go_pending) {
                    g_ponder_hit = true;
                    g_control.pondering = false;
                }
            } else {
                if (command == "go") {
                    std::lock_guard<std::mutex> lock(g_search_mutex);
                    g_go_pending = true;
                }
                std::lock_guard<std::mutex> lock(mutex_);
                queue_.push_back(line);
                cv_.notify_one();
            }
        }
        std::lock_guard<std::mutex> lock(mutex_);
        eof_ = true;
        cv_.notify_one();
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<std::string> queue_;
    bool eof_ = false;
};

// ---------------------------------------------------------------------------
// Search output
// ---------------------------------------------------------------------------

std::string pv_to_hub(Position pos, const std::vector<Move>& pv) {
    std::string s;
    for (size_t k = 0; k < pv.size(); ++k) {
        if (k != 0) s += " ";
        s += move_to_hub(pv[k]);
        pos.apply(pv[k]);
    }
    return s;
}

void write_info(const Position& root, const SearchInfo& info) {
    std::string line = "info";
    add_pair(line, "depth", std::to_string(info.depth));
    add_pair(line, "score", fixed(info.score / 100.0, 2));
    if (info.nodes != 0) add_pair(line, "nodes", std::to_string(info.nodes));
    if (info.seconds >= 0.001) add_pair(line, "time", fixed(info.seconds, 3));
    if (info.seconds > 0.0) add_pair(line, "nps", fixed(info.nodes / info.seconds / 1e6, 1));
    if (!info.pv.empty()) add_pair(line, "pv", pv_to_hub(root, info.pv));
    write_line(line);
}

// Time per move from a clock: the remaining time divided by the moves to go (or 30 if
// unknown), plus the increment. A simple policy, not part of the protocol.
double time_per_move(int moves, double game_time, double inc) {
    double base = (moves > 0 ? game_time / moves : game_time / 30.0);
    double t = base + inc;
    return t > 0.01 ? t : 0.01;
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------

struct Level {
    int depth = -1;
    uint64_t nodes = 0;
    double move_time = -1.0;
    bool smart = false;
    int moves = 0;
    double game_time = 30.0;
    double inc = 0.0;

    void reset() { *this = Level(); }
};

} // namespace

int run_hub() {
    LineReader reader;
    reader.start();

    Game game;
    Level level;

    while (true) {
        std::string line;
        if (!reader.next(line)) return EXIT_SUCCESS;  // end of input

        Scanner scan(line);
        if (scan.eos()) {
            error("missing command");
            continue;
        }

        std::string command;
        try {
            command = scan.get_command();
        } catch (const BadInput&) {
            error("bad command");
            continue;
        }

        if (command == "go") {
            bool ponder = false;
            try {
                while (!scan.eos()) {
                    Pair p = scan.get_pair();
                    if (p.name == "ponder") ponder = true;
                }
            } catch (const BadInput&) {
                error("bad go");
                continue;
            }

            SearchLimits limits;
            limits.depth = level.depth > 0 ? level.depth : 0;
            limits.nodes = level.nodes;
            if (level.move_time >= 0.0) {
                limits.seconds = level.move_time;
            } else if (level.smart) {
                limits.seconds = time_per_move(level.moves, level.game_time, level.inc);
            } else {
                limits.seconds = kDefaultTime;
            }

            {
                std::lock_guard<std::mutex> lock(g_search_mutex);
                g_go_pending = false;
                g_searching = true;
                // A "stop" or "ponder-hit" that arrived before this point still applies.
                g_control.pondering = ponder && !g_ponder_hit;
            }

            const Position root = game.pos();
            SearchResult r = search(root, limits, g_control,
                                    [&root](const SearchInfo& info) { write_info(root, info); });

            {
                std::lock_guard<std::mutex> lock(g_search_mutex);
                g_searching = false;
                g_control.stop = false;
                g_control.pondering = false;
                g_ponder_hit = false;
            }

            std::string done = "done";
            if (r.has_move) add_pair(done, "move", move_to_hub(r.best));
            if (r.has_answer) add_pair(done, "ponder", move_to_hub(r.answer));
            write_line(done);

            level.reset();

        } else if (command == "hub") {
            std::string id = "id";
            add_pair(id, "name", "EnglishDraughts");
            add_pair(id, "version", "1.0");
            write_line(id);

            std::string param = "param";
            add_pair(param, "name", "variant");
            add_pair(param, "value", "english");
            add_pair(param, "type", "enum");
            add_pair(param, "values", "english");
            write_line(param);

            write_line("wait");

        } else if (command == "init") {
            write_line("ready");

        } else if (command == "level") {
            Level next = level;
            try {
                while (!scan.eos()) {
                    Pair p = scan.get_pair();
                    if (p.name == "depth") {
                        next.depth = std::atoi(p.value.c_str());
                    } else if (p.name == "nodes") {
                        next.nodes = std::strtoull(p.value.c_str(), nullptr, 10);
                    } else if (p.name == "move-time") {
                        next.move_time = std::strtod(p.value.c_str(), nullptr);
                    } else if (p.name == "moves") {
                        next.smart = true;
                        next.moves = std::atoi(p.value.c_str());
                    } else if (p.name == "time") {
                        next.smart = true;
                        next.game_time = std::strtod(p.value.c_str(), nullptr);
                    } else if (p.name == "inc") {
                        next.smart = true;
                        next.inc = std::strtod(p.value.c_str(), nullptr);
                    }
                    // "infinite" and "ponder" are accepted; the search follows "go" and "stop".
                }
            } catch (const BadInput&) {
                error("bad level");
                continue;
            }
            level = next;

        } else if (command == "new-game") {
            // No transposition table is kept between searches, so there is nothing to clear.

        } else if (command == "ping") {
            write_line("pong");

        } else if (command == "ponder-hit" || command == "stop") {
            // Only meaningful during a search, where the reader thread handles them.

        } else if (command == "pos") {
            std::string pos_text = pos_to_hub(Position::start());
            std::string moves;
            try {
                while (!scan.eos()) {
                    Pair p = scan.get_pair();
                    if (p.name == "start") {
                        pos_text = pos_to_hub(Position::start());
                    } else if (p.name == "pos") {
                        pos_text = p.value;
                    } else if (p.name == "moves") {
                        moves = p.value;
                    }
                }
            } catch (const BadInput&) {
                error("bad position");
                continue;
            }

            Position start;
            if (!pos_from_hub(pos_text, start)) {
                error("bad position");
                continue;
            }
            game.init(start);

            std::stringstream ss(moves);
            std::string arg;
            while (ss >> arg) {
                Move mv;
                ParseStatus status = move_from_hub(game.pos(), arg, mv);
                if (status == ParseStatus::BadInput) {
                    error("bad move");
                    break;
                }
                if (status == ParseStatus::Illegal) {
                    error("illegal move");
                    break;
                }
                game.add_move(mv);
            }

            level.reset();

        } else if (command == "quit") {
            std::exit(EXIT_SUCCESS);  // as Scan does; the reader thread may still be running

        } else if (command == "set-param") {
            std::string name, value;
            try {
                while (!scan.eos()) {
                    Pair p = scan.get_pair();
                    if (p.name == "name") name = p.value;
                    else if (p.name == "value") value = p.value;
                }
            } catch (const BadInput&) {
                error("bad parameter");
                continue;
            }
            if (name.empty()) {
                error("missing name");
                continue;
            }
            // The only parameter is the variant, which is always English draughts.

        } else {
            error("bad command");
        }
    }
}

} // namespace draughts
