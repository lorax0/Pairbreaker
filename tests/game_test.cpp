#include "pairbreaker/game.hpp"

#include <gtest/gtest.h>

#include <algorithm>

#include "test_util.hpp"

namespace pairbreaker {
namespace {

using test::at;
using test::freeGame;
using test::playAll;

TEST(Game, BlackMovesFirstAndTurnsAlternate) {
    Game game(Rules{.tournament = false});
    EXPECT_EQ(game.toMove(), Player::Black);
    playAll(game, {"A1"});
    EXPECT_EQ(game.board().at(at("A1")), Stone::Black);
    EXPECT_EQ(game.toMove(), Player::White);
    playAll(game, {"B1"});
    EXPECT_EQ(game.board().at(at("B1")), Stone::White);
    EXPECT_EQ(game.toMove(), Player::Black);
}

TEST(Game, RejectsOccupiedAndOffBoardPoints) {
    Game game = freeGame({"K10"});
    EXPECT_EQ(game.play(at("K10")), MoveError::Occupied);
    EXPECT_EQ(game.play({-1, 0}), MoveError::OffBoard);
    EXPECT_EQ(game.play({0, kMaxSize}), MoveError::OffBoard);
    EXPECT_EQ(game.history().size(), 1U);
}

TEST(TournamentRule, FirstStoneGoesOnTheCentre) {
    Game game;
    EXPECT_EQ(game.play(at("A1")), MoveError::MustOpenInCenter);
    EXPECT_EQ(game.play(at("K10")), MoveError::None);
}

TEST(TournamentRule, BlacksSecondStoneKeepsItsDistance) {
    Game game;
    playAll(game, {"K10", "L11"});
    EXPECT_EQ(game.play(at("M12")), MoveError::TooCloseToCenter);
    EXPECT_EQ(game.play(at("H8")), MoveError::TooCloseToCenter);
    EXPECT_EQ(game.play(at("N10")), MoveError::None);
}

TEST(TournamentRule, WhiteAndLaterMovesAreFree) {
    Game game;
    playAll(game, {"K10", "L10", "O10", "L11", "K11"});
}

TEST(TournamentRule, FreeRulesAllowAnyOpening) {
    Game game = freeGame({"A1", "B2", "K11"});
    EXPECT_EQ(game.history().size(), 3U);
}

TEST(Captures, CapturesAPairInEveryDirection) {
    for (const Point d : kDirections) {
        Game game(Rules{.tournament = false});
        const Point start = game.board().center();
        ASSERT_EQ(game.play(start + 3 * d), MoveError::None);
        ASSERT_EQ(game.play(start + d), MoveError::None);
        ASSERT_EQ(game.play(at("A1")), MoveError::None);
        ASSERT_EQ(game.play(start + 2 * d), MoveError::None);
        ASSERT_EQ(game.play(start), MoveError::None);

        EXPECT_EQ(game.board().at(start + d), Stone::Empty);
        EXPECT_EQ(game.board().at(start + 2 * d), Stone::Empty);
        EXPECT_EQ(game.captures(Player::Black), 2);
        EXPECT_EQ(game.history().back().capturedCount, 2);
    }
}

TEST(Captures, MovingIntoAFlankedGapIsSafe) {
    Game safe = freeGame({"A10", "B10", "D10"});
    playAll(safe, {"C10"});
    EXPECT_EQ(safe.board().at(at("B10")), Stone::White);
    EXPECT_EQ(safe.board().at(at("C10")), Stone::White);
    EXPECT_EQ(safe.captures(Player::Black), 0);
}

TEST(Captures, ThreeStonesAreNotAPair) {
    Game game = freeGame({"A10", "B10", "T1", "C10", "T2", "D10", "E10"});
    EXPECT_EQ(game.board().at(at("B10")), Stone::White);
    EXPECT_EQ(game.captures(Player::Black), 0);
}

TEST(Captures, OneStoneCanTakeTwoPairs) {
    Game game = freeGame({"G10", "H10", "K7", "J10", "T1", "K9", "T2", "K8", "K10"});
    EXPECT_EQ(game.captures(Player::Black), 4);
    EXPECT_EQ(game.history().back().capturedCount, 4);
    for (const char* point : {"H10", "J10", "K9", "K8"}) {
        EXPECT_EQ(game.board().at(at(point)), Stone::Empty) << point;
    }
}

TEST(Captures, FivePairsWin) {
    Game game(Rules{.tournament = false});
    for (int row = 1; row <= 5; ++row) {
        const std::string r = std::to_string(row * 3);
        playAll(game, {"A" + r, "B" + r});
        playAll(game, {"T" + r, "C" + r});
        ASSERT_EQ(game.play(at("D" + r)), MoveError::None);
        if (row < 5) {
            EXPECT_FALSE(game.over());
            playAll(game, {"S" + r});
        }
    }
    EXPECT_EQ(game.captures(Player::Black), 10);
    EXPECT_EQ(game.outcome(), Outcome::Captures);
    EXPECT_EQ(game.winner(), Player::Black);
}

TEST(FiveInRow, HorizontalVerticalAndDiagonalLinesWin) {
    const std::array<std::array<const char*, 5>, 4> lines{{
        {"C3", "D3", "E3", "F3", "G3"},
        {"C3", "C4", "C5", "C6", "C7"},
        {"C3", "D4", "E5", "F6", "G7"},
        {"C7", "D6", "E5", "F4", "G3"},
    }};
    const std::array<const char*, 4> white{"P15", "Q17", "R15", "S17"};
    for (const auto& line : lines) {
        Game game(Rules{.tournament = false});
        for (std::size_t i = 0; i < 5; ++i) {
            ASSERT_FALSE(game.over());
            ASSERT_EQ(game.play(at(line[i])), MoveError::None);
            if (i < 4) {
                ASSERT_EQ(game.play(at(white[i])), MoveError::None);
            }
        }
        EXPECT_EQ(game.outcome(), Outcome::FiveInRow);
        EXPECT_EQ(game.winner(), Player::Black);
        EXPECT_EQ(game.winningRow().size(), 5U);
    }
}

TEST(FiveInRow, StoneInTheMiddleCompletesTheRow) {
    Game game = freeGame({"C3", "P15", "D3", "P17", "F3", "R15", "G3", "R17", "E3"});
    EXPECT_EQ(game.outcome(), Outcome::FiveInRow);
    const auto& row = game.winningRow();
    EXPECT_EQ(row.front(), at("C3"));
    EXPECT_EQ(row.back(), at("G3"));
}

TEST(FiveInRow, LongerLinesAlsoWin) {
    Game game = freeGame({"C3", "P15", "D3", "P17", "E3", "R15", "G3", "R17", "H3", "S2", "F3"});
    EXPECT_EQ(game.outcome(), Outcome::FiveInRow);
    EXPECT_EQ(game.winningRow().size(), 6U);
}

TEST(FiveInRow, FourIsNotEnough) {
    Game game = freeGame({"C3", "P15", "D3", "P17", "E3", "R15", "F3"});
    EXPECT_FALSE(game.over());
}

TEST(Game, NoMovesAfterTheEnd) {
    Game game = freeGame({"C3", "P15", "D3", "P17", "E3", "R15", "F3", "R17", "G3"});
    EXPECT_EQ(game.play(at("A1")), MoveError::GameOver);
}

TEST(Undo, RestoresCapturedStonesCountersAndTurn) {
    Game game = freeGame({"A10", "B10", "T1", "C10"});
    const Board before = game.board();
    playAll(game, {"D10"});
    ASSERT_EQ(game.captures(Player::Black), 2);

    ASSERT_TRUE(game.undo());
    EXPECT_EQ(game.board(), before);
    EXPECT_EQ(game.captures(Player::Black), 0);
    EXPECT_EQ(game.toMove(), Player::Black);
}

TEST(Undo, ReopensAFinishedGame) {
    Game game = freeGame({"C3", "P15", "D3", "P17", "E3", "R15", "F3", "R17", "G3"});
    ASSERT_TRUE(game.over());
    ASSERT_TRUE(game.undo());
    EXPECT_FALSE(game.over());
    EXPECT_TRUE(game.winningRow().empty());
    EXPECT_EQ(game.play(at("B3")), MoveError::None);
}

TEST(Undo, NothingToUndoOnAnEmptyBoard) {
    Game game;
    EXPECT_FALSE(game.undo());
}

TEST(Board, CountsStones) {
    Board board;
    board.set({0, 0}, Stone::Black);
    board.set({0, 0}, Stone::White);
    board.set({1, 0}, Stone::Black);
    EXPECT_EQ(board.stoneCount(), 2);
    board.set({0, 0}, Stone::Empty);
    EXPECT_EQ(board.stoneCount(), 1);
}

TEST(Game, EveryErrorHasAMessage) {
    for (const MoveError error :
         {MoveError::None, MoveError::GameOver, MoveError::OffBoard, MoveError::Occupied,
          MoveError::MustOpenInCenter, MoveError::TooCloseToCenter}) {
        EXPECT_STRNE(describe(error), "unknown error");
    }
}

TEST(Game, NoWinnerWhileTheGameGoesOn) {
    const Game game = freeGame({"A1"});
    EXPECT_FALSE(game.winner());
    EXPECT_EQ(game.outcome(), Outcome::Ongoing);
}

TEST(Keryo, CapturesThreeStones) {
    Game game(Rules{.variant = Variant::Keryo, .tournament = false});
    playAll(game, {"A10", "B10", "T1", "C10", "T2", "D10", "E10"});
    EXPECT_EQ(game.captures(Player::Black), 3);
    for (const char* point : {"B10", "C10", "D10"}) {
        EXPECT_EQ(game.board().at(at(point)), Stone::Empty) << point;
    }
}

TEST(Keryo, StillCapturesPairs) {
    Game game(Rules{.variant = Variant::Keryo, .tournament = false});
    playAll(game, {"A10", "B10", "T1", "C10", "D10"});
    EXPECT_EQ(game.captures(Player::Black), 2);
}

TEST(Keryo, FourStonesAreNotCaptured) {
    Game game(Rules{.variant = Variant::Keryo, .tournament = false});
    playAll(game, {"A10", "B10", "T1", "C10", "T2", "D10", "T3", "E10", "F10"});
    EXPECT_EQ(game.captures(Player::Black), 0);
}

TEST(Keryo, FifteenStonesWin) {
    Game game(Rules{.variant = Variant::Keryo, .tournament = false});
    for (int row = 1; row <= 5; ++row) {
        const std::string r = std::to_string(row * 3);
        playAll(game, {"A" + r, "B" + r, "T" + r, "C" + r, "S" + r, "D" + r});
        ASSERT_EQ(game.play(at("E" + r)), MoveError::None);
        if (row < 5) {
            EXPECT_FALSE(game.over());
            playAll(game, {"R" + r});
        }
    }
    EXPECT_EQ(game.captures(Player::Black), 15);
    EXPECT_EQ(game.outcome(), Outcome::Captures);
}

TEST(Keryo, ClassicDoesNotCaptureThrees) {
    Game game = freeGame({"A10", "B10", "T1", "C10", "T2", "D10", "E10"});
    EXPECT_EQ(game.captures(Player::Black), 0);
}

TEST(SmallBoard, CentreAndEdgesFollowTheSize) {
    Game game(Rules{.size = 13});
    EXPECT_EQ(game.board().center(), at("G7"));
    EXPECT_EQ(game.play(at("K10")), MoveError::MustOpenInCenter);
    playAll(game, {"G7", "H8"});
    EXPECT_EQ(game.play(at("N13")), MoveError::None);
    EXPECT_EQ(game.play(at("O1")), MoveError::OffBoard);
    EXPECT_EQ(game.play(at("A14")), MoveError::OffBoard);
}

TEST(SmallBoard, CapturesStopAtTheEdge) {
    Game game(Rules{.size = 9, .tournament = false});
    playAll(game, {"J5", "H5", "A1", "G5", "F5"});
    EXPECT_EQ(game.captures(Player::Black), 2);
    Game edge(Rules{.size = 9, .tournament = false});
    playAll(edge, {"A1", "H5", "A2", "J5", "G5"});
    EXPECT_EQ(edge.captures(Player::Black), 0);
}

TEST(Game, WinsAtSeesFivesAndCaptureWins) {
    Game game = freeGame({"C3", "P15", "D3", "P17", "E3", "R15", "F3", "R17"});
    EXPECT_TRUE(game.makesFive(at("G3"), Player::Black));
    EXPECT_TRUE(game.winsAt(at("B3"), Player::Black));
    EXPECT_FALSE(game.winsAt(at("H3"), Player::Black));
    EXPECT_EQ(game.capturesAt(at("Q16"), Player::Black), 0);
}

}  // namespace
}  // namespace pairbreaker
