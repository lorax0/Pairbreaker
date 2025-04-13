#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

#include "pairbreaker/game.hpp"

namespace pairbreaker {

enum class Level : std::uint8_t { Easy, Medium, Hard, Random };

struct SearchOptions {
    Level level = Level::Medium;
    std::chrono::milliseconds timeLimit{1000};
    int depth = 0;
    std::uint64_t seed = 0;
    bool transpositions = true;
    bool vcf = true;
};

struct SearchResult {
    Point move;
    int score = 0;
    int depth = 0;
    std::uint64_t nodes = 0;
    std::uint64_t tableHits = 0;
    bool forced = false;
};

inline constexpr int kWinScore = 100'000'000;
inline constexpr int kWinThreshold = kWinScore - 1000;

SearchResult chooseMove(const Game& game, const SearchOptions& options);

int evaluate(const Game& game);

std::optional<std::vector<Point>> findVcf(const Game& game, int maxDepth = 8,
                                          std::uint64_t nodeLimit = 50'000);

std::uint64_t zobrist(const Game& game);

}  // namespace pairbreaker
