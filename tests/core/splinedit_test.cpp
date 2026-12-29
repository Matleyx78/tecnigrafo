// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/splinedit.hpp"

#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/core/vec2.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

// The operations of SPLINEDIT (docs/tappe/0.8.2/PT15-splinedit-core.md). The
// bases and the results are the SPLINE entities that AutoCAD saved in
// autocad-splinedit (columns F and V: each copy 45 lower than the one
// before), autocad-splinedit-2 and autocad-spline-razionali of
// Matleyx78/dxf-test-file (docs/tappe/0.8.2/dxf-di-prova.md). Knots and
// control points of a construction are compared with the tolerances of the
// case archive of solid-space (tests/corpus/casi/geom2d/fit-autocad-*); a
// step on the data is also compared bit for bit with its input.
namespace tg::core {
namespace {

constexpr double kKnotTolerance = 2e-7;
constexpr double kControlTolerance = 7e-7;
/// The rows of a column of autocad-splinedit and autocad-splinedit-2.
constexpr double kRow = 45.0;

Spline splineOf(int degree, std::uint32_t flags, std::vector<double> knots,
                std::vector<Vec2> points, std::vector<double> weights = {}) {
    Spline spline;
    spline.degree = degree;
    spline.flags = flags;
    spline.knots = std::move(knots);
    spline.controlPoints = std::move(points);
    spline.weights = std::move(weights);
    return spline;
}

/// The spline `rows` rows lower, as the copies of the recipes.
Spline lowered(Spline spline, int rows) {
    const Vec2 shift{0.0, -kRow * rows};
    for (Vec2& point : spline.controlPoints) {
        point += shift;
    }
    for (Vec2& point : spline.fitPoints) {
        point += shift;
    }
    return spline;
}

/// The spline of `result`, or a failure and an empty spline.
Spline valueOf(const std::optional<Spline>& result) {
    if (!result) {
        ADD_FAILURE() << "Expected a spline";
        return Spline{};
    }
    return *result;
}

void expectPoints(const std::vector<Vec2>& actual, const std::vector<Vec2>& expected) {
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_NEAR(actual[i].x, expected[i].x, kControlTolerance) << "point " << i;
        EXPECT_NEAR(actual[i].y, expected[i].y, kControlTolerance) << "point " << i;
    }
}

/// Degree, flags and knots of the file; control points and weights within
/// the tolerances of the case archive.
void expectSpline(const Spline& actual, const Spline& expected) {
    EXPECT_EQ(actual.degree, expected.degree);
    EXPECT_EQ(actual.flags, expected.flags);
    ASSERT_EQ(actual.knots.size(), expected.knots.size());
    for (std::size_t i = 0; i < expected.knots.size(); ++i) {
        EXPECT_NEAR(actual.knots[i], expected.knots[i], kKnotTolerance) << "knot " << i;
    }
    expectPoints(actual.controlPoints, expected.controlPoints);
    ASSERT_EQ(actual.weights.size(), expected.weights.size());
    for (std::size_t i = 0; i < expected.weights.size(); ++i) {
        EXPECT_NEAR(actual.weights[i], expected.weights[i], kControlTolerance) << "weight " << i;
    }
}

void expectNoFitData(const Spline& spline) {
    EXPECT_TRUE(spline.fitPoints.empty());
    EXPECT_FALSE(spline.startTangent);
    EXPECT_FALSE(spline.endTangent);
    EXPECT_FALSE(spline.fitTolerance);
    EXPECT_FALSE(spline.fitByTecnigrafo);
}

// --- autocad-splinedit, column F: the base through 5 fit points (8C).

Spline baseF(int rows) {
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
    return lowered(spline, rows);
}

FitInput fitOf(const Spline& spline) {
    const std::optional<FitInput> fit = fitInputOf(spline);
    if (!fit) {
        ADD_FAILURE() << "Expected fit data";
        return FitInput{};
    }
    return *fit;
}

// F1: Close, 70 = 3115 (A6); the fit points stay in the model (D14: the
// writer leaves them out).
TEST(SplineditTest, CloseThroughFitPointsGivesF1) {
    Spline base = baseF(1);
    base.z = 2.5;
    const Spline closed = valueOf(closedSpline(base));
    expectSpline(closed, splineOf(3, 3115,
                                  {0.0, 0.0, 0.0, 0.0, 23.2845442300252, 44.25905256752861,
                                   68.52528424861168, 94.90576946022222, 157.1446640519483,
                                   157.1446640519483, 157.1446640519483, 157.1446640519483},
                                  {{11.3, -32.3},
                                   {10.73036396198699, -23.86487439603769},
                                   {24.87945487469463, -1.412528666108617},
                                   {42.77002787100228, -40.26256615607793},
                                   {56.23495247177536, 6.015248667927532},
                                   {96.51234380800501, -52.59584607656067},
                                   {12.8226201971273, -54.84684000453857},
                                   {11.3, -32.3}}));
    EXPECT_EQ(closed.fitPoints, base.fitPoints);
    EXPECT_FALSE(closed.startTangent);
    EXPECT_EQ(closed.z, 2.5);
}

// Close of a spline through fit points with tangents (F12): D14 asks for the
// periodic spline, 3115, so the tangents go and the curve is the one of the
// same fit points closed without them, not the 1067 of the old SPLINE.
TEST(SplineditTest, CloseDropsTheTangentsOfTheOpenSpline) {
    const Spline base = baseF(12);
    FitInput fit = fitOf(base);
    fit.startTangent = Vec2{-0.3603992792021639, -0.932798134405596};
    fit.endTangent = Vec2{0.8730854600909708, 0.4875672049858746};
    const Spline withTangents = valueOf(refittedSpline(base, fit));
    ASSERT_TRUE(withTangents.startTangent);
    const Spline closed = valueOf(closedSpline(withTangents));
    EXPECT_EQ(closed.flags, 3115U);
    EXPECT_FALSE(closed.startTangent);
    EXPECT_FALSE(closed.endTangent);
    EXPECT_EQ(closed.fitPoints, base.fitPoints);
    expectSpline(closed, valueOf(closedSpline(base)));
}

// F2: Close, then Open (A7), the base again.
TEST(SplineditTest, OpenAfterCloseGivesF2) {
    const Spline base = baseF(2);
    const Spline opened = valueOf(openedSpline(valueOf(closedSpline(base))));
    expectSpline(opened, splineOf(3, 1064,
                                  {0.0, 0.0, 0.0, 0.0, 23.28454423002521, 44.25905256752862,
                                   68.52528424861168, 94.90576946022217, 94.90576946022217,
                                   94.90576946022217, 94.90576946022217},
                                  {{11.3, -77.3},
                                   {15.37605064250071, -66.94704343116149},
                                   {23.12377109913397, -47.2682365589744},
                                   {42.79342043770849, -84.81592375278315},
                                   {58.5749478484138, -40.00578063446378},
                                   {68.38842763580743, -63.08083651367869},
                                   {73.49999999999999, -75.09999999999998}}));
    EXPECT_EQ(opened.fitPoints, base.fitPoints);
    EXPECT_EQ(opened.fitTolerance, 1e-10);
}

// F4 and F5: convert to Polyline with precision 4 and 25 (LWPOLYLINE AB and
// AD, 26 and 114 vertices, which the contract does not promise).
TEST(SplineditTest, PolylineGivesPointsOfTheCurveF4F5) {
    Spline base = baseF(4);
    base.z = -1.25;
    const std::optional<SplinePolyline> coarse = polylineOf(base, 4);
    const std::optional<SplinePolyline> fine = polylineOf(base, 25);
    if (!coarse || !fine) {
        FAIL() << "Expected two polylines";
    }
    EXPECT_EQ(coarse->elevation, -1.25);
    EXPECT_FALSE(coarse->polyline.isClosed());
    EXPECT_GT(fine->polyline.vertexCount(), coarse->polyline.vertexCount());
    for (const SplinePolyline* converted : {&*coarse, &*fine}) {
        const auto vertices = converted->polyline.vertices();
        ASSERT_GE(vertices.size(), base.fitPoints.size());
        EXPECT_NEAR(vertices.front().position.x, 11.3, kControlTolerance);
        EXPECT_NEAR(vertices.front().position.y, -167.3, kControlTolerance);
        EXPECT_NEAR(vertices.back().position.x, 73.5, kControlTolerance);
        EXPECT_NEAR(vertices.back().position.y, -165.1, kControlTolerance);
        for (const PolylineVertex& vertex : vertices) {
            EXPECT_EQ(vertex.bulge, 0.0);
            EXPECT_EQ(vertex.startWidth, 0.0);
            EXPECT_EQ(vertex.endWidth, 0.0);
            EXPECT_LT(distance(base, vertex.position), 1e-9);
        }
        // The knots inside the domain are vertices: the fit points, as in
        // AB and AD.
        for (const Vec2& fitPoint : base.fitPoints) {
            EXPECT_TRUE(std::ranges::any_of(
                vertices,
                [&fitPoint](const PolylineVertex& vertex) {
                    return std::abs(vertex.position.x - fitPoint.x) < kControlTolerance &&
                           std::abs(vertex.position.y - fitPoint.y) < kControlTolerance;
                }))
                << fitPoint.x << ", " << fitPoint.y;
        }
    }
}

TEST(SplineditTest, PolylineOfAClosedSplineIsClosed) {
    const Spline closed = valueOf(closedSpline(baseF(1)));
    const std::optional<SplinePolyline> converted = polylineOf(closed, 10);
    if (!converted) {
        FAIL() << "Expected a polyline";
    }
    EXPECT_TRUE(converted->polyline.isClosed());
    const auto vertices = converted->polyline.vertices();
    ASSERT_GE(vertices.size(), 3U);
    EXPECT_NE(vertices.front().position, vertices.back().position);
}

TEST(SplineditTest, PolylineRefusesAPrecisionOutsideTheRange) {
    EXPECT_FALSE(polylineOf(baseF(4), -1));
    EXPECT_FALSE(polylineOf(baseF(4), 100));
    EXPECT_TRUE(polylineOf(baseF(4), 0));
}

// F6: Reverse (AE); the flags stay.
TEST(SplineditTest, ReverseGivesF6) {
    const Spline base = baseF(6);
    const Spline reversed = valueOf(reversedSpline(base));
    expectSpline(reversed, splineOf(3, 1064,
                                    {0.0, 0.0, 0.0, 0.0, 26.38048521161049, 50.64671689269355,
                                     71.62122523019696, 94.90576946022216, 94.90576946022216,
                                     94.90576946022216, 94.90576946022216},
                                    {{73.5, -255.1},
                                     {68.38842763580746, -243.0808365136787},
                                     {58.57494784841382, -220.0057806344639},
                                     {42.79342043770848, -264.815923752783},
                                     {23.12377109913396, -227.2682365589745},
                                     {15.37605064250071, -246.9470434311615},
                                     {11.3, -257.3}}));
    expectPoints(reversed.fitPoints,
                 {{73.5, -255.1}, {57.8, -233.9}, {41.2, -251.6}, {24.9, -238.4}, {11.3, -257.3}});
    // A step on the data: the same doubles in reverse order.
    std::vector<Vec2> points = base.controlPoints;
    std::ranges::reverse(points);
    EXPECT_EQ(reversed.controlPoints, points);
    std::vector<Vec2> fitPoints = base.fitPoints;
    std::ranges::reverse(fitPoints);
    EXPECT_EQ(reversed.fitPoints, fitPoints);
    for (std::size_t i = 0; i < base.knots.size(); ++i) {
        EXPECT_EQ(reversed.knots[i],
                  base.knots.front() + base.knots.back() - base.knots[base.knots.size() - 1 - i]);
    }
    EXPECT_EQ(reversed.fitTolerance, base.fitTolerance);
}

TEST(SplineditTest, ReverseSwapsAndTurnsTheTangents) {
    Spline base = baseF(0);
    base.startTangent = Vec2{0.6, 0.8};
    base.endTangent = Vec2{1.0, 0.0};
    const Spline reversed = valueOf(reversedSpline(base));
    EXPECT_EQ(reversed.startTangent, (Vec2{-1.0, -0.0}));
    EXPECT_EQ(reversed.endTangent, (Vec2{-0.6, -0.8}));
    const Spline back = valueOf(reversedSpline(reversed));
    EXPECT_EQ(back.controlPoints, base.controlPoints);
    EXPECT_EQ(back.startTangent, base.startTangent);
    EXPECT_EQ(back.endTangent, base.endTangent);
}

// The fit points of S6 of autocad-spline-passaggi, without the closing point
// (FitInput) and with it, as the DXF has them: the reversed curve starts at
// the same point, and the fit data give it back.
TEST(SplineditTest, ReverseOfAClosedFitStartsAtTheSamePoint) {
    FitInput fit;
    fit.points = {{103.7, 55.4}, {121.5, 74.8}, {142.9, 69.3}, {151.8, 49.7}};
    fit.closed = true;
    fit.startTangent = Vec2{0.2149137257182488, 0.976633037787429};
    Spline closed = valueOf(fittedSpline(fit));
    const Spline reversed = valueOf(reversedSpline(closed));
    const std::vector<Vec2> points{fit.points[0], fit.points[3], fit.points[2], fit.points[1]};
    EXPECT_EQ(reversed.fitPoints, points);
    EXPECT_EQ(reversed.controlPoints.front(), points.front());
    expectSpline(reversed, valueOf(refittedSpline(reversed, fitOf(reversed))));
    EXPECT_EQ(valueOf(reversedSpline(reversed)).fitPoints, fit.points);

    closed.fitPoints.push_back(fit.points.front());
    std::vector<Vec2> repeated = points;
    repeated.push_back(points.front());
    EXPECT_EQ(valueOf(reversedSpline(closed)).fitPoints, repeated);
}

TEST(SplineditTest, ReverseOfARationalSplineReversesTheWeights) {
    // R1 of autocad-spline-razionali (A4).
    const Spline base =
        splineOf(3, 12, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0},
                 {{11.7, 13.4}, {25.2, 32.1}, {39.8, 16.9}, {54.1, 35.3}, {68.6, 12.4}},
                 {1.0, 2.7, 1.0, 0.45, 1.0});
    const Spline reversed = valueOf(reversedSpline(base));
    EXPECT_EQ(reversed.weights, (std::vector<double>{1.0, 0.45, 1.0, 2.7, 1.0}));
    EXPECT_EQ(reversed.knots, (std::vector<double>{0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0}));
    EXPECT_EQ(reversed.flags, 12U);
    EXPECT_EQ(reversed.controlPoints.front(), base.controlPoints.back());
}

