// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The spline in selection, in the snaps and in the intersections, through
// solid-space's spline.hpp, any_curve.hpp, arc_length.hpp and any_tangency.hpp
// (docs/tappe/0.8.2/PT13-selezione-snap.md). The curves are chosen so that
// the expected points follow from plain geometry.

#include "tg/core/arc.hpp"
#include "tg/core/block_table.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/curve_parts.hpp"
#include "tg/core/document.hpp"
#include "tg/core/document_query.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/fillet.hpp"
#include "tg/core/insert.hpp"
#include "tg/core/intersections.hpp"
#include "tg/core/line.hpp"
#include "tg/core/math.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/snap_points.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

namespace tg::core {
namespace {

constexpr double kInfinity = std::numeric_limits<double>::infinity();

// nearest() and the points that solid-space constructs are within 2^-44 of
// the magnitude (spline.hpp, kRelativeNearestError and kRelativePointError):
// for these small drawings 1e-11 is far above that error and far below any
// distance that matters. The NURBS circle has weights sqrt(2)/2, rounded to a
// double, so its points are on the circle within a few units of 1e-15.
constexpr double kBuilt = 1e-11;

/// sqrt(12.5): the parabola() meets y = 2.5 at x = 5 -/+ this.
const double kRoot = std::sqrt(12.5);

void expectNear(const Vec2& actual, const Vec2& expected) {
    EXPECT_NEAR(actual.x, expected.x, kBuilt);
    EXPECT_NEAR(actual.y, expected.y, kBuilt);
}

/// The quadratic Bezier from (0, 0) to (10, 0) with control point (5, 10):
/// C(t) = (10 t, 20 t (1 - t)), that is y = 2x - x²/5, with its top at (5, 5).
/// Its middle control point lies 5 above the curve.
Spline parabola() {
    Spline spline;
    spline.degree = 2;
    spline.knots = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    spline.controlPoints = {{0, 0}, {5, 10}, {10, 0}};
    return spline;
}

/// parabola() mirrored on y = 2.5: y = 5 - 2x + x²/5.
Spline mirroredParabola() {
    Spline spline;
    spline.degree = 2;
    spline.knots = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    spline.controlPoints = {{0, 5}, {5, -5}, {10, 5}};
    return spline;
}

/// The circle of radius 10 around the origin as a closed rational quadratic
/// spline (four quarters), from (10, 0) counter-clockwise.
Spline nurbsCircle() {
    const double w = std::numbers::sqrt2 / 2.0;
    Spline spline;
    spline.degree = 2;
    spline.flags = kSplineClosed | kSplineRational | kSplinePlanar;
    spline.knots = {0.0, 0.0, 0.0, 0.25, 0.25, 0.5, 0.5, 0.75, 0.75, 1.0, 1.0, 1.0};
    spline.controlPoints = {{10, 0},    {10, 10}, {0, 10},   {-10, 10}, {-10, 0},
                            {-10, -10}, {0, -10}, {10, -10}, {10, 0}};
    spline.weights = {1.0, w, 1.0, w, 1.0, w, 1.0, w, 1.0};
    return spline;
}

/// A straight spline from (0, 0) to (10, 0).
Spline straight() {
    Spline spline;
    spline.degree = 2;
    spline.knots = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    spline.controlPoints = {{0, 0}, {5, 0}, {10, 0}};
    return spline;
}

/// A spline that solid-space refuses (decision D12): an inner knot repeated
/// degree + 1 times between two different points, so the curve breaks.
Spline broken() {
    Spline spline;
    spline.degree = 2;
    spline.knots = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 2.0, 2.0, 2.0};
    spline.controlPoints = {{0, 0}, {1, 2}, {2, 3}, {3, 3}, {4, 2}, {5, 0}};
    return spline;
}

/// A polyline of straight segments through `vertices`.
Polyline polyline(std::initializer_list<Vec2> vertices) {
    Polyline result;
    for (const Vec2& vertex : vertices) {
        result.addVertex(vertex, 0.0);
    }
    return result;
}

SnapModes noSnap() {
    return SnapModes{false, false, false, false, false, false, false, false};
}

std::vector<SnapPoint> snapPointsOf(const Spline& spline, const SnapModes& modes,
                                    const std::optional<Vec2>& from = std::nullopt) {
    std::vector<SnapPoint> out;
    appendSnapPointsOf(spline, modes, out, from);
    return out;
}

// --- distance, closestPoint and closestPosition -----------------------------

TEST(SplineQueryNearest, FromOutsideTheTopIsTheTop) {
    // The only foot of the perpendicular from (5, 10) is the top (5, 5).
    EXPECT_NEAR(distance(parabola(), {5, 10}), 5.0, kBuilt);
    EXPECT_NEAR(distanceOf(parabola(), {5, 10}), 5.0, kBuilt);
    const std::optional<Vec2> point = closestPoint(parabola(), {5, 10});
    ASSERT_TRUE(point.has_value());
    expectNear(point.value_or(Vec2{}), {5, 5});
    const std::optional<CurvePoint> position = closestPosition(parabola(), {5, 10});
    ASSERT_TRUE(position.has_value());
    const CurvePoint found = position.value_or(CurvePoint{});
    expectNear(found.point, {5, 5});
    EXPECT_EQ(found.position.segment, 0U);
    EXPECT_EQ(found.position.location, Location::Inside);
    EXPECT_EQ(found.position.station, 0.0);
    EXPECT_NEAR(found.position.parameter, 0.5, kBuilt);
}

TEST(SplineQueryNearest, FromAPointOnTheCurve) {
    // t = 0.25: (2.5, 3.75).
    const Vec2 on{2.5, 3.75};
    EXPECT_NEAR(distance(parabola(), on), 0.0, kBuilt);
    const std::optional<Vec2> point = closestPoint(parabola(), on);
    ASSERT_TRUE(point.has_value());
    expectNear(point.value_or(Vec2{}), on);
    const std::optional<CurvePoint> position = closestPosition(parabola(), on);
    ASSERT_TRUE(position.has_value());
    EXPECT_NEAR(position.value_or(CurvePoint{}).position.parameter, 0.25, kBuilt);
}

TEST(SplineQueryNearest, BeyondAnEndIsThatEndBitForBit) {
    SnapModes ends = noSnap();
    ends.endpoint = true;
    const std::vector<SnapPoint> endpoints = snapPointsOf(parabola(), ends);
    ASSERT_EQ(endpoints.size(), 2U);
    // The curve leaves (0, 0) along (1, 2): (-3, -1) lies behind its start,
    // never on the ray of its extension.
    const std::optional<Vec2> beforeStart = closestPoint(parabola(), {-3, -1});
    ASSERT_TRUE(beforeStart.has_value());
    EXPECT_EQ(beforeStart.value_or(Vec2{}), endpoints[0].point);
    EXPECT_EQ(distance(parabola(), {-3, -1}), std::sqrt(10.0));
    const std::optional<CurvePoint> atStart = closestPosition(parabola(), {-3, -1});
    ASSERT_TRUE(atStart.has_value());
    EXPECT_EQ(atStart.value_or(CurvePoint{}).point, endpoints[0].point);
    EXPECT_EQ(atStart.value_or(CurvePoint{}).position.location, Location::AtStart);
    EXPECT_EQ(atStart.value_or(CurvePoint{}).position.parameter, 0.0);
    // Beyond the end, on the right.
    const std::optional<CurvePoint> atEnd = closestPosition(parabola(), {13, -1});
    ASSERT_TRUE(atEnd.has_value());
    EXPECT_EQ(atEnd.value_or(CurvePoint{}).point, endpoints[1].point);
    EXPECT_EQ(atEnd.value_or(CurvePoint{}).position.location, Location::AtEnd);
    EXPECT_EQ(atEnd.value_or(CurvePoint{}).position.parameter, 1.0);
}

TEST(SplineQueryNearest, AClosedSplineFromInsideAndOutside) {
    EXPECT_NEAR(distance(nurbsCircle(), {3, 4}), 5.0, kBuilt);
    expectNear(closestPoint(nurbsCircle(), {3, 4}).value_or(Vec2{}), {6, 8});
    EXPECT_NEAR(distance(nurbsCircle(), {-12, 0}), 2.0, kBuilt);
    expectNear(closestPoint(nurbsCircle(), {-12, 0}).value_or(Vec2{}), {-10, 0});
}

// --- intersects and isInsideOf ----------------------------------------------

TEST(SplineQueryRectangle, ARectangleThatCutsTheCurve) {
    const BBox cutting{{4, 4}, {6, 6}};
    EXPECT_TRUE(intersects(parabola(), cutting));
    EXPECT_TRUE(intersectsOf(parabola(), cutting));
    EXPECT_FALSE(isInsideOf(parabola(), cutting));
    // Borders included: touching the top.
    EXPECT_TRUE(intersects(parabola(), BBox{{4, 5}, {6, 6}}));
    EXPECT_FALSE(intersects(parabola(), BBox{{4, 5.001}, {6, 6}}));
    EXPECT_FALSE(intersects(parabola(), BBox{}));
    EXPECT_FALSE(isInsideOf(parabola(), BBox{}));
}

TEST(SplineQueryRectangle, AWindowHoldsTheCurveAndNotItsControlPoints) {
    // The curve stays below y = 5; its control point (5, 10) is well outside.
    const BBox window{{-1, -1}, {11, 6}};
    EXPECT_TRUE(isInsideOf(parabola(), window));
    EXPECT_TRUE(intersects(parabola(), window));
    EXPECT_FALSE(isInsideOf(parabola(), BBox{{-1, -1}, {11, 4.9}}));
    const BBox box = boundingBox(parabola());
    EXPECT_LE(box.min().x, 0.0);
    EXPECT_LE(box.min().y, 0.0);
    EXPECT_GE(box.max().x, 10.0);
    EXPECT_GE(box.max().y, 5.0);
    EXPECT_NEAR(box.max().y, 5.0, kBuilt);
    EXPECT_TRUE(isInsideOf(parabola(), box));
}

TEST(SplineQueryRectangle, ARectangleInsideAClosedSplineDoesNotMeetIt) {
    EXPECT_FALSE(intersects(nurbsCircle(), BBox{{-5, -5}, {5, 5}}));
    EXPECT_FALSE(isInsideOf(nurbsCircle(), BBox{{-5, -5}, {5, 5}}));
    EXPECT_TRUE(isInsideOf(nurbsCircle(), BBox{{-10, -10}, {10, 10}}));
    EXPECT_TRUE(intersects(nurbsCircle(), BBox{{9, -1}, {11, 1}}));
}

// --- a spline solid-space refuses (decision D12) ----------------------------

TEST(SplineQueryRefused, OnlyTheWindowOfItsControlPointsChoosesIt) {
    const Spline spline = broken();
    ASSERT_TRUE(supported(spline));
    ASSERT_FALSE(acceptedBySolidSpace(spline));
    EXPECT_EQ(boundingBox(spline).min(), (Vec2{0, 0}));
    EXPECT_EQ(boundingBox(spline).max(), (Vec2{5, 3}));
    EXPECT_TRUE(isInsideOf(spline, BBox{{0, 0}, {5, 3}}));
    EXPECT_FALSE(isInsideOf(spline, BBox{{0, 0}, {5, 2.9}}));
    EXPECT_EQ(distance(spline, {1, 1}), kInfinity);
    EXPECT_EQ(distanceOf(spline, {0, 0}), kInfinity);
    EXPECT_FALSE(closestPoint(spline, {0, 0}).has_value());
    EXPECT_FALSE(closestPosition(spline, {0, 0}).has_value());
    EXPECT_FALSE(intersects(spline, BBox{{0, 0}, {5, 3}}));
    SnapModes every;
    every.perpendicular = true;
    every.tangent = true;
    every.quadrant = true;
    every.nearest = true;
    EXPECT_TRUE(snapPointsOf(spline, every, Vec2{2, 10}).empty());
    EXPECT_TRUE(tangentPoints({2, 10}, spline).empty());
    const Intersections found =
        intersect(spline, Extension::None, Line{{-1, 1}, {6, 1}}, Extension::None);
    EXPECT_FALSE(found.complete);
    EXPECT_TRUE(found.crossings.empty());
    const Intersections swapped =
        intersect(Line{{-1, 1}, {6, 1}}, Extension::None, spline, Extension::None);
    EXPECT_FALSE(swapped.complete);
    EXPECT_TRUE(swapped.crossings.empty());

    Document document = Document::newDrawing();
    const EntityId id = document.add(spline);
    EXPECT_FALSE(pickEntity(document, {0, 0}, 1.0).has_value());
    EXPECT_EQ(selectInRectangle(document, BBox{{-1, -1}, {6, 4}}, RectangleMode::Window),
              (std::vector<EntityId>{id}));
    EXPECT_TRUE(
        selectInRectangle(document, BBox{{-1, -1}, {1, 1}}, RectangleMode::Crossing).empty());
    EXPECT_FALSE(findSnap(document, {0, 0}, 1.0, SnapModes{}).has_value());
}

// --- a diagnosis on a spline solid-space accepts ----------------------------

TEST(SplineQueryDiagnosis, APointBeyondTheDomainGivesNoAnswer) {
    // 2^51 is beyond robust::kMaxCoordinate (2^50): nearest() and the two
    // predicates give a diagnosis about the point, not about the spline.
    const double far = 0x1p51;
    ASSERT_TRUE(acceptedBySolidSpace(parabola()));
    EXPECT_EQ(distance(parabola(), {far, 0}), kInfinity);
    EXPECT_FALSE(closestPoint(parabola(), {far, 0}).has_value());
    EXPECT_FALSE(closestPosition(parabola(), {far, 0}).has_value());
    const BBox huge{{-far, -far}, {far, far}};
    EXPECT_FALSE(intersects(parabola(), huge));
    // Without the window of the control points, which is for a refused spline.
    EXPECT_FALSE(isInsideOf(parabola(), huge));
}

// --- the snap points ----------------------------------------------------------

TEST(SplineQuerySnap, EndpointsOfAnOpenSplineAndNoneOfAClosedOne) {
    SnapModes ends = noSnap();
    ends.endpoint = true;
    const std::vector<SnapPoint> open = snapPointsOf(parabola(), ends);
    ASSERT_EQ(open.size(), 2U);
    EXPECT_EQ(open[0], (SnapPoint{{0, 0}, SnapKind::Endpoint}));
    EXPECT_EQ(open[1], (SnapPoint{{10, 0}, SnapKind::Endpoint}));
    EXPECT_TRUE(snapPointsOf(nurbsCircle(), ends).empty());
}

TEST(SplineQuerySnap, MidpointAtHalfTheLength) {
    SnapModes middle = noSnap();
    middle.midpoint = true;
    // Symmetric about x = 5: the middle is the top.
    const std::vector<SnapPoint> open = snapPointsOf(parabola(), middle);
    ASSERT_EQ(open.size(), 1U);
    EXPECT_EQ(open[0].kind, SnapKind::Midpoint);
    expectNear(open[0].point, {5, 5});
    // A closed spline from its start (10, 0): half the circle.
    const std::vector<SnapPoint> closed = snapPointsOf(nurbsCircle(), middle);
    ASSERT_EQ(closed.size(), 1U);
    EXPECT_EQ(closed[0].kind, SnapKind::Midpoint);
    expectNear(closed[0].point, {-10, 0});
}

TEST(SplineQuerySnap, PerpendicularFeetNeedTheBasePoint) {
    SnapModes feet = noSnap();
    feet.perpendicular = true;
    EXPECT_TRUE(snapPointsOf(parabola(), feet).empty());
    const std::vector<SnapPoint> open = snapPointsOf(parabola(), feet, Vec2{5, 10});
    ASSERT_EQ(open.size(), 1U);
    EXPECT_EQ(open[0].kind, SnapKind::Perpendicular);
    expectNear(open[0].point, {5, 5});
    // From outside a circle: the two ends of the diameter through the point.
    const std::vector<SnapPoint> closed = snapPointsOf(nurbsCircle(), feet, Vec2{20, 0});
    ASSERT_EQ(closed.size(), 2U);
    std::vector<Vec2> points{closed[0].point, closed[1].point};
    std::ranges::sort(points, [](const Vec2& a, const Vec2& b) { return a.x < b.x; });
    expectNear(points[0], {-10, 0});
    expectNear(points[1], {10, 0});
}

TEST(SplineQuerySnap, TangentPointsFromTheBasePoint) {
    // The tangent at x0 passes through (5, 7.5) when x0² - 10 x0 + 12.5 = 0.
    std::vector<Vec2> open = tangentPoints({5, 7.5}, parabola());
    ASSERT_EQ(open.size(), 2U);
    std::ranges::sort(open, [](const Vec2& a, const Vec2& b) { return a.x < b.x; });
    expectNear(open[0], {5 - kRoot, 2.5});
    expectNear(open[1], {5 + kRoot, 2.5});
    // From (20, 0) to the circle of radius 10: cos = 1/2.
    std::vector<Vec2> closed = tangentPoints({20, 0}, nurbsCircle());
    ASSERT_EQ(closed.size(), 2U);
    std::ranges::sort(closed, [](const Vec2& a, const Vec2& b) { return a.y < b.y; });
    expectNear(closed[0], {5, -5 * std::numbers::sqrt3});
    expectNear(closed[1], {5, 5 * std::numbers::sqrt3});
}

TEST(SplineQuerySnap, AStraightSplineSeenFromItsLineIsAStretch) {
    // From a point of its line the whole spline is a tangent stretch, and no
    // perpendicular falls on it: no point.
    EXPECT_TRUE(tangentPoints({20, 0}, straight()).empty());
    SnapModes feet = noSnap();
    feet.perpendicular = true;
    EXPECT_TRUE(snapPointsOf(straight(), feet, Vec2{20, 0}).empty());
    Document document = Document::newDrawing();
    document.add(straight());
    SnapModes tangent = noSnap();
    tangent.tangent = true;
    EXPECT_FALSE(findSnap(document, {5, 0}, 1.0, tangent, Vec2{20, 0}).has_value());
}

TEST(SplineQuerySnap, FindSnapOnAnOpenSpline) {
    Document document = Document::newDrawing();
    document.add(parabola());
    SnapModes ends = noSnap();
    ends.endpoint = true;
    EXPECT_EQ(findSnap(document, {0.1, 0.1}, 0.5, ends), (SnapPoint{{0, 0}, SnapKind::Endpoint}));
    SnapModes middle = noSnap();
    middle.midpoint = true;
    const std::optional<SnapPoint> mid = findSnap(document, {5, 5.2}, 0.5, middle);
    ASSERT_TRUE(mid.has_value());
    EXPECT_EQ(mid.value_or(SnapPoint{}).kind, SnapKind::Midpoint);
    expectNear(mid.value_or(SnapPoint{}).point, {5, 5});
    SnapModes feet = noSnap();
    feet.perpendicular = true;
    const std::optional<SnapPoint> foot = findSnap(document, {5.1, 5}, 0.5, feet, Vec2{5, 10});
    ASSERT_TRUE(foot.has_value());
    EXPECT_EQ(foot.value_or(SnapPoint{}).kind, SnapKind::Perpendicular);
    expectNear(foot.value_or(SnapPoint{}).point, {5, 5});
    SnapModes tangent = noSnap();
    tangent.tangent = true;
    const std::optional<SnapPoint> touch =
        findSnap(document, {5 + kRoot, 2.6}, 0.5, tangent, Vec2{5, 7.5});
    ASSERT_TRUE(touch.has_value());
    EXPECT_EQ(touch.value_or(SnapPoint{}).kind, SnapKind::Tangent);
    expectNear(touch.value_or(SnapPoint{}).point, {5 + kRoot, 2.5});
    SnapModes near = noSnap();
    near.nearest = true;
    const std::optional<SnapPoint> nearest = findSnap(document, {5, 5.3}, 0.5, near);
    ASSERT_TRUE(nearest.has_value());
    EXPECT_EQ(nearest.value_or(SnapPoint{}).kind, SnapKind::Nearest);
    expectNear(nearest.value_or(SnapPoint{}).point, {5, 5});
}

TEST(SplineQuerySnap, FindSnapOnAClosedSpline) {
    Document document = Document::newDrawing();
    document.add(nurbsCircle());
    SnapModes ends = noSnap();
    ends.endpoint = true;
    EXPECT_FALSE(findSnap(document, {10, 0.1}, 0.5, ends).has_value());
    SnapModes middle = noSnap();
    middle.midpoint = true;
    const std::optional<SnapPoint> mid = findSnap(document, {-10.1, 0}, 0.5, middle);
    ASSERT_TRUE(mid.has_value());
    expectNear(mid.value_or(SnapPoint{}).point, {-10, 0});
    SnapModes feet = noSnap();
    feet.perpendicular = true;
    const std::optional<SnapPoint> foot = findSnap(document, {-10.1, 0}, 0.5, feet, Vec2{20, 0});
    ASSERT_TRUE(foot.has_value());
    EXPECT_EQ(foot.value_or(SnapPoint{}).kind, SnapKind::Perpendicular);
    expectNear(foot.value_or(SnapPoint{}).point, {-10, 0});
    SnapModes tangent = noSnap();
    tangent.tangent = true;
    const std::optional<SnapPoint> touch = findSnap(document, {5, 8.7}, 0.5, tangent, Vec2{20, 0});
    ASSERT_TRUE(touch.has_value());
    EXPECT_EQ(touch.value_or(SnapPoint{}).kind, SnapKind::Tangent);
    expectNear(touch.value_or(SnapPoint{}).point, {5, 5 * std::numbers::sqrt3});
    SnapModes near = noSnap();
    near.nearest = true;
    const std::optional<SnapPoint> nearest = findSnap(document, {6.1, 8.1}, 0.5, near);
    ASSERT_TRUE(nearest.has_value());
    EXPECT_EQ(nearest.value_or(SnapPoint{}).kind, SnapKind::Nearest);
    EXPECT_NEAR((nearest.value_or(SnapPoint{}).point).length(), 10.0, kBuilt);
}

TEST(SplineQuerySnap, IntersectionWithALine) {
    Document document = Document::newDrawing();
    document.add(parabola());
    document.add(Line{{-5, 2.5}, {15, 2.5}});
    SnapModes onlyIntersection = noSnap();
    onlyIntersection.intersection = true;
    const std::optional<SnapPoint> snap =
        findSnap(document, {5 + kRoot, 2.6}, 0.5, onlyIntersection);
    ASSERT_TRUE(snap.has_value());
    EXPECT_EQ(snap.value_or(SnapPoint{}).kind, SnapKind::Intersection);
    expectNear(snap.value_or(SnapPoint{}).point, {5 + kRoot, 2.5});
}

// --- intersect --------------------------------------------------------------

TEST(SplineQueryIntersect, ALineCrossesTwiceAlongTheSpline) {
    const Intersections found =
        intersect(parabola(), Extension::None, Line{{-5, 2.5}, {15, 2.5}}, Extension::None);
    EXPECT_TRUE(found.complete);
    EXPECT_TRUE(found.shared.empty());
    ASSERT_EQ(found.crossings.size(), 2U);
    expectNear(found.crossings[0].point, {5 - kRoot, 2.5});
    expectNear(found.crossings[1].point, {5 + kRoot, 2.5});
    for (const Crossing& crossing : found.crossings) {
        EXPECT_EQ(crossing.contact, Contact::Crossing);
        EXPECT_EQ(crossing.onA.location, Location::Inside);
        EXPECT_EQ(crossing.onA.station, 0.0);
        EXPECT_EQ(crossing.onB.location, Location::Inside);
        EXPECT_EQ(crossing.onB.parameter, 0.0);
    }
    EXPECT_NEAR(found.crossings[0].onA.parameter, (5 - kRoot) / 10, kBuilt);
    EXPECT_NEAR(found.crossings[1].onA.parameter, (5 + kRoot) / 10, kBuilt);
}

// The circle of radius 3 on the top (5, 5) meets y = 5 - u²/5 (u = x - 5)
// where s = u² solves s² + 25 s - 225 = 0. A tangency is in the band of
// any_curve.hpp, where the answer is free: the cases cross.
const double kSquare = (std::sqrt(1525.0) - 25.0) / 2.0;
const double kHalfChord = std::sqrt(kSquare);
const double kChordY = 5.0 - kSquare / 5.0;

TEST(SplineQueryIntersect, AnArcCrossesOnce) {
    // The arc from 270° to 340° holds only the right point, at about 332°.
    const Arc arc{{5, 5}, 3, degreesToRadians(270.0), degreesToRadians(340.0)};
    const Intersections found = intersect(parabola(), Extension::None, arc, Extension::None);
    EXPECT_TRUE(found.complete);
    ASSERT_EQ(found.crossings.size(), 1U);
    EXPECT_EQ(found.crossings[0].contact, Contact::Crossing);
    expectNear(found.crossings[0].point, {5 + kHalfChord, kChordY});
    EXPECT_EQ(found.crossings[0].onB.location, Location::Inside);
}

TEST(SplineQueryIntersect, ACircleCrossesTwice) {
    const Intersections found =
        intersect(parabola(), Extension::None, Circle{{5, 5}, 3}, Extension::None);
    EXPECT_TRUE(found.complete);
    ASSERT_EQ(found.crossings.size(), 2U);
    expectNear(found.crossings[0].point, {5 - kHalfChord, kChordY});
    expectNear(found.crossings[1].point, {5 + kHalfChord, kChordY});
    for (const Crossing& crossing : found.crossings) {
        EXPECT_EQ(crossing.contact, Contact::Crossing);
    }
}

TEST(SplineQueryIntersect, AnEllipse) {
    // ((x - 5)/6)² + (y/3)² = 1 with u = x - 5, y = 5 - u²/5:
    // 4 u⁴ - 175 u² + 1600 = 0; the root u² = (175 - sqrt(5025))/8 is on the
    // spline, the other falls beyond its ends.
    const Ellipse ellipse{{5, 0}, {6, 0}, 0.5, 0.0, kTwoPi};
    const Intersections found = intersect(parabola(), Extension::None, ellipse, Extension::None);
    EXPECT_TRUE(found.complete);
    ASSERT_EQ(found.crossings.size(), 2U);
    const double u = std::sqrt((175.0 - std::sqrt(5025.0)) / 8.0);
    expectNear(found.crossings[0].point, {5 - u, 5 - u * u / 5});
    expectNear(found.crossings[1].point, {5 + u, 5 - u * u / 5});
    for (const Crossing& crossing : found.crossings) {
        EXPECT_EQ(crossing.contact, Contact::Crossing);
        EXPECT_EQ(crossing.onB.station, 0.0);
    }
}

TEST(SplineQueryIntersect, AVertexOnTheSplineOnceOnTheFollowingPiece) {
    // Both pieces meet y = 2x - x²/5 only at their common vertex, the top.
    const Polyline vee = polyline({{2, 8}, {5, 5}, {8, 8}});
    const Intersections found = intersect(parabola(), Extension::None, vee, Extension::None);
    EXPECT_TRUE(found.complete);
    ASSERT_EQ(found.crossings.size(), 1U);
    expectNear(found.crossings[0].point, {5, 5});
    EXPECT_EQ(found.crossings[0].onB.segment, 1U);
    EXPECT_EQ(found.crossings[0].onB.location, Location::AtStart);
    // The same with the polyline as A.
    const Intersections asA = intersect(vee, Extension::None, parabola(), Extension::None);
    ASSERT_EQ(asA.crossings.size(), 1U);
    EXPECT_EQ(asA.crossings[0].onA.segment, 1U);
    EXPECT_EQ(asA.crossings[0].onA.location, Location::AtStart);
}

TEST(SplineQueryIntersect, TwoPassagesOnDifferentPiecesStayDistinct) {
    // Piece 0, x = 5, and piece 3, y = 1.5 x - 2.5, both pass through the
    // top (5, 5) inside them; pieces 1 and 2 miss the spline.
    const Polyline path = polyline({{5, 0}, {5, 10}, {7, 10}, {7, 8}, {3, 2}});
    const Intersections found = intersect(parabola(), Extension::None, path, Extension::None);
    EXPECT_TRUE(found.complete);
    ASSERT_EQ(found.crossings.size(), 2U);
    expectNear(found.crossings[0].point, {5, 5});
    expectNear(found.crossings[1].point, {5, 5});
    EXPECT_EQ(found.crossings[0].onB.segment, 0U);
    EXPECT_EQ(found.crossings[0].onB.location, Location::Inside);
    EXPECT_EQ(found.crossings[1].onB.segment, 3U);
    EXPECT_EQ(found.crossings[1].onB.location, Location::Inside);
}

TEST(SplineQueryIntersect, TwoSplines) {
    const Intersections found =
        intersect(parabola(), Extension::None, mirroredParabola(), Extension::None);
    EXPECT_TRUE(found.complete);
    EXPECT_TRUE(found.shared.empty());
    ASSERT_EQ(found.crossings.size(), 2U);
    expectNear(found.crossings[0].point, {5 - kRoot, 2.5});
    expectNear(found.crossings[1].point, {5 + kRoot, 2.5});
    for (const Crossing& crossing : found.crossings) {
        EXPECT_EQ(crossing.contact, Contact::Crossing);
        EXPECT_NEAR(crossing.onA.parameter, crossing.onB.parameter, kBuilt);
    }
}

TEST(SplineQueryIntersect, SwappingTheArgumentsDoesNotReverseTheList) {
    // The line runs in the same direction as the spline: as A it gives the
    // points in the same order, with the positions swapped.
    const Line line{{-5, 2.5}, {15, 2.5}};
    const Polyline path = polyline({{5, 0}, {5, 10}, {7, 10}, {7, 8}, {3, 2}});
    for (const Entity& other : {Entity{line}, Entity{path}, Entity{mirroredParabola()}}) {
        const Intersections asA = intersect(parabola(), Extension::None, other, Extension::None);
        const Intersections asB = intersect(other, Extension::None, parabola(), Extension::None);
        EXPECT_EQ(asB.complete, asA.complete);
        ASSERT_EQ(asB.crossings.size(), asA.crossings.size());
        for (std::size_t i = 0; i < asA.crossings.size(); ++i) {
            EXPECT_EQ(asB.crossings[i].point, asA.crossings[i].point);
            EXPECT_EQ(asB.crossings[i].contact, asA.crossings[i].contact);
            EXPECT_EQ(asB.crossings[i].onA, asA.crossings[i].onB);
            EXPECT_EQ(asB.crossings[i].onB, asA.crossings[i].onA);
        }
    }
    // A line running the other way: along it the second point comes first.
    const Line back{{15, 2.5}, {-5, 2.5}};
    const Intersections asB = intersect(back, Extension::None, parabola(), Extension::None);
    ASSERT_EQ(asB.crossings.size(), 2U);
    expectNear(asB.crossings[0].point, {5 + kRoot, 2.5});
    expectNear(asB.crossings[1].point, {5 - kRoot, 2.5});
}

TEST(SplineQueryIntersect, ExtendedFollowsTheRayAtTheEnd) {
    // The curve arrives at (10, 0) along (1, -2): the ray meets x = 12 at
    // (12, -4).
    const Line vertical{{12, -10}, {12, 0}};
    const Intersections none = intersect(parabola(), Extension::None, vertical, Extension::None);
    EXPECT_TRUE(none.complete);
    EXPECT_TRUE(none.crossings.empty());
    const Intersections found =
        intersect(parabola(), Extension::Extended, vertical, Extension::None);
    EXPECT_TRUE(found.complete);
    ASSERT_EQ(found.crossings.size(), 1U);
    expectNear(found.crossings[0].point, {12, -4});
    EXPECT_EQ(found.crossings[0].onA.location, Location::AfterEnd);
    EXPECT_GT(found.crossings[0].onA.parameter, 1.0);
}

// --- two splines with a stretch in common (PT18, point 5) -------------------
//
// intersect() of any_curve.hpp ends on these since solid-space#470 (PS18),
// the commit of the submodule of PT18
// (docs/tappe/0.8.2/PT18-trim-extend.md, point 5).

/// parabola() with its control points in the reverse order: the same points,
/// run from (10, 0) to (0, 0).
Spline reversedParabola() {
    Spline spline = parabola();
    std::ranges::reverse(spline.controlPoints);
    return spline;
}

/// A straight spline from (5, 0) to (15, 0): it shares [5, 10] with
/// straight().
Spline shiftedStraight() {
    Spline spline = straight();
    for (Vec2& point : spline.controlPoints) {
        point.x += 5.0;
    }
    return spline;
}

TEST(SplineQueryOverlap, TwoEqualOpenSplinesShareTheirWholeCurve) {
    const Intersections found = intersect(parabola(), Extension::None, parabola(), Extension::None);
    EXPECT_TRUE(found.complete);
    EXPECT_TRUE(found.crossings.empty());
    ASSERT_EQ(found.shared.size(), 1U);
    const SharedStretch& stretch = found.shared[0];
    // An open curve: a stretch with ends, not a carrier without them.
    EXPECT_FALSE(stretch.whole);
    expectNear(stretch.from, {0, 0});
    expectNear(stretch.to, {10, 0});
}

TEST(SplineQueryOverlap, TwoEqualClosedSplinesShareTheWholeCurve) {
    const Intersections found =
        intersect(nurbsCircle(), Extension::None, nurbsCircle(), Extension::None);
    EXPECT_TRUE(found.complete);
    EXPECT_TRUE(found.crossings.empty());
    ASSERT_EQ(found.shared.size(), 1U);
    EXPECT_TRUE(found.shared[0].whole);
}

TEST(SplineQueryOverlap, ASplineAndItsReversedCopy) {
    const Intersections found =
        intersect(parabola(), Extension::None, reversedParabola(), Extension::None);
    EXPECT_TRUE(found.complete);
    EXPECT_TRUE(found.crossings.empty());
    ASSERT_EQ(found.shared.size(), 1U);
    EXPECT_FALSE(found.shared[0].whole);
    // In the direction of A, the first input.
    expectNear(found.shared[0].from, {0, 0});
    expectNear(found.shared[0].to, {10, 0});
}

TEST(SplineQueryOverlap, TwoStraightSplinesShareAPart) {
    const Intersections found =
        intersect(straight(), Extension::None, shiftedStraight(), Extension::None);
    EXPECT_TRUE(found.complete);
    EXPECT_TRUE(found.crossings.empty());
    ASSERT_EQ(found.shared.size(), 1U);
    const SharedStretch& stretch = found.shared[0];
    EXPECT_FALSE(stretch.whole);
    expectNear(stretch.from, {5, 0});
    expectNear(stretch.to, {10, 0});
}

TEST(SplineQueryOverlap, TheIntersectionSnapAnswersNearTwoOverlappingSplines) {
    Document document = Document::newDrawing();
    document.add(parabola());
    document.add(parabola());
    document.add(Line{{-5, 2.5}, {15, 2.5}});
    SnapModes onlyIntersection = noSnap();
    onlyIntersection.intersection = true;
    // The shared stretch gives no point: near its top, nothing.
    EXPECT_FALSE(findSnap(document, {5, 5.1}, 0.5, onlyIntersection).has_value());
    // The line still crosses both.
    const std::optional<SnapPoint> snap =
        findSnap(document, {5 + kRoot, 2.6}, 0.5, onlyIntersection);
    ASSERT_TRUE(snap.has_value());
    EXPECT_EQ(snap.value_or(SnapPoint{}).kind, SnapKind::Intersection);
    expectNear(snap.value_or(SnapPoint{}).point, {5 + kRoot, 2.5});
}

// --- pickEntity and selectInRectangle ---------------------------------------

TEST(SplineQueryDocument, AClickAWindowAndACrossingPickASpline) {
    Document document = Document::newDrawing();
    const EntityId id = document.add(parabola());
    EXPECT_EQ(pickEntity(document, {5, 5.05}, 0.1), id);
    EXPECT_FALSE(pickEntity(document, {5, 5.2}, 0.1).has_value());
    // The control point is not on the curve.
    EXPECT_FALSE(pickEntity(document, {5, 10}, 1.0).has_value());

    const BBox across{{4, 4}, {6, 6}};
    EXPECT_TRUE(selectInRectangle(document, across, RectangleMode::Window).empty());
    EXPECT_EQ(selectInRectangle(document, across, RectangleMode::Crossing),
              (std::vector<EntityId>{id}));
    EXPECT_EQ(selectInRectangle(document, BBox{{-1, -1}, {11, 6}}, RectangleMode::Window),
              (std::vector<EntityId>{id}));
    EXPECT_TRUE(
        selectInRectangle(document, BBox{{4, 6}, {6, 10}}, RectangleMode::Crossing).empty());
}

TEST(SplineQueryDocument, AnInsertPicksThroughItsSpline) {
    Document document = Document::newDrawing();
    BlockDefinition definition{"Bow"};
    EntityRecord member{EntityId{}, Entity{parabola()}};
    member.properties.layer = document.layerZero();
    member.properties.linetype = document.byLayerLinetype();
    definition.entities.push_back(member);
    document.replaceBlock("Bow", definition);
    Insert insert;
    insert.block = "Bow";
    insert.insertion = {100, 0};
    insert.scaleX = 2.0;
    insert.scaleY = 2.0;
    // The spline becomes y = 2x' - x'²/5 scaled by 2 from (100, 0): its top
    // at (110, 10), its control point at (110, 20).
    const EntityId id = document.add(insert);

    EXPECT_EQ(pickEntity(document, {110, 10.05}, 0.1), id);
    EXPECT_FALSE(pickEntity(document, {110, 20}, 1.0).has_value());

    const BBox across{{108, 9}, {112, 11}};
    EXPECT_TRUE(selectInRectangle(document, across, RectangleMode::Window).empty());
    EXPECT_EQ(selectInRectangle(document, across, RectangleMode::Crossing),
              (std::vector<EntityId>{id}));
    EXPECT_EQ(selectInRectangle(document, BBox{{99, -1}, {121, 11}}, RectangleMode::Window),
              (std::vector<EntityId>{id}));
    EXPECT_TRUE(
        selectInRectangle(document, BBox{{108, 12}, {112, 20}}, RectangleMode::Crossing).empty());
}

}  // namespace
}  // namespace tg::core
