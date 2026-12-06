// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The ellipse and the spline in the bridge with solid-space
// (docs/tappe/0.8.2/PT12-ponte.md): the translations of the bridge, the
// splines that solid-space refuses (decision D12) and how the commands drop
// the fit data.

#include "solid_space_bridge.hpp"

#include "tg/core/document.hpp"
#include "tg/core/intersections.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

namespace g = bridge::g;

/// Each Location of Tecnigrafo with its location of solid-space, and a
/// measure to carry with it.
struct LocationPair {
    Location ours;
    g::Location kernel;
    double measure;
};

constexpr std::array kLocations{
    LocationPair{Location::BeforeStart, g::Location::beforeStart, -0.375},
    LocationPair{Location::AtStart, g::Location::atStart, 0.5},
    LocationPair{Location::Inside, g::Location::inside, 1.1},
    LocationPair{Location::AtEnd, g::Location::atEnd, 2.0},
    LocationPair{Location::AfterEnd, g::Location::afterEnd, 3.0 + std::numbers::pi / 7.0},
};

bool sameBits(double a, double b) {
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

void expectSameBits(const std::vector<double>& actual, const std::vector<double>& expected) {
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i) {
        EXPECT_TRUE(sameBits(actual[i], expected[i])) << "index " << i;
    }
}

void expectSameBits(const std::vector<Vec2>& actual, const std::vector<g::Point2>& expected) {
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i) {
        EXPECT_TRUE(sameBits(actual[i].x, expected[i].x)) << "index " << i;
        EXPECT_TRUE(sameBits(actual[i].y, expected[i].y)) << "index " << i;
    }
}

void expectSamePoint(const g::Point2& actual, const g::Point2& expected) {
    EXPECT_TRUE(sameBits(actual.x, expected.x));
    EXPECT_TRUE(sameBits(actual.y, expected.y));
}

void expectSamePoints(const std::vector<g::Point2>& actual,
                      const std::vector<g::Point2>& expected) {
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i) {
        expectSamePoint(actual[i], expected[i]);
    }
}

/// V3: handle C5 of autocad-spline-vertici.dxf (degree 3, by control
/// vertices), digit for digit (docs/tappe/0.8.2/dxf-di-prova.md).
Spline v3() {
    Spline spline;
    spline.degree = 3;
    spline.flags = kSplinePlanar;
    spline.knots = {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0};
    spline.controlPoints = {{11.9, 53.6}, {24.3, 72.4}, {39.1, 57.2}, {53.6, 75.8}, {68.2, 52.9}};
    return spline;
}

/// VC: handle 142 of autocad-spline-vertici.dxf (closed and periodic).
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
    return spline;
}

/// S1: handle 8C of autocad-spline-passaggi.dxf (by fit points, 70 = 1064).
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
    spline.fitTolerance = 0.0000000001;
    return spline;
}

/// A spline of degree 2 whose inner knot 1 is repeated degree + 1 times:
/// the curve breaks between control points 2 and 3 unless they are the same
/// point (the corner of Kink).
Spline brokenAtKnot(Vec2 beforeKnot, Vec2 afterKnot) {
    Spline spline;
    spline.degree = 2;
    spline.knots = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0};
    spline.controlPoints = {{0.0, 0.0}, {1.0, 2.0}, beforeKnot, afterKnot, {4.0, 2.0}, {5.0, 0.0}};
    return spline;
}

// --- splineOf and splineFrom -------------------------------------------------

TEST(SolidSpaceBridge, SplineOfCopiesTheCurveBitForBit) {
    Spline spline = s1();
    spline.weights = {1.0, 2.7, 1.0, 0.45, 1.0, 1.0, 1.0};
    const g::Spline curve = bridge::splineOf(spline);
    EXPECT_EQ(curve.degree, 3);
    expectSameBits(curve.knots, spline.knots);
    expectSameBits(spline.controlPoints, curve.controlPoints);
    expectSameBits(curve.weights, spline.weights);
}

TEST(SolidSpaceBridge, SplineOfKeepsTheWeightsWhateverTheFlagsSay) {
    Spline spline = v3();
    spline.weights = {1.0, 1.5, 1.0, 1.0, 1.0};
    ASSERT_EQ(spline.flags & kSplineRational, 0U);
    EXPECT_EQ(bridge::splineOf(spline).weights, spline.weights);

    spline.weights.clear();
    spline.flags |= kSplineRational;
    EXPECT_TRUE(bridge::splineOf(spline).weights.empty());
}