// F7: Fit data Add, a point after fit point 2 (AF).
TEST(SplineditTest, FitDataAddGivesF7) {
    const Spline base = baseF(7);
    FitInput fit = fitOf(base);
    fit.points.insert(fit.points.begin() + 2, Vec2{32.6, -272.7});
    const Spline refitted = valueOf(refittedSpline(base, fit));
    expectSpline(refitted, splineOf(3, 1064,
                                    {0.0, 0.0, 0.0, 0.0, 23.28454423002532, 36.46710847223546,
                                     61.8673053218664, 86.1335370029495, 112.51402221456,
                                     112.51402221456, 112.51402221456, 112.51402221456},
                                    {{11.3, -302.3},
                                     {15.66718326020914, -297.1095884769419},
                                     {22.50685098549853, -288.9806211174337},
                                     {36.18469923309549, -261.3377087954866},
                                     {37.75029284188879, -315.6299912561672},
                                     {59.67469028343163, -264.1825524995724},
                                     {68.76507040941206, -287.7988951079806},
                                     {73.5, -300.1}}));
    EXPECT_EQ(refitted.fitPoints, fit.points);
}

// F8: Fit data Delete of fit point 3 (B0).
TEST(SplineditTest, FitDataDeleteGivesF8) {
    const Spline base = baseF(8);
    FitInput fit = fitOf(base);
    fit.points.erase(fit.points.begin() + 2);
    expectSpline(
        valueOf(refittedSpline(base, fit)),
        splineOf(3, 1064,
                 {0.0, 0.0, 0.0, 0.0, 23.28454423002523, 56.49086892879307, 82.87135414040362,
                  82.87135414040362, 82.87135414040362, 82.87135414040362},
                 {{11.3, -347.3},
                  {14.93269475917432, -340.2778320709133},
                  {23.74601236039274, -323.2412792331521},
                  {60.00526140683509, -316.955990856624},
                  {69.35891644739584, -336.4635456838708},
                  {73.5, -345.1}}));
}

