// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/spline.hpp"

#include "tg/core/document.hpp"
#include "tg/core/document_query.hpp"
#include "tg/core/generated.hpp"
#include "tg/core/math.hpp"
#include "tg/core/similarity.hpp"
#include "tg/core/snap_points.hpp"
#include "tg/core/transform2d.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <numbers>
#include <optional>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

// The SPLINE in the model (docs/tappe/0.8.2/PT6-spline-core.md). The splines
// of the test files are copied from the DXF of Matleyx78/dxf-test-file
// (docs/tappe/0.8.2/dxf-di-prova.md, "File pubblicati"), digit for digit.

constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();
/// The digits the DXF of AutoCAD writes (16 significant), so the values
/// AutoCAD computed are matched within it.
constexpr double kDxfDigits = 1e-9;

/// S1: handle 8C of autocad-spline-passaggi.dxf.
Spline s1() {
    Spline spline;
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
    spline.fitPoints = {{11.3, 12.7}, {24.9, 31.6}, {41.2, 18.4}, {57.8, 36.1}, {73.5, 14.9}};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    spline.fitTolerance = 0.0000000001;
    return spline;
}

/// S2: handle 8D of autocad-spline-passaggi.dxf.
Spline s2() {
    Spline spline;
    spline.degree = 3;
    spline.flags = 1064;
    spline.knots = {0.0,
                    0.0,
                    0.0,
                    0.0,
                    24.48040032352411,
                    46.48608140818949,
                    71.35875717900273,
                    71.35875717900273,
                    71.35875717900273,
                    71.35875717900273};
    spline.controlPoints = {{11.6, 52.3},
                            {9.604109185529647, 44.3877185569211},
                            {27.19662087371466, 92.31384074854263},
                            {44.6086756707811, 38.21256629136583},
                            {55.09837901631634, 83.51231248690384},
                            {60.1, 76.90000000000002}};
    spline.fitPoints = {
        {11.6, 52.3}, {26.4, 71.79999999999998}, {43.7, 58.2}, {60.1, 76.90000000000002}};
    spline.startTangent = Vec2{-0.2445904627489805, -0.9696264773263154};
    spline.endTangent = Vec2{0.6032669379568075, -0.7975393417056102};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    spline.fitTolerance = 0.0000000001;
    return spline;
}

/// V5: handle E7 of autocad-spline-vertici.dxf.
Spline v5() {
    Spline spline;
    spline.degree = 5;
    spline.flags = 8;
    spline.knots = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0,
                    2.0, 2.0, 2.0, 3.0, 3.0, 3.0, 3.0, 3.0, 3.0};
    spline.controlPoints = {{12.6, 93.10000000000002},
                            {20.7, 104.26},
                            {26.955, 107.545},
                            {31.8525, 106.2708333333333},
                            {39.90749999999999, 101.2358333333333},
                            {46.43249999999999, 104.4908333333333},
                            {49.56249999999998, 106.6241666666666},
                            {56.05749999999999, 108.7691666666666},
                            {64.02249999999999, 100.4041666666666},
                            {68.79499999999999, 97.345},
                            {74.77999999999998, 99.16},
                            {82.4, 109.6}};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    return spline;
}

