// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "generated_drawing.hpp"
#include "tg/core/generated.hpp"
#include "tg/render/scene_renderer.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <vector>

namespace tg::render {
namespace {

using core::Vec2;

core::Spline s1() {
    core::Spline spline;
    spline.degree = 3;
    spline.flags = 1064;
    spline.knots = {0.0,
                    0.0,
                    0.0,
                    0.0,
                    23.2845442300252,
                    44.25905256752861,
                    68.52528424861168,
                    94.90576946022219,
                    94.90576946022219,
                    94.90576946022219,
                    94.90576946022219};
    spline.controlPoints = {{11.3, 12.7},
                            {15.37605064250071, 23.0529565688385},
                            {23.12377109913396, 42.73176344102557},
                            {42.79342043770851, 5.184076247216859},
                            {58.57494784841378, 49.99421936553621},
                            {68.38842763580744, 26.9191634863213},
                            {73.5, 14.9}};
    return spline;
}

core::Spline closedSpline() {
    core::Spline spline;
    spline.degree = 3;
    spline.flags = core::kSplineClosed | core::kSplinePeriodic | core::kSplinePlanar;
    spline.knots = {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0, 5.0};
    spline.controlPoints = {{0.0, 0.0},  {2.0, 0.0},  {3.0, 2.0},   {1.0, 4.0},
                            {-1.0, 2.0}, {-2.0, 0.0}, {-1.0, -1.0}, {0.0, 0.0}};
    return spline;
}

core::Spline discontinuousSpline() {
    core::Spline spline;
    spline.degree = 1;
    spline.knots = {0.0, 0.0, 1.0, 1.0, 2.0, 2.0};
    spline.controlPoints = {{0.0, 0.0}, {1.0, 0.0}, {10.0, 0.0}, {11.0, 0.0}};
    return spline;
}

double pointSegmentDistance(const Vec2& point, const Vec2& from, const Vec2& to) {
    const Vec2 edge = to - from;
    const double lengthSquared = edge.lengthSquared();
    const double t = std::clamp(
        ((point - from).x * edge.x + (point - from).y * edge.y) / lengthSquared, 0.0, 1.0);
    return (point - (from + (edge * t))).length();
}

TEST(SplineDrawing, S1FollowsTheCurveWithinTheRequestedTolerance) {
    const core::Spline spline = s1();
    constexpr double kTolerance = 0.25;
    const auto branches = splinePoints(spline, kTolerance);
    ASSERT_EQ(branches.size(), 1U);
    const auto& points = branches.front();
    EXPECT_EQ(points.front(), spline.controlPoints.front());
    EXPECT_EQ(points.back(), spline.controlPoints.back());
    const auto limits = core::domain(spline);
    for (int sample = 1; sample < 100; ++sample) {
        const double u = limits[0] + ((limits[1] - limits[0]) * sample / 100.0);
        const Vec2 point = core::pointAt(spline, u);
        double distance = std::numeric_limits<double>::infinity();
        for (std::size_t i = 1; i < points.size(); ++i) {
            distance = std::min(distance, pointSegmentDistance(point, points[i - 1], points[i]));
        }
        EXPECT_LE(distance, kTolerance);
    }
}

TEST(SplineDrawing, ClosedSplineClosesItself) {
    const auto branches = splinePoints(closedSpline(), 0.1);
    ASSERT_EQ(branches.size(), 1U);
    EXPECT_EQ(branches.front().front(), branches.front().back());
}

TEST(SplineDrawing, FinerToleranceAddsPointsUpToTheGlobalLimit) {
    const auto coarse = splinePoints(s1(), 2.0);
    const auto fine = splinePoints(s1(), 0.02);
    ASSERT_EQ(coarse.size(), 1U);
    ASSERT_EQ(fine.size(), 1U);
    EXPECT_GT(fine.front().size(), coarse.front().size());
    EXPECT_LE(fine.front().size(), 4097U);
}

TEST(SplineDrawing, DiscontinuousKnotProducesTwoBranchesWithoutAJoiningChord) {
    const auto branches = splinePoints(discontinuousSpline(), 0.1);
    ASSERT_EQ(branches.size(), 2U);
    EXPECT_EQ(branches[0].back(), (Vec2{1.0, 0.0}));
    EXPECT_EQ(branches[1].front(), (Vec2{10.0, 0.0}));
}

class StrokePainter final : public Painter {
public:
    std::vector<std::vector<Vec2>> strokes;

    void clear([[maybe_unused]] const Color& background) override {}

    void setPen([[maybe_unused]] const Color& color, [[maybe_unused]] double widthPx,
                [[maybe_unused]] LineStyle style) override {}

    void drawLine(const Vec2& from, const Vec2& to) override { strokes.push_back({from, to}); }

    void drawPolyline(std::span<const Vec2> points, [[maybe_unused]] bool closed) override {
        strokes.emplace_back(points.begin(), points.end());
    }

    void fillPolygon([[maybe_unused]] std::span<const Vec2> points,
                     [[maybe_unused]] const Color& color) override {}

    void fillLoops([[maybe_unused]] std::span<const std::vector<Vec2>> loops,
                   [[maybe_unused]] const Color& color) override {}

    void drawText([[maybe_unused]] const TextRun& run) override {}
};

TEST(SplineDrawing, DashedPatternRunsSeparatelyAlongEachBranch) {
    core::Linetype dashed;
    dashed.pattern.elements = {5.0, -2.0};
    core::EffectiveProperties properties;
    properties.linetype = &dashed;
    const core::GeneratedItem item{discontinuousSpline(), properties};
    Viewport viewport;
    viewport.setScreenSize(100.0, 100.0);
    viewport.setScale(1.0);
    StrokePainter painter;
    drawGeneratedItem(item, false, viewport, SceneStyle{}, painter);
    ASSERT_EQ(painter.strokes.size(), 2U);
    EXPECT_NEAR((painter.strokes[0].back() - painter.strokes[0].front()).length(), 1.0, 1e-9);
    EXPECT_NEAR((painter.strokes[1].back() - painter.strokes[1].front()).length(), 1.0, 1e-9);
}

TEST(SplineDrawing, DashedPatternHasFiveUnitStrokesAndTwoUnitGaps) {
    core::Spline line;
    line.degree = 1;
    line.knots = {0.0, 0.0, 1.0, 1.0};
    line.controlPoints = {{0.0, 0.0}, {20.0, 0.0}};
    core::Linetype dashed;
    dashed.pattern.elements = {5.0, -2.0};
    core::EffectiveProperties properties;
    properties.linetype = &dashed;
    StrokePainter painter;
    Viewport viewport;
    viewport.setScreenSize(100.0, 100.0);
    viewport.setScale(1.0);
    drawGeneratedItem(core::GeneratedItem{line, properties}, false, viewport, SceneStyle{},
                      painter);
    ASSERT_FALSE(painter.strokes.empty());
    double drawn = 0.0;
    std::vector<double> gaps;
    for (std::size_t i = 0; i < painter.strokes.size(); ++i) {
        drawn += (painter.strokes[i].back() - painter.strokes[i].front()).length();
        if (i > 0) {
            const double gap =
                (painter.strokes[i].front() - painter.strokes[i - 1].back()).length();
            if (gap > 1e-9) {
                gaps.push_back(gap);
            }
        }
    }
    EXPECT_NEAR(drawn, 15.0, 1e-9);
    ASSERT_EQ(gaps.size(), 2U);
    EXPECT_NEAR(gaps[0], 2.0, 1e-9);
    EXPECT_NEAR(gaps[1], 2.0, 1e-9);
}

}  // namespace
}  // namespace tg::render
