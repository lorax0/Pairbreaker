#pragma once

#include <array>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "pairbreaker/game.hpp"

namespace pairbreaker {

enum class Seat : std::uint8_t { Human, Easy, Medium, Hard };

std::string_view toString(Seat seat);
std::optional<Seat> parseSeat(std::string_view text);

struct GameRecord {
    Rules rules;
    std::array<Seat, 2> seats{Seat::Human, Seat::Medium};
    std::vector<Point> moves;

    friend bool operator==(const GameRecord&, const GameRecord&) = default;
};

GameRecord recordOf(const Game& game, std::array<Seat, 2> seats);

std::string serialize(const GameRecord& record);
std::expected<GameRecord, std::string> parseRecord(std::string_view text);

std::expected<Game, std::string> replay(const GameRecord& record);

}  // namespace pairbreaker