/// Vc: handle 142 of autocad-spline-vertici.dxf.
Spline vc() {
    Spline spline;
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

/// R1: handle A4 of autocad-spline-razionali.dxf.
Spline r1() {
    Spline spline;
    spline.degree = 3;
    spline.flags = 12;
    spline.knots = {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0};
    spline.controlPoints = {
        {11.7, 13.4}, {25.2, 32.1}, {39.8, 16.9}, {54.1, 35.3}, {68.59999999999999, 12.4}};
    spline.weights = {1.0, 2.7, 1.0, 0.45, 1.0};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    return spline;
}

/// G1: handle 8E of autocad-spline-a-mano.dxf.
Spline g1() {
    Spline spline;
    spline.degree = 1;
    spline.flags = 8;
    spline.knots = {0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 4.0};
    spline.controlPoints = {
        {101.7, 12.4}, {118.3, 33.9}, {136.2, 16.8}, {152.9, 35.2}, {169.4, 14.6}};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    return spline;
}

/// K2: handle 8D of autocad-spline-a-mano.dxf.
Spline k2() {
    Spline spline;
    spline.degree = 3;
    spline.flags = 1096;
    spline.knots = {0.0,
                    0.0,
                    0.0,
                    0.0,
                    4.825406120734832,
                    9.405199602705764,
                    14.331276305426,
                    19.46746995555354,
                    19.46746995555354,
                    19.46746995555354,
                    19.46746995555354};
    spline.controlPoints = {{11.3, 52.7},
                            {15.49453625632919, 62.93989787806291},
                            {23.67010733666647, 82.89848396280028},
                            {42.01136314913499, 44.88929220021304},
                            {58.30709532406316, 89.61757418429924},
                            {68.36568507789579, 66.63251349862207},
                            {73.5, 54.9}};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    return spline;
}

/// Sf: handle B0 of autocad-break-lengthen.dxf.
Spline sf() {
    Spline spline;
    spline.degree = 3;
    spline.flags = 1064;
    spline.knots = {0.0,
                    0.0,
                    0.0,
                    0.0,
                    20.72920644887305,
                    40.4116859674703,
                    60.91778262188019,
                    60.91778262188019,
                    60.91778262188019,
                    60.91778262188019};
    spline.controlPoints = {{61.29999999999999, 202.4},
                            {56.27906382806274, 207.1470669261952},
                            {77.78309072760809, 230.1087238718699},
                            {88.77164993514567, 193.6612215202355},
                            {98.42624639390139, 215.2514663247959},
                            {103.7, 219.6}};
    spline.fitPoints = {{61.29999999999999, 202.4},
                        {74.59999999999998, 218.3},
                        {89.19999999999998, 205.1},
                        {103.7, 219.6}};
    spline.startTangent = Vec2{-0.7266466544661496, 0.6870113824043619};
    spline.endTangent = Vec2{0.7715393663129646, 0.6361815827492884};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    spline.fitTolerance = 0.0000000001;
    return spline;
}

/// SfScaled: handle CA of autocad-break-lengthen.dxf.
Spline sfScaled() {
    Spline spline;
    spline.degree = 3;
    spline.flags = 1064;
    spline.knots = {0.0,
                    0.0,
                    0.0,
                    0.0,
                    28.39901283495605,
                    55.36400977543429,
                    83.45736219197583,
                    83.45736219197583,
                    83.45736219197583,
                    83.45736219197583};
    spline.controlPoints = {{64.593, 244.472},
                            {57.71431744444598, 250.9754816888875},
                            {87.17483429682308, 282.4329517044617},
                            {102.2291604111495, 232.4998734827225},
                            {115.4559575596449, 262.0785088649704},
                            {122.681, 268.036}};
    spline.fitPoints = {
        {64.593, 244.472}, {82.81399999999997, 266.255}, {102.816, 248.171}, {122.681, 268.036}};
    spline.startTangent = Vec2{-0.7266466544661495, 0.6870113824043618};
    spline.endTangent = Vec2{0.7715393663129662, 0.636181582749286};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    spline.fitTolerance = 0.0000000001;
    return spline;
}

/// Sv: handle C9 of autocad-break-lengthen.dxf.
Spline sv() {
    Spline spline;
    spline.degree = 3;
    spline.flags = 8;
    spline.knots = {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0};
    spline.controlPoints = {
        {121.7, 201.8}, {134.2, 219.4}, {148.9, 203.6}, {162.3, 220.7}, {176.5, 204.1}};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    return spline;
}

/// SvScaled: handle E3 of autocad-break-lengthen.dxf.
Spline svScaled() {
    Spline spline;
    spline.degree = 3;
    spline.flags = 8;
    spline.knots = {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0};
    spline.controlPoints = {{147.341, 243.65},
                            {164.466, 267.762},
                            {184.605, 246.116},
                            {202.963, 269.5429999999999},
                            {222.417, 246.801}};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    return spline;
}

/// BlockFit: handle A8 of autocad-spline-blocco.dxf.
Spline blockFit() {
    Spline spline;
    spline.degree = 3;
    spline.flags = 1064;
    spline.knots = {0.0,
                    0.0,
                    0.0,
                    0.0,
                    14.36001392756985,
                    26.69289680222653,
                    40.28002306203585,
                    40.28002306203585,
                    40.28002306203585,
                    40.28002306203585};
    spline.controlPoints = {{3.1, 2.399999999999999},
                            {5.877679471426461, 8.849069663725863},
                            {11.04092735227285, 20.83682621274311},
                            {20.22430653216844, -1.989238291722301},
                            {25.52264179146625, 9.288350151212879},
                            {28.3, 15.2}};
    spline.fitPoints = {
        {3.1, 2.399999999999999}, {11.7, 13.9}, {19.8, 4.599999999999998}, {28.3, 15.2}};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    spline.fitTolerance = 0.0000000001;
    return spline;
}

/// I2Fit: handle AD of autocad-spline-blocco.dxf.
Spline i2Fit() {
    Spline spline;
    spline.degree = 3;
    spline.flags = 8;
    spline.knots = {0.0,
                    0.0,
                    0.0,
                    0.0,
                    14.36001392756985,
                    26.69289680222653,
                    40.28002306203585,
                    40.28002306203585,
                    40.28002306203585,
                    40.28002306203585};
    spline.controlPoints = {{66.2, 52.4},
                            {71.75535894285292, 58.84906966372586},
                            {82.08185470454571, 70.83682621274309},
                            {100.4486130643369, 48.01076170827768},
                            {111.0452835829325, 59.28835015121288},
                            {116.6, 65.2}};
    spline.knotTolerance = 0.000000001;
    spline.controlTolerance = 0.0000000001;
    return spline;
}

/// The clamped uniform spline of `degree` with `count` control points on a
/// line, whatever the degree.
Spline clampedUniform(int degree, std::size_t count) {
    Spline spline;
    spline.degree = degree;
    for (std::size_t i = 0; i < count; ++i) {
        spline.controlPoints.emplace_back(static_cast<double>(i), 0.0);
    }
    const std::size_t inner = count - static_cast<std::size_t>(degree) - 1;
    for (int i = 0; i <= degree; ++i) {
        spline.knots.push_back(0.0);
    }
    for (std::size_t i = 1; i <= inner; ++i) {
        spline.knots.push_back(static_cast<double>(i));
    }
    for (int i = 0; i <= degree; ++i) {
        spline.knots.push_back(static_cast<double>(inner + 1));
    }
    return spline;
}

/// The rational quadratic quarter of the unit circle of the card.
Spline quarterCircle() {
    Spline spline;
    spline.degree = 2;
    spline.flags = kSplinePlanar;  // 70 = 8: the weights count anyway
    spline.knots = {0, 0, 0, 1, 1, 1};
    spline.controlPoints = {{1, 0}, {1, 1}, {0, 1}};
    spline.weights = {1, std::numbers::sqrt2 / 2.0, 1};
    return spline;
}

void expectNear(const Vec2& actual, const Vec2& expected, double tolerance) {
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
}

void expectNear(const std::vector<Vec2>& actual, const std::vector<Vec2>& expected,
                double tolerance) {
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i) {
        expectNear(actual.at(i), expected.at(i), tolerance);
    }
}

