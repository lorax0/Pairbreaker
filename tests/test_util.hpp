#pragma once

#include <gtest/gtest.h>

#include <initializer_list>
#include <string_view>

#include "pairbreaker/game.hpp"
#include "pairbreaker/notation.hpp"

namespace pairbreaker::test {

inline Point at(std::string_view text) {
    const auto point = parsePoint(text);
    EXPECT_TRUE(point.has_value()) << text;
    return point.value_or(Point{});
}

inline void playAll(Game& game, std::initializer_list<std::string_view> moves) {
    for (const std::string_view move : moves) {
        ASSERT_EQ(game.play(at(move)), MoveError::None) << "move " << move;
    }
}

inline Game freeGame(std::initializer_list<std::string_view> moves) {
    Game game(Rules{.tournament = false});
    playAll(game, moves);
    return game;
}

}  // namespace pairbreaker::test
