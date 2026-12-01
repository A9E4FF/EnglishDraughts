// English draughts engine and command line, matching FrisianDraughts' Scan 3.1 interface.
//
//   draughts          text mode: play in the terminal
//   draughts hub      Hub protocol on standard input and output

#include <iostream>
#include <string>

#include "modes.hpp"

int main(int argc, char* argv[]) {
    std::string arg;
    if (argc > 1) arg = argv[1];

    if (arg.empty()) return draughts::run_terminal();
    if (arg == "hub") return draughts::run_hub();

    std::cerr << "usage: " << argv[0] << " <command>" << std::endl;
    return 1;
}