void expectNear(const std::vector<double>& actual, const std::vector<double>& expected,
                double tolerance) {
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i) {
        EXPECT_NEAR(actual.at(i), expected.at(i), tolerance) << "index " << i;
    }
}

std::vector<Vec2> mapped(const std::vector<Vec2>& points, const Transform2D& m) {
    std::vector<Vec2> result;
    result.reserve(points.size());
    for (const Vec2& point : points) {
        result.push_back(m.apply(point));
    }
    return result;
}

// --- construction -----------------------------------------------------------

TEST(SplineConstruction, ControlSplineMatchesTheAutoCADControlVertexCases) {
    struct Case {
        std::vector<Vec2> input;
        int degree;
        bool closed;
        std::vector<double> knots;
        std::vector<Vec2> controlPoints;
        std::uint32_t flags{kSplinePlanar};
    };

    const std::vector<Case> cases{
        {{{101.7, 12.4}, {118.3, 33.9}, {136.2, 16.8}, {152.9, 35.2}, {169.4, 14.6}},
         1,
         false,
         {0, 0, 1, 2, 3, 4, 4},
         {{101.7, 12.4}, {118.3, 33.9}, {136.2, 16.8}, {152.9, 35.2}, {169.4, 14.6}}},
        {{{12.4, 11.7}, {27.9, 38.2}, {44.6, 15.3}, {61.8, 41.9}, {78.3, 19.6}},
         2,
         false,
         {0, 0, 0, 1, 2, 3, 3, 3},
         {{12.4, 11.7}, {27.9, 38.2}, {44.6, 15.3}, {61.8, 41.9}, {78.3, 19.6}}},
        {{{108.6, 13.2}, {121.7, 42.8}, {137.9, 17.4}, {153.1, 44.6}, {168.7, 16.1}, {184.2, 39.5}},
         3,
         false,
         {0, 0, 0, 0, 1, 2, 3, 3, 3, 3},
         {{108.6, 13.2},
          {121.7, 42.8},
          {137.9, 17.4},
          {153.1, 44.6},
          {168.7, 16.1},
          {184.2, 39.5}}},
        {{{207.3, 14.8},
          {218.9, 43.1},
          {231.6, 12.9},
          {246.2, 45.7},
          {259.4, 16.6},
          {273.8, 41.3},
          {288.5, 18.2}},
         5,
         false,
         {0, 0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2},
         {{207.3, 14.8},
          {218.9, 43.1},
          {231.6, 12.9},
          {246.2, 45.7},
          {259.4, 16.6},
          {273.8, 41.3},
          {288.5, 18.2}}},
        {{{14.7, 72.3}, {39.8, 63.4}, {71.2, 79.6}, {58.3, 104.7}, {23.6, 101.2}},
         3,
         true,
         {0, 0, 0, 0, 1, 2, 3, 4, 5, 5, 5, 5},
         {{54.66666666666665, 99.93333333333334},
          {46.73333333333332, 103.5333333333333},
          {23.60000000000002, 101.2000000000001},
          {14.7, 72.3},
          {39.8, 63.4},
          {71.2, 79.6},
          {62.59999999999998, 96.33333333333332},
          {54.66666666666665, 99.93333333333334}},
         kSplinePlanar | kSplineClosed | kSplinePeriodic | 2048U},
        {{{116.4, 68.9}, {163.5, 74.2}, {171.8, 103.6}, {124.1, 96.7}},
         2,
         true,
         {0, 0, 0, 1, 2, 3, 4, 4, 4},
         {{147.95, 100.15},
          {124.1, 96.7},
          {116.4, 68.9},
          {163.5, 74.2},
          {171.8, 103.6},
          {147.95, 100.15}},
         kSplinePlanar | kSplineClosed | kSplinePeriodic | 2048U},
        {{{213.9, 71.4}, {236.7, 104.3}, {262.5, 66.8}, {284.1, 98.9}},
         5,
         false,
         {0, 0, 0, 0, 1, 1, 1, 1},
         {{213.9, 71.4}, {236.7, 104.3}, {262.5, 66.8}, {284.1, 98.9}}},
        {{{104.3, 52.6}, {123.8, 73.1}, {146.5, 66.7}, {155.2, 47.9}},
         1,
         true,
         {0, 0, 1, 2, 3, 4, 4},
         {{155.2, 47.9}, {104.3, 52.6}, {123.8, 73.1}, {146.5, 66.7}, {155.2, 47.9}},
         kSplinePlanar | kSplineClosed | kSplinePeriodic | 2048U}};

    for (const Case& test : cases) {
        const Spline actual = controlSpline(test.input, test.degree, test.closed);
        EXPECT_EQ(actual.degree, std::min(test.degree, static_cast<int>(test.input.size()) - 1));
        EXPECT_EQ(actual.flags, test.flags);
        EXPECT_EQ(actual.knots, test.knots);
        expectNear(actual.controlPoints, test.controlPoints, 1e-12);
        EXPECT_TRUE(actual.weights.empty());
    }
}

