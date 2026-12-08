// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/break.hpp"

#include "tg/core/arc.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/line.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/solid.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <initializer_list>
#include <utility>

namespace tg::core {
namespace {
const ToleranceRule kRule{4};

Polyline path(std::initializer_list<PolylineVertex> vertices, bool closed = false) {
    return Polyline{{vertices}, closed};
}

void expectPositions(const Polyline& actual, std::initializer_list<Vec2> expected) {
    ASSERT_EQ(actual.vertexCount(), expected.size());
    std::size_t index = 0;
    for (const Vec2 point : expected) {
        EXPECT_EQ(actual.vertices()[index].position, point) << "vertex " << index;
        ++index;
    }
}

TEST(BreakTest, CurveModificationCasesCoverEverySupportedCurve) {
    auto result = breakEntity(Line{{5, 500}, {60, 500}}, {20, 500}, {35, 500}, kRule);
    ASSERT_EQ(result.pieces.size(), 2U);
    EXPECT_EQ(std::get<Line>(result.pieces[0]), (Line{{5, 500}, {20, 500}}));
    EXPECT_EQ(std::get<Line>(result.pieces[1]), (Line{{35, 500}, {60, 500}}));

    result = breakEntity(Arc{{85, 500}, 15, 0, kPi}, {85, 515}, {95.607, 510.607}, kRule);
    ASSERT_EQ(result.pieces.size(), 2U);
    EXPECT_NEAR(std::get<Arc>(result.pieces[0]).endAngle, kPi / 4, 1e-3);
    EXPECT_NEAR(std::get<Arc>(result.pieces[1]).startAngle, kPi / 2, 1e-12);

    result = breakEntity(Circle{{130, 505}, 10}, {140, 505}, {130, 515}, kRule);
    ASSERT_EQ(result.pieces.size(), 1U);
    EXPECT_TRUE(std::holds_alternative<Arc>(result.pieces[0]));

    result = breakEntity(path({{{350, 500}}, {{380, 500}}, {{380, 515}}}), {360, 500}, {380, 508},
                         kRule);
    ASSERT_EQ(result.pieces.size(), 2U);
    expectPositions(std::get<Polyline>(result.pieces[0]), {{350, 500}, {360, 500}});
    expectPositions(std::get<Polyline>(result.pieces[1]), {{380, 508}, {380, 515}});
}

TEST(BreakTest, OnePointSplitsLinesAndArcs) {
    auto result = breakEntity(Line{{0, 0}, {10, 0}}, {4, 1}, {4, 1}, kRule);
    ASSERT_EQ(result.pieces.size(), 2U);
    EXPECT_EQ(std::get<Line>(result.pieces[0]), (Line{{0, 0}, {4, 0}}));
    EXPECT_EQ(std::get<Line>(result.pieces[1]), (Line{{4, 0}, {10, 0}}));
    result = breakEntity(Arc{{0, 0}, 10, 0, kPi}, {0, 10}, {0, 10}, kRule);
    ASSERT_EQ(result.pieces.size(), 2U);
    EXPECT_DOUBLE_EQ(std::get<Arc>(result.pieces[0]).endAngle, kPi / 2);
    EXPECT_DOUBLE_EQ(std::get<Arc>(result.pieces[1]).startAngle, kPi / 2);
}

TEST(BreakTest, OrdersPointsAndDropsADegenerateEndPiece) {
    const Entity line = Line{{0, 0}, {10, 0}};
    auto result = breakEntity(line, {8, 0}, {2, 0}, kRule);
    ASSERT_EQ(result.pieces.size(), 2U);
    EXPECT_EQ(std::get<Line>(result.pieces[0]), (Line{{0, 0}, {2, 0}}));
    EXPECT_EQ(std::get<Line>(result.pieces[1]), (Line{{8, 0}, {10, 0}}));
    result = breakEntity(line, {0, 0}, {4, 0}, kRule);
    ASSERT_EQ(result.pieces.size(), 1U);
    EXPECT_EQ(std::get<Line>(result.pieces[0]), (Line{{4, 0}, {10, 0}}));
}

TEST(BreakTest, CircleKeepsCounterClockwiseComplementAndRejectsOnePoint) {
    auto result = breakEntity(Circle{{0, 0}, 10}, {10, 0}, {0, 10}, kRule);
    ASSERT_EQ(result.pieces.size(), 1U);
    EXPECT_DOUBLE_EQ(std::get<Arc>(result.pieces[0]).startAngle, kPi / 2);
    EXPECT_DOUBLE_EQ(std::get<Arc>(result.pieces[0]).endAngle, 0);
    result = breakEntity(Circle{{0, 0}, 10}, {10, 0}, {10, 0}, kRule);
    EXPECT_EQ(result.outcome, BreakOutcome::Refused);
    EXPECT_TRUE(result.pieces.empty());
    EXPECT_EQ(result.message, "Arc cannot be full 360 degrees");
}

TEST(BreakTest, OpenPolylineCanonicalizesAnInternalVertexInEitherOrder) {
    const Entity polyline = path({{{0, 0}}, {{10, 0}}, {{10, 10}}});
    for (const auto& points :
         {std::pair{Vec2{10, 0}, Vec2{10, 5}}, std::pair{Vec2{10, 5}, Vec2{10, 0}}}) {
        const auto result = breakEntity(polyline, points.first, points.second, kRule);
        ASSERT_EQ(result.pieces.size(), 2U);
        expectPositions(std::get<Polyline>(result.pieces[0]), {{0, 0}, {10, 0}});
        expectPositions(std::get<Polyline>(result.pieces[1]), {{10, 5}, {10, 10}});
    }
}

TEST(BreakTest, PolylineWidthsAreInterpolatedAtBothCuts) {
    const Entity wide = path({{{0, 0}, 0, 0, 2}, {{10, 0}}});
    const auto result = breakEntity(wide, {2, 0}, {6, 0}, kRule);
    ASSERT_EQ(result.pieces.size(), 2U);
    const auto& first = std::get<Polyline>(result.pieces[0]);
    const auto& second = std::get<Polyline>(result.pieces[1]);
    EXPECT_DOUBLE_EQ(first.vertices()[0].startWidth, 0);
    EXPECT_DOUBLE_EQ(first.vertices()[0].endWidth, 0.4);
    EXPECT_DOUBLE_EQ(second.vertices()[0].startWidth, 1.2);
    EXPECT_DOUBLE_EQ(second.vertices()[0].endWidth, 2);
}

TEST(BreakTest, ClosedPolylineUsesBothAreaDirections) {
    auto result = breakEntity(path({{{0, 0}}, {{10, 0}}, {{10, 10}}, {{0, 10}}}, true), {5, 0},
                              {0, 5}, kRule);
    ASSERT_EQ(result.pieces.size(), 1U);
    expectPositions(std::get<Polyline>(result.pieces[0]), {{0, 5}, {0, 0}, {5, 0}});
    result = breakEntity(path({{{0, 0}}, {{0, 10}}, {{10, 10}}, {{10, 0}}}, true), {5, 0}, {0, 5},
                         kRule);
    ASSERT_EQ(result.pieces.size(), 1U);
    expectPositions(std::get<Polyline>(result.pieces[0]), {{5, 0}, {0, 0}, {0, 5}});
}

TEST(BreakTest, ClosedPolylineHandlesAcrossStartAndVertexZero) {
    const auto result = breakEntity(path({{{0, 0}}, {{10, 0}}, {{10, 10}}, {{0, 10}}}, true),
                                    {0, 0}, {5, 0}, kRule);
    ASSERT_EQ(result.pieces.size(), 1U);
    expectPositions(std::get<Polyline>(result.pieces[0]),
                    {{5, 0}, {10, 0}, {10, 10}, {0, 10}, {0, 0}});
}

TEST(BreakTest, ZeroAreaClosedPolylineUsesStorageDirection) {
    const auto result = breakEntity(path({{{0, 0}}, {{10, 10}}, {{0, 10}}, {{10, 0}}}, true),
                                    {8, 10}, {8, 0}, kRule);
    ASSERT_EQ(result.pieces.size(), 1U);
    expectPositions(std::get<Polyline>(result.pieces[0]), {{8, 0}, {0, 0}, {10, 10}, {8, 10}});
}

TEST(BreakTest, BulgeContributesToClosedPolylineDirection) {
    const auto result =
        breakEntity(path({{{0, 0}, -1}, {{10, 0}}, {{5, 1}}}, true), {5, 5}, {5, 1}, kRule);
    ASSERT_EQ(result.outcome, BreakOutcome::Done);
    ASSERT_EQ(result.pieces.size(), 1U);
    const auto& piece = std::get<Polyline>(result.pieces[0]);
    EXPECT_FALSE(piece.isClosed());
    expectPositions(piece, {{5, 5}, {10, 0}, {5, 1}});
    EXPECT_NEAR(piece.vertices()[0].bulge, std::tan(-kPi / 8), 1e-12);
}

TEST(BreakTest, ClosedPolylineRejectsEveryFormOfTheSamePlace) {
    const Entity square = path({{{0, 0}}, {{10, 0}}, {{10, 10}}, {{0, 10}}}, true);
    for (const auto& points :
         {std::pair{Vec2{5, 0}, Vec2{5, 0}}, std::pair{Vec2{5, 1}, Vec2{5, -1}},
          std::pair{Vec2{10, 0}, Vec2{11, -1}}}) {
        const auto result = breakEntity(square, points.first, points.second, kRule);
        EXPECT_EQ(result.outcome, BreakOutcome::Refused);
        EXPECT_TRUE(result.pieces.empty());
        EXPECT_EQ(result.message, "Cannot break a closed, periodic curve at only one point.");
    }
}

TEST(BreakTest, UnsupportedEntityAndSingleVertexPolylineAreNotHandled) {
    Polyline point;
    point.addVertex({3, 4});
    EXPECT_EQ(breakEntity(Entity{point}, {3, 4}, {3, 4}, kRule).outcome, BreakOutcome::NotHandled);
    EXPECT_EQ(breakEntity(Entity{Solid{}}, {0, 0}, {0, 0}, kRule).outcome,
              BreakOutcome::NotHandled);
}

TEST(BreakTest, NotRepresentablePartRefusesTheWholeOperation) {
    const Circle circle{{1e15, 1e15}, 1};
    const Vec2 first{0x1.c6bf526340008p+49, 0x1.c6bf526340003p+49};
    const Vec2 second{0x1.c6bf526340007p+49, 0x1.c6bf526340003p+49};
    const auto result = breakEntity(circle, first, second, kRule);
    EXPECT_EQ(result.outcome, BreakOutcome::Refused);
    EXPECT_TRUE(result.pieces.empty());
    EXPECT_EQ(result.message, "Cannot break this object.");
}

TEST(BreakTest, EllipticalArcOrdersCutsFromItsStartAcrossParameterZero) {
    const Ellipse arc{{0, 0}, {10, 0}, 0.5, 5.0, 7.0};
    for (const auto& cuts : {std::pair{pointAt(arc, 5.5), pointAt(arc, 0.5)},
                             std::pair{pointAt(arc, 0.5), pointAt(arc, 5.5)}}) {
        const auto result = breakEntity(arc, cuts.first, cuts.second, kRule);
        ASSERT_EQ(result.outcome, BreakOutcome::Done);
        ASSERT_EQ(result.pieces.size(), 2U);
        const auto& before = std::get<Ellipse>(result.pieces[0]);
        const auto& after = std::get<Ellipse>(result.pieces[1]);
        EXPECT_DOUBLE_EQ(before.startParameter, 5.0);
        EXPECT_NEAR(before.endParameter, 5.5, 1e-12);
        EXPECT_NEAR(after.startParameter, 0.5, 1e-12);
        EXPECT_DOUBLE_EQ(after.endParameter, 7.0);
    }
}

TEST(BreakTest, FullEllipseKeepsComplementInInputOrderAndRejectsOnePoint) {
    const Ellipse ellipse{{0, 0}, {10, 0}, 0.5, 0.0, kTwoPi};
    for (const auto& cuts : {std::pair{3 * kPi / 2, kPi / 2}, std::pair{kPi / 2, 3 * kPi / 2}}) {
        const auto result = breakEntity(ellipse, pointAt(ellipse, cuts.first),
                                        pointAt(ellipse, cuts.second), kRule);
        ASSERT_EQ(result.pieces.size(), 1U);
        const auto& remaining = std::get<Ellipse>(result.pieces.front());
        EXPECT_NEAR(parameterSpan(remaining), kPi, 1e-12);
        EXPECT_NEAR(remaining.startParameter, cuts.second, 1e-12);
        EXPECT_NEAR(remaining.endParameter, cuts.first, 1e-12);
    }
    for (const double parameter : {0.0, kPi / 3}) {
        const Vec2 point = pointAt(ellipse, parameter);
        const auto result = breakEntity(ellipse, point, point, kRule);
        EXPECT_EQ(result.outcome, BreakOutcome::Refused);
        EXPECT_EQ(result.message, "Cannot break a closed, periodic curve at only one point.");
    }
}

TEST(BreakTest, OpenSplineBreaksAtTwoPointsAndAtOnePointWithoutFitData) {
    Spline spline =
        controlSpline(std::array{Vec2{0, 0}, Vec2{3, 1}, Vec2{7, 1}, Vec2{10, 0}}, 3, false);
    spline.flags |= kSplineFitMethod | kSplineKnotsUniform;
    spline.fitPoints = {{0, 0}, {10, 0}};
    spline.fitTolerance = 1e-6;
    const auto limits = domain(spline);
    for (const auto& cuts :
         {std::pair{pointAt(spline, limits[0] + 0.25), pointAt(spline, limits[0] + 0.75)},
          std::pair{pointAt(spline, limits[0] + 0.5), pointAt(spline, limits[0] + 0.5)}}) {
        const auto result = breakEntity(spline, cuts.first, cuts.second, kRule);
        ASSERT_EQ(result.outcome, BreakOutcome::Done);
        ASSERT_EQ(result.pieces.size(), 2U);
        for (const Entity& piece : result.pieces) {
            const auto& part = std::get<Spline>(piece);
            EXPECT_EQ(part.flags, 1288U);
            EXPECT_TRUE(part.fitPoints.empty());
        }
    }
}

TEST(BreakTest, ClosedSplineRejectsOnePointIncludingItsJoin) {
    const Spline spline =
        controlSpline(std::array{Vec2{0, 0}, Vec2{4, 0}, Vec2{4, 4}, Vec2{0, 4}}, 3, true);
    const auto limits = domain(spline);
    for (const auto& cuts :
         {std::pair{pointAt(spline, limits[0]), pointAt(spline, limits[1])},
          std::pair{pointAt(spline, limits[0] + 1), pointAt(spline, limits[0] + 1)}}) {
        const auto result = breakEntity(spline, cuts.first, cuts.second, kRule);
        EXPECT_EQ(result.outcome, BreakOutcome::Refused);
        EXPECT_EQ(result.message, "Cannot break a closed, periodic curve at only one point.");
    }
}

}  // namespace
}  // namespace tg::core
