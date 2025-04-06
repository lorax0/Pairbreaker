#pragma once

#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include "pairbreaker/game.hpp"

namespace pairbreaker {

struct GameRecord {
    Rules rules;
    std::vector<Point> moves;

    friend bool operator==(const GameRecord&, const GameRecord&) = default;
};

GameRecord recordOf(const Game& game);

std::string serialize(const GameRecord& record);
std::expected<GameRecord, std::string> parseRecord(std::string_view text);

std::expected<Game, std::string> replay(const GameRecord& record);

}  // namespace pairbreaker
