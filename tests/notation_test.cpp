#include "pairbreaker/notation.hpp"

#include <gtest/gtest.h>

namespace pairbreaker {
namespace {

TEST(Notation, CentreIsK10) {
    EXPECT_EQ(toString(Board().center()), "K10");
}

TEST(Notation, CornersUseAAndT) {
    EXPECT_EQ(toString({0, 0}), "A1");
    EXPECT_EQ(toString({18, 18}), "T19");
    EXPECT_EQ(toString({8, 0}), "J1");
}

TEST(Notation, EveryPointRoundTrips) {
    for (int i = 0; i < kCellCount; ++i) {
        const Point p = Board::point(i);
        EXPECT_EQ(parsePoint(toString(p)), p) << toString(p);
    }
}

TEST(Notation, AcceptsLowercaseAndSpaces) {
    EXPECT_EQ(parsePoint("  k10 "), Board().center());
    EXPECT_EQ(parsePoint("t19"), (Point{18, 18}));
}

TEST(Notation, RejectsInvalidInput) {
    for (const char* text : {"", "K", "10", "I5", "U5", "K0", "K20", "K010", "K1x", "KK", "K-1"}) {
        EXPECT_FALSE(parsePoint(text).has_value()) << text;
    }
}

}  // namespace
}  // namespace pairbreaker