TEST(SolidSpaceBridge, SplineOfAndSplineFromRoundTripWithoutWeights) {
    Spline spline = v3();
    spline.flags = kSplinePlanar | kSplineClosed | 2048U;
    spline.z = -12.75;
    const Spline back = bridge::splineFrom(bridge::splineOf(spline), spline.flags, spline.z);
    EXPECT_EQ(back, spline);
    expectSameBits(back.knots, spline.knots);
    EXPECT_TRUE(sameBits(back.z, spline.z));
}

TEST(SolidSpaceBridge, SplineOfAndSplineFromRoundTripWithWeights) {
    Spline spline = vc();
    spline.flags |= kSplineRational;
    spline.weights = {1.0, 1.85, 1.0, 3.2, 1.0, 1.0, 1.0, 1.0};
    spline.z = 4.5;
    const Spline back = bridge::splineFrom(bridge::splineOf(spline), spline.flags, spline.z);
    EXPECT_EQ(back, spline);
    expectSameBits(back.weights, spline.weights);
}

TEST(SolidSpaceBridge, SplineFromSetsTheRationalFlagFromTheWeights) {
    g::Spline curve = bridge::splineOf(v3());
    EXPECT_EQ(bridge::splineFrom(curve, kSplinePlanar | kSplineRational, 0.0).flags, kSplinePlanar);
    curve.weights = {1.0, 2.0, 1.0, 1.0, 1.0};
    EXPECT_EQ(bridge::splineFrom(curve, kSplinePlanar, 0.0).flags, kSplinePlanar | kSplineRational);
}

TEST(SolidSpaceBridge, SplineFromHasNoFitDataAndTheTolerancesOfAutoCad) {
    const Spline spline = bridge::splineFrom(bridge::splineOf(s1()), 1288, 7.0);
    EXPECT_EQ(spline.flags, 1288U);
    EXPECT_TRUE(spline.fitPoints.empty());
    EXPECT_FALSE(spline.startTangent.has_value());
    EXPECT_FALSE(spline.endTangent.has_value());
    EXPECT_FALSE(spline.fitTolerance.has_value());
    EXPECT_EQ(spline.knotTolerance, 1e-9);
    EXPECT_EQ(spline.controlTolerance, 1e-10);
    EXPECT_EQ(spline.z, 7.0);
    EXPECT_FALSE(spline.fitByTecnigrafo);
}

// --- anyCurveOf and anyPiecesOf ----------------------------------------------

TEST(SolidSpaceBridge, AnyCurveOfALine) {
    const auto found = bridge::anyCurveOf(Line{{1.0, 2.0}, {3.0, 5.0}});
    ASSERT_TRUE(found.has_value());
    const g::AnyCurve curve = found.value_or(g::AnyCurve{});
    const auto* segment = std::get_if<g::Segment>(&curve);
    ASSERT_NE(segment, nullptr);
    expectSamePoint(segment->start, g::Point2{1.0, 2.0});
    expectSamePoint(segment->end, g::Point2{3.0, 5.0});
}

TEST(SolidSpaceBridge, AnyCurveOfAnArcIsCurveOf) {
    const Arc arc{{1.0, 1.0}, 2.0, 1.5, 0.5};
    const auto found = bridge::anyCurveOf(arc);
    ASSERT_TRUE(found.has_value());
    const g::AnyCurve curve = found.value_or(g::AnyCurve{});
    const auto* kernelArc = std::get_if<g::Arc>(&curve);
    ASSERT_NE(kernelArc, nullptr);
    const auto expected = std::get<g::Arc>(bridge::curveOf(arc).value_or(g::Curve{}));
    expectSamePoint(kernelArc->center, expected.center);
    EXPECT_EQ(kernelArc->radius, expected.radius);
    EXPECT_EQ(kernelArc->startAngle, expected.startAngle);
    EXPECT_EQ(kernelArc->sweep, expected.sweep);
}

TEST(SolidSpaceBridge, AnyCurveOfACircle) {
    const auto found = bridge::anyCurveOf(Circle{{-1.0, 4.0}, 3.0});
    ASSERT_TRUE(found.has_value());
    const g::AnyCurve curve = found.value_or(g::AnyCurve{});
    const auto* circle = std::get_if<g::Circle>(&curve);
    ASSERT_NE(circle, nullptr);
    expectSamePoint(circle->center, g::Point2{-1.0, 4.0});
    EXPECT_EQ(circle->radius, 3.0);
}