// --- supported --------------------------------------------------------------

TEST(SplineSupported, TheSplinesOfTheTestFilesAreSupported) {
    for (const Spline& spline :
         {s1(), s2(), v5(), vc(), r1(), g1(), k2(), sf(), sv(), blockFit()}) {
        EXPECT_TRUE(supported(spline));
        EXPECT_TRUE(isSupported(Entity{spline}));
    }
}

TEST(SplineSupported, TheDegreeGoesFromOneToTen) {
    EXPECT_TRUE(supported(clampedUniform(1, 2)));
    EXPECT_TRUE(supported(clampedUniform(10, 11)));
    EXPECT_TRUE(supported(clampedUniform(10, 14)));
    Spline zero = clampedUniform(1, 3);
    zero.degree = 0;
    zero.knots = {0, 1, 2, 3};
    EXPECT_FALSE(supported(zero));
    EXPECT_FALSE(supported(clampedUniform(11, 12)));
}

TEST(SplineSupported, AtLeastDegreePlusOneControlPoints) {
    // Three control points and 3 + 3 + 1 knots for degree 3: with fewer
    // than degree + 1 control points the domain is empty too.
    Spline spline = clampedUniform(2, 3);
    spline.degree = 3;
    spline.knots = {0, 0, 0, 1, 2, 2, 2};
    EXPECT_FALSE(supported(spline));
}

TEST(SplineSupported, EachConditionOnTheKnotsAlone) {
    const Spline base = s1();
    const std::vector<std::function<void(Spline&)>> changes{
        [](Spline& s) { s.knots.push_back(s.knots.back()); },
        [](Spline& s) { s.knots.pop_back(); },
        [](Spline& s) { s.knots.at(5) = kNan; },
        [](Spline& s) { s.knots.back() = kInfinity; },
        [](Spline& s) { s.knots.front() = -kInfinity; },
        [](Spline& s) { s.knots.at(5) = s.knots.at(4) - 1.0; },
        // An empty domain: knots[degree] == knots[controlPoints.size()].
        [](Spline& s) { s.knots.assign(s.knots.size(), 2.0); },
    };
    ASSERT_TRUE(supported(base));
    for (std::size_t i = 0; i < changes.size(); ++i) {
        Spline changed = base;
        changes.at(i)(changed);
        EXPECT_FALSE(supported(changed)) << "change " << i;
    }
}

TEST(SplineSupported, EachConditionOnWeightsAndValuesAlone) {
    const Spline base = r1();
    const std::vector<std::function<void(Spline&)>> changes{
        [](Spline& s) { s.weights.pop_back(); },
        [](Spline& s) { s.weights.push_back(1.0); },
        [](Spline& s) { s.weights.at(1) = 0.0; },
        [](Spline& s) { s.weights.at(1) = -2.7; },
        [](Spline& s) { s.weights.at(1) = kNan; },
        [](Spline& s) { s.weights.at(1) = kInfinity; },
        [](Spline& s) { s.controlPoints.at(2).x = kNan; },
        [](Spline& s) { s.controlPoints.at(2).y = kInfinity; },
        [](Spline& s) { s.fitPoints = {{0, 0}, {kNan, 1}}; },
        [](Spline& s) { s.startTangent = Vec2{kNan, 0}; },
        [](Spline& s) { s.endTangent = Vec2{0, kInfinity}; },
        [](Spline& s) { s.knotTolerance = kNan; },
        [](Spline& s) { s.controlTolerance = kInfinity; },
        [](Spline& s) { s.fitTolerance = kNan; },
        [](Spline& s) { s.z = kNan; },
    };
    ASSERT_TRUE(supported(base));
    for (std::size_t i = 0; i < changes.size(); ++i) {
        Spline changed = base;
        changes.at(i)(changed);
        EXPECT_FALSE(supported(changed)) << "change " << i;
    }
}

TEST(SplineSupported, TheFlagsDoNotDecide) {
    // Weights without the rational bit, the rational bit without weights,
    // unknown bits: the flags describe the file, not the curve.
    EXPECT_TRUE(supported(quarterCircle()));
    Spline spline = s1();
    spline.flags = kSplineRational | (1U << 20U);
    EXPECT_TRUE(supported(spline));
}

// --- domain and pointAt -----------------------------------------------------

TEST(SplineDomain, ClampedAndNotClamped) {
    EXPECT_EQ(domain(s1()), (std::array<double, 2>{0.0, 94.90576946022219}));
    Spline unclamped;
    unclamped.degree = 3;
    unclamped.controlPoints = {{0, 0}, {1, 2}, {3, 2}, {4, 0}, {6, 1}};
    unclamped.knots = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    ASSERT_TRUE(supported(unclamped));
    EXPECT_EQ(domain(unclamped), (std::array<double, 2>{3.0, 5.0}));
}

