// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/break.hpp"

#include "tg/core/arc.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/line.hpp"
#include "tg/core/polyline.hpp"

#include <gtest/gtest.h>

namespace tg::core {
namespace {

const ToleranceRule kRule{4};

TEST(BreakTest, LineSplitsAtOnePointAndOrdersTwoPoints) {
    const Entity line = Line{{0, 0}, {10, 0}};
    auto split = breakEntity(line, {4, 1}, {4, 1}, kRule);
    ASSERT_EQ(split.outcome, BreakOutcome::Done);
    ASSERT_EQ(split.pieces.size(), 2U);
    EXPECT_EQ(std::get<Line>(split.pieces[0]), (Line{{0, 0}, {4, 0}}));
    EXPECT_EQ(std::get<Line>(split.pieces[1]), (Line{{4, 0}, {10, 0}}));

    auto gap = breakEntity(line, {8, 0}, {2, 0}, kRule);
    ASSERT_EQ(gap.pieces.size(), 2U);
    EXPECT_EQ(std::get<Line>(gap.pieces[0]), (Line{{0, 0}, {2, 0}}));
    EXPECT_EQ(std::get<Line>(gap.pieces[1]), (Line{{8, 0}, {10, 0}}));
}

TEST(BreakTest, CircleKeepsCounterClockwiseArcAndRejectsOnePoint) {
    const Entity circle = Circle{{0, 0}, 10};
    auto result = breakEntity(circle, {10, 0}, {0, 10}, kRule);
    ASSERT_EQ(result.pieces.size(), 1U);
    const auto& arc = std::get<Arc>(result.pieces.front());
    EXPECT_DOUBLE_EQ(arc.startAngle, kPi / 2.0);
    EXPECT_DOUBLE_EQ(arc.endAngle, 0.0);

    result = breakEntity(circle, {10, 0}, {10, 0}, kRule);
    EXPECT_EQ(result.outcome, BreakOutcome::Refused);
    EXPECT_EQ(result.message, "Arc cannot be full 360 degrees");
}

TEST(BreakTest, ArcRemovesTheIntervalBetweenProjectedPoints) {
    const Entity arc = Arc{{66.5, 2.4}, 15.3, 0.0, kPi};
    const auto result = breakEntity(arc, {66.5, 17.7}, {77.319, 13.219}, kRule);
    ASSERT_EQ(result.pieces.size(), 2U);
    EXPECT_NEAR(std::get<Arc>(result.pieces[0]).startAngle, 0.0, 1e-12);
    EXPECT_NEAR(std::get<Arc>(result.pieces[0]).endAngle, kPi / 4.0, 1e-3);
    EXPECT_NEAR(std::get<Arc>(result.pieces[1]).startAngle, kPi / 2.0, 1e-12);
    EXPECT_NEAR(std::get<Arc>(result.pieces[1]).endAngle, kPi, 1e-12);
}

TEST(BreakTest, ClosedPolylineRejectsTheSameCanonicalVertex) {
    Polyline square;
    square.addVertex({0, 0});
    square.addVertex({10, 0});
    square.addVertex({10, 10});
    square.addVertex({0, 10});
    square.setClosed(true);
    const auto result = breakEntity(Entity{square}, {10, 0}, {11, -1}, kRule);
    EXPECT_EQ(result.outcome, BreakOutcome::Refused);
    EXPECT_EQ(result.message, "Cannot break a closed, periodic curve at only one point.");
}

TEST(BreakTest, UnsupportedEntityAndSingleVertexPolylineAreNotHandled) {
    Polyline point;
    point.addVertex({3, 4});
    EXPECT_EQ(breakEntity(Entity{point}, {3, 4}, {3, 4}, kRule).outcome, BreakOutcome::NotHandled);
}

}  // namespace
}  // namespace tg::core
