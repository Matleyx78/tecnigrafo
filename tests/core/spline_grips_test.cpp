// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/document.hpp"
#include "tg/core/generated.hpp"
#include "tg/core/grips.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/vec2.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// The grips of the spline (docs/tappe/0.8.2/PT17-grip.md; docs/adr/0059,
// point 7): fit points for a spline that has them, control points for the
// others. The bases are those of autocad-spline-passaggi (S1),
// autocad-spline-vertici (V3, VC) and autocad-splinedit (F, V) of
// Matleyx78/dxf-test-file (docs/tappe/0.8.2/dxf-di-prova.md); the moved
// splines are F10, V4 and V6 of autocad-splinedit, with the tolerances of
// the case archive of solid-space (tests/corpus/casi/geom2d/fit-autocad-*).
namespace tg::core {
namespace {

constexpr double kKnotTolerance = 2e-7;
constexpr double kControlTolerance = 7e-7;

Spline splineOf(int degree, std::uint32_t flags, std::vector<double> knots,
                std::vector<Vec2> points) {
    Spline spline;
    spline.degree = degree;
    spline.flags = flags;
    spline.knots = std::move(knots);
    spline.controlPoints = std::move(points);
    return spline;
}

/// S1: handle 8C of autocad-spline-passaggi.dxf (by fit points, 70 = 1064),
/// the same data as the base F of autocad-splinedit.
Spline s1() {
    Spline spline =
        splineOf(3, 1064,
                 {0.0, 0.0, 0.0, 0.0, 23.2845442300252, 44.25905256752861, 68.52528424861168,
                  94.90576946022219, 94.90576946022219, 94.90576946022219, 94.90576946022219},
                 {{11.3, 12.7},
                  {15.37605064250071, 23.0529565688385},
                  {23.12377109913396, 42.73176344102557},
                  {42.79342043770851, 5.184076247216859},
                  {58.57494784841378, 49.99421936553621},
                  {68.38842763580745, 26.9191634863213},
                  {73.5, 14.9}});
    spline.fitPoints = {{11.3, 12.7}, {24.9, 31.6}, {41.2, 18.4}, {57.8, 36.1}, {73.5, 14.9}};
    spline.fitTolerance = 1e-10;
    return spline;
}

/// V3: handle C5 of autocad-spline-vertici.dxf (degree 3, by control
/// vertices).
Spline v3() {
    return splineOf(3, kSplinePlanar, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0},
                    {{11.9, 53.6}, {24.3, 72.4}, {39.1, 57.2}, {53.6, 75.8}, {68.2, 52.9}});
}

/// VC: handle 142 of autocad-spline-vertici.dxf (closed and periodic): the
/// last control point repeats the first one.
Spline vc() {
    return splineOf(3, 11, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0, 5.0},
                    {{132.0166666666667, 17.08333333333333},
                     {137.1, 20.56666666666667},
                     {141.6999999999999, 33.5},
                     {122.3, 41.79999999999998},
                     {107.6, 29.4},
                     {111.2, 12.6},
                     {126.9333333333333, 13.6},
                     {132.0166666666667, 17.08333333333333}});
}

/// The base V of autocad-splinedit (by control vertices, 70 = 8).
Spline baseV() {
    return splineOf(3, kSplinePlanar, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0},
                    {{131.9, 13.6}, {144.3, 32.4}, {159.1, 17.2}, {173.6, 35.8}, {188.2, 12.9}});
}

/// A spline that solid-space refuses (decision D12): an inner knot repeated
/// degree + 1 times between two different points, so the curve breaks.
Spline broken() {
    return splineOf(2, kSplinePlanar, {0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0},
                    {{0, 0}, {1, 2}, {2, 3}, {3, 3}, {4, 2}, {5, 0}});
}

const Spline& splineIn(const GripResult& result) {
    const auto* spline = std::get_if<Spline>(&result.entity);
    if (spline == nullptr) {
        static const Spline kEmpty;
        ADD_FAILURE() << "Expected a spline";
        return kEmpty;
    }
    return *spline;
}

void expectSpline(const Spline& actual, const Spline& expected) {
    EXPECT_EQ(actual.degree, expected.degree);
    EXPECT_EQ(actual.flags, expected.flags);
    ASSERT_EQ(actual.knots.size(), expected.knots.size());
    for (std::size_t i = 0; i < expected.knots.size(); ++i) {
        EXPECT_NEAR(actual.knots[i], expected.knots[i], kKnotTolerance) << "knot " << i;
    }
    ASSERT_EQ(actual.controlPoints.size(), expected.controlPoints.size());
    for (std::size_t i = 0; i < expected.controlPoints.size(); ++i) {
        EXPECT_NEAR(actual.controlPoints[i].x, expected.controlPoints[i].x, kControlTolerance)
            << "point " << i;
        EXPECT_NEAR(actual.controlPoints[i].y, expected.controlPoints[i].y, kControlTolerance)
            << "point " << i;
    }
}

GripResult moved(const Spline& spline, std::size_t index, const Vec2& target) {
    return moveGripIn(Document{}, Entity{spline}, index, target);
}

TEST(SplineGripsTest, FitPointsAreTheGripsOfS1) {
    const std::vector<Vec2> expected{
        {11.3, 12.7}, {24.9, 31.6}, {41.2, 18.4}, {57.8, 36.1}, {73.5, 14.9}};
    EXPECT_EQ(gripPointsOf(s1()), expected);
    EXPECT_EQ(gripPoints(Entity{s1()}), expected);
}

