// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/break.hpp"

#include "tg/core/arc.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/intersections.hpp"
#include "tg/core/line.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/solid.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <initializer_list>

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

// A piecewise linear spline keeps the expected endpoints and lengths analytic.
Spline fitSpline(bool closed = false) {
    Spline spline;
    spline.degree = 1;
    spline.flags = kSplinePlanar | kSplineKnotsChord | kSplineFitMethod;
    spline.knots = {0, 0, 1, 2, 2};
    spline.controlPoints = {{0, 0}, {10, 0}, {10, 10}};
    if (closed) {
        spline.flags |= kSplineClosed | kSplinePeriodic;
        spline.knots = {0, 0, 1, 2, 3, 4, 4};
        spline.controlPoints = {{0, 0}, {10, 0}, {10, 10}, {0, 10}, {0, 0}};
    }
    spline.fitPoints = spline.controlPoints;
    spline.fitTolerance = 0.0;
    return spline;
}

TEST(BreakTest, OrdersEllipticalArcCutsFromItsStartAcrossParameterZero) {
    for (const double endParameter : {7.0, 7 - kTwoPi}) {
        const Ellipse arc{{0, 0}, {10, 0}, 0.5, 5, endParameter};
        const Vec2 first = pointAt(arc, 5.5);
        const Vec2 second = pointAt(arc, 0.5);
        for (const bool reverse : {false, true}) {
            const auto result =
                breakEntity(arc, reverse ? second : first, reverse ? first : second, kRule);
            ASSERT_EQ(result.outcome, BreakOutcome::Done);
            ASSERT_EQ(result.pieces.size(), 2U);
            const auto& before = std::get<Ellipse>(result.pieces[0]);
            const auto& after = std::get<Ellipse>(result.pieces[1]);
            EXPECT_DOUBLE_EQ(before.startParameter, 5);
            EXPECT_NEAR(before.endParameter, 5.5, 1e-12);
            EXPECT_NEAR(parameterSpan(before), 0.5, 1e-12);
            EXPECT_NEAR(after.startParameter, 0.5, 1e-12);
            EXPECT_DOUBLE_EQ(after.endParameter, arc.endParameter);
            EXPECT_NEAR(parameterSpan(after), 6.5 - kTwoPi, 1e-12);
        }
    }
}

TEST(BreakTest, SplitsAnEllipticalArcAtOnePointAndDropsEmptyPieces) {
    const Ellipse arc{{0, 0}, {10, 0}, 0.5, 0, kPi};
    const auto result = breakEntity(arc, {0, 5}, {0, 5}, kRule);
    ASSERT_EQ(result.outcome, BreakOutcome::Done);
    ASSERT_EQ(result.pieces.size(), 2U);
    EXPECT_NEAR(std::get<Ellipse>(result.pieces[0]).endParameter, kPi / 2, 1e-12);
    EXPECT_NEAR(std::get<Ellipse>(result.pieces[1]).startParameter, kPi / 2, 1e-12);
    const auto fromStart = breakEntity(arc, {10, 0}, {0, 5}, kRule);
    ASSERT_EQ(fromStart.pieces.size(), 1U);
    EXPECT_NEAR(std::get<Ellipse>(fromStart.pieces[0]).startParameter, kPi / 2, 1e-12);
}

TEST(BreakTest, WholeEllipseKeepsTheDirectedComplementInBothInputOrders) {
    const Ellipse whole{{0, 0}, {10, 0}, 0.5, 0, kTwoPi};
    for (const bool reverse : {false, true}) {
        const Vec2 first = reverse ? Vec2{0, 5} : Vec2{0, -5};
        const Vec2 second = reverse ? Vec2{0, -5} : Vec2{0, 5};
        const auto result = breakEntity(whole, first, second, kRule);
        ASSERT_EQ(result.outcome, BreakOutcome::Done);
        ASSERT_EQ(result.pieces.size(), 1U);
        const auto& arc = std::get<Ellipse>(result.pieces[0]);
        EXPECT_NEAR(arc.startParameter, reverse ? 3 * kPi / 2 : kPi / 2, 1e-12);
        EXPECT_NEAR(arc.endParameter, reverse ? kPi / 2 : 3 * kPi / 2, 1e-12);
        EXPECT_NEAR(parameterSpan(arc), kPi, 1e-12);
    }
    // B1 and B2: both the seam and a point away from it refuse a single cut.
    for (const Vec2 point : {Vec2{10, 0}, Vec2{0, 5}}) {
        const auto result = breakEntity(whole, point, point, kRule);
        EXPECT_EQ(result.outcome, BreakOutcome::Refused);
        EXPECT_TRUE(result.pieces.empty());
        EXPECT_EQ(result.message, "Cannot break a closed, periodic curve at only one point.");
    }
}

