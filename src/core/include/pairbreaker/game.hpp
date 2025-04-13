#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "pairbreaker/board.hpp"

namespace pairbreaker {

inline constexpr int kRowToWin = 5;

enum class Variant : std::uint8_t { Classic, Keryo };

struct Rules {
    Variant variant = Variant::Classic;
    int size = kMaxSize;
    bool tournament = true;

    [[nodiscard]] int capturesToWin() const { return variant == Variant::Keryo ? 15 : 10; }
    [[nodiscard]] int longestCapture() const { return variant == Variant::Keryo ? 3 : 2; }
    [[nodiscard]] bool valid() const { return size >= kMinSize && size <= kMaxSize; }

    friend bool operator==(const Rules&, const Rules&) = default;
};

enum class Outcome : std::uint8_t { Ongoing, FiveInRow, Captures, Draw };

enum class MoveError : std::uint8_t {
    None,
    GameOver,
    OffBoard,
    Occupied,
    MustOpenInCenter,
    TooCloseToCenter,
};

const char* describe(MoveError error);

struct Move {
    Point point;
    Player player = Player::Black;
    std::array<Point, 24> captured{};
    std::uint8_t capturedCount = 0;

    [[nodiscard]] std::span<const Point> capturedStones() const {
        return {captured.data(), capturedCount};
    }
};

class Game {
public:
    explicit Game(Rules rules = {}) : rules_(rules), board_(rules.size) {}

    [[nodiscard]] const Rules& rules() const { return rules_; }
    [[nodiscard]] const Board& board() const { return board_; }
    [[nodiscard]] Player toMove() const { return toMove_; }
    [[nodiscard]] int captures(Player player) const { return captures_[indexOf(player)]; }
    [[nodiscard]] const std::vector<Move>& history() const { return history_; }

    [[nodiscard]] Outcome outcome() const { return outcome_; }
    [[nodiscard]] bool over() const { return outcome_ != Outcome::Ongoing; }
    [[nodiscard]] std::optional<Player> winner() const;
    [[nodiscard]] const std::vector<Point>& winningRow() const { return winningRow_; }

    [[nodiscard]] MoveError check(Point p) const;
    [[nodiscard]] bool isLegal(Point p) const { return check(p) == MoveError::None; }

    [[nodiscard]] int capturesAt(Point p, Player player) const;
    [[nodiscard]] bool makesFive(Point p, Player player) const;
    [[nodiscard]] bool winsAt(Point p, Player player) const;

    MoveError play(Point p);
    bool undo();

private:
    void capture(Move& move);
    [[nodiscard]] std::vector<Point> rowThrough(Point p) const;

    Rules rules_;
    Board board_;
    Player toMove_ = Player::Black;
    std::array<int, 2> captures_{};
    std::vector<Move> history_;
    Outcome outcome_ = Outcome::Ongoing;
    std::vector<Point> winningRow_;
};

}  // namespace pairbreaker