TEST(SplinePointAt, AClampedSplineGivesItsEndControlPointsBitForBit) {
    const Spline spline = s1();
    const std::array<double, 2> range = domain(spline);
    EXPECT_EQ(pointAt(spline, range.at(0)), spline.controlPoints.front());
    EXPECT_EQ(pointAt(spline, range.at(1)), spline.controlPoints.back());
    EXPECT_EQ(pointAt(spline, range.at(0), KnotSide::Before), spline.controlPoints.front());
    EXPECT_EQ(pointAt(spline, range.at(1), KnotSide::Before), spline.controlPoints.back());
    // Outside the domain the parameter is clamped.
    EXPECT_EQ(pointAt(spline, -5.0), spline.controlPoints.front());
    EXPECT_EQ(pointAt(spline, 1000.0), spline.controlPoints.back());
    // With weights too.
    const Spline rational = r1();
    EXPECT_EQ(pointAt(rational, 0.0), rational.controlPoints.front());
    EXPECT_EQ(pointAt(rational, 2.0), rational.controlPoints.back());
}

TEST(SplinePointAt, TheWeightsCountWithoutTheRationalBit) {
    const Spline spline = quarterCircle();
    ASSERT_TRUE(supported(spline));
    const Vec2 middle = pointAt(spline, 0.5);
    const double half = std::numbers::sqrt2 / 2.0;
    EXPECT_NEAR(middle.x, half, 1e-15);
    EXPECT_NEAR(middle.y, half, 1e-15);
    // Not the point of the same control points without weights.
    EXPECT_GT(std::abs(middle.x - 0.75), 0.04);
    // Every point of it is on the unit circle.
    for (int i = 0; i <= 16; ++i) {
        const Vec2 point = pointAt(spline, static_cast<double>(i) / 16.0);
        EXPECT_NEAR(hypot(point.x, point.y), 1.0, 1e-15);
    }
}

TEST(SplinePointAt, DegreeOneGivesTheVerticesAtTheKnots) {
    const Spline spline = g1();
    ASSERT_EQ(spline.knots, (std::vector<double>{0, 0, 1, 2, 3, 4, 4}));
    for (std::size_t i = 0; i < spline.controlPoints.size(); ++i) {
        const auto u = static_cast<double>(i);
        EXPECT_EQ(pointAt(spline, u), spline.controlPoints.at(i)) << "knot " << u;
        EXPECT_EQ(pointAt(spline, u, KnotSide::Before), spline.controlPoints.at(i)) << "knot " << u;
    }
    // Halfway, the middle of the segment.
    expectNear(pointAt(spline, 0.5),
               (spline.controlPoints.at(0) + spline.controlPoints.at(1)) * 0.5, 1e-12);
}

TEST(SplinePointAt, ADiscontinuousKnotHasBothLimits) {
    Spline spline;
    spline.degree = 1;
    spline.knots = {0, 0, 1, 1, 2, 2};
    spline.controlPoints = {{0, 0}, {1, 0}, {10, 0}, {11, 0}};
    ASSERT_TRUE(supported(spline));
    EXPECT_EQ(pointAt(spline, 1.0, KnotSide::Before), (Vec2{1, 0}));
    EXPECT_EQ(pointAt(spline, 1.0, KnotSide::After), (Vec2{10, 0}));
    EXPECT_EQ(pointAt(spline, 1.0), (Vec2{10, 0}));
    // Away from the knot both sides are the same.
    EXPECT_EQ(pointAt(spline, 0.5, KnotSide::Before), pointAt(spline, 0.5, KnotSide::After));
    EXPECT_EQ(pointAt(spline, 1.5, KnotSide::Before), pointAt(spline, 1.5));
}

TEST(SplinePointAt, BothSidesOfAContinuousKnotMeet) {
    for (const Spline& spline : {s1(), v5(), vc(), r1()}) {
        const auto degree = static_cast<std::size_t>(spline.degree);
        for (std::size_t i = degree + 1; i < spline.controlPoints.size(); ++i) {
            const double knot = spline.knots.at(i);
            expectNear(pointAt(spline, knot, KnotSide::Before),
                       pointAt(spline, knot, KnotSide::After), 1e-12);
        }
    }
}

// --- withoutFitData ---------------------------------------------------------

TEST(SplineWithoutFitData, DropsTangentsAndTolerance) {
    const Spline before = s2();
    ASSERT_TRUE(before.startTangent.has_value() && before.endTangent.has_value());
    ASSERT_EQ(before.flags, 1064U);
    const Spline after = withoutFitData(before);
    EXPECT_TRUE(after.fitPoints.empty());
    EXPECT_FALSE(after.startTangent.has_value());
    EXPECT_FALSE(after.endTangent.has_value());
    EXPECT_FALSE(after.fitTolerance.has_value());
    EXPECT_EQ(after.flags, kSplinePlanar);
    EXPECT_EQ(after.knots, before.knots);
    EXPECT_EQ(after.controlPoints, before.controlPoints);
    EXPECT_EQ(after.weights, before.weights);
    EXPECT_EQ(after.knotTolerance, before.knotTolerance);
    EXPECT_EQ(after.controlTolerance, before.controlTolerance);
    EXPECT_EQ(after.degree, before.degree);
}

