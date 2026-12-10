// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/offset.hpp"

#include "tg/core/ellipse.hpp"
#include "tg/core/math.hpp"
#include "tg/core/proximity.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace tg::core {
namespace {

// Points that solid-space constructs are rounded within 2^-48 of the
// magnitude, curves within 2^-46 (solid_space/geom2d/offset.hpp): for these
// small drawings 1e-12 is far above that error and far below any distance
// that matters.
constexpr double kBuilt = 1e-12;
// The same at coordinates of about 1e6 (docs/adr/0036, point 4): the curve
// error 2^-46 * 1e6 is about 1.4e-8.
constexpr double kBuilt1e6 = 2e-8;
// The bulge of a joint arc that turns a quarter clockwise: -tan(pi / 8).
const double kQuarterClockwise = -std::tan(std::numbers::pi / 8.0);

const ToleranceRule kMillimetres{4};

Entity line(Vec2 start, Vec2 end) {
    return Line{start, end};
}

Entity circle(Vec2 center, double radius) {
    return Circle{center, radius};
}

/// An ARC from `startDegrees` to `endDegrees`, counter-clockwise.
Entity arc(Vec2 center, double radius, double startDegrees, double endDegrees) {
    return Arc{center, radius, normalizeAngle(degreesToRadians(startDegrees)),
               normalizeAngle(degreesToRadians(endDegrees))};
}

/// A vertex as the tests write it: position, bulge and widths.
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

OffsetResult offset(const Entity& entity, double distance, Vec2 side) {
    return offsetEntity(entity, distance, side, kMillimetres);
}

/// The copy in `result`, which must be Done with an entity of type T; a
/// default T and a failure otherwise.
template <typename T>
T copyAs(const OffsetResult& result) {
    EXPECT_EQ(result.outcome, OffsetOutcome::Done);
    EXPECT_TRUE(result.entity.has_value());
    const Entity entity = result.entity.value_or(Entity{});
    const T* copy = std::get_if<T>(&entity);
    EXPECT_NE(copy, nullptr);
    return copy != nullptr ? *copy : T{};
}

void expectNear(Vec2 actual, Vec2 expected, double tolerance) {
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
}

/// The copy is a polyline with these vertices, open or closed as said.
void expectPolyline(const OffsetResult& result, std::initializer_list<V> vertices, bool closed,
                    double tolerance = kBuilt) {
    ASSERT_EQ(result.outcome, OffsetOutcome::Done);
    const auto copy = copyAs<Polyline>(result);
    EXPECT_EQ(copy.isClosed(), closed);
    ASSERT_EQ(copy.vertexCount(), vertices.size());
    std::size_t i = 0;
    for (const V& expected : vertices) {
        const PolylineVertex& actual = copy.vertices()[i];
        SCOPED_TRACE("vertex " + std::to_string(i));
        expectNear(actual.position, Vec2{expected.x, expected.y}, tolerance);
        EXPECT_NEAR(actual.bulge, expected.bulge, kBuilt);
        EXPECT_EQ(actual.startWidth, expected.startWidth);
        EXPECT_EQ(actual.endWidth, expected.endWidth);
        ++i;
    }
}

// ---------------------------------------------------------------------------
// Lines, circles and arcs (autocad-offset.dxf, cases a, b and c)

TEST(Offset, LineOnBothSides) {
    const Entity l = line({0, 0}, {20, 0});

    const OffsetResult left = offset(l, 5, {10, 10});
    ASSERT_EQ(left.outcome, OffsetOutcome::Done);
    const auto up = copyAs<Line>(left);
    expectNear(up.start, {0, 5}, kBuilt);
    expectNear(up.end, {20, 5}, kBuilt);

    const OffsetResult right = offset(l, 5, {10, -10});
    ASSERT_EQ(right.outcome, OffsetOutcome::Done);
    const auto down = copyAs<Line>(right);
    expectNear(down.start, {0, -5}, kBuilt);
    expectNear(down.end, {20, -5}, kBuilt);
}

TEST(Offset, CircleInsideAndOutside) {
    const Entity c = circle({50, 0}, 10);

    const OffsetResult inside = offset(c, 3, {50, 1});
    ASSERT_EQ(inside.outcome, OffsetOutcome::Done);
    const auto smaller = copyAs<Circle>(inside);
    EXPECT_EQ(smaller.center, (Vec2{50, 0}));
    EXPECT_NEAR(smaller.radius, 7, kBuilt);

    const OffsetResult outside = offset(c, 3, {50, 20});
    ASSERT_EQ(outside.outcome, OffsetOutcome::Done);
    EXPECT_NEAR(copyAs<Circle>(outside).radius, 13, kBuilt);
}

TEST(Offset, ArcKeepsItsAnglesBitForBit) {
    const Entity a = arc({100, 0}, 10, 0, 180);
    const Arc& source = std::get<Arc>(a);

    const OffsetResult inside = offset(a, 4, {100, 1});
    ASSERT_EQ(inside.outcome, OffsetOutcome::Done);
    const auto smaller = copyAs<Arc>(inside);
    EXPECT_EQ(smaller.center, source.center);
    EXPECT_NEAR(smaller.radius, 6, kBuilt);
    EXPECT_EQ(smaller.startAngle, source.startAngle);
    EXPECT_EQ(smaller.endAngle, source.endAngle);

    const OffsetResult outside = offset(a, 4, {100, 15});
    ASSERT_EQ(outside.outcome, OffsetOutcome::Done);
    const auto larger = copyAs<Arc>(outside);
    EXPECT_NEAR(larger.radius, 14, kBuilt);
    EXPECT_EQ(larger.startAngle, source.startAngle);
    EXPECT_EQ(larger.endAngle, source.endAngle);
}

TEST(Offset, ArcThroughZeroDegrees) {
    const Entity a = arc({0, 0}, 10, 300, 60);
    const OffsetResult inside = offset(a, 2, {0, 0});
    ASSERT_EQ(inside.outcome, OffsetOutcome::Done);
    const auto copy = copyAs<Arc>(inside);
    EXPECT_NEAR(copy.radius, 8, kBuilt);
    EXPECT_EQ(copy.startAngle, std::get<Arc>(a).startAngle);
    EXPECT_EQ(copy.endAngle, std::get<Arc>(a).endAngle);

    const OffsetResult outside = offset(a, 2, {20, 0});
    ASSERT_EQ(outside.outcome, OffsetOutcome::Done);
    EXPECT_NEAR(copyAs<Arc>(outside).radius, 12, kBuilt);
}

TEST(Offset, ArcAndCircleVanishAtTheirRadius) {
    EXPECT_EQ(offset(circle({50, 0}, 10), 10, {50, 0}).outcome, OffsetOutcome::Vanished);
    EXPECT_EQ(offset(circle({50, 0}, 10), 12, {50, 0}).outcome, OffsetOutcome::Vanished);
    EXPECT_EQ(offset(arc({100, 0}, 10, 0, 180), 10, {100, 5}).outcome, OffsetOutcome::Vanished);
    const OffsetResult vanished = offset(circle({50, 0}, 10), 10, {50, 0});
    EXPECT_FALSE(vanished.entity.has_value());
}

TEST(Offset, PointExactlyOnTheCurveGivesNoSide) {
    EXPECT_EQ(offset(line({0, 0}, {20, 0}), 5, {10, 0}).outcome, OffsetOutcome::NoSide);
    // On the extension of the line: still on the line.
    EXPECT_EQ(offset(line({0, 0}, {20, 0}), 5, {30, 0}).outcome, OffsetOutcome::NoSide);
    EXPECT_EQ(offset(circle({50, 0}, 10), 3, {60, 0}).outcome, OffsetOutcome::NoSide);
    EXPECT_EQ(offset(arc({100, 0}, 10, 0, 180), 4, {110, 0}).outcome, OffsetOutcome::NoSide);
    // On the circle of the arc, outside the arc itself.
    EXPECT_EQ(offset(arc({100, 0}, 10, 0, 180), 4, {100, -10}).outcome, OffsetOutcome::NoSide);
    const Polyline rectangle =
        polyline({{150, -25}, {250, -25}, {250, 25}, {150, 25}}, /*closed=*/true);
    EXPECT_EQ(offset(rectangle, 10, {200, -25}).outcome, OffsetOutcome::NoSide);
}

TEST(Offset, NoSideAtAllFails) {
    // Decision B5 of #464: a curve that is exactly a point has no side.
    const OffsetResult point = offset(line({0, 0}, {0, 0}), 1, {0, 1});
    EXPECT_EQ(point.outcome, OffsetOutcome::Failed);
    EXPECT_FALSE(point.entity.has_value());
    EXPECT_EQ(offset(Polyline{}, 1, {0, 1}).outcome, OffsetOutcome::Failed);
    EXPECT_EQ(offset(polyline({{3, 4}}), 1, {0, 1}).outcome, OffsetOutcome::Failed);
    EXPECT_EQ(offset(polyline({{3, 4}, {3, 4}}), 1, {0, 1}).outcome, OffsetOutcome::Failed);
}

TEST(Offset, DiagnosisOfOffsetCurveFails) {
    // The radius 2^50 + 1 is beyond solid-space's domain: offsetCurve gives a
    // diagnosis (outOfDomain, input 1), and the copy fails.
    constexpr double kRadius = 0x1p50;
    const OffsetResult beyond = offset(circle({0, 0}, kRadius), 1, {0.8 * kRadius, 0.8 * kRadius});
    EXPECT_EQ(beyond.outcome, OffsetOutcome::Failed);
    EXPECT_FALSE(beyond.entity.has_value());
}

// ---------------------------------------------------------------------------
// Polylines (autocad-offset.dxf, cases d-h; request Matleyx78/solid-space#22)

TEST(Offset, RectangleInsideAndOutside) {
    // Case d, request case 1.
    const Polyline rectangle =
        polyline({{150, -25}, {250, -25}, {250, 25}, {150, 25}}, /*closed=*/true);

    const OffsetResult inside = offset(rectangle, 10, {200, 0});
    expectPolyline(inside, {{160, -15}, {240, -15}, {240, 15}, {160, 15}}, true);
    EXPECT_TRUE(inside.simple);

    const OffsetResult outside = offset(rectangle, 10, {200, -35});
    expectPolyline(outside, {{140, -35}, {260, -35}, {260, 35}, {140, 35}}, true);
    EXPECT_TRUE(outside.simple);
}

TEST(Offset, SlotWithHalfCircles) {
    // Case e, request case 2.
    const Polyline slot =
        polyline({{300, -10}, {340, -10, 1}, {340, 10}, {300, 10, 1}}, /*closed=*/true);
    expectPolyline(offset(slot, 4, {320, 0}), {{300, -6}, {340, -6, 1}, {340, 6}, {300, 6, 1}},
                   true);
    expectPolyline(offset(slot, 4, {320, -20}),
                   {{300, -14}, {340, -14, 1}, {340, 14}, {300, 14, 1}}, true);
}

TEST(Offset, SlotInsideByItsRadiusOrMoreFails) {
    // Request case 2: the half circles vanish and the shifted lines do not meet.
    const Polyline slot = polyline({{0, -5}, {20, -5, 1}, {20, 5}, {0, 5, 1}}, /*closed=*/true);
    EXPECT_EQ(offset(slot, 5, {10, 0}).outcome, OffsetOutcome::Failed);
    EXPECT_EQ(offset(slot, 6, {10, 0}).outcome, OffsetOutcome::Failed);
}

TEST(Offset, NarrowU) {
    // Case f, request case 5: with 4 the bottom turns backwards and the two
    // sides no longer meet. AutoCAD makes nothing either.
    const Polyline u = polyline({{400, 0}, {400, -20}, {406, -20}, {406, 0}});
    expectPolyline(offset(u, 2, {403, -10}), {{402, 0}, {402, -18}, {404, -18}, {404, 0}}, false);
    const OffsetResult tooNarrow = offset(u, 4, {403, -10});
    EXPECT_EQ(tooNarrow.outcome, OffsetOutcome::Failed);
    EXPECT_FALSE(tooNarrow.entity.has_value());
}

TEST(Offset, HollowWithAnArcGetsJointArcsWithoutWidth) {
    // Case g with distance 2: the arc of radius 3 becomes radius 1, and the
    // joints are arcs of radius 2 centred on the vertices, which have no
    // width; the shifted pieces keep the widths of their sources.
    const Polyline hollow =
        polyline({{450, 0, 0, 1, 2}, {470, 0, 1, 3, 4}, {476, 0, 0, 5, 6}, {496, 0}});
    const OffsetResult result = offset(hollow, 2, {480, 10});
    expectPolyline(result,
                   {{450, 2, 0, 1, 2},
                    {470, 2, kQuarterClockwise},
                    {472, 0, 1, 3, 4},
                    {474, 0, kQuarterClockwise},
                    {476, 2, 0, 5, 6},
                    {496, 2}},
                   false);
    EXPECT_TRUE(result.simple);
}

TEST(Offset, HollowWhoseArcVanishesFails) {
    // Case g with distance 5, request case 4: the arc vanishes and the two
    // lines, on the same line y = 5, do not meet (openJoint).
    const Polyline hollow = polyline({{450, 0}, {470, 0, 1}, {476, 0}, {496, 0}});
    EXPECT_EQ(offset(hollow, 5, {480, 10}).outcome, OffsetOutcome::Failed);
}

TEST(Offset, ShortSideOfAnLIsRemoved) {
    // Request case 3: the short side, cut by the joint, turns backwards and is
    // removed; the long side keeps its cut. The copy is not simple, and its
    // only segment takes the widths of segment 1, not of segment 0.
    const Polyline l = polyline({{0, 0, 0, 1, 2}, {4, 0, 0, 3, 4}, {4, 20}});
    const OffsetResult result = offset(l, 5, {2, 10});
    expectPolyline(result, {{-1, 5, 0, 3, 4}, {-1, 20}}, false);
    EXPECT_FALSE(result.simple);
}

TEST(Offset, RectangleAndLAtCoordinatesOf1e6) {
    // Case h, request case 6: the same answers for the translated data.
    const Polyline rectangle =
        polyline({{1000150, 999975}, {1000250, 999975}, {1000250, 1000025}, {1000150, 1000025}},
                 /*closed=*/true);
    expectPolyline(offset(rectangle, 10, {1000200, 1000000}),
                   {{1000160, 999985}, {1000240, 999985}, {1000240, 1000015}, {1000160, 1000015}},
                   true, kBuilt1e6);

    const Polyline l = polyline({{1e6, 1e6}, {1e6 + 4, 1e6}, {1e6 + 4, 1e6 + 20}});
    expectPolyline(offset(l, 5, {1e6 + 2, 1e6 + 10}), {{1e6 - 1, 1e6 + 5}, {1e6 - 1, 1e6 + 20}},
                   false, kBuilt1e6);
}

TEST(Offset, OpenPolylineWithAnArcAtACorner) {
    // The counter-clockwise half circle from (10,0) to (20,0) passes below
    // the line, so (10,0) is a sharp corner. Moved to the left by 2, the line
    // is y = 2 and the arc keeps its centre (15,0) with radius 3: they meet
    // at (15 - sqrt(5), 2), the one nearer to (10,0) (step 2 of
    // offsetPolyline). The arc reaches it extending backwards by asin(2/3).
    const Polyline open = polyline({{0, 0}, {10, 0, 1}, {20, 0}});
    const double bulge = std::tan((std::numbers::pi + std::asin(2.0 / 3.0)) / 4.0);
    expectPolyline(offset(open, 2, {5, 5}), {{0, 2}, {15 - std::sqrt(5.0), 2, bulge}, {18, 0}},
                   false);
}

TEST(Offset, ClockwiseArcSegmentInsideIsOnTheRight) {
    // A clockwise half circle from (0,0) to (10,0) over the top: its centre
    // (5,0) is on its right, so the signed distance is negative and the
    // radius shrinks from 5 to 3 (offset.hpp: R + distance when clockwise).
    const Polyline half = polyline({{0, 0, -1}, {10, 0}});
    expectPolyline(offset(half, 2, {5, 0}), {{2, 0, -1}, {8, 0}}, false);
    expectPolyline(offset(half, 2, {5, 10}), {{-2, 0, -1}, {12, 0}}, false);
}

TEST(Offset, WidthsAndPropertiesOfThePolyline) {
    Polyline constant = polyline({{0, 0}, {10, 0}, {10, 10}});
    constant.setConstantWidth(0.5);
    constant.setContinuousLinetype(true);
    const OffsetResult result = offset(constant, 2, {5, 5});
    expectPolyline(result, {{0, 2}, {8, 2}, {8, 10}}, false);
    const auto copy = copyAs<Polyline>(result);
    EXPECT_EQ(copy.constantWidth(), 0.5);
    EXPECT_TRUE(copy.continuousLinetype());

    const Polyline perSegment = polyline({{0, 0, 0, 1, 2}, {10, 0, 0, 3, 4}, {10, 10, 0, 7, 8}});
    // The widths of the last vertex of an open polyline belong to no segment.
    expectPolyline(offset(perSegment, 2, {5, 5}), {{0, 2, 0, 1, 2}, {8, 2, 0, 3, 4}, {8, 10}},
                   false);

    const Polyline closed =
        polyline({{0, 0, 0, 1, 2}, {10, 0, 0, 3, 4}, {10, 10, 0, 5, 6}, {0, 10, 0, 7, 8}},
                 /*closed=*/true);
    expectPolyline(offset(closed, 1, {5, 5}),
                   {{1, 1, 0, 1, 2}, {9, 1, 0, 3, 4}, {9, 9, 0, 5, 6}, {1, 9, 0, 7, 8}}, true);
}

TEST(Offset, AlmostStraightSegmentPassesAsStraight) {
    // A bulge that PolylineSegment::isArc() treats as straight passes to
    // solid-space with bulge 0 (docs/adr/0035, point 1): the copy is straight.
    const Polyline nearlyStraight = polyline({{0, 0, 1e-13}, {10, 0}});
    expectPolyline(offset(nearlyStraight, 1, {5, 5}), {{0, 1}, {10, 1}}, false);
}

// ---------------------------------------------------------------------------
// Ellipses and splines (docs/tappe/0.8.2/PT19-offset.md; autocad-curve-modifica
// O1-O3 and autocad-curve-modifica-2 O1-O5, from the corpus of solid-space at
// 4ed0575949e82e476b6381f69e414da6e4e0fc4f)

// The ends of the pieces: the tolerances of the corpus cases (the same as the
// questions of tests/verifica/casi/offset/curve-corpus).
constexpr double kPieceEnd = 1e-10;

Entity ellipse(Vec2 center, Vec2 majorAxis, double ratio, double start = 0.0,
               double end = 2.0 * std::numbers::pi) {
    return Ellipse{center, majorAxis, ratio, start, end};
}

/// A spline with uniform clamped knots is enough for most tests; the others
/// give their knots.
Spline splineCurve(int degree, std::vector<double> knots, std::vector<Vec2> controlPoints,
                   std::vector<double> weights = {}) {
    Spline curve;
    curve.degree = degree;
    curve.knots = std::move(knots);
    curve.controlPoints = std::move(controlPoints);
    curve.weights = std::move(weights);
    return curve;
}

Entity spline(int degree, std::vector<double> knots, std::vector<Vec2> controlPoints,
              std::vector<double> weights = {}) {
    return splineCurve(degree, std::move(knots), std::move(controlPoints), std::move(weights));
}

/// The pieces of a Done result: `entity`, then `more`, each a Spline.
std::vector<Spline> pieces(const OffsetResult& result) {
    std::vector<Spline> list;
    EXPECT_EQ(result.outcome, OffsetOutcome::Done);
    if (result.outcome != OffsetOutcome::Done || !result.entity) {
        return list;
    }
    list.push_back(copyAs<Spline>(result));
    for (const Entity& piece : result.more) {
        const auto* copy = std::get_if<Spline>(&piece);
        EXPECT_NE(copy, nullptr);
        if (copy != nullptr) {
            list.push_back(*copy);
        }
    }
    return list;
}

Vec2 startOf(const Spline& piece) {
    return pointAt(piece, domain(piece)[0]);
}

Vec2 endOf(const Spline& piece) {
    return pointAt(piece, domain(piece)[1]);
}

/// A piece as solid-space makes it: degree 3, no weights, the flags of a
/// planar spline (8), plus closed (9) when it is closed, as AutoCAD writes
/// them after the file is opened again.
void expectPiece(const Spline& piece, bool closed, double z = 0.0) {
    EXPECT_EQ(piece.degree, 3);
    EXPECT_TRUE(piece.weights.empty());
    EXPECT_EQ(piece.flags, closed ? (kSplinePlanar | kSplineClosed) : kSplinePlanar);
    EXPECT_EQ(piece.z, z);
    EXPECT_TRUE(piece.fitPoints.empty());
}

// O1 of autocad-curve-modifica: an ellipse outside; inside it stays one
// closed piece (the radius of curvature at the ends of the major axis is
// 10^2 / 25 = 4 > 3.7).
TEST(OffsetCurve, EllipseOutsideAndInside) {
    const Entity e = ellipse({40, 200}, {25, 0}, 0.4);
    const std::vector<Spline> outside = pieces(offset(e, 3.7, {80, 200}));
    ASSERT_EQ(outside.size(), 1U);
    expectPiece(outside[0], /*closed=*/true);
    expectNear(startOf(outside[0]), {68.7, 200}, kPieceEnd);
    expectNear(endOf(outside[0]), {68.7, 200}, kPieceEnd);
    EXPECT_NEAR(distance(e, startOf(outside[0])), 3.7, kPieceEnd);

    const std::vector<Spline> inside = pieces(offset(e, 3.7, {40, 200}));
    ASSERT_EQ(inside.size(), 1U);
    expectPiece(inside[0], /*closed=*/true);
    expectNear(startOf(inside[0]), {61.3, 200}, kPieceEnd);
}

// O5 of autocad-curve-modifica-2: inside, the parallel loses the two ends of
// the major axis and is two open pieces, along the curve from parameter 0:
// first the one above, then the one below with the ends exchanged.
TEST(OffsetCurve, EllipseInsideInTwoPieces) {
    const Entity e = ellipse({320.4, 220.7}, {22.20000000000005, 0}, 0.2747747747747742);
    const OffsetResult result = offset(e, 3.8, {320.4, 224});
    EXPECT_EQ(result.more.size(), 1U);
    const std::vector<Spline> list = pieces(result);
    ASSERT_EQ(list.size(), 2U);
    for (const Spline& piece : list) {
        expectPiece(piece, /*closed=*/false);
    }
    const Vec2 right{337.097745447719, 220.7};
    const Vec2 left{303.70225455228103, 220.7};
    expectNear(startOf(list[0]), right, kPieceEnd);
    expectNear(endOf(list[0]), left, kPieceEnd);
    expectNear(startOf(list[1]), left, kPieceEnd);
    expectNear(endOf(list[1]), right, kPieceEnd);
    // The piece above passes above the centre, the one below below it.
    const double middle0 = pointAt(list[0], (domain(list[0])[0] + domain(list[0])[1]) / 2).y;
    const double middle1 = pointAt(list[1], (domain(list[1])[0] + domain(list[1])[1]) / 2).y;
    EXPECT_GT(middle0, 220.7);
    EXPECT_LT(middle1, 220.7);
}

// O2 of autocad-curve-modifica: an elliptical arc inside, one open piece
// with the ends of the corpus.
TEST(OffsetCurve, EllipticalArc) {
    const Entity e = ellipse({140, 200}, {25, 0}, 0.4, degreesToRadians(55.28499604605177),
                             degreesToRadians(137.7001379921806));
    const std::vector<Spline> list = pieces(offset(e, 2.9, {140, 200}));
    ASSERT_EQ(list.size(), 1U);
    expectPiece(list[0], /*closed=*/false);
    expectNear(startOf(list[0]), {153.4628883716858, 205.42527974148544}, kPieceEnd);
    expectNear(endOf(list[0]), {122.67622630087634, 204.07529888400902}, kPieceEnd);
}

// S3 of autocad-curve-modifica (O3): an open spline on both sides. On the
// left the ends of the corpus; on the right the same ends mirrored through
// the ends of the curve, which the pieces keep within the corpus tolerance.
TEST(OffsetCurve, OpenSplineOnBothSides) {
    const Entity s3 = spline(3,
                             {0, 0, 0, 0, 23.3238075793812, 43.71988563375234, 66.08056540875023,
                              66.08056540875023, 66.08056540875023, 66.08056540875023},
                             {{210, 185},
                              {216.3512435232112, 190.8974480399293},
                              {228.2564883903646, 201.9520647854661},
                              {251.2760873807152, 188.4301237272632},
                              {263.5703948186868, 197.9968495431988},
                              {270, 203}});
    const Vec2 leftStart{207.07409630068142, 188.15104546814447};
    const Vec2 leftEnd{267.3592837685526, 206.39361426578955};
    const std::vector<Spline> left = pieces(offset(s3, 4.3, {240, 220}));
    ASSERT_EQ(left.size(), 1U);
    expectPiece(left[0], /*closed=*/false);
    expectNear(startOf(left[0]), leftStart, kPieceEnd);
    expectNear(endOf(left[0]), leftEnd, kPieceEnd);

    const std::vector<Spline> right = pieces(offset(s3, 4.3, {240, 170}));
    ASSERT_EQ(right.size(), 1U);
    expectPiece(right[0], /*closed=*/false);
    expectNear(startOf(right[0]), Vec2{210, 185} * 2.0 - leftStart, 1e-9);
    expectNear(endOf(right[0]), Vec2{270, 203} * 2.0 - leftEnd, 1e-9);
}

// O1 of autocad-curve-modifica-2: a closed spline outside is one closed piece,
// 70 = 9. The Z of the spline goes to its pieces.
TEST(OffsetCurve, ClosedSplineIsOneClosedPiece) {
    Spline closed = splineCurve(
        3,
        {0, 0, 0, 0, 24.91947029934625, 49.0429028909158, 73.79224631655033, 95.29038577093102,
         117.7318652230527, 117.7318652230527, 117.7318652230527, 117.7318652230527},
        {{14.2, 204.6},
         {20.08356198339369, 198.7364280369946},
         {42.28887715739082, 195.0878354375045},
         {53.84961876962468, 226.1467698341874},
         {28.51909450918712, 243.4533760206427},
         {4.059534403865763, 228.435977788867},
         {8.901499118178373, 209.8804986680344},
         {14.2, 204.6}});
    closed.flags = kSplinePlanar | kSplineClosed;
    closed.z = 7.5;
    const std::vector<Spline> list = pieces(offset(Entity{closed}, 2.3, {0, 220}));
    ASSERT_EQ(list.size(), 1U);
    expectPiece(list[0], /*closed=*/true, 7.5);
    const Vec2 seam{12.57642429559193, 202.97088922044696};
    expectNear(startOf(list[0]), seam, kPieceEnd);
    expectNear(endOf(list[0]), seam, kPieceEnd);
}

// O2 and O3 of autocad-curve-modifica-2: a rational spline and one of degree
// 2 give pieces of degree 3 without weights.
TEST(OffsetCurve, RationalAndDegreeTwoSplinesGiveCubicPiecesWithoutWeights) {
    const Entity rational = spline(
        3, {0, 0, 0, 0, 1, 2, 2, 2, 2},
        {{72.4, 206.3}, {86.09999999999997, 234.8}, {101.7, 207.9}, {117.2, 236.4}, {131.6, 209.1}},
        {1, 2.2, 1, 0.7, 1});
    const std::vector<Spline> r = pieces(offset(rational, 1.9, {100, 240}));
    ASSERT_EQ(r.size(), 1U);
    expectPiece(r[0], /*closed=*/false);
    expectNear(startOf(r[0]), {70.68757527350643, 207.12316557027938}, kPieceEnd);
    expectNear(endOf(r[0]), {133.28054274023236, 209.98644012671596}, kPieceEnd);

    const Entity quadratic =
        spline(2, {0, 0, 0, 1, 2, 3, 3, 3},
               {{152.3, 205.7}, {166.8, 233.9}, {182.4, 206.8}, {197.1, 235.2}, {211.5, 207.4}});
    const std::vector<Spline> q = pieces(offset(quadratic, 3.1, {180, 190}));
    ASSERT_EQ(q.size(), 1U);
    expectPiece(q[0], /*closed=*/false);
    expectNear(startOf(q[0]), {155.05690578240953, 204.28244206223624}, kPieceEnd);
    expectNear(endOf(q[0]), {208.74736174854027, 205.97417299204963}, kPieceEnd);
}

TEST(OffsetCurve, PointExactlyOnTheCurveGivesNoSide) {
    // The ends of the major axis and the first control point of a clamped
    // spline are exactly on the curve: nearest() gives the distance 0.
    EXPECT_EQ(offset(ellipse({40, 200}, {25, 0}, 0.4), 3.7, {65, 200}).outcome,
              OffsetOutcome::NoSide);
    EXPECT_EQ(
        offset(ellipse({40, 200}, {25, 0}, 0.4, 0, std::numbers::pi / 2), 1, {65, 200}).outcome,
        OffsetOutcome::NoSide);
    const Entity quadratic =
        spline(2, {0, 0, 0, 1, 2, 3, 3, 3},
               {{152.3, 205.7}, {166.8, 233.9}, {182.4, 206.8}, {197.1, 235.2}, {211.5, 207.4}});
    const OffsetResult onStart = offset(quadratic, 3.1, {152.3, 205.7});
    EXPECT_EQ(onStart.outcome, OffsetOutcome::NoSide);
    EXPECT_FALSE(onStart.entity.has_value());
    EXPECT_TRUE(onStart.more.empty());
    // An inner control point is not on the curve: it has a side (Right).
    EXPECT_EQ(pieces(offset(quadratic, 3.1, {182.4, 206.8})).size(), 1U);
}

TEST(OffsetCurve, SplineThatSolidSpaceRefusesFails) {
    // Decision D12: the inner knot repeated twice breaks a curve of degree 1.
    const Entity broken = spline(1, {0, 0, 1, 1, 2, 2}, {{0, 0}, {1, 0}, {2, 0}, {3, 0}});
    ASSERT_TRUE(supported(std::get<Spline>(broken)));
    ASSERT_FALSE(acceptedBySolidSpace(std::get<Spline>(broken)));
    const OffsetResult result = offset(broken, 2, {2, 2});
    EXPECT_EQ(result.outcome, OffsetOutcome::Failed);
    EXPECT_FALSE(result.entity.has_value());
    EXPECT_TRUE(result.more.empty());
}

// Through (docs/adr/0035, point 10): offsetThrough takes the distance from
// the same call to nearest() that gives the side (docs/tappe/0.8.2/
// PT19-offset.md, point 1); the copy passes through the point.
TEST(OffsetCurve, ThroughPassesThroughThePoint) {
    const Entity e = ellipse({40, 200}, {25, 0}, 0.4);
    const Vec2 outside{80, 200};
    const OffsetResult through = offsetThrough(e, outside, kMillimetres);
    const std::vector<Spline> ring = pieces(through);
    ASSERT_EQ(ring.size(), 1U);
    expectPiece(ring[0], true);
    expectNear(startOf(ring[0]), outside, kPieceEnd);
    // The same copy as with the distance of the point, 15 exactly.
    EXPECT_EQ(through.entity, offset(e, 15.0, outside).entity);
    // Inside (closer than the radius of curvature 4 at the end of the major
    // axis), the copy still passes through the point.
    const std::vector<Spline> inner = pieces(offsetThrough(e, {61.3, 200}, kMillimetres));
    ASSERT_EQ(inner.size(), 1U);
    expectNear(startOf(inner[0]), {61.3, 200}, kPieceEnd);

    const Entity quadratic =
        spline(2, {0, 0, 0, 1, 2, 3, 3, 3},
               {{152.3, 205.7}, {166.8, 233.9}, {182.4, 206.8}, {197.1, 235.2}, {211.5, 207.4}});
    const Vec2 below{180, 190};
    const std::vector<Spline> q = pieces(offsetThrough(quadratic, below, kMillimetres));
    ASSERT_EQ(q.size(), 1U);
    expectPiece(q[0], false);
    // Within the tolerance of free_offset.hpp: 2^-16 times the larger of the
    // distance and the longest side of the box of the curve (about 59).
    EXPECT_LT(distance(Entity{q[0]}, below), 60 * 0x1p-16);
}

// A point on the curve gives NoSide before any offset; a refused spline
// gives Failed (D12), as with a distance.
TEST(OffsetCurve, ThroughOnTheCurveHasNoSide) {
    const OffsetResult onEllipse =
        offsetThrough(ellipse({40, 200}, {25, 0}, 0.4), {65, 200}, kMillimetres);
    EXPECT_EQ(onEllipse.outcome, OffsetOutcome::NoSide);
    EXPECT_FALSE(onEllipse.entity.has_value());
    const Entity quadratic =
        spline(2, {0, 0, 0, 1, 2, 3, 3, 3},
               {{152.3, 205.7}, {166.8, 233.9}, {182.4, 206.8}, {197.1, 235.2}, {211.5, 207.4}});
    EXPECT_EQ(offsetThrough(quadratic, {152.3, 205.7}, kMillimetres).outcome,
              OffsetOutcome::NoSide);
    const Entity broken = spline(1, {0, 0, 1, 1, 2, 2}, {{0, 0}, {1, 0}, {2, 0}, {3, 0}});
    EXPECT_EQ(offsetThrough(broken, {2, 2}, kMillimetres).outcome, OffsetOutcome::Failed);
}

// The other types take the distance of proximity.hpp: 0 is NoSide, an empty
// polyline (infinite distance) Failed.
TEST(OffsetCurve, ThroughOfTheOtherTypes) {
    EXPECT_EQ(offsetThrough(line({0, 0}, {20, 0}), {10, -6}, kMillimetres).entity,
              line({0, -6}, {20, -6}));
    EXPECT_EQ(offsetThrough(circle({50, 0}, 10), {50, 15}, kMillimetres).entity,
              circle({50, 0}, 15));
    EXPECT_EQ(offsetThrough(line({0, 0}, {20, 0}), {10, 0}, kMillimetres).outcome,
              OffsetOutcome::NoSide);
    EXPECT_EQ(offsetThrough(Polyline{}, {10, 0}, kMillimetres).outcome, OffsetOutcome::Failed);
}

// D17 (docs/DECISIONI.md, 2026-12-02): at the corner of a spline the side is
// the one both one-sided tangents give, or the outer side of the turn. The
// side shows in the start of the copy: (-10, 1) on the left of the first
// stretch, (-10, -1) on its right.
TEST(OffsetCurve, CornerOfASplineGivesTheSideOfDecisionD17) {
    // From (-10,0) to (0,0), then to (-10,10): a turn to the left.
    const Entity kink = spline(1, {0, 0, 1, 2, 2}, {{-10, 0}, {0, 0}, {-10, 10}});
    const auto startFrom = [](const Entity& curve, Vec2 point) {
        const std::vector<Spline> list = pieces(offset(curve, 1, point));
        return list.empty() ? Vec2{} : startOf(list.front());
    };
    // The example of the sheet: the point outside the corner is on the right.
    expectNear(startFrom(kink, {2, 1}), {-10, -1}, 1e-9);
    // With one product 0, the side of the other.
    expectNear(startFrom(kink, {2, 0}), {-10, -1}, 1e-9);
    // Inside the corner: the left of both stretches.
    expectNear(startFrom(kink, {-1, 0.5}), {-10, 1}, 1e-9);

    // The same stretches the other way: the turn is to the right, (2,0) on
    // the left, so the copy starts on the left of (-10,10) to (0,0).
    const Entity reversed = spline(1, {0, 0, 1, 2, 2}, {{-10, 10}, {0, 0}, {-10, 0}});
    const Vec2 leftOfStart =
        Vec2{-10, 10} + Vec2{1, 1} * (std::numbers::sqrt2 / 2.0);  // left of (1,-1)
    expectNear(startFrom(reversed, {2, 0}), leftOfStart, 1e-9);

    // A spline that goes back on itself: no turn, no side.
    const Entity back = spline(1, {0, 0, 1, 2, 2}, {{-10, 0}, {0, 0}, {-5, 0}});
    EXPECT_EQ(offset(back, 1, {2, 1}).outcome, OffsetOutcome::NoSide);
}

}  // namespace
}  // namespace tg::core
