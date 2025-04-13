#include "pairbreaker/record.hpp"

#include <gtest/gtest.h>

#include "test_util.hpp"

namespace pairbreaker {
namespace {

using test::at;
using test::playAll;

TEST(Record, SerializesRulesSeatsAndMoves) {
    Game game;
    playAll(game, {"K10", "L11", "N13"});
    const std::string text = serialize(recordOf(game, {Seat::Human, Seat::Hard}));
    EXPECT_EQ(text,
              "pairbreaker 1\n"
              "rules tournament\n"
              "black human\n"
              "white hard\n"
              "moves K10 L11 N13\n");
}

TEST(Record, RoundTripsALongGame) {
    Game game(Rules{.tournament = false});
    for (int i = 0; i < 45; ++i) {
        ASSERT_EQ(game.play(Board::point(i * 7 % kCellCount)), MoveError::None);
    }
    const GameRecord record = recordOf(game, {Seat::Easy, Seat::Medium});
    const auto parsed = parseRecord(serialize(record));
    ASSERT_TRUE(parsed) << parsed.error();
    EXPECT_EQ(*parsed, record);

    const auto replayed = replay(*parsed);
    ASSERT_TRUE(replayed) << replayed.error();
    EXPECT_EQ(replayed->board(), game.board());
    EXPECT_EQ(replayed->toMove(), game.toMove());
}

TEST(Record, ReplayRebuildsCaptures) {
    GameRecord record{.rules = {.tournament = false}, .seats = {}, .moves = {}};
    for (const char* move : {"A10", "B10", "T1", "C10", "D10"}) {
        record.moves.push_back(at(move));
    }
    const auto game = replay(record);
    ASSERT_TRUE(game);
    EXPECT_EQ(game->captures(Player::Black), 2);
    EXPECT_EQ(game->board().at(at("B10")), Stone::Empty);
}

TEST(Record, StoresVariantAndSize) {
    Game game(Rules{.variant = Variant::Keryo, .size = 13});
    playAll(game, {"G7"});
    const std::string text = serialize(recordOf(game, {Seat::Human, Seat::Easy}));
    EXPECT_NE(text.find("variant keryo\n"), std::string::npos);
    EXPECT_NE(text.find("size 13\n"), std::string::npos);
    const auto parsed = parseRecord(text);
    ASSERT_TRUE(parsed) << parsed.error();
    EXPECT_EQ(parsed->rules, game.rules());
}

TEST(Record, RejectsBadSizes) {
    EXPECT_FALSE(parseRecord("pairbreaker 1\nsize 7\n"));
    EXPECT_FALSE(parseRecord("pairbreaker 1\nsize 20\n"));
    EXPECT_FALSE(parseRecord("pairbreaker 1\nsize x\n"));
    EXPECT_FALSE(parseRecord("pairbreaker 1\nvariant gomoku\n"));
}

TEST(Record, MovesOffASmallBoardFailOnReplay) {
    const auto record = parseRecord("pairbreaker 1\nrules free\nsize 9\nmoves K10\n");
    ASSERT_TRUE(record);
    EXPECT_FALSE(replay(*record));
}

TEST(Record, IgnoresCommentsAndBlankLines) {
    const auto record =
        parseRecord("# saved game\n\npairbreaker 1\nrules free\n\nmoves A1\nmoves B2\n");
    ASSERT_TRUE(record) << record.error();
    EXPECT_FALSE(record->rules.tournament);
    EXPECT_EQ(record->moves, (std::vector<Point>{at("A1"), at("B2")}));
}

TEST(Record, ReportsWhatIsWrong) {
    const auto expectError = [](std::string_view text, std::string_view message) {
        const auto record = parseRecord(text);
        ASSERT_FALSE(record) << text;
        EXPECT_NE(record.error().find(message), std::string::npos) << record.error();
    };
    expectError("", "not a Pairbreaker save file");
    expectError("chess 1\n", "not a Pairbreaker save file");
    expectError("pairbreaker 2\n", "unsupported save version 2");
    expectError("pairbreaker 1\nrules fast\n", "line 2: rules must be");
    expectError("pairbreaker 1\nblack robot\n", "unknown player 'robot'");
    expectError("pairbreaker 1\nmoves K10 Z99\n", "'Z99' is not a point");
    expectError("pairbreaker 1\ncolour red\n", "unknown keyword 'colour'");
}

TEST(Record, ReplayStopsAtTheFirstIllegalMove) {
    GameRecord record;
    record.moves = {at("K10"), at("K10")};
    const auto game = replay(record);
    ASSERT_FALSE(game);
    EXPECT_EQ(game.error(), "move 2 (K10): that point is already taken");
}

TEST(Seat, NamesRoundTrip) {
    for (const Seat seat : {Seat::Human, Seat::Easy, Seat::Medium, Seat::Hard}) {
        EXPECT_EQ(parseSeat(toString(seat)), seat);
    }
    EXPECT_FALSE(parseSeat("expert"));
}

}  // namespace
}  // namespace pairbreaker