TEST(SplineWithoutFitData, DropsTheBitsOfTheKnotsAndOfTheFitMethod) {
    const Spline before = k2();
    ASSERT_EQ(before.flags, 1096U);  // 1024 + 64 + 8
    EXPECT_EQ(withoutFitData(before).flags, kSplinePlanar);
    Spline other = r1();
    other.flags = kSplineClosed | kSplinePeriodic | kSplineRational | kSplinePlanar |
                  kSplineLinear | kSplineKnotsUniform | kSplineFitMethod | (1U << 20U);
    other.fitByTecnigrafo = true;
    const Spline after = withoutFitData(other);
    EXPECT_EQ(after.flags, kSplineClosed | kSplinePeriodic | kSplineRational | kSplinePlanar |
                               kSplineLinear | (1U << 20U));
    EXPECT_FALSE(after.fitByTecnigrafo);
    EXPECT_EQ(after.weights, other.weights);
}

// --- transformed ------------------------------------------------------------

TEST(SplineTransformed, ARotationKeepsKnotsAndFitPointsAndTurnsTheTangents) {
    const Spline before = s2();
    const Similarity rotation = Similarity::rotation(degreesToRadians(33.0), {5, -2});
    const Transform2D m = rotation.matrix();
    for (const Spline& after : {transformed(before, rotation), transformed(before, m)}) {
        EXPECT_EQ(after.knots, before.knots);
        EXPECT_EQ(after.flags, before.flags);
        EXPECT_EQ(after.fitTolerance, before.fitTolerance);
        EXPECT_EQ(after.controlPoints, mapped(before.controlPoints, m));
        EXPECT_EQ(after.fitPoints, mapped(before.fitPoints, m));
        ASSERT_TRUE(after.startTangent.has_value() && after.endTangent.has_value());
        expectNear(after.startTangent.value_or(Vec2{}),
                   m.applyToVector(before.startTangent.value_or(Vec2{})), 1e-15);
        expectNear(after.endTangent.value_or(Vec2{}),
                   m.applyToVector(before.endTangent.value_or(Vec2{})), 1e-15);
    }
}

TEST(SplineTransformed, AMirrorReflectsTheTangents) {
    const Spline before = s2();
    const std::optional<Similarity> mirror = Similarity::reflection({0, 0}, {0, 1});
    ASSERT_TRUE(mirror.has_value());
    const Spline after = transformed(before, mirror.value_or(Similarity{}));
    ASSERT_TRUE(after.startTangent.has_value() && after.endTangent.has_value());
    const Vec2 start = before.startTangent.value_or(Vec2{});
    const Vec2 end = before.endTangent.value_or(Vec2{});
    expectNear(after.startTangent.value_or(Vec2{}), {-start.x, start.y}, 1e-15);
    expectNear(after.endTangent.value_or(Vec2{}), {-end.x, end.y}, 1e-15);
    EXPECT_EQ(after.knots, before.knots);
    EXPECT_EQ(after.flags, before.flags);
    EXPECT_EQ(after.fitPoints.size(), before.fitPoints.size());
}

TEST(SplineTransformed, AMoveKeepsTheTangentsBitForBit) {
    const Spline before = s2();
    const Spline after = transformed(before, Similarity::translation({12.5, -3.25}));
    EXPECT_EQ(after.startTangent, before.startTangent);
    EXPECT_EQ(after.endTangent, before.endTangent);
    EXPECT_EQ(after.knots, before.knots);
}

TEST(SplineTransformed, TheTangentsStayUnitVectors) {
    const std::optional<Similarity> scaling = Similarity::scaling(7.3, {1, 2});
    ASSERT_TRUE(scaling.has_value());
    const Similarity map =
        Similarity::rotation(degreesToRadians(71.0), {0, 0}) * scaling.value_or(Similarity{});
    const Spline after = transformed(s2(), map);
    const Vec2 start = after.startTangent.value_or(Vec2{});
    const Vec2 end = after.endTangent.value_or(Vec2{});
    EXPECT_NEAR(hypot(start.x, start.y), 1.0, 1e-15);
    EXPECT_NEAR(hypot(end.x, end.y), 1.0, 1e-15);
}

TEST(SplineTransformed, AutoCadScaleMultipliesTheChordKnotsOfAFitSpline) {
    // SCALE 1.37 from 52.4,236.8 of the copies of SF and SV drawn 40 higher
    // (autocad-break-lengthen, y 240).
    const std::optional<Similarity> scaling = Similarity::scaling(1.37, {52.4, 236.8});
    ASSERT_TRUE(scaling.has_value());
    const Similarity map = scaling.value_or(Similarity{}) * Similarity::translation({0, 40});
    const Spline fit = transformed(sf(), map);
    const Spline expectedFit = sfScaled();
    ASSERT_EQ(sf().knots.back(), 60.91778262188019);
    expectNear(fit.knots, expectedFit.knots, kDxfDigits);  // 60.9178 -> 83.4574
    EXPECT_EQ(fit.knots.front(), 0.0);
    expectNear(fit.controlPoints, expectedFit.controlPoints, kDxfDigits);
    expectNear(fit.fitPoints, expectedFit.fitPoints, kDxfDigits);
    expectNear(fit.startTangent.value_or(Vec2{}), expectedFit.startTangent.value_or(Vec2{}),
               kDxfDigits);
    expectNear(fit.endTangent.value_or(Vec2{}), expectedFit.endTangent.value_or(Vec2{}),
               kDxfDigits);
    EXPECT_EQ(fit.flags, expectedFit.flags);
    // The same through the matrix, as a block reference would map it.
    EXPECT_EQ(transformed(sf(), map.matrix()).knots, fit.knots);

    const Spline vertices = transformed(sv(), map);
    EXPECT_EQ(vertices.knots, sv().knots);
    EXPECT_EQ(vertices.knots, svScaled().knots);
    expectNear(vertices.controlPoints, svScaled().controlPoints, kDxfDigits);
    EXPECT_EQ(vertices.flags, svScaled().flags);
}