// F9: Fit data Kink at fit point 3 (B1, 70 = 1288). AutoCAD raised the last
// of the four equal knots by 1e-8 when it read the file again
// (dxf-di-prova.md): within the knot tolerance.
TEST(SplineditTest, KinkGivesF9) {
    Spline base = baseF(9);
    base.z = 3.0;
    const Spline kinked = valueOf(kinkedSpline(base, 2));
    expectSpline(kinked, splineOf(3, 1288,
                                  {0.0, 0.0, 0.0, 0.0, 23.2845442300252, 44.25905256752861,
                                   44.25905256752861, 44.25905256752861, 44.25905257752861,
                                   68.52528424861168, 94.90576946022222, 94.90576946022222,
                                   94.90576946022222, 94.90576946022222},
                                  {{11.3, -392.3},
                                   {15.37605064250071, -381.9470434311615},
                                   {23.12377109913396, -362.2682365589743},
                                   {35.82798755889222, -386.5195049706567},
                                   {41.2, -386.6},
                                   {41.2, -386.6},
                                   {47.41509197698309, -386.6931278578638},
                                   {58.57494784841378, -355.0057806344638},
                                   {68.38842763580743, -378.0808365136786},
                                   {73.5, -390.1}}));
    expectNoFitData(kinked);
    EXPECT_EQ(kinked.z, 3.0);
}

