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

core::Spline vc() {
    core::Spline spline;
    spline.degree = 3;
    spline.flags = 11;
    spline.knots = {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0, 5.0};
    spline.controlPoints = {{132.0166666666667, 17.08333333333333},
                            {137.1, 20.56666666666667},
                            {141.6999999999999, 33.5},
                            {122.3, 41.79999999999998},
                            {107.6, 29.4},
                            {111.2, 12.6},
                            {126.9333333333333, 13.6},
                            {132.0166666666667, 17.08333333333333}};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    return spline;
}

core::Spline discontinuousSpline() {
    core::Spline spline;
    spline.degree = 1;
    spline.knots = {0.0, 0.0, 1.0, 1.0, 2.0, 2.0};
    spline.controlPoints = {{0.0, 0.0}, {1.0, 0.0}, {10.0, 0.0}, {11.0, 0.0}};
    return spline;
}

core::Spline c1() {
    core::Spline spline;
    spline.degree = 3;
    spline.flags = 1064;
    spline.knots = {0.0,
                    0.0,
                    0.0,
                    0.0,
                    27.36293112954093,
                    52.88507837462986,
                    80.94679606973896,
                    110.5868028173765,
                    110.5868028173765,
                    110.5868028173765,
                    110.5868028173765};
    spline.controlPoints = {{5.299999999999998, 10.2},
                            {10.70217757469203, 21.99967202781098},
                            {21.14311254173659, 44.80521786028994},
                            {43.37610374082521, -1.471365358275022},
                            {60.90422589837734, 51.72253406506827},
                            {72.33056217124593, 25.54617470985528},
                            {78.2, 12.1}};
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
    const auto branches = splinePoints(vc(), 0.01);
    ASSERT_EQ(branches.size(), 1U);
    EXPECT_LE(branches.front().size(), 4097U);
    EXPECT_EQ(branches.front().front(), branches.front().back());
}

TEST(SplineDrawing, FinerToleranceAddsPointsUpToTheGlobalLimit) {
    const auto coarse = splinePoints(s1(), 2.0);
    const core::Spline spline = s1();
    const auto fine = splinePoints(spline, 0.01);
    ASSERT_EQ(coarse.size(), 1U);
    ASSERT_EQ(fine.size(), 1U);
    EXPECT_GT(fine.front().size(), coarse.front().size());
    EXPECT_LE(fine.front().size(), 4097U);
    EXPECT_EQ(fine.front().back(), spline.controlPoints.back());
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
    core::Linetype dashed;
    dashed.pattern.elements = {5.0, -2.0};
    core::EffectiveProperties properties;
    properties.linetype = &dashed;
    StrokePainter painter;
    Viewport viewport;
    viewport.setScreenSize(100.0, 100.0);
    viewport.setScale(1.0);
    drawGeneratedItem(core::GeneratedItem{c1(), properties}, false, viewport, SceneStyle{},
                      painter);
    ASSERT_GT(painter.strokes.size(), 1U);
    std::vector<double> strokeLengths;
    std::vector<double> gaps;
    double strokeLength = 0.0;
    for (std::size_t i = 0; i < painter.strokes.size(); ++i) {
        const auto& piece = painter.strokes[i];
        if (strokeLength > 0.0) {
            const double gap = (piece.front() - painter.strokes[i - 1].back()).length();
            if (gap > 1e-9) {
                strokeLengths.push_back(strokeLength);
                gaps.push_back(gap);
                strokeLength = 0.0;
            }
        }
        for (std::size_t point = 1; point < piece.size(); ++point) {
            strokeLength += (piece[point] - piece[point - 1]).length();
        }
    }
    strokeLengths.push_back(strokeLength);
    ASSERT_EQ(gaps.size() + 1, strokeLengths.size());
    for (std::size_t i = 0; i + 1 < strokeLengths.size(); ++i) {
        EXPECT_NEAR(strokeLengths[i], 5.0, 1e-9);
    }
    for (const double gap : gaps) {
        EXPECT_NEAR(gap, 2.0, 0.03);
    }
}

}  // namespace
}  // namespace tg::render