TEST(SplineTransformed, OnlyChordKnotsWithFitPointsScale) {
    const std::optional<Similarity> scaling = Similarity::scaling(2.0, {0, 0});
    ASSERT_TRUE(scaling.has_value());
    const Similarity map = scaling.value_or(Similarity{});
    // Chord without fit points (bits kept after the fit data went).
    Spline chordOnly = withoutFitData(s1());
    chordOnly.flags |= kSplineKnotsChord;
    EXPECT_EQ(transformed(chordOnly, map).knots, chordOnly.knots);
    // Fit points with other knots.
    Spline uniform = s1();
    uniform.flags = kSplinePlanar | kSplineFitMethod | kSplineKnotsUniform;
    EXPECT_EQ(transformed(uniform, map).knots, uniform.knots);
    // Chord with fit points.
    const Spline chord = transformed(s1(), map);
    EXPECT_EQ(chord.knots.back(), 2.0 * s1().knots.back());
}

TEST(SplineTransformed, AutoCadRotateAndMirrorOfSf) {
    // ROTATE 27.5 about 118.6,277.3 of SF drawn 80 higher; MIRROR about the
    // line 40,316.2 - 200,341.9 of SF drawn 120 higher.
    const Similarity rotation = Similarity::rotation(degreesToRadians(27.5), {118.6, 277.3}) *
                                Similarity::translation({0, 80});
    const Spline turned = transformed(sf(), rotation);
    const Spline expectedTurned = [] {
        Spline spline;
        spline.controlPoints = {
            {65.41936133138924, 255.3655597108415}, {58.77378498407995, 257.257849185665},
            {67.24557654868869, 287.5545422440344}, {93.82213127354269, 260.2991647913775},
            {92.41659732451239, 283.9079423501668}, {95.08654451050324, 290.2002872426724}};
        spline.startTangent = Vec2{-0.9617700075060852, 0.2738584536977909};
        spline.endTangent = Vec2{0.3906078125429095, 0.9205571882183328};
        return spline;
    }();
    expectNear(turned.controlPoints, expectedTurned.controlPoints, kDxfDigits);
    expectNear(turned.startTangent.value_or(Vec2{}), expectedTurned.startTangent.value_or(Vec2{}),
               kDxfDigits);
    expectNear(turned.endTangent.value_or(Vec2{}), expectedTurned.endTangent.value_or(Vec2{}),
               kDxfDigits);
    expectNear(turned.knots, sf().knots, kDxfDigits);

    const std::optional<Similarity> mirror = Similarity::reflection({40, 316.2}, {200, 341.9});
    ASSERT_TRUE(mirror.has_value());
    const Spline reflected =
        transformed(sf(), mirror.value_or(Similarity{}) * Similarity::translation({0, 120}));
    expectNear(reflected.startTangent.value_or(Vec2{}),
               Vec2{-0.4749427713127849, -0.8800166839201015}, kDxfDigits);
    expectNear(reflected.endTangent.value_or(Vec2{}), Vec2{0.9319617066584063, -0.3625567229032594},
               kDxfDigits);
    expectNear(reflected.controlPoints.front(), Vec2{62.17020181268514, 316.9824011661626},
               kDxfDigits);
    expectNear(reflected.controlPoints.back(), Vec2{107.8238824561156, 313.9260236195136},
               kDxfDigits);
}

TEST(SplineTransformed, ANonUniformScaleDropsTheFitDataAsAutoCadExplodes) {
    // I2 of autocad-spline-blocco: SPLINE_BLK at 60,50 with scale (2, 1),
    // exploded.
    const Spline before = blockFit();
    ASSERT_EQ(before.flags, 1064U);
    const Transform2D map = Transform2D::translation({60, 50}) * Transform2D::scaling(2.0, 1.0);
    const Spline after = transformed(before, map);
    const Spline expected = i2Fit();
    EXPECT_EQ(after.flags, 8U);
    EXPECT_EQ(after.flags, expected.flags);
    EXPECT_EQ(after.knots, before.knots);
    EXPECT_EQ(after.knots, expected.knots);
    expectNear(after.controlPoints, expected.controlPoints, kDxfDigits);
    EXPECT_TRUE(after.fitPoints.empty());
    EXPECT_FALSE(after.startTangent.has_value());
    EXPECT_FALSE(after.endTangent.has_value());
    EXPECT_FALSE(after.fitTolerance.has_value());
    EXPECT_EQ(after.weights, before.weights);

    // The geometry generated for a block reference goes the same way.
    const std::vector<GeneratedShape> shapes = transformedShape(GeneratedShape{before}, map);
    ASSERT_EQ(shapes.size(), 1U);
    ASSERT_TRUE(std::holds_alternative<Spline>(shapes.front()));
    EXPECT_EQ(std::get<Spline>(shapes.front()), after);
}

