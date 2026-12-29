// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/spline_fit.hpp"

#include "solid_space_bridge.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

// The SPLINE through fit points (docs/tappe/0.8.2/PT14-spline-fit.md). The
// expected knots and control points are those AutoCAD saved, as the case
// archive of solid-space keeps them (tests/corpus/casi/geom2d/fit-autocad-*),
// with the tolerances of those cases.
namespace tg::core {
namespace {

namespace g = bridge::g;

constexpr double kKnotTolerance = 2e-7;
constexpr double kControlTolerance = 7e-7;

void expectKnots(const Spline& spline, const std::vector<double>& expected) {
    ASSERT_EQ(spline.knots.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_NEAR(spline.knots[i], expected[i], kKnotTolerance) << "knot " << i;
    }
}

void expectControlPoints(const Spline& spline, const std::vector<Vec2>& expected) {
    ASSERT_EQ(spline.controlPoints.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_NEAR(spline.controlPoints[i].x, expected[i].x, kControlTolerance) << "point " << i;
        EXPECT_NEAR(spline.controlPoints[i].y, expected[i].y, kControlTolerance) << "point " << i;
    }
}

FitInput fitOf(std::vector<Vec2> points, KnotMethod knots = KnotMethod::Chord) {
    FitInput fit;
    fit.points = std::move(points);
    fit.knots = knots;
    return fit;
}

// K1-K3 of autocad-spline-a-mano: the same points with the three knot
// parameterizations (fit-autocad-a-mano-k1, -k2, -k3).
TEST(SplineFitTest, ChordGivesK1) {
    const FitInput fit =
        fitOf({{11.3, 12.7}, {24.9, 31.6}, {41.2, 18.4}, {57.8, 36.1}, {73.5, 14.9}});
    const std::optional<Spline> spline = fittedSpline(fit, 2.5);
    if (!spline.has_value()) {
        FAIL() << "Expected a spline";
    }
    EXPECT_EQ(spline->degree, 3);
    EXPECT_EQ(spline->flags, 1064U);
    expectKnots(*spline,
                {0, 0, 0, 0, 23.2845442300252, 44.25905256752861, 68.52528424861168,
                 94.90576946022219, 94.90576946022219, 94.90576946022219, 94.90576946022219});
    expectControlPoints(*spline, {{11.3, 12.7},
                                  {15.37605064250071, 23.0529565688385},
                                  {23.12377109913396, 42.73176344102557},
                                  {42.79342043770851, 5.184076247216859},
                                  {58.57494784841378, 49.99421936553621},
                                  {68.38842763580745, 26.9191634863213},
                                  {73.5, 14.9}});
    EXPECT_TRUE(spline->weights.empty());
    EXPECT_EQ(spline->fitPoints, fit.points);
    EXPECT_FALSE(spline->startTangent);
    EXPECT_FALSE(spline->endTangent);
    EXPECT_EQ(spline->fitTolerance, 1e-10);
    EXPECT_FALSE(spline->fitByTecnigrafo);
    EXPECT_EQ(spline->knotTolerance, 1e-9);
    EXPECT_EQ(spline->controlTolerance, 1e-10);
    EXPECT_EQ(spline->z, 2.5);
    EXPECT_TRUE(supported(*spline));
    // The ends are the first and the last fit point, bit for bit.
    EXPECT_EQ(spline->controlPoints.front(), fit.points.front());
    EXPECT_EQ(spline->controlPoints.back(), fit.points.back());
}

TEST(SplineFitTest, SquareRootGivesK2) {
    const std::optional<Spline> spline =
        fittedSpline(fitOf({{11.3, 52.7}, {24.9, 71.6}, {41.2, 58.4}, {57.8, 76.1}, {73.5, 54.9}},
                           KnotMethod::SquareRoot));
    if (!spline.has_value()) {
        FAIL() << "Expected a spline";
    }
    EXPECT_EQ(spline->flags, 1096U);
    expectKnots(*spline,
                {0, 0, 0, 0, 4.825406120734832, 9.405199602705764, 14.331276305426,
                 19.46746995555354, 19.46746995555354, 19.46746995555354, 19.46746995555354});
    expectControlPoints(*spline, {{11.3, 52.7},
                                  {15.49453625632919, 62.93989787806291},
                                  {23.67010733666647, 82.89848396280028},
                                  {42.01136314913499, 44.88929220021304},
                                  {58.30709532406316, 89.61757418429924},
                                  {68.36568507789579, 66.63251349862207},
                                  {73.5, 54.9}});
}

TEST(SplineFitTest, UniformGivesK3) {
    const std::optional<Spline> spline =
        fittedSpline(fitOf({{11.3, 92.7}, {24.9, 111.6}, {41.2, 98.4}, {57.8, 116.1}, {73.5, 94.9}},
                           KnotMethod::Uniform));
    if (!spline.has_value()) {
        FAIL() << "Expected a spline";
    }
    EXPECT_EQ(spline->flags, 1160U);
    expectKnots(*spline, {0, 0, 0, 0, 1, 2, 3, 4, 4, 4, 4});
    expectControlPoints(*spline, {{11.3, 92.70000000000002},
                                  {15.6047619047619, 102.8333333333333},
                                  {24.21428571428571, 123.0999999999999},
                                  {41.24285714285714, 84.50000000000001},
                                  {58.0142857142857, 129.3},
                                  {68.33809523809525, 106.3666666666666},
                                  {73.5, 94.9}});
}

// S2 of autocad-spline-passaggi: both tangents (fit-autocad-passaggi-s2).
TEST(SplineFitTest, BothTangentsGiveS2) {
    FitInput fit = fitOf({{11.6, 52.3}, {26.4, 71.8}, {43.7, 58.2}, {60.1, 76.9}});
    fit.startTangent = Vec2{-0.2445904627489805, -0.9696264773263154};
    fit.endTangent = Vec2{0.6032669379568075, -0.7975393417056102};
    const std::optional<Spline> spline = fittedSpline(fit);
    if (!spline.has_value()) {
        FAIL() << "Expected a spline";
    }
    EXPECT_EQ(spline->flags, 1064U);
    expectKnots(*spline, {0, 0, 0, 0, 24.48040032352411, 46.48608140818949, 71.35875717900274,
                          71.35875717900274, 71.35875717900274, 71.35875717900274});
    expectControlPoints(*spline, {{11.6, 52.3},
                                  {9.604109185529648, 44.3877185569211},
                                  {27.19662087371466, 92.31384074854263},
                                  {44.6086756707811, 38.21256629136583},
                                  {55.09837901631634, 83.51231248690384},
                                  {60.1, 76.90000000000002}});
    if (!spline->startTangent.has_value() || !spline->endTangent.has_value()) {
        FAIL() << "Expected both tangents";
    }
    EXPECT_NEAR(spline->startTangent->x, -0.2445904627489805, 1e-15);
    EXPECT_NEAR(spline->startTangent->y, -0.9696264773263154, 1e-15);
    EXPECT_NEAR(spline->endTangent->x, 0.6032669379568075, 1e-15);
    EXPECT_NEAR(spline->endTangent->y, -0.7975393417056102, 1e-15);

    // A tangent of any length gives the same unit vector and the same curve.
    FitInput longer = fit;
    longer.startTangent = Vec2{-2.445904627489805, -9.696264773263154};
    longer.endTangent = Vec2{6.032669379568075e300, -7.975393417056102e300};
    const std::optional<Spline> same = fittedSpline(longer);
    if (!same.has_value()) {
        FAIL() << "Expected a spline";
    }
    if (!same->startTangent.has_value() || !same->endTangent.has_value()) {
        FAIL() << "Expected both tangents";
    }
    EXPECT_NEAR(same->startTangent->x, spline->startTangent->x, 1e-15);
    EXPECT_NEAR(same->startTangent->y, spline->startTangent->y, 1e-15);
    EXPECT_NEAR(same->endTangent->x, spline->endTangent->x, 1e-15);
    EXPECT_NEAR(same->endTangent->y, spline->endTangent->y, 1e-15);
    expectControlPoints(*same, spline->controlPoints);
}

// F2 of autocad-spline-cv-a-mano: Close of the new SPLINE, periodic, 3115
// (fit-autocad-cv-a-mano-f2).
TEST(SplineFitTest, ClosedWithoutTangentGivesF2) {
    FitInput fit =
        fitOf({{216.5, 129.8}, {248.1, 138.6}, {281.7, 131.2}, {268.4, 166.3}, {227.9, 163.1}});
    fit.closed = true;
    const std::optional<Spline> spline = fittedSpline(fit);
    if (!spline.has_value()) {
        FAIL() << "Expected a spline";
    }
    EXPECT_EQ(spline->flags, 3115U);
    expectKnots(*spline, {0, 0, 0, 0, 32.80243893371344, 67.20767109395331, 104.7429877970264,
                          145.3692108555387, 180.5665118884304, 180.5665118884304,
                          180.5665118884304, 180.5665118884304});
    expectControlPoints(*spline, {{216.5, 129.8},
                                  {220.8067172343069, 126.935764194057},
                                  {248.5582515911096, 149.857336445981},
                                  {293.1408150597645, 115.5077999199478},
                                  {271.8985515112385, 178.9242431610577},
                                  {224.8369691658846, 174.3462712491211},
                                  {211.8788551130066, 132.873349823002},
                                  {216.5, 129.8}});
    EXPECT_EQ(spline->fitPoints, fit.points);
    EXPECT_FALSE(spline->startTangent);
    EXPECT_FALSE(spline->endTangent);
    EXPECT_TRUE(acceptedBySolidSpace(*spline));
    EXPECT_TRUE(isClosed(*spline));
}

// S6 of autocad-spline-passaggi: the closed spline of the old SPLINE, with
// its tangent, 1067 (fit-autocad-passaggi-s6).
TEST(SplineFitTest, ClosedWithTangentGivesS6) {
    FitInput fit = fitOf({{103.7, 55.4}, {121.5, 74.8}, {142.9, 69.3}, {151.8, 49.7}});
    fit.closed = true;
    fit.startTangent = Vec2{0.2149137257182488, 0.976633037787429};
    const std::optional<Spline> spline = fittedSpline(fit);
    if (!spline.has_value()) {
        FAIL() << "Expected a spline";
    }
    EXPECT_EQ(spline->flags, 1067U);
    expectKnots(*spline,
                {0, 0, 0, 0, 26.32869157402244, 48.42416622382347, 69.95019697730888,
                 118.3867534197315, 118.3867534197315, 118.3867534197315, 118.3867534197315});
    expectControlPoints(*spline, {{103.7, 55.4},
                                  {105.5861323998199, 63.97115667763527},
                                  {119.320093403089, 79.34151218711689},
                                  {143.9444659971065, 72.78688079414236},
                                  {166.1114251440496, 35.91864016775119},
                                  {100.2301063979989, 39.63175291389148},
                                  {103.7, 55.4}});
    EXPECT_TRUE(spline->startTangent.has_value());
    EXPECT_EQ(spline->endTangent, spline->startTangent);
}

// F1 of autocad-spline-cv-a-mano: tolerance 0.7. The control points are ours
// (decision D3): the curve passes within the tolerance of the fit points.
TEST(SplineFitTest, ToleranceGivesF1WithinTheTolerance) {
    FitInput fit =
        fitOf({{111.8, 133.4}, {127.3, 161.9}, {143.6, 129.7}, {158.2, 163.5}, {179.4, 137.8}});
    fit.tolerance = 0.7;
    const std::optional<Spline> spline = fittedSpline(fit);
    if (!spline.has_value()) {
        FAIL() << "Expected a spline";
    }
    EXPECT_EQ(spline->flags, 1064U);
    EXPECT_EQ(spline->fitTolerance, 0.7);
    EXPECT_TRUE(spline->fitByTecnigrafo);
    EXPECT_EQ(spline->fitPoints, fit.points);
    expectKnots(*spline,
                {0, 0, 0, 0, 32.44225639501667, 68.53283688355967, 105.3513105075436,
                 138.66692246350203, 138.66692246350203, 138.66692246350203, 138.66692246350203});
    EXPECT_EQ(spline->controlPoints.size(), 7U);
    EXPECT_EQ(spline->controlPoints.front(), fit.points.front());
    EXPECT_EQ(spline->controlPoints.back(), fit.points.back());
    const g::Spline curve = bridge::splineOf(*spline);
    for (const Vec2& point : fit.points) {
        const auto nearest = g::nearest(curve, bridge::toPoint(point));
        ASSERT_TRUE(nearest.hasValue());
        EXPECT_LE(nearest.value().distance, 0.7 + 1e-9);
    }
}

TEST(SplineFitTest, RefusedDataGiveNothing) {
    EXPECT_FALSE(fittedSpline(fitOf({{0, 0}})));
    EXPECT_FALSE(fittedSpline(fitOf({{0, 0}, {10, 0}, {10, 0}})));
    FitInput closed = fitOf({{0, 0}, {10, 0}});
    closed.closed = true;
    EXPECT_FALSE(fittedSpline(closed));
    FitInput negative = fitOf({{0, 0}, {10, 0}, {20, 10}});
    negative.tolerance = -1.0;
    EXPECT_FALSE(fittedSpline(negative));
    const double nan = std::numeric_limits<double>::quiet_NaN();
    EXPECT_FALSE(fittedSpline(fitOf({{0, 0}, {nan, 0}, {20, 10}})));
    const FitInput beyond = fitOf({{0, 0}, {0x1p60, 0}, {20, 10}});
    EXPECT_FALSE(fittedSpline(beyond));
}

// A zero tangent goes to the diagnosis of solid-space, never divided by its
// length: no NaN, no spline. The same for a tangent that is not finite.
TEST(SplineFitTest, ZeroOrInfiniteTangentIsRefused) {
    FitInput fit = fitOf({{0, 0}, {10, 0}, {20, 10}});
    fit.startTangent = Vec2{0, 0};
    EXPECT_FALSE(fittedSpline(fit));
    fit.startTangent.reset();
    fit.endTangent = Vec2{0, 0};
    EXPECT_FALSE(fittedSpline(fit));
    fit.endTangent = Vec2{std::numeric_limits<double>::infinity(), 1.0};
    EXPECT_FALSE(fittedSpline(fit));
}

// Decision D11: fitByTecnigrafo only with an effective tolerance other than
// 0, also 1e-10 entered by the user.
TEST(SplineFitTest, FitByTecnigrafoOnlyWithATolerance) {
    FitInput fit = fitOf({{0, 0}, {10, 5}, {20, 0}, {30, 5}});
    const std::optional<Spline> exact = fittedSpline(fit);
    if (!exact.has_value()) {
        FAIL() << "Expected a spline";
    }
    EXPECT_FALSE(exact->fitByTecnigrafo);
    EXPECT_EQ(exact->fitTolerance, 1e-10);

    fit.tolerance = 1e-10;
    const std::optional<Spline> tiny = fittedSpline(fit);
    if (!tiny.has_value()) {
        FAIL() << "Expected a spline";
    }
    EXPECT_TRUE(tiny->fitByTecnigrafo);
    EXPECT_EQ(tiny->fitTolerance, 1e-10);
}

TEST(SplineFitTest, FitInputOfGivesBackTheInput) {
    FitInput open =
        fitOf({{11.6, 52.3}, {26.4, 71.8}, {43.7, 58.2}, {60.1, 76.9}}, KnotMethod::SquareRoot);
    open.startTangent = Vec2{0.6, -0.8};
    open.endTangent = Vec2{0.0, 1.0};
    open.tolerance = 0.25;
    FitInput closed =
        fitOf({{103.7, 55.4}, {121.5, 74.8}, {142.9, 69.3}, {151.8, 49.7}}, KnotMethod::Uniform);
    closed.closed = true;
    closed.startTangent = Vec2{0.0, 1.0};
    FitInput periodic = fitOf({{0, 0}, {10, 0}, {10, 10}});
    periodic.closed = true;
    for (const FitInput& fit : {open, closed, periodic}) {
        const std::optional<Spline> spline = fittedSpline(fit);
        if (!spline.has_value()) {
            FAIL() << "Expected a spline";
        }
        EXPECT_EQ(fitInputOf(*spline), fit);
    }
}

// A DXF repeats the first fit point of a closed spline at the end (S6 of
// autocad-spline-passaggi): FitInput does not. An open spline that ends where
// it starts keeps both points.
TEST(SplineFitTest, FitInputOfGivesTheJunctionOnce) {
    FitInput fit = fitOf({{103.7, 55.4}, {121.5, 74.8}, {142.9, 69.3}, {151.8, 49.7}});
    fit.closed = true;
    fit.startTangent = Vec2{0.0, 1.0};
    const std::optional<Spline> drawn = fittedSpline(fit);
    if (!drawn.has_value()) {
        FAIL() << "Expected a spline";
    }
    Spline spline = *drawn;
    spline.fitPoints.push_back(fit.points.front());
    EXPECT_EQ(fitInputOf(spline), fit);

    spline.flags &= ~kSplineClosed;
    const std::optional<FitInput> open = fitInputOf(spline);
    if (!open.has_value()) {
        FAIL() << "Expected the fit input";
    }
    EXPECT_EQ(open->points, spline.fitPoints);
}

// The conventional group 44 of AutoCAD, 1e-10 for tolerance 0, is not the
// 1e-10 the user enters: fitByTecnigrafo tells them apart.
TEST(SplineFitTest, FitInputOfTellsTheConventionalToleranceFromTheEnteredOne) {
    FitInput fit = fitOf({{0, 0}, {10, 5}, {20, 0}});
    const std::optional<Spline> conventional = fittedSpline(fit);
    if (!conventional.has_value()) {
        FAIL() << "Expected a spline";
    }
    const std::optional<FitInput> conventionalInput = fitInputOf(*conventional);
    if (!conventionalInput.has_value()) {
        FAIL() << "Expected the fit input";
    }
    EXPECT_EQ(conventionalInput->tolerance, 0.0);

    fit.tolerance = 1e-10;
    const std::optional<Spline> entered = fittedSpline(fit);
    if (!entered.has_value()) {
        FAIL() << "Expected a spline";
    }
    const std::optional<FitInput> enteredInput = fitInputOf(*entered);
    if (!enteredInput.has_value()) {
        FAIL() << "Expected the fit input";
    }
    EXPECT_EQ(enteredInput->tolerance, 1e-10);
    EXPECT_EQ(enteredInput, fit);
}

// Splines read from a file: tolerance from group 44 (1e-10 is AutoCAD's 0),
// Chord without any knot bit, nothing without fit points.
TEST(SplineFitTest, FitInputOfSplinesFromAFile) {
    std::optional<Spline> spline = fittedSpline(fitOf({{0, 0}, {10, 5}, {20, 0}}));
    if (!spline.has_value()) {
        FAIL() << "Expected a spline";
    }
    spline->flags = kSplinePlanar | kSplineFitMethod;
    spline->fitTolerance = 0.7;
    const std::optional<FitInput> fit = fitInputOf(*spline);
    if (!fit.has_value()) {
        FAIL() << "Expected the fit input";
    }
    EXPECT_EQ(fit->knots, KnotMethod::Chord);
    EXPECT_EQ(fit->tolerance, 0.7);

    spline->fitTolerance.reset();
    const std::optional<FitInput> withoutTolerance = fitInputOf(*spline);
    if (!withoutTolerance.has_value()) {
        FAIL() << "Expected the fit input";
    }
    EXPECT_EQ(withoutTolerance->tolerance, 0.0);

    EXPECT_FALSE(fitInputOf(withoutFitData(*spline)));
    const std::vector<Vec2> points{{0, 0}, {10, 10}, {20, 0}, {30, 10}};
    EXPECT_FALSE(fitInputOf(controlSpline(points, 3, false)));
}

}  // namespace
}  // namespace tg::core