TEST(SolidSpaceBridge, AnyCurveOfAnEllipseIsEllipseOf) {
    const Ellipse ellipse{{2.0, 3.0}, {4.0, 1.0}, 0.5, 0.25, 2.0};
    const auto found = bridge::anyCurveOf(ellipse);
    ASSERT_TRUE(found.has_value());
    const g::AnyCurve curve = found.value_or(g::AnyCurve{});
    const auto* kernelEllipse = std::get_if<g::Ellipse>(&curve);
    ASSERT_NE(kernelEllipse, nullptr);
    const g::Ellipse expected = bridge::ellipseOf(ellipse);
    expectSamePoint(kernelEllipse->center, expected.center);
    expectSamePoint(kernelEllipse->majorAxis, expected.majorAxis);
    EXPECT_EQ(kernelEllipse->ratio, expected.ratio);
    EXPECT_EQ(kernelEllipse->startParameter, expected.startParameter);
    EXPECT_EQ(kernelEllipse->endParameter, expected.endParameter);
}

TEST(SolidSpaceBridge, AnyCurveOfASplineIsSplineOf) {
    const auto found = bridge::anyCurveOf(s1());
    ASSERT_TRUE(found.has_value());
    const g::AnyCurve curve = found.value_or(g::AnyCurve{});
    const auto* spline = std::get_if<g::Spline>(&curve);
    ASSERT_NE(spline, nullptr);
    const g::Spline expected = bridge::splineOf(s1());
    EXPECT_EQ(spline->degree, expected.degree);
    EXPECT_EQ(spline->knots, expected.knots);
    expectSamePoints(spline->controlPoints, expected.controlPoints);
    EXPECT_EQ(spline->weights, expected.weights);
}

TEST(SolidSpaceBridge, AnyCurveOfAPolylineOrATypeWithoutCurveIsNothing) {
    Polyline polyline;
    polyline.addVertex({0.0, 0.0}, 0.0);
    polyline.addVertex({1.0, 0.0}, 0.0);
    EXPECT_FALSE(bridge::anyCurveOf(polyline).has_value());
    EXPECT_FALSE(bridge::anyCurveOf(Text{}).has_value());
    EXPECT_FALSE(bridge::anyCurveOf(Solid{}).has_value());
}

TEST(SolidSpaceBridge, AnyPiecesOfAPolylineWithAnArcArePiecesOf) {
    Polyline polyline;
    polyline.addVertex({0.0, 0.0}, 0.0);
    polyline.addVertex({4.0, 0.0}, 1.0);
    polyline.addVertex({4.0, 4.0}, 0.0);
    polyline.addVertex({0.0, 4.0}, 0.0);
    const std::vector<g::AnyCurve> curves = bridge::anyPiecesOf(polyline);
    const std::vector<g::PolylineSegment> pieces = bridge::piecesOf(polyline);
    ASSERT_EQ(curves.size(), polyline.segmentCount());
    ASSERT_EQ(curves.size(), pieces.size());
    for (std::size_t i = 0; i < curves.size(); ++i) {
        const auto* piece = std::get_if<g::PolylineSegment>(&curves[i]);
        ASSERT_NE(piece, nullptr) << "segment " << i;
        expectSamePoint(piece->start, pieces[i].start);
        expectSamePoint(piece->end, pieces[i].end);
        EXPECT_EQ(piece->bulge, pieces[i].bulge);
    }
    EXPECT_EQ(std::get<g::PolylineSegment>(curves[1]).bulge, 1.0);
}

// --- positionOf and splinePositionOf -----------------------------------------

TEST(SolidSpaceBridge, LocationOfKeepsEveryLocation) {
    for (const LocationPair& pair : kLocations) {
        EXPECT_EQ(bridge::locationOf(pair.kernel), pair.ours);
    }
}

