#include "pairbreaker/game.hpp"

#include <algorithm>

namespace pairbreaker {

const char* describe(MoveError error) {
    switch (error) {
        case MoveError::None:
            return "ok";
        case MoveError::GameOver:
            return "the game is over";
        case MoveError::OffBoard:
            return "that point is not on the board";
        case MoveError::Occupied:
            return "that point is already taken";
        case MoveError::MustOpenInCenter:
            return "the first stone goes on the centre point";
        case MoveError::TooCloseToCenter:
            return "Black's second stone must be at least three points from the centre";
    }
    return "unknown error";
}

std::optional<Player> Game::winner() const {
    switch (outcome_) {
        case Outcome::FiveInRow:
        case Outcome::Captures:
            return history_.back().player;
        case Outcome::Ongoing:
        case Outcome::Draw:
            break;
    }
    return std::nullopt;
}

MoveError Game::check(Point p) const {
    if (over()) {
        return MoveError::GameOver;
    }
    if (!board_.contains(p)) {
        return MoveError::OffBoard;
    }
    if (board_.at(p) != Stone::Empty) {
        return MoveError::Occupied;
    }
    if (rules_.tournament) {
        if (history_.empty() && p != board_.center()) {
            return MoveError::MustOpenInCenter;
        }
        if (history_.size() == 2 && distance(p, board_.center()) < 3) {
            return MoveError::TooCloseToCenter;
        }
    }
    return MoveError::None;
}

int Game::capturesAt(Point p, Player player) const {
    const Stone own = stoneOf(player);
    const Stone enemy = stoneOf(opponent(player));
    int stones = 0;
    for (const Point d : kDirections) {
        for (int length = 2; length <= rules_.longestCapture(); ++length) {
            bool flanked = board_.atOrEmpty(p + (length + 1) * d) == own;
            for (int i = 1; flanked && i <= length; ++i) {
                flanked = board_.atOrEmpty(p + i * d) == enemy;
            }
            if (flanked) {
                stones += length;
            }
        }
    }
    return stones;
}

bool Game::makesFive(Point p, Player player) const {
    const Stone own = stoneOf(player);
    for (const Point axis : kAxes) {
        int count = 1;
        for (Point q = p + axis; board_.atOrEmpty(q) == own; q = q + axis) {
            ++count;
        }
        for (Point q = p - axis; board_.atOrEmpty(q) == own; q = q - axis) {
            ++count;
        }
        if (count >= kRowToWin) {
            return true;
        }
    }
    return false;
}

bool Game::winsAt(Point p, Player player) const {
    return makesFive(p, player) ||
           captures(player) + capturesAt(p, player) >= rules_.capturesToWin();
}

MoveError Game::play(Point p) {
    if (const MoveError error = check(p); error != MoveError::None) {
        return error;
    }

    Move move{.point = p, .player = toMove_};
    board_.set(p, stoneOf(toMove_));
    capture(move);
    captures_[indexOf(toMove_)] += move.capturedCount;
    history_.push_back(move);

    if (auto row = rowThrough(p); !row.empty()) {
        outcome_ = Outcome::FiveInRow;
        winningRow_ = std::move(row);
    } else if (captures(toMove_) >= rules_.capturesToWin()) {
        outcome_ = Outcome::Captures;
    } else if (board_.full()) {
        outcome_ = Outcome::Draw;
    }

    toMove_ = opponent(toMove_);
    return MoveError::None;
}

bool Game::undo() {
    if (history_.empty()) {
        return false;
    }
    const Move move = history_.back();
    history_.pop_back();

    const Stone captured = stoneOf(opponent(move.player));
    for (const Point stone : move.capturedStones()) {
        board_.set(stone, captured);
    }
    board_.set(move.point, Stone::Empty);
    captures_[indexOf(move.player)] -= move.capturedCount;
    toMove_ = move.player;
    outcome_ = Outcome::Ongoing;
    winningRow_.clear();
    return true;
}

void Game::capture(Move& move) {
    const Stone own = stoneOf(move.player);
    const Stone enemy = stoneOf(opponent(move.player));
    for (const Point d : kDirections) {
        for (int length = 2; length <= rules_.longestCapture(); ++length) {
            bool flanked = board_.atOrEmpty(move.point + (length + 1) * d) == own;
            for (int i = 1; flanked && i <= length; ++i) {
                flanked = board_.atOrEmpty(move.point + i * d) == enemy;
            }
            if (!flanked) {
                continue;
            }
            for (int i = 1; i <= length; ++i) {
                board_.set(move.point + i * d, Stone::Empty);
                move.captured[move.capturedCount++] = move.point + i * d;
            }
        }
    }
}

std::vector<Point> Game::rowThrough(Point p) const {
    const Stone own = board_.at(p);
    for (const Point axis : kAxes) {
        Point start = p;
        while (board_.atOrEmpty(start - axis) == own) {
            start = start - axis;
        }
        std::vector<Point> row;
        for (Point q = start; board_.atOrEmpty(q) == own; q = q + axis) {
            row.push_back(q);
        }
        if (static_cast<int>(row.size()) >= kRowToWin) {
            return row;
        }
    }
    return {};
}

}  // namespace pairbreaker
