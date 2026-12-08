// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/fillet.hpp"

#include "tg/core/ellipse.hpp"
#include "tg/core/math.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/text.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <numbers>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

// Points and arcs that solid-space constructs are rounded within 2^-48 and
// 2^-46 of the magnitude (solid_space/geom2d/tangency.hpp): for these small
// drawings 1e-9 is far above that error and far below any distance that
// matters. Angles are compared in radians with the same bound.
constexpr double kBuilt = 1e-9;

const ToleranceRule kMillimetres{4};

/// tan(pi / 8): the bulge of a quarter turn counter-clockwise.
const double kQuarter = std::tan(std::numbers::pi / 8.0);

Entity line(Vec2 start, Vec2 end) {
    return Line{start, end};
}

/// An ARC from `startDegrees` to `endDegrees`, counter-clockwise.
Arc arcOf(Vec2 center, double radius, double startDegrees, double endDegrees) {
    return Arc{center, radius, normalizeAngle(degreesToRadians(startDegrees)),
               normalizeAngle(degreesToRadians(endDegrees))};
}

struct V {
    double x{0.0};
    double y{0.0};
    double bulge{0.0};
    double startWidth{0.0};
    double endWidth{0.0};
};

Polyline polyline(std::initializer_list<V> vertices, bool closed = false) {
    std::vector<PolylineVertex> list;
    for (const V& vertex : vertices) {
        list.push_back(PolylineVertex{Vec2{vertex.x, vertex.y}, vertex.bulge, vertex.startWidth,
                                      vertex.endWidth});
    }
    return Polyline{std::move(list), closed};
}

void expectPoint(const Vec2& actual, const Vec2& expected) {
    EXPECT_NEAR(actual.x, expected.x, kBuilt);
    EXPECT_NEAR(actual.y, expected.y, kBuilt);
}

void expectLine(const std::optional<Entity>& actual, const Vec2& start, const Vec2& end) {
    if (!actual) {
        ADD_FAILURE() << "no line";
        return;
    }
    const auto* got = std::get_if<Line>(&*actual);
    ASSERT_NE(got, nullptr);
    expectPoint(got->start, start);
    expectPoint(got->end, end);
}

/// The difference of two angles, as the shortest turn between them.
double angleGap(double a, double b) {
    return std::abs(std::remainder(a - b, kTwoPi));
}

void expectArc(const std::optional<Entity>& actual, const Arc& expected) {
    if (!actual) {
        ADD_FAILURE() << "no arc";
        return;
    }
    const auto* got = std::get_if<Arc>(&*actual);
    ASSERT_NE(got, nullptr);
    expectPoint(got->center, expected.center);
    EXPECT_NEAR(got->radius, expected.radius, kBuilt);
    EXPECT_LT(angleGap(got->startAngle, expected.startAngle), kBuilt);
    EXPECT_LT(angleGap(got->endAngle, expected.endAngle), kBuilt);
}

void expectVertices(const Polyline& actual, std::initializer_list<V> expected) {
    ASSERT_EQ(actual.vertexCount(), expected.size());
    std::size_t i = 0;
    for (const V& vertex : expected) {
        const PolylineVertex& got = actual.vertices()[i];
        expectPoint(got.position, {vertex.x, vertex.y});
        EXPECT_NEAR(got.bulge, vertex.bulge, kBuilt) << "vertex " << i;
        EXPECT_NEAR(got.startWidth, vertex.startWidth, kBuilt) << "vertex " << i;
        EXPECT_NEAR(got.endWidth, vertex.endWidth, kBuilt) << "vertex " << i;
        ++i;
    }
}

Polyline polylineOf(const std::optional<Entity>& entity) {
    if (!entity) {
        ADD_FAILURE() << "no polyline";
        return {};
    }
    const auto* polyline = std::get_if<Polyline>(&*entity);
    if (polyline == nullptr) {
        ADD_FAILURE() << "not a polyline";
        return {};
    }
    return *polyline;
}

void expectCircle(const std::optional<Circle>& actual, const Vec2& center, double radius) {
    if (!actual) {
        ADD_FAILURE() << "no circle";
        return;
    }
    expectPoint(actual->center, center);
    EXPECT_EQ(actual->radius, radius);
}

// --- fillet: two entities ---

