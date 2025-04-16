#pragma once

#include <string>

#include "pairbreaker/game.hpp"

namespace pairbreaker::cli {

struct Style {
    bool color = true;
    bool unicode = true;
};

void prepareConsole();

bool stdinIsTerminal();
bool stdoutIsTerminal();

void clearScreen();

std::string renderBoard(const Game& game, const Style& style);
std::string stoneSymbol(Player player, const Style& style);

}  // namespace pairbreaker::cli
