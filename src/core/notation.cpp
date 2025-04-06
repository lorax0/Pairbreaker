#include "pairbreaker/notation.hpp"

#include <cctype>

namespace pairbreaker {

static_assert(kColumns.size() == kMaxSize);

std::string toString(Point p) {
    if (p.x < 0 || p.x >= kMaxSize || p.y < 0 || p.y >= kMaxSize) {
        return "??";
    }
    return kColumns[static_cast<std::size_t>(p.x)] + std::to_string(p.y + 1);
}

std::optional<Point> parsePoint(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
        text.remove_suffix(1);
    }
    if (text.size() < 2 || text.size() > 3) {
        return std::nullopt;
    }

    const auto letter = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    const std::size_t column = kColumns.find(letter);
    if (column == std::string_view::npos) {
        return std::nullopt;
    }

    int row = 0;
    for (const char c : text.substr(1)) {
        if (std::isdigit(static_cast<unsigned char>(c)) == 0) {
            return std::nullopt;
        }
        row = row * 10 + (c - '0');
    }
    if (text[1] == '0' || row < 1 || row > kMaxSize) {
        return std::nullopt;
    }
    return Point{static_cast<int>(column), row - 1};
}

}  // namespace pairbreaker