TEST(Fillet, KeepsThePartThatContinuesTheArc) {
    // B2 of #367: the picks lie on the parts that do not continue the arc.
    const Entity first = line({0, 0}, {30, 0});
    const Entity second = line({0, 0}, {0, 30});
    const CornerResult result = fillet(first, {5, 0}, second, {0, 5}, 10.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectLine(result.first, {10, 0}, {30, 0});
    expectLine(result.second, {0, 10}, {0, 30});
    expectArc(result.added, arcOf({10, 10}, 10, 180, 270));
}

TEST(Fillet, TheSameStretchesWithReversedOrSwappedCurves) {
    const Entity first = line({30, 0}, {0, 0});
    const Entity second = line({0, 30}, {0, 0});
    const CornerResult reversed = fillet(first, {5, 0}, second, {0, 5}, 10.0, true, kMillimetres);
    ASSERT_EQ(reversed.outcome, CornerOutcome::Done);
    expectLine(reversed.first, {30, 0}, {10, 0});
    expectLine(reversed.second, {0, 30}, {0, 10});
    expectArc(reversed.added, arcOf({10, 10}, 10, 180, 270));

    const CornerResult swapped = fillet(line({0, 0}, {0, 30}), {0, 5}, line({0, 0}, {30, 0}),
                                        {5, 0}, 10.0, true, kMillimetres);
    ASSERT_EQ(swapped.outcome, CornerOutcome::Done);
    expectLine(swapped.first, {0, 10}, {0, 30});
    expectLine(swapped.second, {10, 0}, {30, 0});
    expectArc(swapped.added, arcOf({10, 10}, 10, 180, 270));
}

TEST(Fillet, ExtendsTheStartOfAnArcBackwards) {
    // Case e of autocad-raccordi.dxf: the arc is extended from its start, to
    // about 351.15 degrees, and keeps its end at 180 degrees.
    const Entity arc = arcOf({230, 0}, 10, 0, 180);
    const Entity bottom = line({215, -5}, {250, -5});
    const CornerResult result =
        fillet(arc, {238.6603, 5}, bottom, {245, -5}, 3.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    // The fillet circle touches the circle of the arc from outside: its centre
    // is at 13 from (230,0), on y = -2.
    const double cx = 230.0 + std::sqrt(169.0 - 4.0);
    const double angle = std::atan2(-2.0, cx - 230.0);
    expectArc(result.first, Arc{{230, 0}, 10, normalizeAngle(angle), kPi});
    expectLine(result.second, {cx, -5}, {250, -5});

    const CornerResult swapped =
        fillet(bottom, {245, -5}, arc, {238.6603, 5}, 3.0, true, kMillimetres);
    ASSERT_EQ(swapped.outcome, CornerOutcome::Done);
    expectArc(swapped.second, Arc{{230, 0}, 10, normalizeAngle(angle), kPi});
    expectLine(swapped.first, {cx, -5}, {250, -5});
}

TEST(Fillet, ExtendsTheEndOfAnArc) {
    // Case e mirrored about x = 230: the arc keeps its start at 0 degrees and
    // its end goes to about 188.85 degrees.
    const Entity arc = arcOf({230, 0}, 10, 0, 180);
    const CornerResult result =
        fillet(arc, {221.3397, 5}, line({210, -5}, {245, -5}), {215, -5}, 3.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    const double cx = 230.0 - std::sqrt(169.0 - 4.0);
    const double angle = std::atan2(-2.0, cx - 230.0);
    expectArc(result.first, Arc{{230, 0}, 10, 0, normalizeAngle(angle)});
    expectLine(result.second, {210, -5}, {cx, -5});
}

TEST(Fillet, RadiusTooLargeChangesNothing) {
    // The point of tangency on L1 is (10,0), past its end: keeping the part
    // that continues the arc would turn L1 back past (5,0).
    for (const bool trim : {true, false}) {
        for (const Entity& first : {line({2, 0}, {5, 0}), line({5, 0}, {2, 0})}) {
            const CornerResult result =
                fillet(first, {3, 0}, line({0, 0}, {0, 30}), {0, 20}, 10.0, trim, kMillimetres);
            EXPECT_EQ(result.outcome, CornerOutcome::RadiusTooLarge);
            EXPECT_FALSE(result.first || result.second || result.added);
        }
    }
}

TEST(Fillet, ExtendsALineToItsPointOfTangency) {
    const CornerResult result = fillet(line({15, 0}, {30, 0}), {20, 0}, line({0, 0}, {0, 30}),
                                       {0, 20}, 10.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectLine(result.first, {10, 0}, {30, 0});
    expectLine(result.second, {0, 10}, {0, 30});
}

TEST(Fillet, WithoutTrimTheEntitiesStay) {
    const Entity first = line({0, 0}, {30, 0});
    const Entity second = line({0, 0}, {0, 30});
    const CornerResult result = fillet(first, {20, 0}, second, {0, 20}, 10.0, false, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, first);
    EXPECT_EQ(result.second, second);
    expectArc(result.added, arcOf({10, 10}, 10, 180, 270));
}

TEST(Fillet, RadiusZeroGivesTheCorner) {
    // Case f of autocad-raccordi.dxf.
    const CornerResult result = fillet(line({300, -10}, {300, 20}), {300, 10},
                                       line({290, 0}, {330, 0}), {320, 0}, 0.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectLine(result.first, {300, 0}, {300, 20});
    expectLine(result.second, {300, 0}, {330, 0});
    EXPECT_FALSE(result.added);
}

TEST(Fillet, ParallelLinesGiveTheSemicircle) {
    // Case c of autocad-raccordi.dxf: radius 10 whatever the radius asked.
    const Entity first = line({100, 0}, {130, 0});
    const Entity second = line({100, 20}, {130, 20});
    const CornerResult result = fillet(first, {120, 0}, second, {120, 20}, 5.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, first);
    EXPECT_EQ(result.second, second);
    expectArc(result.added, arcOf({130, 10}, 10, 270, 90));
}

TEST(Fillet, ACircleIsNeverCut) {
    // Case d of autocad-raccordi.dxf.
    const Entity circle = Circle{{170, 10}, 10};
    const CornerResult result =
        fillet(circle, {170, 0}, line({150, -5}, {200, -5}), {185, -5}, 3.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, circle);
    expectLine(result.second, {175, -5}, {200, -5});
    expectArc(result.added, arcOf({175, -2}, 3, 112.61986494804044, 270));
}

TEST(Fillet, AnArcReadAsItsWholeCircleIsNeverCut) {
    // R492-4 of #492: from 1 rad to the double before 1 the sweep of
    // docs/adr/0035, point 1, rounds to kFullTurn, and solid-space reads the
    // arc as its whole circle. Like a CIRCLE it stays as it is.
    const Entity whole = Arc{{170, 10}, 10, 1.0, std::nextafter(1.0, 0.0)};
    const CornerResult result =
        fillet(whole, {170, 0}, line({150, -5}, {200, -5}), {185, -5}, 3.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, whole);
    expectLine(result.second, {175, -5}, {200, -5});
    expectArc(result.added, arcOf({175, -2}, 3, 112.61986494804044, 270));
}

TEST(Fillet, EmptyKeptPartsEraseTheEntities) {
    // B14 of #464: both lines are consumed, only the arc remains.
    const CornerResult result =
        fillet(line({0, 0}, {1, 0}), {1, 0}, line({0, 0}, {0, 1}), {0, 1}, 1.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_FALSE(result.first);
    EXPECT_FALSE(result.second);
    expectArc(result.added, arcOf({1, 1}, 1, 180, 270));
}

TEST(Fillet, ADegenerateArcGivesTheCorner) {
    // An arc of radius 1e-9 mm is degenerate for the rule of millimetres
    // (docs/adr/0036, point 5): the result of radius 0.
    const Entity first = line({-10, 0}, {0, 0});
    const Entity second = line({0, 0}, {10, 1e-9});
    const CornerResult result =
        fillet(first, {-5, 0}, second, {5, 5e-10}, 1e-9, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, first);
    EXPECT_EQ(result.second, second);
    EXPECT_FALSE(result.added);
}

TEST(Fillet, OutcomesWithoutAFillet) {
    // No circle of radius 5 fits between them.
    EXPECT_EQ(fillet(Circle{{0, 0}, 10}, {0, 10}, line({-20, 40}, {20, 40}), {0, 40}, 5.0, true,
                     kMillimetres)
                  .outcome,
              CornerOutcome::None);
    // Concentric circles whose radii differ by 2 * radius.
    EXPECT_EQ(
        fillet(Circle{{0, 0}, 10}, {10, 0}, Circle{{0, 0}, 20}, {20, 0}, 5.0, true, kMillimetres)
            .outcome,
        CornerOutcome::InfinitelyMany);
    // The pick of the line lies exactly on the circle.
    EXPECT_EQ(fillet(Circle{{0, 0}, 10}, {0, -15}, line({-20, -10}, {20, -10}), {0, -10}, 5.0, true,
                     kMillimetres)
                  .outcome,
              CornerOutcome::AmbiguousPick);
    // A text, and a polyline with another entity.
    const Entity text = Text{};
    EXPECT_EQ(fillet(text, {0, 0}, line({0, 0}, {10, 0}), {5, 0}, 2.0, true, kMillimetres).outcome,
              CornerOutcome::NotAllowed);
    EXPECT_EQ(fillet(polyline({{0, 5}, {10, 5}}), {5, 5}, line({0, 0}, {10, 0}), {5, 0}, 2.0, true,
                     kMillimetres)
                  .outcome,
              CornerOutcome::NotAllowed);
}

TEST(Fillet, BeyondTheDomain) {
    // Slope 2^-52: the lines meet at x = -2^52, beyond solid-space's domain.
    const Entity low = line({0, 0}, {1, 0});
    const Entity high = line({0, 1}, {1, 1.0000000000000002});
    for (const double radius : {1.0, 0.0}) {
        EXPECT_EQ(fillet(low, {0.5, 0}, high, {0.5, 1}, radius, true, kMillimetres).outcome,
                  CornerOutcome::OutOfDomain)
            << "radius " << radius;
    }
    EXPECT_EQ(circleTangentTangentRadius(low, {0.5, 0}, high, {0.5, 1}, 1.0).outcome,
              CornerOutcome::OutOfDomain);
    // Two parallel lines far away (solid-space#137).
    const double far = 0x1p50;
    EXPECT_EQ(fillet(line({far, -far}, {0, 0}), {far, -far}, line({0, far}, {far, 0}), {0, far},
                     1.0, true, kMillimetres)
                  .outcome,
              CornerOutcome::OutOfDomain);
    // A radius beyond kMaxCoordinate is data beyond the domain.
    const Entity across = line({0, 0}, {10, 0});
    const Entity up = line({0, 0}, {0, 10});
    EXPECT_EQ(fillet(across, {5, 0}, up, {0, 5}, 2e15, true, kMillimetres).outcome,
              CornerOutcome::None);
    EXPECT_EQ(circleTangentTangentRadius(across, {5, 0}, up, {0, 5}, 2e15).outcome,
              CornerOutcome::None);
}

// --- fillet: ellipses and splines (docs/tappe/0.8.2/PT20-fillet.md) ---

/// The ellipse of semiaxes 10 and 5 around the origin, from `start` to `end`
/// in radians: the whole ellipse from 0 to 2 pi.
Ellipse ellipseFrom(double start, double end) {
    return Ellipse{{0, 0}, {10, 0}, 0.5, start, end};
}

/// A spline by control vertices, as SPLINE CV writes it (70 = 8).
Spline splineOf(int degree, std::vector<double> knots, std::vector<Vec2> controls) {
    Spline spline;
    spline.degree = degree;
    spline.knots = std::move(knots);
    spline.controlPoints = std::move(controls);
    return spline;
}

/// The segment from (0, 0) to (10, 0) as a spline of degree 1, and the same
/// with its direction reversed (the data of fillet/curve-limiti).
Spline straight() {
    return splineOf(1, {0, 0, 1, 1}, {{0, 0}, {10, 0}});
}

Spline reversedStraight() {
    return splineOf(1, {0, 0, 1, 1}, {{10, 0}, {0, 0}});
}

const Ellipse& ellipseIn(const std::optional<Entity>& entity) {
    static const Ellipse kNone{};
    if (!entity || !std::holds_alternative<Ellipse>(*entity)) {
        ADD_FAILURE() << "no ellipse";
        return kNone;
    }
    return std::get<Ellipse>(*entity);
}

const Spline& splineIn(const std::optional<Entity>& entity) {
    static const Spline kNone{};
    if (!entity || !std::holds_alternative<Spline>(*entity)) {
        ADD_FAILURE() << "no spline";
        return kNone;
    }
    return std::get<Spline>(*entity);
}

const Arc& arcIn(const std::optional<Entity>& entity) {
    static const Arc kNone{};
    if (!entity || !std::holds_alternative<Arc>(*entity)) {
        ADD_FAILURE() << "no arc";
        return kNone;
    }
    return std::get<Arc>(*entity);
}

void expectKnots(const Spline& spline, std::initializer_list<double> knots) {
    ASSERT_EQ(spline.knots.size(), knots.size());
    std::size_t i = 0;
    for (const double knot : knots) {
        EXPECT_NEAR(spline.knots[i], knot, kBuilt) << "knot " << i;
        ++i;
    }
}

void expectControls(const Spline& spline, std::initializer_list<Vec2> controls) {
    ASSERT_EQ(spline.controlPoints.size(), controls.size());
    std::size_t i = 0;
    for (const Vec2& control : controls) {
        expectPoint(spline.controlPoints[i], control);
        ++i;
    }
}

Vec2 startOf(const Arc& arc) {
    return arc.center + arc.radius * Vec2{std::cos(arc.startAngle), std::sin(arc.startAngle)};
}

Vec2 endOf(const Arc& arc) {
    return arc.center + arc.radius * Vec2{std::cos(arc.endAngle), std::sin(arc.endAngle)};
}

/// `point` lies on the ellipse of ellipseFrom() and the fillet arc touches
/// it there: on the circle of the arc, with the normal of the ellipse through
/// the centre of the arc. Independent of solid-space.
void expectTangentToTheEllipse(const Vec2& point, const Arc& arc) {
    EXPECT_NEAR(point.x * point.x / 100.0 + point.y * point.y / 25.0, 1.0, kBuilt);
    EXPECT_NEAR(distance(point, arc.center), arc.radius, kBuilt);
    const Vec2 normal{point.x / 100.0, point.y / 25.0};
    const Vec2 toCentre = arc.center - point;
    EXPECT_NEAR(normal.x * toCentre.y - normal.y * toCentre.x, 0.0, kBuilt);
}

TEST(FilletCurves, AWholeEllipseStaysWhole) {
    // The line y = 2 crosses the ellipse; the fillet of radius 1 lies outside
    // it, below the line, on the right. Like a circle, the whole ellipse is
    // never cut (F1 of autocad-curve-modifica-2).
    const Entity whole = ellipseFrom(0.0, kTwoPi);
    const CornerResult result =
        fillet(whole, {9, 0}, line({-20, 2}, {20, 2}), {15, 2}, 1.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, whole);
    const Arc& arc = arcIn(result.added);
    EXPECT_EQ(arc.radius, 1.0);
    EXPECT_NEAR(arc.center.y, 1.0, kBuilt);
    expectLine(result.second, {arc.center.x, 2}, {20, 2});
    expectPoint(startOf(arc), {arc.center.x, 2});
    expectTangentToTheEllipse(endOf(arc), arc);
}

TEST(FilletCurves, AnEllipticalArcAndALineFromBothSides) {
    // The upper half of the ellipse and the line y = 2: the fillet on the
    // right keeps the arc from its start, the one on the left up to its end
    // (F4 and F5 of autocad-curve-modifica-2), symmetric to each other.
    const Entity upper = ellipseFrom(0.0, kPi);
    const Entity across = line({-20, 2}, {20, 2});
    const CornerResult right = fillet(upper, {9.5, 1}, across, {15, 2}, 1.0, true, kMillimetres);
    ASSERT_EQ(right.outcome, CornerOutcome::Done);
    const Ellipse& rightArc = ellipseIn(right.first);
    EXPECT_EQ(rightArc.startParameter, 0.0);
    const Arc& rightFillet = arcIn(right.added);
    expectPoint(pointAt(rightArc, rightArc.endParameter), endOf(rightFillet));
    expectTangentToTheEllipse(endOf(rightFillet), rightFillet);
    expectLine(right.second, {rightFillet.center.x, 2}, {20, 2});

    const CornerResult left = fillet(upper, {-9.5, 1}, across, {-15, 2}, 1.0, true, kMillimetres);
    ASSERT_EQ(left.outcome, CornerOutcome::Done);
    const Ellipse& leftArc = ellipseIn(left.first);
    EXPECT_EQ(leftArc.endParameter, kPi);
    EXPECT_NEAR(leftArc.startParameter, kPi - rightArc.endParameter, kBuilt);
    const Arc& leftFillet = arcIn(left.added);
    expectPoint(pointAt(leftArc, leftArc.startParameter), startOf(leftFillet));
    expectTangentToTheEllipse(startOf(leftFillet), leftFillet);
    expectLine(left.second, {-20, 2}, {-rightFillet.center.x, 2});
}

TEST(FilletCurves, AnEllipticalArcExtendsAlongItsEllipse) {
    // The line x = 9 and the fillet below the ellipse: the point of tangency
    // is on the lower half, beyond the upper half arc (AfterEnd), which runs
    // its start backwards to reach it; the lower half arc, with the fillet
    // above, runs its end forward. The two are mirror images.
    const Entity upright = line({9, -10}, {9, 10});
    const CornerResult upper =
        fillet(ellipseFrom(0.0, kPi), {10, -1}, upright, {9, -6}, 1.0, true, kMillimetres);
    ASSERT_EQ(upper.outcome, CornerOutcome::Done);
    const Ellipse& upperArc = ellipseIn(upper.first);
    EXPECT_EQ(upperArc.endParameter, kPi);
    EXPECT_GT(upperArc.startParameter, 3.0 * kPi / 2.0);
    const Arc& upperFillet = arcIn(upper.added);
    expectPoint(pointAt(upperArc, upperArc.startParameter), startOf(upperFillet));
    expectTangentToTheEllipse(startOf(upperFillet), upperFillet);
    expectLine(upper.second, {9, -10}, {9, upperFillet.center.y});

    const CornerResult lower =
        fillet(ellipseFrom(kPi, kTwoPi), {10, 1}, upright, {9, 6}, 1.0, true, kMillimetres);
    ASSERT_EQ(lower.outcome, CornerOutcome::Done);
    const Ellipse& lowerArc = ellipseIn(lower.first);
    EXPECT_EQ(lowerArc.startParameter, kPi);
    EXPECT_NEAR(lowerArc.endParameter, kTwoPi - upperArc.startParameter, kBuilt);
    const Arc& lowerFillet = arcIn(lower.added);
    expectPoint(pointAt(lowerArc, lowerArc.endParameter), endOf(lowerFillet));
    expectTangentToTheEllipse(endOf(lowerFillet), lowerFillet);
    expectLine(lower.second, {9, -upperFillet.center.y}, {9, 10});
}

TEST(FilletCurves, AnEllipticalArcAndAnArc) {
    // The upper half of the ellipse and the left half of the circle of radius
    // 5 around (10, 0): the fillet circle touches that circle from outside.
    const Entity circleArc = arcOf({10, 0}, 5, 90, 270);
    const CornerResult result =
        fillet(ellipseFrom(0.0, kPi), {5, 4}, circleArc, {5, 0}, 1.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    const Arc& made = arcIn(result.added);
    EXPECT_NEAR(distance(made.center, {10, 0}), 6.0, kBuilt);
    const Ellipse& kept = ellipseIn(result.first);
    EXPECT_EQ(kept.endParameter, kPi);
    expectPoint(pointAt(kept, kept.startParameter), endOf(made));
    expectTangentToTheEllipse(endOf(made), made);
    const auto* arc = std::get_if<Arc>(&*result.second);
    ASSERT_NE(arc, nullptr);
    EXPECT_LT(angleGap(arc->endAngle, std::get<Arc>(circleArc).endAngle), kBuilt);
    expectPoint(startOf(*arc), startOf(made));
}

TEST(FilletCurves, ASplineAndALineLoseTheFitData) {
    // A straight spline by fit points (70 = 1064): cut, it keeps bit 1024 and
    // gets 256, without its fit data (70 = 1288, F4 of
    // autocad-curve-modifica).
    Spline byFit = straight();
    byFit.flags = kSplinePlanar | kSplineKnotsChord | kSplineFitMethod;
    byFit.fitPoints = {{0, 0}, {10, 0}};
    byFit.fitTolerance = 0.0;
    const CornerResult result =
        fillet(byFit, {8, 0}, line({0, 0}, {0, 10}), {0, 8}, 2.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    const Spline& kept = splineIn(result.first);
    EXPECT_EQ(kept.flags, 1288U);
    EXPECT_TRUE(kept.fitPoints.empty());
    EXPECT_FALSE(kept.fitTolerance);
    expectKnots(kept, {0.2, 0.2, 1, 1});
    expectControls(kept, {{2, 0}, {10, 0}});
    expectLine(result.second, {0, 2}, {0, 10});
    expectArc(result.added, arcOf({2, 2}, 2, 180, 270));
}

TEST(FilletCurves, AnEllipseAndASpline) {
    // The straight spline on y = 2 gives the fillet of the line y = 2
    // (AWholeEllipseStaysWhole); the ellipse stays whole.
    const Entity whole = ellipseFrom(0.0, kTwoPi);
    const Entity onTwo = splineOf(1, {0, 0, 1, 1}, {{0, 2}, {20, 2}});
    const CornerResult result = fillet(whole, {9, 0}, onTwo, {15, 2}, 1.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, whole);
    const Arc& arc = arcIn(result.added);
    EXPECT_NEAR(arc.center.y, 1.0, kBuilt);
    const Spline& kept = splineIn(result.second);
    expectKnots(kept, {arc.center.x / 20.0, arc.center.x / 20.0, 1, 1});
    expectControls(kept, {{arc.center.x, 2}, {20, 2}});
    expectTangentToTheEllipse(endOf(arc), arc);
}

TEST(FilletCurves, TwoSplines) {
    const Entity upward = splineOf(1, {0, 0, 1, 1}, {{0, 0}, {0, 10}});
    const CornerResult result = fillet(straight(), {8, 0}, upward, {0, 8}, 2.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectKnots(splineIn(result.first), {0.2, 0.2, 1, 1});
    expectControls(splineIn(result.first), {{2, 0}, {10, 0}});
    expectKnots(splineIn(result.second), {0.2, 0.2, 1, 1});
    expectControls(splineIn(result.second), {{0, 2}, {0, 10}});
    expectArc(result.added, arcOf({2, 2}, 2, 180, 270));
}

TEST(FilletCurves, ASplineAndAnArc) {
    // The fillet circle of radius 1 above the x axis touches the circle of
    // radius 5 around (10, 0) from outside: centre (10 - sqrt(35), 1).
    const double x = 10.0 - std::sqrt(35.0);
    const CornerResult result =
        fillet(straight(), {2, 0}, arcOf({10, 0}, 5, 90, 270), {5, 0.5}, 1.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectKnots(splineIn(result.first), {0, 0, x / 10.0, x / 10.0});
    expectControls(splineIn(result.first), {{0, 0}, {x, 0}});
    const Arc made = arcOf({x, 1}, 1, 270, 360 - radiansToDegrees(std::atan2(1.0, 10.0 - x)));
    expectArc(result.added, made);
    expectArc(result.second, Arc{{10, 0}, 5, degreesToRadians(90), std::atan2(1.0, x - 10.0)});
}

TEST(FilletCurves, RadiusZeroBetweenASplineAndALine) {
    // The corner (5, 0), each curve kept on the side of its pick, in either
    // order; no arc (F6 of autocad-curve-modifica-2).
    const Entity upright = line({5, -5}, {5, 5});
    const CornerResult result =
        fillet(straight(), {8, 0}, upright, {5, 3}, 0.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectKnots(splineIn(result.first), {0.5, 0.5, 1, 1});
    expectControls(splineIn(result.first), {{5, 0}, {10, 0}});
    expectLine(result.second, {5, 0}, {5, 5});
    EXPECT_FALSE(result.added);

    const CornerResult swapped =
        fillet(upright, {5, -3}, straight(), {2, 0}, 0.0, true, kMillimetres);
    ASSERT_EQ(swapped.outcome, CornerOutcome::Done);
    expectLine(swapped.first, {5, -5}, {5, 0});
    expectKnots(splineIn(swapped.second), {0, 0, 0.5, 0.5});
    expectControls(splineIn(swapped.second), {{0, 0}, {5, 0}});
    EXPECT_FALSE(swapped.added);
}

TEST(FilletCurves, TwoEllipsesAreRefusedWithoutSolidSpace) {
    // Whole or arcs, in either order, with or without trim (docs/adr/0060,
    // point 3; F3 of autocad-curve-modifica). The radius guard comes first.
    const Entity whole = ellipseFrom(0.0, kTwoPi);
    const Entity half = Ellipse{{15, 0}, {10, 0}, 0.5, 0.0, kPi};
    for (const bool trim : {true, false}) {
        EXPECT_EQ(fillet(whole, {0, 5}, half, {15, 5}, 1.0, trim, kMillimetres).outcome,
                  CornerOutcome::TwoEllipses);
        EXPECT_EQ(fillet(half, {15, 5}, whole, {0, 5}, 0.0, trim, kMillimetres).outcome,
                  CornerOutcome::TwoEllipses);
    }
    EXPECT_EQ(fillet(whole, {0, 5}, half, {15, 5}, 1125899906842625.0, true, kMillimetres).outcome,
              CornerOutcome::None);
}

TEST(FilletCurves, WithoutTrimOnlyTheArcIsAdded) {
    const Entity first = straight();
    const Entity second = line({0, 0}, {0, 10});
    const CornerResult result = fillet(first, {8, 0}, second, {0, 8}, 2.0, false, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, first);
    EXPECT_EQ(result.second, second);
    expectArc(result.added, arcOf({2, 2}, 2, 180, 270));
}

TEST(FilletCurves, AnAmbiguousPick) {
    // The pick of the spline is nearest its corner (4, 0), where the two
    // one-sided tangent lines give different sides of the line (#351): the
    // case raccordo-qualsiasi-spline-spigolo-lati-diversi of solid-space, as
    // in fillet/curve-esiti.
    const Entity cornered = splineOf(1, {0, 0, 1, 2, 2}, {{0, 0}, {4, 0}, {0, 2}});
    const Entity upright = line({5, -3}, {5, 3});
    EXPECT_EQ(fillet(cornered, {2, 0}, upright, {5, 0.3}, 1.0, true, kMillimetres).outcome,
              CornerOutcome::AmbiguousPick);
    EXPECT_EQ(fillet(upright, {5, 0.3}, cornered, {2, 0}, 1.0, false, kMillimetres).outcome,
              CornerOutcome::AmbiguousPick);
}

TEST(FilletCurves, ASplineThatSolidSpaceRefusesIsNotAllowed) {
    // Decision D12: an inner knot repeated degree + 1 times, and a spline
    // that is a single point.
    const Entity broken = splineOf(1, {0, 0, 1, 1, 2, 2}, {{0, 0}, {1, 0}, {2, 0}, {3, 0}});
    const Entity point = splineOf(1, {0, 0, 1, 1}, {{0, 0}, {0, 0}});
    const Entity upright = line({0, 0}, {0, 10});
    EXPECT_EQ(fillet(broken, {0, 0}, upright, {0, 8}, 1.0, true, kMillimetres).outcome,
              CornerOutcome::NotAllowed);
    EXPECT_EQ(fillet(upright, {0, 8}, broken, {0, 0}, 1.0, true, kMillimetres).outcome,
              CornerOutcome::NotAllowed);
    EXPECT_EQ(fillet(point, {0, 0}, upright, {0, 8}, 1.0, true, kMillimetres).outcome,
              CornerOutcome::NotAllowed);
}

TEST(FilletCurves, TheRadiusGuardIsNotTheRefusedConstruction) {
    // A radius beyond 2^50 is data beyond the domain: None, before the refusal
    // of a spline (docs/adr/0035, point 23).
    const Entity broken = splineOf(1, {0, 0, 1, 1, 2, 2}, {{0, 0}, {1, 0}, {2, 0}, {3, 0}});
    EXPECT_EQ(fillet(broken, {0, 0}, line({0, 0}, {0, 10}), {0, 8}, 1125899906842625.0, true,
                     kMillimetres)
                  .outcome,
              CornerOutcome::None);
    // Curves and radius within the domain, but the points of tangency and the
    // centre beyond 2^50: solid-space's outOfDomain on the radius.
    const double low = 1124899906842624.0;
    const double high = 1125899906842624.0;
    const Entity huge = splineOf(1, {0, 0, 1, 1}, {{low, low}, {high, low}});
    EXPECT_EQ(fillet(huge, {high, low}, line({low, low}, {low, high}), {low, high}, 2e12, true,
                     kMillimetres)
                  .outcome,
              CornerOutcome::OutOfDomain);
}

TEST(FilletCurves, EmptyAndDegenerateKeptPartsAtBothEnds) {
    // fillet/curve-limiti: with radius 10 the points of tangency are the far
    // ends of the curves, at the end of the spline or at its start when
    // reversed, and nothing is kept; with 9.9999999 the pieces left are
    // 1e-7 long, degenerate for millimetres. Only the arc remains.
    const Entity upright = line({0, 0}, {0, 10});
    for (const Entity& spline : {Entity{straight()}, Entity{reversedStraight()}}) {
        for (const double radius : {10.0, 9.9999999}) {
            const CornerResult result =
                fillet(spline, {8, 0}, upright, {0, 8}, radius, true, kMillimetres);
            ASSERT_EQ(result.outcome, CornerOutcome::Done) << "radius " << radius;
            EXPECT_FALSE(result.first);
            EXPECT_FALSE(result.second);
            expectArc(result.added, arcOf({radius, radius}, radius, 180, 270));
        }
    }
}

TEST(FilletCurves, ASplineExtendsAlongItsRaysAtBothEnds) {
    // fillet/curve-spline-semiretta-segmento (solid-space case
    // raccordo-qualsiasi-spline-semiretta-segmento): the point of tangency is
    // on the ray before the start (BeforeStart), or after the end of the
    // reversed spline (AfterEnd); the spline grows by a straight span.
    const Entity upright = line({-3, -10}, {-3, 10});
    const double y = -0.585786437626905;
    const CornerResult start = fillet(splineOf(2, {0, 0, 0, 1, 1, 1}, {{0, 0}, {4, 4}, {8, 0}}),
                                      {1, 0.875}, upright, {-3, 0}, 1.0, true, kMillimetres);
    ASSERT_EQ(start.outcome, CornerOutcome::Done);
    const double k = 0.1616116523516816;
    expectKnots(splineIn(start.first), {-k, -k, -k, 0, 0, 1, 1, 1});
    expectControls(splineIn(start.first), {{-1.292893218813453, -1.292893218813453},
                                           {-0.6464466094067263, -0.6464466094067263},
                                           {0, 0},
                                           {4, 4},
                                           {8, 0}});
    expectLine(start.second, {-3, y}, {-3, 10});
    expectArc(start.added, arcOf({-2, y}, 1, 180, 315));

    const CornerResult end = fillet(splineOf(2, {0, 0, 0, 1, 1, 1}, {{8, 0}, {4, 4}, {0, 0}}),
                                    {1, 0.875}, upright, {-3, 0}, 1.0, true, kMillimetres);
    ASSERT_EQ(end.outcome, CornerOutcome::Done);
    expectKnots(splineIn(end.first), {0, 0, 0, 1, 1, 1 + k, 1 + k, 1 + k});
    expectControls(splineIn(end.first), {{8, 0},
                                         {4, 4},
                                         {0, 0},
                                         {-0.646446609406726, -0.646446609406726},
                                         {-1.292893218813452, -1.292893218813452}});
    expectLine(end.second, {-3, y}, {-3, 10});
    expectArc(end.added, arcOf({-2, y}, 1, 180, 315));
}

TEST(FilletCurves, ASplineExtensionTheModelCannotHoldChangesNothing) {
    // The splines of ASplineExtendsAlongItsRaysAtBothEnds with knots that
    // reach 2^50: the new span would put a knot beyond it, a part that
    // solid-space does not give (NotRepresentable). On either ray, in either
    // order: None, and no entity changes; without trim the fillet is made.
    const double far = 0x1p50;
    const Entity upright = line({-3, -10}, {-3, 10});
    const Entity before = splineOf(2, {-far, -far, -far, 0, 0, 0}, {{0, 0}, {4, 4}, {8, 0}});
    const Entity after = splineOf(2, {0, 0, 0, far, far, far}, {{8, 0}, {4, 4}, {0, 0}});
    for (const Entity& spline : {before, after}) {
        const CornerResult result =
            fillet(spline, {1, 0.875}, upright, {-3, 0}, 1.0, true, kMillimetres);
        EXPECT_EQ(result.outcome, CornerOutcome::None);
        EXPECT_FALSE(result.first);
        EXPECT_FALSE(result.second);
        EXPECT_FALSE(result.added);
        EXPECT_EQ(fillet(upright, {-3, 0}, spline, {1, 0.875}, 1.0, true, kMillimetres).outcome,
                  CornerOutcome::None);
        const CornerResult kept =
            fillet(spline, {1, 0.875}, upright, {-3, 0}, 1.0, false, kMillimetres);
        ASSERT_EQ(kept.outcome, CornerOutcome::Done);
        EXPECT_EQ(kept.first, spline);
        EXPECT_EQ(kept.second, upright);
        expectArc(kept.added, arcOf({-2, -0.585786437626905}, 1, 180, 315));
    }
}

// --- fillet: two segments of one polyline ---

TEST(FilletSegments, TwoConsecutiveSegments) {
    const Polyline open = polyline({{0, 0}, {20, 0}, {20, 20}, {0, 20}});
    const CornerResult result = filletSegments(open, {10, 0}, {20, 10}, 5.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectVertices(polylineOf(result.first),
                   {{0, 0}, {15, 0, kQuarter}, {20, 5}, {20, 20}, {0, 20}});
    EXPECT_FALSE(result.second);
    EXPECT_FALSE(result.added);
    // The same corner with the picks swapped, within the errors of
    // solid-space (swapping the curves need not give the same bits).
    const CornerResult swapped = filletSegments(open, {20, 10}, {10, 0}, 5.0, true, kMillimetres);
    ASSERT_EQ(swapped.outcome, CornerOutcome::Done);
    expectVertices(polylineOf(swapped.first),
                   {{0, 0}, {15, 0, kQuarter}, {20, 5}, {20, 20}, {0, 20}});
}

TEST(FilletSegments, AcrossTheClosingSegment) {
    const Polyline square = polyline({{0, 0}, {40, 0}, {40, 40}, {0, 40}}, true);
    const CornerResult result = filletSegments(square, {0, 20}, {20, 0}, 5.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectVertices(polylineOf(result.first),
                   {{0, 5, kQuarter}, {5, 0}, {40, 0}, {40, 40}, {0, 40}});
    EXPECT_TRUE(polylineOf(result.first).isClosed());
}

TEST(FilletSegments, SegmentsThatAreNotConsecutiveOrCurved) {
    const Polyline open = polyline({{0, 0}, {20, 0}, {20, 20}, {0, 20}});
    EXPECT_EQ(filletSegments(open, {10, 0}, {10, 20}, 5.0, true, kMillimetres).outcome,
              CornerOutcome::NotAllowed);
    EXPECT_EQ(filletSegments(open, {10, 0}, {12, 0}, 5.0, true, kMillimetres).outcome,
              CornerOutcome::NotAllowed);
    // FILLET on the arcs of a polyline is left out (docs/adr/0035).
    const Polyline curved = polyline({{0, 0}, {20, 0, 0.5}, {20, 20}});
    EXPECT_EQ(filletSegments(curved, {10, 0}, {20, 10}, 5.0, true, kMillimetres).outcome,
              CornerOutcome::NotAllowed);
}

TEST(FilletSegments, WithoutTrimThePolylineStaysAndTheArcIsApart) {
    // B6 of #464, the case of the test by hand in AutoCAD.
    const Polyline corner = polyline({{0, 10}, {0, 0}, {10, 0}});
    const CornerResult result = filletSegments(corner, {0, 5}, {5, 0}, 1.0, false, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, Entity{corner});
    EXPECT_FALSE(result.second);
    expectArc(result.added, arcOf({1, 1}, 1, 180, 270));

    const CornerResult zero = filletSegments(corner, {0, 5}, {5, 0}, 0.0, false, kMillimetres);
    ASSERT_EQ(zero.outcome, CornerOutcome::Done);
    EXPECT_EQ(zero.first, Entity{corner});
    EXPECT_FALSE(zero.added);
}

TEST(FilletSegments, RadiusZeroKeepsTheVertex) {
    const Polyline corner = polyline({{0, 10}, {0, 0}, {10, 0}});
    const CornerResult result = filletSegments(corner, {0, 5}, {5, 0}, 0.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    EXPECT_EQ(result.first, Entity{corner});
}

TEST(FilletSegments, AHairpinBeyondTheDomain) {
    // The centre is at about 2e16 from the vertex.
    const Polyline hairpin = polyline({{10, 0}, {0, 0}, {10, 1e-15}});
    EXPECT_EQ(filletSegments(hairpin, {10, 0}, {10, 1e-15}, 1.0, true, kMillimetres).outcome,
              CornerOutcome::OutOfDomain);
    const PolylineCorners corners = filletPolyline(hairpin, 1.0, true, kMillimetres);
    EXPECT_EQ(corners.done, 0U);
    EXPECT_EQ(corners.tooShort, 1U);
    EXPECT_EQ(corners.polyline, hairpin);
}

TEST(FilletSegments, WidthsAreInterpolatedOnTheCutSegment) {
    const Polyline corner = polyline({{0, 10, 0, 1, 3}, {0, 0, 0, 2, 2}, {10, 0}});
    const CornerResult result = filletSegments(corner, {0, 8}, {8, 0}, 5.0, true, kMillimetres);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectVertices(polylineOf(result.first),
                   {{0, 10, 0, 1, 2}, {0, 5, kQuarter, 2, 2}, {5, 0, 0, 2, 2}, {10, 0}});
}

// --- fillet Polyline ---

TEST(FilletPolyline, ARectangle) {
    const Polyline square = polyline({{0, 0}, {40, 0}, {40, 40}, {0, 40}}, true);
    const PolylineCorners corners = filletPolyline(square, 5.0, true, kMillimetres);
    EXPECT_EQ(corners.done, 4U);
    EXPECT_EQ(corners.tooShort, 0U);
    EXPECT_TRUE(corners.added.empty());
    expectVertices(corners.polyline, {{0, 5, kQuarter},
                                      {5, 0},
                                      {35, 0, kQuarter},
                                      {40, 5},
                                      {40, 35, kQuarter},
                                      {35, 40},
                                      {5, 40, kQuarter},
                                      {0, 35}});
}

TEST(FilletPolyline, ASegmentConsumedWholeIsNotCreated) {
    // 20 by 10 with radius 5: the short sides are consumed by their two
    // fillets, and no point segment enters the polyline (docs/adr/0036).
    const Polyline slot = polyline({{0, 0}, {20, 0}, {20, 10}, {0, 10}}, true);
    const PolylineCorners corners = filletPolyline(slot, 5.0, true, kMillimetres);
    EXPECT_EQ(corners.done, 4U);
    EXPECT_EQ(corners.tooShort, 0U);
    expectVertices(corners.polyline, {{0, 5, kQuarter},
                                      {5, 0},
                                      {15, 0, kQuarter},
                                      {20, 5, kQuarter},
                                      {15, 10},
                                      {5, 10, kQuarter}});
}

TEST(FilletPolyline, SegmentsTooShort) {
    const Polyline step = polyline({{0, 0}, {20, 0}, {20, 2}, {40, 2}});
    const PolylineCorners corners = filletPolyline(step, 5.0, true, kMillimetres);
    EXPECT_EQ(corners.done, 0U);
    EXPECT_EQ(corners.tooShort, 2U);
    EXPECT_EQ(corners.polyline, step);
}

TEST(FilletPolyline, EachVertexOnThePolylineAsTheOthersLeftIt) {
    // B15 of #464.
    const Polyline cup = polyline({{0, 2}, {0, 0}, {1, 0}, {1, 2}});
    const PolylineCorners trimmed = filletPolyline(cup, 0.75, true, kMillimetres);
    EXPECT_EQ(trimmed.done, 1U);
    EXPECT_EQ(trimmed.tooShort, 1U);
    expectVertices(trimmed.polyline, {{0, 2}, {0, 0.75, kQuarter}, {0.75, 0}, {1, 0}, {1, 2}});

    // Without trim each vertex is judged on the original segments (B6).
    const PolylineCorners kept = filletPolyline(cup, 0.75, false, kMillimetres);
    EXPECT_EQ(kept.done, 2U);
    EXPECT_EQ(kept.tooShort, 0U);
    EXPECT_EQ(kept.polyline, cup);
    ASSERT_EQ(kept.added.size(), 2U);
    expectArc(kept.added[0], arcOf({0.75, 0.75}, 0.75, 180, 270));
    expectArc(kept.added[1], arcOf({0.25, 0.75}, 0.75, 270, 0));
}

TEST(FilletPolyline, ARectangleWithoutTrim) {
    const Polyline square = polyline({{0, 0}, {40, 0}, {40, 40}, {0, 40}}, true);
    const PolylineCorners corners = filletPolyline(square, 5.0, false, kMillimetres);
    EXPECT_EQ(corners.done, 4U);
    EXPECT_EQ(corners.polyline, square);
    ASSERT_EQ(corners.added.size(), 4U);
    // The visit starts from vertex 0, the closing vertex.
    expectArc(corners.added[0], arcOf({5, 5}, 5, 180, 270));
    expectArc(corners.added[1], arcOf({35, 5}, 5, 270, 0));
    expectArc(corners.added[2], arcOf({35, 35}, 5, 0, 90));
    expectArc(corners.added[3], arcOf({5, 35}, 5, 90, 180));
}

TEST(FilletPolyline, ACurvedSegmentLeavesItsVerticesAsTheyAre) {
    const Polyline curved = polyline({{0, 0}, {20, 0, 0.5}, {20, 20}, {0, 20}});
    const PolylineCorners corners = filletPolyline(curved, 2.0, true, kMillimetres);
    EXPECT_EQ(corners.done, 0U);
    EXPECT_EQ(corners.tooShort, 2U);
    EXPECT_EQ(corners.polyline, curved);
}

// --- CIRCLE Ttr ---

TEST(CircleTangentTangentRadius, BetweenTwoLinesAndACircleAndALine) {
    // Cases m and n of autocad-raccordi.dxf.
    const TangentCircleResult lines = circleTangentTangentRadius(
        line({0, 200}, {40, 200}), {10, 200}, line({0, 200}, {0, 240}), {0, 210}, 8.0);
    ASSERT_EQ(lines.outcome, CornerOutcome::Done);
    expectCircle(lines.circle, {8, 208}, 8.0);

    const TangentCircleResult mixed = circleTangentTangentRadius(
        Circle{{80, 220}, 10}, {74, 212}, line({60, 200}, {110, 200}), {90, 200}, 6.0);
    ASSERT_EQ(mixed.outcome, CornerOutcome::Done);
    expectCircle(mixed.circle, {80.0 + std::sqrt(60.0), 206}, 6.0);
}

TEST(CircleTangentTangentRadius, APolylineSegmentAndATextNotAllowed) {
    const Entity corner = polyline({{0, 240}, {0, 200}, {40, 200}});
    const TangentCircleResult result =
        circleTangentTangentRadius(corner, {10, 200}, corner, {0, 210}, 8.0);
    ASSERT_EQ(result.outcome, CornerOutcome::Done);
    expectCircle(result.circle, {8, 208}, 8.0);
    EXPECT_EQ(circleTangentTangentRadius(Text{}, {0, 0}, corner, {0, 210}, 8.0).outcome,
              CornerOutcome::NotAllowed);
}

TEST(CircleTangentTangentRadius, AnEllipseOrASplineNotAllowed) {
    // The contract has no circle tangent to two curves of any kind
    // (docs/tappe/0.8.2/PT20-fillet.md, "Che cosa resta fuori";
    // fillet/curve-limiti).
    const Entity upright = line({0, 0}, {0, 10});
    EXPECT_EQ(
        circleTangentTangentRadius(ellipseFrom(0.0, kTwoPi), {0, 5}, upright, {0, 8}, 1.0).outcome,
        CornerOutcome::NotAllowed);
    EXPECT_EQ(circleTangentTangentRadius(upright, {0, 8}, straight(), {8, 0}, 1.0).outcome,
              CornerOutcome::NotAllowed);
}

// --- Tangent points ---

TEST(TangentPoints, FromOutsideOnAndInsideACircle) {
    const Entity circle = Circle{{0, 0}, 5};
    const double y = 5.0 * std::sqrt(75.0) / 10.0;
    const std::vector<Vec2> outside = tangentPoints({10, 0}, circle);
    ASSERT_EQ(outside.size(), 2U);
    expectPoint(outside[0], {2.5, y});
    expectPoint(outside[1], {2.5, -y});
    EXPECT_EQ(tangentPoints({5, 0}, circle), (std::vector<Vec2>{{5, 0}}));
    EXPECT_TRUE(tangentPoints({2, 0}, circle).empty());
    EXPECT_TRUE(tangentPoints({5, 5}, line({0, 0}, {10, 0})).empty());
    // Only the points on an arc.
    const std::vector<Vec2> onArc = tangentPoints({10, 0}, Entity{arcOf({0, 0}, 5, 0, 90)});
    ASSERT_EQ(onArc.size(), 1U);
    expectPoint(onArc[0], {2.5, y});
}

TEST(TangentPoints, APolylineListsTheCommonVertexOnce) {
    // B7 of #464.
    const Entity halves = polyline({{0, 0, 1}, {2, 0, 1}, {4, 0}});
    const std::vector<Vec2> points = tangentPoints({2, 1}, halves);
    ASSERT_EQ(points.size(), 1U);
    expectPoint(points[0], {2, 0});
}

TEST(TangentPoints, ARefusedSegmentKeepsThePointsOfTheOthers) {
    // The last segment is curved and reaches beyond solid-space's domain.
    const Entity halves = polyline({{0, 0, 1}, {2, 0, 1}, {4, 0, 1}, {0x1p51, 0}});
    const std::vector<Vec2> points = tangentPoints({2, 1}, halves);
    ASSERT_FALSE(points.empty());
    expectPoint(points.front(), {2, 0});
}

}  // namespace
}  // namespace tg::core