TEST(SplineditTest, KinkRefusesAnEndAndASplineWithoutFitPoints) {
    EXPECT_FALSE(kinkedSpline(baseF(9), 0));
    EXPECT_FALSE(kinkedSpline(baseF(9), 4));
    EXPECT_FALSE(kinkedSpline(baseF(9), 5));
    EXPECT_FALSE(kinkedSpline(withoutFitData(baseF(9)), 2));
}

// F10: Fit data Move of the first fit point (B2).
TEST(SplineditTest, FitDataMoveGivesF10) {
    const Spline base = baseF(10);
    FitInput fit = fitOf(base);
    fit.points.front() = Vec2{14.6, -432.1};
    expectSpline(
        valueOf(refittedSpline(base, fit)),
        splineOf(3, 1064,
                 {0.0, 0.0, 0.0, 0.0, 17.1400116686075, 38.11452000611094, 62.38075168719404,
                  88.76123689880444, 88.76123689880444, 88.76123689880444, 88.76123689880444},
                 {{14.6, -432.1},
                  {17.76591862091075, -424.9743503693508},
                  {24.80602284881093, -409.1289285192981},
                  {42.82102513040066, -445.3261366980154},
                  {58.56688932405922, -399.8568362686995},
                  {68.38566773051744, -423.0298256430892},
                  {73.5, -435.0999999999998}}));
}

// F11: Fit data Purge (B3, 70 = 8): the same curve, bit for bit.
TEST(SplineditTest, PurgeGivesF11) {
    const Spline base = baseF(11);
    const Spline purged = valueOf(purgedSpline(base));
    expectSpline(purged, splineOf(3, 8,
                                  {0.0, 0.0, 0.0, 0.0, 23.2845442300252, 44.25905256752861,
                                   68.52528424861168, 94.90576946022221, 94.90576946022221,
                                   94.90576946022221, 94.90576946022221},
                                  {{11.3, -482.3},
                                   {15.37605064250071, -471.9470434311615},
                                   {23.12377109913396, -452.2682365589743},
                                   {42.7934204377085, -489.8159237527831},
                                   {58.57494784841378, -445.0057806344638},
                                   {68.38842763580743, -468.0808365136786},
                                   {73.5, -480.1}}));
    EXPECT_EQ(purged.knots, base.knots);
    EXPECT_EQ(purged.controlPoints, base.controlPoints);
    expectNoFitData(purged);
}

// F12: Fit data Tangents, start and end (B4).
TEST(SplineditTest, FitDataTangentsGivesF12) {
    const Spline base = baseF(12);
    FitInput fit = fitOf(base);
    fit.startTangent = Vec2{-0.3603992792021639, -0.932798134405596};
    fit.endTangent = Vec2{0.8730854600909708, 0.4875672049858746};
    const Spline refitted = valueOf(refittedSpline(base, fit));
    expectSpline(refitted, splineOf(3, 1064,
                                    {0.0, 0.0, 0.0, 0.0, 23.28454423002519, 44.25905256752869,
                                     68.52528424861188, 94.90576946022249, 94.90576946022249,
                                     94.90576946022249, 94.90576946022249},
                                    {{11.3, -527.2999999999998},
                                     {8.502755680982673, -534.5399264727505},
                                     {26.04053946310231, -489.5278411696245},
                                     {41.6933286992627, -538.5483511393874},
                                     {59.957800426303, -482.2981913909543},
                                     {65.82252731053264, -529.3874198135987},
                                     {73.5, -525.1}}));
    EXPECT_TRUE(refitted.startTangent);
    EXPECT_TRUE(refitted.endTangent);
    EXPECT_NEAR(refitted.startTangent.value_or(Vec2{}).x, -0.3603992792021639, 1e-15);
    EXPECT_NEAR(refitted.endTangent.value_or(Vec2{}).y, 0.4875672049858746, 1e-15);
}

// F13: Fit data toLerance 0.65 (B5). The control points are ours (D3), so
// only what the contract promises is compared.
TEST(SplineditTest, FitDataToleranceGivesF13) {
    const Spline base = baseF(13);
    FitInput fit = fitOf(base);
    fit.tolerance = 0.65;
    const Spline refitted = valueOf(refittedSpline(base, fit));
    EXPECT_EQ(refitted.flags, 1064U);
    EXPECT_EQ(refitted.controlPoints.size(), 7U);
    EXPECT_EQ(refitted.fitTolerance, 0.65);
    EXPECT_TRUE(refitted.fitByTecnigrafo);
    EXPECT_EQ(refitted.fitPoints, base.fitPoints);
    if (refitted.controlPoints.empty()) {
        return;
    }
    EXPECT_EQ(refitted.controlPoints.front(), base.fitPoints.front());
    EXPECT_EQ(refitted.controlPoints.back(), base.fitPoints.back());
}

TEST(SplineditTest, RefitRefusesWhatFitSplineRefuses) {
    const Spline base = baseF(7);
    FitInput fit = fitOf(base);
    fit.points.insert(fit.points.begin() + 1, fit.points.front());
    EXPECT_FALSE(refittedSpline(base, fit));
    fit = fitOf(base);
    fit.points.resize(1);
    EXPECT_FALSE(refittedSpline(base, fit));
}

// --- autocad-splinedit, column V: the base by control vertices (A5).