TEST(SolidSpaceBridge, PositionOnACurveOfCurvesHppGoesToStation) {
    const std::array<g::AnyCurve, 4> curves{
        g::AnyCurve{g::Segment{{0.0, 0.0}, {1.0, 0.0}}},
        g::AnyCurve{g::Arc{{0.0, 0.0}, 1.0, 0.0, 1.0}},
        g::AnyCurve{g::Circle{{0.0, 0.0}, 1.0}},
        g::AnyCurve{g::PolylineSegment{{0.0, 0.0}, {1.0, 0.0}, 0.5}},
    };
    for (const g::AnyCurve& curve : curves) {
        for (const LocationPair& pair : kLocations) {
            const CurvePosition position =
                bridge::positionOf(g::AnyPosition{pair.kernel, pair.measure}, curve, 3);
            EXPECT_EQ(position.segment, 3U);
            EXPECT_EQ(position.location, pair.ours);
            EXPECT_TRUE(sameBits(position.station, pair.measure));
            EXPECT_TRUE(sameBits(position.parameter, 0.0));
        }
    }
}

TEST(SolidSpaceBridge, PositionOnAnEllipseOrASplineGoesToParameter) {
    const std::array<g::AnyCurve, 2> curves{
        g::AnyCurve{bridge::ellipseOf(Ellipse{{0.0, 0.0}, {2.0, 0.0}, 0.5, 0.0, 0.0})},
        g::AnyCurve{bridge::splineOf(v3())},
    };
    for (const g::AnyCurve& curve : curves) {
        for (const LocationPair& pair : kLocations) {
            const CurvePosition position =
                bridge::positionOf(g::AnyPosition{pair.kernel, pair.measure}, curve);
            EXPECT_EQ(position.segment, 0U);
            EXPECT_EQ(position.location, pair.ours);
            EXPECT_TRUE(sameBits(position.parameter, pair.measure));
            EXPECT_TRUE(sameBits(position.station, 0.0));
        }
    }
}

TEST(SolidSpaceBridge, PositionOfASplinePositionGoesToParameter) {
    for (const LocationPair& pair : kLocations) {
        const CurvePosition position =
            bridge::positionOf(g::SplinePosition{pair.kernel, pair.measure});
        EXPECT_EQ(position.segment, 0U);
        EXPECT_EQ(position.location, pair.ours);
        EXPECT_TRUE(sameBits(position.parameter, pair.measure));
        EXPECT_TRUE(sameBits(position.station, 0.0));
    }
}

TEST(SolidSpaceBridge, SplinePositionOfKeepsLocationAndParameter) {
    for (const LocationPair& pair : kLocations) {
        CurvePosition position{0, pair.ours, 0.0};
        position.parameter = pair.measure;
        const g::SplinePosition kernel = bridge::splinePositionOf(position);
        EXPECT_EQ(kernel.location, pair.kernel);
        EXPECT_TRUE(sameBits(kernel.parameter, position.parameter));
        EXPECT_EQ(bridge::positionOf(kernel), position);
    }
}

TEST(SolidSpaceBridge, PositionsWithTheSameParameterStayDistinctAndInOrder) {
    // Two cuts that solid-space gives with the same rounded parameter, and a
    // third at the end with it too: the bridge neither merges nor reorders.
    const g::AnyCurve curve{bridge::splineOf(v3())};
    const std::array kernel{g::AnyPosition{g::Location::inside, 2.0},
                            g::AnyPosition{g::Location::inside, 2.0},
                            g::AnyPosition{g::Location::atEnd, 2.0}};
    std::vector<CurvePosition> cuts;
    cuts.reserve(kernel.size());
    for (const g::AnyPosition& position : kernel) {
        cuts.push_back(bridge::positionOf(position, curve));
    }
    ASSERT_EQ(cuts.size(), 3U);
    EXPECT_EQ(cuts[0].location, Location::Inside);
    EXPECT_EQ(cuts[1].location, Location::Inside);
    EXPECT_EQ(cuts[2].location, Location::AtEnd);
    for (const CurvePosition& cut : cuts) {
        EXPECT_EQ(cut.parameter, 2.0);
    }
    std::vector<g::SplinePosition> back;
    back.reserve(cuts.size());
    for (const CurvePosition& cut : cuts) {
        back.push_back(bridge::splinePositionOf(cut));
    }
    ASSERT_EQ(back.size(), 3U);
    EXPECT_EQ(back[0].location, g::Location::inside);
    EXPECT_EQ(back[1].location, g::Location::inside);
    EXPECT_EQ(back[2].location, g::Location::atEnd);
}

// --- droppingFitData ---------------------------------------------------------

