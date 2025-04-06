#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "pairbreaker/board.hpp"

namespace pairbreaker {

inline constexpr std::string_view kColumns = "ABCDEFGHJKLMNOPQRST";

std::string toString(Point p);

std::optional<Point> parsePoint(std::string_view text);

}  // namespace pairbreaker