Spline baseV(int rows) {
    return lowered(
        splineOf(3, 8, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0},
                 {{131.9, 13.6}, {144.3, 32.4}, {159.1, 17.2}, {173.6, 35.8}, {188.2, 12.9}}),
        rows);
}

// V1: Refine Add, picked at control vertex 3 (B6).
TEST(SplineditTest, RefineAddGivesV1) {
    const Spline refined = valueOf(splineWithKnotAt(baseV(1), Vec2{159.1, -27.8}));
    expectSpline(refined,
                 splineOf(3, 8, {0.0, 0.0, 0.0, 0.0, 0.9777719048903474, 1.0, 2.0, 2.0, 2.0, 2.0},
                          {{131.9, -31.4},
                           {144.0243716206403, -13.01788818806147},
                           {151.5355120961886, -20.03106647716665},
                           {166.188846310455, -18.70672128451977},
                           {173.6, -9.200000000000003},
                           {188.2, -32.1}}));
}

TEST(SplineditTest, RefineAddRefusesTheEndsAndAFullKnot) {
    const Spline base = baseV(1);
    // The pick nearest to the start or the end of the curve.
    EXPECT_FALSE(splineWithKnotAt(base, Vec2{120.0, -50.0}));
    EXPECT_FALSE(splineWithKnotAt(base, Vec2{200.0, -50.0}));
    // A knot of degree 1 already there once: twice would break the curve.
    const Spline linear =
        splineOf(1, 8, {0.0, 0.0, 1.0, 2.0, 2.0}, {{0.0, 0.0}, {10.0, 5.0}, {20.0, 0.0}});
    EXPECT_FALSE(splineWithKnotAt(linear, Vec2{10.0, 8.0}));
    const Spline refined = valueOf(splineWithKnotAt(linear, Vec2{5.0, 2.5}));
    EXPECT_EQ(refined.controlPoints.size(), 4U);
}

// V2: Refine Delete of control vertex 3 (B7): a step on the data.
TEST(SplineditTest, RefineDeleteGivesV2) {
    const Spline base = baseV(2);
    const Spline deleted = valueOf(splineWithoutControlPoint(base, 2));
    expectSpline(
        deleted,
        splineOf(3, 8, {0.0, 0.0, 0.0, 0.0, 2.0, 2.0, 2.0, 2.0},
                 {{131.9, -76.4}, {144.3, -57.6}, {173.6, -54.2}, {188.2, -77.09999999999998}}));
    EXPECT_EQ(deleted.knots, (std::vector<double>{0.0, 0.0, 0.0, 0.0, 2.0, 2.0, 2.0, 2.0}));
    EXPECT_EQ(deleted.controlPoints,
              (std::vector<Vec2>{base.controlPoints[0], base.controlPoints[1],
                                 base.controlPoints[3], base.controlPoints[4]}));
}

TEST(SplineditTest, RefineDeleteOfARationalSplineDropsOneWeight) {
    const Spline base =
        splineOf(3, 12, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0},
                 {{11.7, 13.4}, {25.2, 32.1}, {39.8, 16.9}, {54.1, 35.3}, {68.6, 12.4}},
                 {1.0, 2.7, 1.0, 0.45, 1.0});
    const Spline deleted = valueOf(splineWithoutControlPoint(base, 1));
    EXPECT_EQ(deleted.weights, (std::vector<double>{1.0, 1.0, 0.45, 1.0}));
    EXPECT_EQ(deleted.flags, 12U);
    EXPECT_EQ(deleted.knots, (std::vector<double>{0.0, 0.0, 0.0, 0.0, 2.0, 2.0, 2.0, 2.0}));
}

TEST(SplineditTest, RefineDeleteRefusesAnIndexBeyondThePointsAndTooFewPoints) {
    EXPECT_FALSE(splineWithoutControlPoint(baseV(2), 5));
    const Spline fourPoints = valueOf(splineWithoutControlPoint(baseV(2), 2));
    EXPECT_FALSE(splineWithoutControlPoint(fourPoints, 0));
}

// V3: Refine Elevate order 6 (B8).
TEST(SplineditTest, ElevateOrderGivesV3) {
    const Spline elevated = valueOf(splineWithOrder(baseV(3), 6));
    expectSpline(
        elevated,
        splineOf(5, 8, {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0, 2.0, 2.0, 2.0},
                 {{131.9, -121.4},
                  {139.34, -110.12},
                  {145.28, -106.76},
                  {150.2125, -107.835},
                  {159.0475, -111.885},
                  {167.7925, -105.795},
                  {172.885, -104.28},
                  {179.44, -108.36},
                  {188.2, -122.1}}));
}

TEST(SplineditTest, ElevateToTheSameOrderChangesNothing) {
    const Spline base = baseF(0);
    EXPECT_EQ(valueOf(splineWithOrder(base, 4)), base);
    EXPECT_FALSE(splineWithOrder(base, 3));
    EXPECT_FALSE(splineWithOrder(base, 12));
    const Spline highest = valueOf(splineWithOrder(base, kMaxSplineOrder));
    EXPECT_EQ(highest.degree, 10);
    EXPECT_EQ(highest.flags, 8U);
    expectNoFitData(highest);
}

// V4: Refine Move of control vertex 1 (B9).
TEST(SplineditTest, RefineMoveGivesV4) {
    const Spline base = baseV(4);
    const Spline moved = valueOf(splineWithControlPoint(base, 0, Vec2{134.8, -162.9}));
    expectSpline(
        moved,
        splineOf(
            3, 8, base.knots,
            {{134.8, -162.9}, {144.3, -147.6}, {159.1, -162.8}, {173.6, -144.2}, {188.2, -167.1}}));
    std::vector<Vec2> expected = base.controlPoints;
    expected.front() = Vec2{134.8, -162.9};
    EXPECT_EQ(moved.controlPoints, expected);
}