TEST(SplineTransformed, ANonSimilarityKeepsWeightsAndUnknownFlags) {
    Spline before = r1();
    before.flags |= kSplineFitMethod | kSplineKnotsChord | (1U << 20U);
    const Spline after = transformed(before, Transform2D::scaling(1.0, 3.0));
    EXPECT_EQ(after.flags, kSplineRational | kSplinePlanar | (1U << 20U));
    EXPECT_EQ(after.weights, before.weights);
    EXPECT_EQ(after.knots, before.knots);
}

TEST(SplineTransformed, ASimilarityKeepsEveryFlag) {
    Spline before = s2();
    before.flags |= kSplineClosed | (1U << 20U);
    before.fitByTecnigrafo = true;
    const Spline after = transformed(before, Similarity::rotation(1.0, {3, 4}));
    EXPECT_EQ(after.flags, before.flags);
    EXPECT_TRUE(after.fitByTecnigrafo);
}

TEST(SplineTransformed, ASingularMapGivesNothing) {
    EXPECT_TRUE(transformedShape(GeneratedShape{s1()}, Transform2D::scaling(0.0, 1.0)).empty());
    EXPECT_TRUE(transformedShape(GeneratedShape{r1()}, Transform2D::scaling(2.0, 0.0)).empty());
    // A similarity goes through transformed() too.
    const std::vector<GeneratedShape> moved =
        transformedShape(GeneratedShape{s1()}, Transform2D::translation({1, 2}));
    ASSERT_EQ(moved.size(), 1U);
    EXPECT_EQ(std::get<Spline>(moved.front()), transformed(s1(), Similarity::translation({1, 2})));
}

// --- after the contract (docs/tappe/0.8.2/PT13-selezione-snap.md) -----------

TEST(SplineShape, TheBoxHoldsTheCurveWithinTheControlPoints) {
    const Spline spline = r1();
    const BBox box = boundingBox(spline);
    // bounds() of solid-space: the curve, inside the box of the control
    // points (11.7, 12.4)-(68.6, 35.3), with its clamped ends on the sides.
    EXPECT_NEAR(box.min().x, 11.7, 1e-9);
    EXPECT_NEAR(box.min().y, 12.4, 1e-9);
    EXPECT_NEAR(box.max().x, 68.59999999999999, 1e-9);
    EXPECT_LT(box.max().y, 30.0);
    EXPECT_TRUE(isInsideOf(spline, box));
    EXPECT_TRUE(isInsideOf(spline, BBox{{0, 0}, {100, 100}}));
    EXPECT_FALSE(isInsideOf(spline, BBox{{11.8, 0}, {100, 100}}));
    EXPECT_FALSE(isInsideOf(spline, BBox{}));
    EXPECT_NEAR(distanceOf(spline, pointAt(spline, 0.7)), 0.0, 1e-9);
    EXPECT_EQ(distanceOf(spline, spline.controlPoints.front()), 0.0);
    EXPECT_TRUE(intersectsOf(spline, box));
    EXPECT_TRUE(intersectsOf(spline, BBox{{0, 0}, {30, 30}}));
    SnapModes ends{false, false, false, false, false, false, false, false};
    ends.endpoint = true;
    std::vector<SnapPoint> points;
    appendSnapPointsOf(spline, ends, points, Vec2{0, 0});
    EXPECT_EQ(points, (std::vector<SnapPoint>{{spline.controlPoints.front(), SnapKind::Endpoint},
                                              {spline.controlPoints.back(), SnapKind::Endpoint}}));
    // The grips of PT17: the control points of a spline without fit points.
    EXPECT_EQ(gripPointsOf(spline), spline.controlPoints);
}

TEST(SplineDocument, AClickAWindowAndACrossingSelectIt) {
    Document document = Document::newDrawing();
    const Spline spline = r1();
    const EntityId id = document.add(spline);
    const EntityRecord record = *document.find(id);
    const std::vector<GeneratedItem> items = generate(document, record);
    ASSERT_EQ(items.size(), 1U);
    EXPECT_EQ(std::get<Spline>(items.front().shape), spline);
    EXPECT_EQ(extent(document, record).min(), boundingBox(spline).min());
    EXPECT_EQ(extent(document, record).max(), boundingBox(spline).max());

    const BBox around{{10, 10}, {70, 40}};
    EXPECT_EQ(selectInRectangle(document, around, RectangleMode::Window),
              (std::vector<EntityId>{id}));
    EXPECT_EQ(selectInRectangle(document, around, RectangleMode::Crossing),
              (std::vector<EntityId>{id}));
    EXPECT_EQ(selectInRectangle(document, BBox{{10, 10}, {40, 40}}, RectangleMode::Crossing),
              (std::vector<EntityId>{id}));
    EXPECT_EQ(pickEntity(document, pointAt(spline, 1.0), 1.0), id);
    EXPECT_NEAR(distance(document, record, pointAt(spline, 1.0)), 0.0, 1e-9);

    const TransformOutcome moved =
        transformedIn(document, Entity{spline}, Similarity::translation({5, -7}), {});
    ASSERT_TRUE(moved.entity.has_value());
    EXPECT_EQ(std::get<Spline>(moved.entity.value_or(Entity{})),
              transformed(spline, Similarity::translation({5, -7})));
}

}  // namespace
}  // namespace tg::core
