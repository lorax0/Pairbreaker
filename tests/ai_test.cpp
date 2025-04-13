#include "pairbreaker/ai.hpp"

#include <gtest/gtest.h>

#include <chrono>

#include "test_util.hpp"

namespace pairbreaker {
namespace {

using test::at;
using test::freeGame;

constexpr std::array kLevels{Level::Easy, Level::Medium, Level::Hard};

SearchOptions options(Level level) {
    return {.level = level,
            .timeLimit = std::chrono::milliseconds(300),
            .depth = level == Level::Hard ? 4 : 0,
            .seed = 42};
}

class EveryLevel : public ::testing::TestWithParam<Level> {};

std::string levelName(const ::testing::TestParamInfo<Level>& info) {
    switch (info.param) {
        case Level::Easy:
            return "Easy";
        case Level::Medium:
            return "Medium";
        case Level::Hard:
            return "Hard";
        case Level::Random:
            return "Random";
    }
    return "Unknown";
}

INSTANTIATE_TEST_SUITE_P(Ai, EveryLevel, ::testing::ValuesIn(kLevels), levelName);

TEST_P(EveryLevel, OpensOnTheCentre) {
    const Game game;
    EXPECT_EQ(chooseMove(game, options(GetParam())).move, game.board().center());
}

TEST_P(EveryLevel, CompletesFive) {
    const Game game = freeGame({"C3", "P15", "D3", "P17", "E3", "R15", "F3", "R17"});
    const Point move = chooseMove(game, options(GetParam())).move;
    EXPECT_TRUE(move == at("B3") || move == at("G3")) << toString(move);
}

TEST_P(EveryLevel, TakesTheFifthPairToWin) {
    Game game(Rules{.tournament = false});
    for (int row = 1; row <= 4; ++row) {
        const std::string r = std::to_string(row * 3);
        test::playAll(game, {"T" + r, "A" + r, "B" + r, "S" + r, "C" + r, "D" + r});
    }
    ASSERT_EQ(game.captures(Player::White), 8);
    test::playAll(game, {"B17", "A17", "C17"});
    ASSERT_EQ(game.toMove(), Player::White);
    EXPECT_EQ(chooseMove(game, options(GetParam())).move, at("D17"));
}

TEST_P(EveryLevel, RespectsTheTournamentRule) {
    Game game;
    test::playAll(game, {"K10", "L11"});
    const Point move = chooseMove(game, options(GetParam())).move;
    EXPECT_EQ(game.check(move), MoveError::None) << toString(move);
}

TEST_P(EveryLevel, AlwaysPlaysLegalMoves) {
    Game game;
    while (!game.over() && game.history().size() < 40) {
        const Point move = chooseMove(game, options(GetParam())).move;
        ASSERT_EQ(game.play(move), MoveError::None) << toString(move);
    }
}

TEST(Ai, MediumAndHardBlockAnOpenFour) {
    const Game game = freeGame({"B3", "C3", "P15", "D3", "P17", "E3", "R15", "F3"});
    ASSERT_EQ(game.toMove(), Player::Black);
    for (const Level level : {Level::Medium, Level::Hard}) {
        EXPECT_EQ(chooseMove(game, options(level)).move, at("G3"));
    }
}

TEST(Ai, HardBlocksAnOpenThree) {
    const Game game = freeGame({"K10", "D4", "K12", "E4", "M14", "F4"});
    const Point move = chooseMove(game, options(Level::Hard)).move;
    EXPECT_TRUE(move == at("C4") || move == at("G4") || move == at("B4") || move == at("H4"))
        << toString(move);
}

TEST(Ai, HardFindsAWinInTwo) {
    const Game game = freeGame({"E5", "A19", "F6", "A17", "G7", "C19"});
    const SearchResult result = chooseMove(game, options(Level::Hard));
    EXPECT_GE(result.score, kWinThreshold) << toString(result.move);
}

TEST(Ai, HardStaysWithinItsTimeLimit) {
    Game game;
    test::playAll(game, {"K10", "L11", "N10", "L9", "L10"});
    const auto start = std::chrono::steady_clock::now();
    chooseMove(
        game,
        {.level = Level::Hard, .timeLimit = std::chrono::milliseconds(200), .depth = 0, .seed = 1});
    const auto elapsed = std::chrono::steady_clock::now() - start;
    EXPECT_LT(elapsed, std::chrono::milliseconds(1000));
}

TEST(Ai, SameSeedSameMove) {
    Game game;
    test::playAll(game, {"K10", "L11", "N10"});
    for (const Level level : {Level::Easy, Level::Medium}) {
        EXPECT_EQ(chooseMove(game, options(level)).move, chooseMove(game, options(level)).move);
    }
}

TEST(Ai, MediumBeatsEasy) {
    int wins = 0;
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        Game game;
        while (!game.over() && game.history().size() < 200) {
            const Level level = game.toMove() == Player::Black ? Level::Medium : Level::Easy;
            game.play(
                chooseMove(game, {.level = level, .timeLimit = {}, .depth = 0, .seed = seed}).move);
        }
        wins += static_cast<int>(game.winner() == Player::Black);
    }
    EXPECT_GE(wins, 3);
}

TEST(Evaluate, IsSymmetricBetweenSides) {
    Game game = freeGame({"K10", "L11", "K11"});
    const int forWhite = evaluate(game);
    ASSERT_EQ(game.play(at("A1")), MoveError::None);
    EXPECT_LT(forWhite, 0);
    EXPECT_GT(evaluate(game), 0);
}

Game vcfPosition() {
    return freeGame(
        {"D5", "C5", "E5", "G9", "F5", "C4", "G6", "A19", "G7", "C19", "E6", "E19", "F7", "G19"});
}

TEST(Vcf, FindsAWinThroughFours) {
    const Game game = vcfPosition();
    ASSERT_EQ(game.toMove(), Player::Black);
    const auto line = findVcf(game);
    ASSERT_TRUE(line);
    ASSERT_FALSE(line->empty());
    EXPECT_TRUE(game.isLegal(line->front()));
}

TEST(Vcf, NothingInAQuietPosition) {
    const Game game = freeGame({"K10", "L11", "N10", "L9"});
    EXPECT_FALSE(findVcf(game));
}

TEST(Vcf, HardBotUsesIt) {
    const SearchResult result =
        chooseMove(vcfPosition(), {.level = Level::Hard, .timeLimit = std::chrono::seconds(5)});
    EXPECT_TRUE(result.forced);
    EXPECT_GE(result.score, kWinThreshold);
}

TEST(Zobrist, SamePositionSameHash) {
    const Game a = freeGame({"A1", "B1", "C1", "D1"});
    const Game b = freeGame({"C1", "D1", "A1", "B1"});
    EXPECT_EQ(zobrist(a), zobrist(b));
    EXPECT_NE(zobrist(a), zobrist(freeGame({"A1", "B1", "C1"})));
}

TEST(Zobrist, CapturesChangeTheHash) {
    Game game = freeGame({"A10", "B10", "T1", "C10", "D10"});
    const std::uint64_t withCapture = zobrist(game);
    Game same = freeGame({"A10", "T2", "T1", "T3", "D10"});
    ASSERT_TRUE(same.undo());
    ASSERT_TRUE(same.undo());
    EXPECT_NE(withCapture, zobrist(same));
}

TEST(TranspositionTable, SavesWork) {
    Game game;
    test::playAll(game, {"K10", "L11", "N10", "L9", "L10"});
    SearchOptions with{.level = Level::Hard, .depth = 5, .seed = 1};
    SearchOptions without = with;
    without.transpositions = false;
    const SearchResult a = chooseMove(game, with);
    const SearchResult b = chooseMove(game, without);
    EXPECT_GT(a.tableHits, 0U);
    EXPECT_LT(a.nodes, b.nodes);
    EXPECT_TRUE(game.isLegal(a.move));
}

TEST(Ai, RandomLevelPlaysLegalMoves) {
    Game game;
    while (!game.over() && game.history().size() < 60) {
        const Point move = chooseMove(game, {.level = Level::Random, .seed = 3}).move;
        ASSERT_EQ(game.play(move), MoveError::None) << toString(move);
    }
}

TEST(Ai, PlaysEveryVariantAndSize) {
    for (const Rules rules : {Rules{.variant = Variant::Keryo}, Rules{.size = 13},
                              Rules{.variant = Variant::Keryo, .size = 9, .tournament = false}}) {
        Game game(rules);
        while (!game.over() && game.history().size() < 30) {
            const Point move = chooseMove(game, options(Level::Hard)).move;
            ASSERT_EQ(game.play(move), MoveError::None) << toString(move);
        }
    }
}

TEST(Ai, KeryoBotTakesAWinningThree) {
    Game game(Rules{.variant = Variant::Keryo, .tournament = false});
    for (int row = 1; row <= 4; ++row) {
        const std::string r = std::to_string(row * 3);
        test::playAll(game,
                      {"A" + r, "B" + r, "T" + r, "C" + r, "S" + r, "D" + r, "E" + r, "R" + r});
    }
    ASSERT_EQ(game.captures(Player::Black), 12);
    test::playAll(game, {"A17", "B17", "Q1", "C17", "Q2", "D17"});
    ASSERT_EQ(game.toMove(), Player::Black);
    EXPECT_EQ(chooseMove(game, options(Level::Medium)).move, at("E17"));
}

}  // namespace
}  // namespace pairbreaker