TEST(SolidSpaceBridge, DroppingFitDataPurgeClearsTheFitMethod) {
    Spline before = s1();
    before.startTangent = Vec2{0.6, 0.8};  // not in S1: tangents go too
    before.endTangent = Vec2{1.0, 0.0};
    const Spline after = droppingFitData(before, FitDataDrop::Purge);
    EXPECT_EQ(after.flags, 8U);
    EXPECT_TRUE(after.fitPoints.empty());
    EXPECT_FALSE(after.startTangent.has_value());
    EXPECT_FALSE(after.endTangent.has_value());
    EXPECT_FALSE(after.fitTolerance.has_value());
    EXPECT_EQ(after.knots, before.knots);
    EXPECT_EQ(after.controlPoints, before.controlPoints);
    EXPECT_EQ(after.weights, before.weights);
    EXPECT_EQ(after, withoutFitData(before));
}

TEST(SolidSpaceBridge, DroppingFitDataEditKeepsTheFitMethodAndSetsBit256) {
    Spline before = s1();
    before.startTangent = Vec2{0.6, 0.8};  // not in S1: tangents go too
    before.endTangent = Vec2{1.0, 0.0};
    before.fitByTecnigrafo = true;
    const Spline after = droppingFitData(before, FitDataDrop::Edit);
    EXPECT_EQ(after.flags, 1288U);
    EXPECT_TRUE(after.fitPoints.empty());
    EXPECT_FALSE(after.startTangent.has_value());
    EXPECT_FALSE(after.endTangent.has_value());
    EXPECT_FALSE(after.fitTolerance.has_value());
    EXPECT_FALSE(after.fitByTecnigrafo);
    EXPECT_EQ(after.knots, before.knots);
    EXPECT_EQ(after.controlPoints, before.controlPoints);
}

TEST(SolidSpaceBridge, DroppingFitDataOfASplineByVerticesKeepsItsFlags) {
    EXPECT_EQ(droppingFitData(v3(), FitDataDrop::Purge), v3());
    EXPECT_EQ(droppingFitData(v3(), FitDataDrop::Edit), v3());
    EXPECT_EQ(droppingFitData(v3(), FitDataDrop::Edit).flags, 8U);
}

// --- acceptedBySolidSpace and isClosed (decision D12) ------------------------

TEST(SolidSpaceBridge, SplineByVerticesIsAcceptedAndOpen) {
    ASSERT_TRUE(supported(v3()));
    EXPECT_TRUE(acceptedBySolidSpace(v3()));
    EXPECT_FALSE(isClosed(v3()));
}

TEST(SolidSpaceBridge, ClosedSplineIsAcceptedAndClosed) {
    ASSERT_TRUE(supported(vc()));
    EXPECT_TRUE(acceptedBySolidSpace(vc()));
    EXPECT_TRUE(isClosed(vc()));
}

TEST(SolidSpaceBridge, TheClosedFlagDoesNotCloseTheCurve) {
    Spline spline = v3();
    spline.flags |= kSplineClosed;
    ASSERT_TRUE(supported(spline));
    EXPECT_TRUE(acceptedBySolidSpace(spline));
    EXPECT_FALSE(isClosed(spline));
}

TEST(SolidSpaceBridge, InnerKnotThatBreaksTheCurveIsRefused) {
    const Spline spline = brokenAtKnot({2.0, 3.0}, {3.0, 3.0});
    ASSERT_TRUE(supported(spline));
    EXPECT_FALSE(acceptedBySolidSpace(spline));
}

TEST(SolidSpaceBridge, InnerKnotBetweenEqualPointsIsTheCornerOfKink) {
    const Spline spline = brokenAtKnot({2.5, 3.0}, {2.5, 3.0});
    ASSERT_TRUE(supported(spline));
    EXPECT_TRUE(acceptedBySolidSpace(spline));
    EXPECT_FALSE(isClosed(spline));
}

TEST(SolidSpaceBridge, WeightRatioBeyondTwoToTheTwentyIsRefused) {
    Spline spline = v3();
    spline.flags |= kSplineRational;
    spline.weights = {1.0, 1.0, 0x1p21, 1.0, 1.0};
    ASSERT_TRUE(supported(spline));
    EXPECT_FALSE(acceptedBySolidSpace(spline));
}

}  // namespace
}  // namespace tg::core
