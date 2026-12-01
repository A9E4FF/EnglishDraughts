#pragma once

namespace draughts {

int run_terminal();  // text mode: the game is played in the terminal
int run_hub();       // Hub mode: controlled over the Hub protocol on standard input and output

} // namespace draughts
