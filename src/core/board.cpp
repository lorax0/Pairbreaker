#include "pairbreaker/board.hpp"

namespace pairbreaker {

void Board::set(Point p, Stone stone) {
    Stone& cell = cells_[slot(p)];
    stones_ += static_cast<int>(stone != Stone::Empty) - static_cast<int>(cell != Stone::Empty);
    cell = stone;
}

}  // namespace pairbreaker
