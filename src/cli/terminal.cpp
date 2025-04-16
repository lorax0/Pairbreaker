#include "terminal.hpp"

#include <algorithm>
#include <cstdio>
#include <iostream>

#include "pairbreaker/notation.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace pairbreaker::cli {

namespace {

constexpr const char* kReset = "\x1b[0m";
constexpr const char* kDim = "\x1b[2m";
constexpr const char* kBlackStone = "\x1b[1;33m";
constexpr const char* kWhiteStone = "\x1b[1;36m";
constexpr const char* kLastMove = "\x1b[1;7m";
constexpr const char* kWinning = "\x1b[1;32m";

bool isStarPoint(Point p, int size) {
    const int edge = size >= 13 ? 3 : 2;
    const auto star = [&](int v) { return v == edge || v == size / 2 || v == size - 1 - edge; };
    return star(p.x) && star(p.y);
}

const char* emptyMark(Point p, int size, const Style& style) {
    if (isStarPoint(p, size)) {
        return "+";
    }
    return style.unicode ? "·" : ".";
}

const char* stoneText(Player player, const Style& style) {
    if (player == Player::Black) {
        return style.unicode ? "●" : "X";
    }
    return style.unicode ? "○" : "O";
}

std::string paint(const std::string& text, const char* code, const Style& style) {
    return style.color ? code + text + kReset : text;
}

std::string columnHeader(int size) {
    std::string header = "     ";
    for (const char letter : kColumns.substr(0, static_cast<std::size_t>(size))) {
        header += letter;
        header += ' ';
    }
    return header;
}

std::string rowLabel(int row) {
    const std::string number = std::to_string(row + 1);
    return std::string(3 - number.size(), ' ') + number;
}

}  // namespace

void prepareConsole() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (out != INVALID_HANDLE_VALUE && GetConsoleMode(out, &mode)) {
        SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}

bool stdinIsTerminal() {
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(fileno(stdin)) != 0;
#endif
}

bool stdoutIsTerminal() {
#ifdef _WIN32
    return _isatty(_fileno(stdout)) != 0;
#else
    return isatty(fileno(stdout)) != 0;
#endif
}

void clearScreen() {
    std::cout << "\x1b[2J\x1b[H";
}

std::string stoneSymbol(Player player, const Style& style) {
    return paint(stoneText(player, style), player == Player::Black ? kBlackStone : kWhiteStone,
                 style);
}

std::string renderBoard(const Game& game, const Style& style) {
    const Board& board = game.board();
    const auto& row = game.winningRow();
    const bool hasLast = !game.history().empty();
    const Point last = hasLast ? game.history().back().point : Point{-1, -1};

    std::string out = paint(columnHeader(board.size()), kDim, style) + '\n';
    for (int y = board.size() - 1; y >= 0; --y) {
        out += paint(rowLabel(y), kDim, style) + "  ";
        for (int x = 0; x < board.size(); ++x) {
            const Point p{x, y};
            const Stone stone = board.at(p);
            std::string cell;
            if (stone == Stone::Empty) {
                cell = paint(emptyMark(p, board.size(), style), kDim, style);
            } else {
                const Player owner = stone == Stone::Black ? Player::Black : Player::White;
                cell = stoneSymbol(owner, style);
                if (std::ranges::find(row, p) != row.end()) {
                    cell = paint(stoneText(owner, style), kWinning, style);
                } else if (hasLast && p == last && style.color) {
                    cell.insert(0, kLastMove);
                    cell += kReset;
                }
            }
            if (hasLast && p == last && !style.color) {
                out.back() = '(';
                out += cell + ')';
            } else {
                out += cell + ' ';
            }
        }
        out += paint(rowLabel(y), kDim, style) + '\n';
    }
    out += paint(columnHeader(board.size()), kDim, style) + '\n';
    return out;
}

}  // namespace pairbreaker::cli