TEST(BreakTest, OpenSplineCutsAndSinglePointSplitDropFitDataOnBothPieces) {
    const Spline spline = fitSpline();
    for (const Vec2 second : {Vec2{10, 5}, Vec2{5, 0}}) {
        for (const bool reverse : {false, true}) {
            const Vec2 first{5, 0};
            const auto result =
                breakEntity(spline, reverse ? second : first, reverse ? first : second, kRule);
            ASSERT_EQ(result.outcome, BreakOutcome::Done);
            ASSERT_EQ(result.pieces.size(), 2U);
            const auto& before = std::get<Spline>(result.pieces[0]);
            const auto& after = std::get<Spline>(result.pieces[1]);
            EXPECT_EQ(before.controlPoints.front(), (Vec2{0, 0}));
            EXPECT_EQ(before.controlPoints.back(), first);
            EXPECT_EQ(after.controlPoints.front(), second);
            EXPECT_EQ(after.controlPoints.back(), (Vec2{10, 10}));
            for (const Entity& piece : result.pieces) {
                const auto& part = std::get<Spline>(piece);
                EXPECT_EQ(part.flags, 1288U);
                EXPECT_TRUE(part.fitPoints.empty());
                EXPECT_FALSE(part.fitTolerance);
            }
        }
    }
}

TEST(BreakTest, ClosedSplineKeepsTheComplementInItsDirection) {
    const Spline spline = fitSpline(true);
    for (const bool reverse : {false, true}) {
        const Vec2 first = reverse ? Vec2{0, 5} : Vec2{5, 0};
        const Vec2 second = reverse ? Vec2{5, 0} : Vec2{0, 5};
        const auto result = breakEntity(spline, first, second, kRule);
        ASSERT_EQ(result.outcome, BreakOutcome::Done);
        ASSERT_EQ(result.pieces.size(), 1U);
        const auto& part = std::get<Spline>(result.pieces[0]);
        EXPECT_FALSE(isClosed(part));
        EXPECT_EQ(part.flags, 1288U);
        EXPECT_EQ(part.controlPoints.front(), second);
        EXPECT_EQ(part.controlPoints.back(), first);
        EXPECT_EQ(part.controlPoints.size(), reverse ? 5U : 3U);
    }
}

TEST(BreakTest, ClosedSplineRefusesOnePointIncludingBothRepresentationsOfItsSeam) {
    const Spline spline = fitSpline(true);
    const auto limits = domain(spline);
    const Vec2 start = pointAt(spline, limits[0]);
    const Vec2 end = pointAt(spline, limits[1]);
    EXPECT_EQ(start, end);
    // nearestPosition canonicalizes both domain limits to the same seam (spline.hpp #354).
    const auto seam = std::pair{start, end};
    const auto reversedSeam = std::pair{end, start};
    const auto away = std::pair{Vec2{5, 0}, Vec2{5, 0}};
    for (const auto& points : {seam, reversedSeam, away}) {
        const auto first = nearestPosition(spline, points.first);
        const auto second = nearestPosition(spline, points.second);
        ASSERT_TRUE(first);
        ASSERT_TRUE(second);
        EXPECT_DOUBLE_EQ(first.value_or(CurvePosition{}).parameter,
                         second.value_or(CurvePosition{}).parameter);
        const auto result = breakEntity(spline, points.first, points.second, kRule);
        EXPECT_EQ(result.outcome, BreakOutcome::Refused);
        EXPECT_TRUE(result.pieces.empty());
        EXPECT_EQ(result.message, "Cannot break a closed, periodic curve at only one point.");
    }
}

TEST(BreakTest, SplineRejectedBySolidSpaceIsNotHandled) {
    Spline spline;
    spline.degree = 1;
    spline.knots = {0, 0, 1, 1, 2, 2};
    spline.controlPoints = {{0, 0}, {1, 0}, {2, 0}, {3, 0}};
    ASSERT_TRUE(supported(spline));
    ASSERT_FALSE(acceptedBySolidSpace(spline));
    const auto result = breakEntity(spline, {0, 0}, {3, 0}, kRule);
    EXPECT_EQ(result.outcome, BreakOutcome::NotHandled);
    EXPECT_TRUE(result.pieces.empty());
}

}  // namespace
}  // namespace tg::core