// V5: Refine Weight 1.95 on control vertex 2 (BA, 70 = 12).
TEST(SplineditTest, RefineWeightGivesV5) {
    const Spline base = baseV(5);
    const Spline weighted = valueOf(splineWithWeight(base, 1, 1.95));
    expectSpline(
        weighted,
        splineOf(
            3, 12, base.knots,
            {{131.9, -211.4}, {144.3, -192.6}, {159.1, -207.8}, {173.6, -189.2}, {188.2, -212.1}},
            {1.0, 1.95, 1.0, 1.0, 1.0}));
    EXPECT_EQ(weighted.controlPoints, base.controlPoints);
}

// V6: Move vertex of control vertex 2 (BB).
TEST(SplineditTest, MoveVertexGivesV6) {
    const Spline base = baseV(6);
    const Spline moved = valueOf(splineWithControlPoint(base, 1, Vec2{147.1, -225.2}));
    expectSpline(
        moved,
        splineOf(
            3, 8, base.knots,
            {{131.9, -256.4}, {147.1, -225.2}, {159.1, -252.8}, {173.6, -234.2}, {188.2, -257.1}}));
}

TEST(SplineditTest, MoveDropsTheFitDataAndRefusesAnIndexBeyondThePoints) {
    const Spline moved = valueOf(splineWithControlPoint(baseF(0), 3, Vec2{40.0, 10.0}));
    EXPECT_EQ(moved.flags, 8U);
    expectNoFitData(moved);
    EXPECT_FALSE(splineWithControlPoint(baseF(0), 7, Vec2{40.0, 10.0}));
}

// Moving (10, 0) onto (0, 0) leaves a line that is a single point.
TEST(SplineditTest, MoveThatLeavesAPointIsRefused) {
    const Spline linear = splineOf(1, 8, {0.0, 0.0, 1.0, 1.0}, {{0.0, 0.0}, {10.0, 0.0}});
    EXPECT_FALSE(splineWithControlPoint(linear, 1, Vec2{0.0, 0.0}));
    EXPECT_TRUE(splineWithControlPoint(linear, 1, Vec2{0.0, 1.0}));
}

// --- Refine Weight: R1-R4 of autocad-spline-razionali.

TEST(SplineditTest, WeightsGiveR1ToR4) {
    // R1: open, degree 3, vertex 2 weight 2.7, vertex 4 weight 0.45 (A4).
    const Spline r1 =
        splineOf(3, 8, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0},
                 {{11.7, 13.4}, {25.2, 32.1}, {39.8, 16.9}, {54.1, 35.3}, {68.6, 12.4}});
    const Spline r1Weighted =
        valueOf(splineWithWeight(valueOf(splineWithWeight(r1, 1, 2.7)), 3, 0.45));
    EXPECT_EQ(r1Weighted.flags, 12U);
    EXPECT_EQ(r1Weighted.weights, (std::vector<double>{1.0, 2.7, 1.0, 0.45, 1.0}));
    // R2: closed and periodic (70 = 11), vertex 1 weight 1.85, vertex 3
    // weight 3.2 (D4, 70 = 13: periodic cleared).
    const Spline r2 = splineOf(3, 11, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0, 5.0},
                               {{132.4833333333333, 17.68333333333332},
                                {137.5666666666666, 21.2},
                                {142.1, 34.2},
                                {122.8, 42.29999999999999},
                                {108.1, 29.9},
                                {111.6, 13.1},
                                {127.4, 14.16666666666666},
                                {132.4833333333333, 17.68333333333332}});
    const Spline r2Weighted =
        valueOf(splineWithWeight(valueOf(splineWithWeight(r2, 0, 1.85)), 2, 3.2));
    EXPECT_EQ(r2Weighted.flags, 13U);
    EXPECT_EQ(r2Weighted.weights, (std::vector<double>{1.85, 1.0, 3.2, 1.0, 1.0, 1.0, 1.0, 1.0}));
    // R3: open, degree 2, vertex 2 weight 4.1 (F5).
    const Spline r3 = splineOf(2, 8, {0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 3.0, 3.0},
                               {{12.3, 53.79999999999999},
                                {26.7, 72.2},
                                {41.39999999999999, 57.6},
                                {55.8, 75.09999999999998},
                                {70.2, 53.3}});
    const Spline r3Weighted = valueOf(splineWithWeight(r3, 1, 4.1));
    EXPECT_EQ(r3Weighted.flags, 12U);
    ASSERT_EQ(r3Weighted.weights.size(), 5U);
    EXPECT_NEAR(r3Weighted.weights[1], 4.099999999999998, kControlTolerance);
    // R4: through fit points, vertex 3 weight 0.6 (F6, 70 = 12 from 1064).
    Spline r4 =
        splineOf(3, 1064,
                 {0.0, 0.0, 0.0, 0.0, 23.58410481659204, 45.559545654036, 68.18541580304904,
                  94.01756631360468, 94.01756631360468, 94.01756631360468, 94.01756631360468},
                 {{112.4, 55.2},
                  {116.8837716097492, 65.55462717490745},
                  {125.5454782526455, 85.55759583428296},
                  {144.365805296644, 45.88227162185654},
                  {159.3423639631085, 90.37057661108587},
                  {167.5334634978979, 67.1033595467934},
                  {171.9, 54.7}});
    r4.fitPoints = {{112.4, 55.2}, {171.9, 54.7}};
    r4.fitTolerance = 1e-10;
    const Spline r4Weighted = valueOf(splineWithWeight(r4, 2, 0.6));
    EXPECT_EQ(r4Weighted.flags, 12U);
    EXPECT_EQ(r4Weighted.weights, (std::vector<double>{1.0, 1.0, 0.6, 1.0, 1.0, 1.0, 1.0}));
    EXPECT_EQ(r4Weighted.knots, r4.knots);
    expectNoFitData(r4Weighted);
}

