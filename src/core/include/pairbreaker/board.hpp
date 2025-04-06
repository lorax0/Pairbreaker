#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace pairbreaker {

inline constexpr int kMaxSize = 19;
inline constexpr int kMinSize = 9;
inline constexpr int kCellCount = kMaxSize * kMaxSize;

enum class Stone : std::uint8_t { Empty, Black, White };

enum class Player : std::uint8_t { Black, White };

constexpr Player opponent(Player player) {
    return player == Player::Black ? Player::White : Player::Black;
}

constexpr Stone stoneOf(Player player) {
    return player == Player::Black ? Stone::Black : Stone::White;
}

constexpr std::size_t indexOf(Player player) {
    return player == Player::Black ? 0 : 1;
}

struct Point {
    int x = 0;
    int y = 0;

    friend constexpr bool operator==(Point, Point) = default;
    friend constexpr Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
    friend constexpr Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
    friend constexpr Point operator*(int k, Point p) { return {k * p.x, k * p.y}; }
};

inline constexpr std::array<Point, 4> kAxes{{{1, 0}, {0, 1}, {1, 1}, {1, -1}}};

inline constexpr std::array<Point, 8> kDirections{
    {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}}};

constexpr int distance(Point a, Point b) {
    const int dx = a.x > b.x ? a.x - b.x : b.x - a.x;
    const int dy = a.y > b.y ? a.y - b.y : b.y - a.y;
    return dx > dy ? dx : dy;
}

class Board {
public:
    explicit Board(int size = kMaxSize) : size_(size) {}

    [[nodiscard]] int size() const { return size_; }
    [[nodiscard]] Point center() const { return {size_ / 2, size_ / 2}; }
    [[nodiscard]] bool contains(Point p) const {
        return p.x >= 0 && p.x < size_ && p.y >= 0 && p.y < size_;
    }

    [[nodiscard]] Stone at(Point p) const { return cells_[slot(p)]; }
    [[nodiscard]] Stone atOrEmpty(Point p) const { return contains(p) ? at(p) : Stone::Empty; }

    void set(Point p, Stone stone);

    [[nodiscard]] int stoneCount() const { return stones_; }
    [[nodiscard]] bool full() const { return stones_ == size_ * size_; }

    static constexpr int index(Point p) { return p.y * kMaxSize + p.x; }
    static constexpr std::size_t slot(Point p) { return static_cast<std::size_t>(index(p)); }
    static constexpr Point point(int index) { return {index % kMaxSize, index / kMaxSize}; }

    friend bool operator==(const Board&, const Board&) = default;

private:
    std::array<Stone, kCellCount> cells_{};
    int stones_ = 0;
    int size_;
};

}  // namespace pairbreaker