TEST(SplineGripsTest, ControlPointsAreTheGripsOfV3) {
    EXPECT_EQ(gripPoints(Entity{v3()}), v3().controlPoints);
}

TEST(SplineGripsTest, TheSeamOfVcHasOneGrip) {
    std::vector<Vec2> expected = vc().controlPoints;
    expected.pop_back();
    EXPECT_EQ(gripPoints(Entity{vc()}), expected);
}

// F10 of autocad-splinedit: the first fit point to 14.6,17.9, Fit data Move.
TEST(SplineGripsTest, AFitGripIsFitDataMoveAsF10) {
    const GripResult result = moved(s1(), 0, Vec2{14.6, 17.9});
    ASSERT_EQ(result.outcome, GripOutcome::Moved);
    EXPECT_TRUE(result.refusal.empty());
    const Spline& spline = splineIn(result);
    expectSpline(spline, splineOf(3, 1064,
                                  {0.0, 0.0, 0.0, 0.0, 17.1400116686075, 38.11452000611094,
                                   62.38075168719404, 88.76123689880444, 88.76123689880444,
                                   88.76123689880444, 88.76123689880444},
                                  {{14.6, 17.9},
                                   {17.76591862091075, 25.0256496306492},
                                   {24.80602284881093, 40.8710714807019},
                                   {42.82102513040066, 4.6738633019846},
                                   {58.56688932405922, 50.1431637313005},
                                   {68.38566773051744, 26.9701743569108},
                                   {73.5, 14.9000000000002}}));
    const std::vector<Vec2> fit{
        {14.6, 17.9}, {24.9, 31.6}, {41.2, 18.4}, {57.8, 36.1}, {73.5, 14.9}};
    EXPECT_EQ(spline.fitPoints, fit);
    EXPECT_EQ(gripPointsOf(spline), fit);
}

// V4 and V6 of autocad-splinedit: Move vertex, bit for bit; fit data none.
TEST(SplineGripsTest, AControlGripIsMoveVertexAsV4AndV6) {
    const Spline base = baseV();
    const GripResult v4 = moved(base, 0, Vec2{134.8, 17.1});
    ASSERT_EQ(v4.outcome, GripOutcome::Moved);
    std::vector<Vec2> expected = base.controlPoints;
    expected.front() = Vec2{134.8, 17.1};
    EXPECT_EQ(splineIn(v4).controlPoints, expected);
    EXPECT_EQ(splineIn(v4).knots, base.knots);
    EXPECT_EQ(splineIn(v4).flags, kSplinePlanar);

    const GripResult v6 = moved(base, 1, Vec2{147.1, 44.8});
    ASSERT_EQ(v6.outcome, GripOutcome::Moved);
    expected = base.controlPoints;
    expected[1] = Vec2{147.1, 44.8};
    EXPECT_EQ(splineIn(v6).controlPoints, expected);
}

// The seam grip moves the first and the last point together, with the two
// neighbours, as Move vertex does (1A6 of autocad-splinedit-2).
TEST(SplineGripsTest, TheSeamGripMovesTheFirstAndTheLastPoint) {
    const Spline base = vc();
    const Vec2 target{133.0166666666667, 18.08333333333333};
    const GripResult result = moved(base, 0, target);
    ASSERT_EQ(result.outcome, GripOutcome::Moved);
    const Spline& spline = splineIn(result);
    ASSERT_EQ(spline.controlPoints.size(), base.controlPoints.size());
    EXPECT_EQ(spline.controlPoints.front(), target);
    EXPECT_EQ(spline.controlPoints.back(), target);
    EXPECT_EQ(gripPointsOf(spline).size(), base.controlPoints.size() - 1);
}

// Degree 1, knots 0,0,1,1, vertices (0,0),(10,0): the second grip on (0,0)
// leaves a single point, which solid-space refuses.
TEST(SplineGripsTest, AGripThatLeavesAPointIsInvalid) {
    const Spline linear = splineOf(1, kSplinePlanar, {0.0, 0.0, 1.0, 1.0}, {{0, 0}, {10, 0}});
    ASSERT_EQ(gripPoints(Entity{linear}).size(), 2U);
    const GripResult result = moved(linear, 1, Vec2{0.0, 0.0});
    EXPECT_EQ(result.outcome, GripOutcome::Invalid);
    EXPECT_TRUE(result.refusal.empty());
    EXPECT_EQ(splineIn(result), linear);
    EXPECT_EQ(moveGrip(Entity{linear}, 1, Vec2{0.0, 0.0}).outcome, GripOutcome::Invalid);
}

// A fit grip moved onto its neighbour: two equal consecutive fit points,
// which solid-space refuses.
TEST(SplineGripsTest, AFitGripOnItsNeighbourIsInvalid) {
    const GripResult result = moved(s1(), 1, Vec2{11.3, 12.7});
    EXPECT_EQ(result.outcome, GripOutcome::Invalid);
    EXPECT_EQ(splineIn(result), s1());
}

// Decision D12: a spline that solid-space refuses has no grip.
TEST(SplineGripsTest, ARefusedSplineHasNoGrip) {
    ASSERT_TRUE(supported(broken()));
    ASSERT_FALSE(acceptedBySolidSpace(broken()));
    EXPECT_TRUE(gripPointsOf(broken()).empty());
    EXPECT_TRUE(gripPoints(Entity{broken()}).empty());
}

}  // namespace
}  // namespace tg::core