TEST(SplineditTest, WeightRefusals) {
    const Spline base = baseV(5);
    EXPECT_FALSE(splineWithWeight(base, 1, 2000000.0));
    EXPECT_FALSE(splineWithWeight(base, 1, 0.0));
    EXPECT_FALSE(splineWithWeight(base, 1, -1.0));
    EXPECT_FALSE(splineWithWeight(base, 1, std::numeric_limits<double>::quiet_NaN()));
    EXPECT_FALSE(splineWithWeight(base, 1, std::numeric_limits<double>::infinity()));
    EXPECT_FALSE(splineWithWeight(base, 5, 2.0));
    EXPECT_TRUE(splineWithWeight(base, 1, 1000000.0));
}

// --- autocad-splinedit-2: splines by control vertices.

Spline baseA3(int rows) {
    return lowered(
        splineOf(
            3, 8, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 3.0, 3.0, 3.0},
            {{12.4, 11.7}, {23.8, 34.2}, {38.6, 15.3}, {52.9, 37.4}, {66.1, 13.8}, {79.7, 29.6}}),
        rows);
}

Spline baseA2(int rows) {
    return lowered(splineOf(2, 8, {0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 4.0, 4.0},
                            {{102.3, 12.9},
                             {114.6, 35.1},
                             {129.2, 14.7},
                             {143.8, 36.6},
                             {157.4, 12.2},
                             {171.5, 31.8}}),
                   rows);
}

Spline baseK3(int rows) {
    return lowered(splineOf(3, 11, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0, 5.0},
                            {{222.0833333333334, 14.93333333333333},
                             {228.8333333333333, 17.46666666666667},
                             {236.7, 29.8},
                             {214.1, 39.5},
                             {193.4, 31.2},
                             {196.2, 14.6},
                             {215.3333333333333, 12.4},
                             {222.0833333333334, 14.93333333333333}}),
                   rows);
}

Spline baseK2(int rows) {
    return lowered(splineOf(2, 11, {0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0},
                            {{273.0, 14.65},
                             {287.3, 15.9},
                             {293.6, 33.7},
                             {271.2, 40.6},
                             {252.9, 28.1},
                             {258.7, 13.4},
                             {273.0, 14.65}}),
                   rows);
}

Spline baseR3(int rows) {
    return lowered(splineOf(3, 8, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0, 5.0},
                            {{312.6, 12.1},
                             {321.4, 33.8},
                             {334.7, 16.2},
                             {345.3, 38.7},
                             {358.9, 14.4},
                             {369.2, 35.3},
                             {383.6, 17.9},
                             {394.8, 31.6}}),
                   rows);
}

// Close of A3 and A2 (1A0, 1A2: 70 = 2059).
TEST(SplineditTest, CloseByControlVerticesGives1A0And1A2) {
    Spline a3 = baseA3(1);
    a3.z = 4.0;
    const Spline closed3 = valueOf(closedSpline(a3));
    expectSpline(
        closed3,
        splineOf(3, 2059, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 6.0, 6.0},
                 {{66.16666666666667, -24.63333333333333},
                  {70.63333333333334, -25.93333333333333},
                  {79.70000000000002, -15.4},
                  {12.4, -33.3},
                  {23.8, -10.8},
                  {38.6, -29.7},
                  {52.9, -7.600000000000001},
                  {61.7, -23.33333333333333},
                  {66.16666666666667, -24.63333333333333}}));
    EXPECT_EQ(closed3.z, 4.0);
    expectSpline(valueOf(closedSpline(baseA2(1))),
                 splineOf(2, 2059, {0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 6.0},
                          {{164.45, -23.0},
                           {171.5, -13.2},
                           {102.3, -32.1},
                           {114.6, -9.899999999999997},
                           {129.2, -30.3},
                           {143.8, -8.399999999999997},
                           {157.4, -32.8},
                           {164.45, -23.0}}));
}

// Open of K3 and K2 (1A4, 1A7: 70 = 8), a step on the data.
TEST(SplineditTest, OpenByControlVerticesGives1A4And1A7) {
    const Spline k3 = baseK3(1);
    const Spline opened3 = valueOf(openedSpline(k3));
    expectSpline(opened3, splineOf(3, 8, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 5.0, 5.0, 5.0, 5.0},
                                   {{222.0833333333334, -30.06666666666667},
                                    {228.8333333333333, -27.53333333333333},
                                    {236.7, -15.2},
                                    {214.1, -5.5},
                                    {193.4, -13.8},
                                    {196.2, -30.4},
                                    {215.3333333333333, -32.6}}));
    EXPECT_EQ(opened3.controlPoints,
              std::vector<Vec2>(k3.controlPoints.begin(), k3.controlPoints.end() - 1));
    EXPECT_EQ(opened3.knots,
              (std::vector<double>{0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 5.0, 5.0, 5.0, 5.0}));
    expectSpline(valueOf(openedSpline(baseK2(1))),
                 splineOf(2, 8, {0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 5.0, 5.0, 5.0},
                          {{273.0, -30.35},
                           {287.3, -29.1},
                           {293.6, -11.29999999999999},
                           {271.2, -4.399999999999998},
                           {252.9, -16.9},
                           {258.7, -31.6}}));
}

// Open, then Close, of K3 and K2 (1A5, 1A8).
TEST(SplineditTest, OpenThenCloseGives1A5And1A8) {
    expectSpline(
        valueOf(closedSpline(valueOf(openedSpline(baseK3(2))))),
        splineOf(3, 2059, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 7.0, 7.0, 7.0},
                 {{198.9222222222222, -73.0},
                  {202.5777777777778, -76.13333333333333},
                  {215.3333333333335, -77.59999999999992},
                  {222.0833333333334, -75.06666666666666},
                  {228.8333333333333, -72.53333333333333},
                  {236.7, -60.2},
                  {214.1, -50.5},
                  {193.4, -58.79999999999999},
                  {195.2666666666666, -69.86666666666667},
                  {198.9222222222222, -73.0}}));
    expectSpline(valueOf(closedSpline(valueOf(openedSpline(baseK2(2))))),
                 splineOf(2, 2059, {0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 6.0},
                          {{255.8, -69.25},
                           {258.7000000000001, -76.6},
                           {273.0, -75.35},
                           {287.3, -74.1},
                           {293.6, -56.29999999999999},
                           {271.2, -49.4},
                           {252.9, -61.9},
                           {255.8, -69.25}}));
}

TEST(SplineditTest, OpenOfARationalClosedSplineDropsTheLastWeight) {
    Spline k3 = baseK3(1);
    k3.weights = {2.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 2.0};
    k3.flags = 13;
    const Spline opened = valueOf(openedSpline(k3));
    EXPECT_EQ(opened.weights, (std::vector<double>{2.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0}));
    EXPECT_EQ(opened.flags, 12U);
}

// The closed spline of degree 2 with knots 0 to 6 and no repeated point:
// nothing to remove.
TEST(SplineditTest, ClosedSplineWithoutARepeatedPointDoesNotOpen) {
    const Spline closed = splineOf(2, 8, {0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0},
                                   {{-10.0, 0.0}, {10.0, 0.0}, {0.0, 10.0}, {0.0, -10.0}});
    ASSERT_TRUE(acceptedBySolidSpace(closed));
    EXPECT_TRUE(isClosed(closed));
    EXPECT_FALSE(openedSpline(closed));
    // An open spline by control vertices has no repeated point either.
    EXPECT_FALSE(openedSpline(baseA3(0)));
}

// Move vertex of point 0 of the closed K3 to (190.3, -128.7) (1A6): the last
// point and the neighbours 1 and 6 follow.
TEST(SplineditTest, MoveVertexAtTheSeamGives1A6) {
    const Spline moved = valueOf(splineWithControlPoint(baseK3(3), 0, Vec2{190.3, -128.7}));
    expectSpline(moved,
                 splineOf(3, 11, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0, 5.0},
                          {{190.3, -128.7},
                           {197.05, -126.1666666666666},
                           {236.7, -105.2},
                           {214.1, -95.5},
                           {193.4, -103.8},
                           {196.2, -120.4},
                           {183.55, -131.2333333333333},
                           {190.3, -128.7}}));
    EXPECT_EQ(moved.controlPoints.front(), moved.controlPoints.back());
    EXPECT_EQ(moved.controlPoints.front(), (Vec2{190.3, -128.7}));
}

// Refine Delete of R3 (the second, fourth and seventh point: 1A9, 1AA, 1AB)
// and of R2 (the third: 1AC).
TEST(SplineditTest, RefineDeleteGives1A9To1AC) {
    expectSpline(valueOf(splineWithoutControlPoint(baseR3(1), 1)),
                 splineOf(3, 8, {0.0, 0.0, 0.0, 0.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0, 5.0},
                          {{312.6, -32.9},
                           {334.7, -28.8},
                           {345.3, -6.299999999999998},
                           {358.9, -30.6},
                           {369.2, -9.700000000000003},
                           {383.6, -27.1},
                           {394.8, -13.4}}));
    expectSpline(valueOf(splineWithoutControlPoint(baseR3(2), 3)),
                 splineOf(3, 8, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 4.0, 5.0, 5.0, 5.0, 5.0},
                          {{312.6, -77.9},
                           {321.4, -56.2},
                           {334.7, -73.79999999999998},
                           {358.9, -75.59999999999998},
                           {369.2, -54.7},
                           {383.6, -72.09999999999998},
                           {394.8, -58.39999999999999}}));
    expectSpline(valueOf(splineWithoutControlPoint(baseR3(3), 6)),
                 splineOf(3, 8, {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 5.0, 5.0, 5.0, 5.0},
                          {{312.6, -122.9},
                           {321.4, -101.2},
                           {334.7, -118.8},
                           {345.3, -96.3},
                           {358.9, -120.6},
                           {369.2, -99.7},
                           {394.8, -103.4}}));
    const Spline r2 = lowered(splineOf(2, 8, {0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 5.0, 5.0},
                                       {{418.2999999999998, 13.2},
                                        {427.8999999999999, 36.4},
                                        {441.5, 15.8},
                                        {452.6, 37.9},
                                        {466.1999999999999, 14.7},
                                        {477.4, 34.1},
                                        {489.7, 16.6}}),
                              1);
    expectSpline(valueOf(splineWithoutControlPoint(r2, 2)),
                 splineOf(2, 8, {0.0, 0.0, 0.0, 1.0, 3.0, 4.0, 5.0, 5.0, 5.0},
                          {{418.2999999999998, -31.8},
                           {427.8999999999999, -8.600000000000001},
                           {452.6, -7.100000000000001},
                           {466.1999999999999, -30.3},
                           {477.4, -10.9},
                           {489.7, -28.4}}));
}

// The steps on the data keep what the spline had: the tolerances and the
// bits the model does not name.
TEST(SplineditTest, StepsOnTheDataKeepTheOtherData) {
    Spline base = baseV(0);
    base.flags |= 512U;
    base.knotTolerance = 1e-8;
    base.controlTolerance = 1e-7;
    base.z = 7.0;
    for (const std::optional<Spline>& result :
         {reversedSpline(base), purgedSpline(base), splineWithoutControlPoint(base, 2),
          splineWithControlPoint(base, 1, Vec2{150.0, 30.0}), splineWithWeight(base, 1, 2.0),
          splineWithKnotAt(base, Vec2{159.1, 17.2}), splineWithOrder(base, 5)}) {
        const Spline spline = valueOf(result);
        EXPECT_NE(spline.flags & 512U, 0U);
        EXPECT_EQ(spline.knotTolerance, 1e-8);
        EXPECT_EQ(spline.controlTolerance, 1e-7);
        EXPECT_EQ(spline.z, 7.0);
    }
}

}  // namespace
}  // namespace tg::core
