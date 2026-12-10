// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/join.hpp"

#include "tg/core/ellipse.hpp"
#include "tg/core/math.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

namespace tg::core {
namespace {

const ToleranceRule kMillimetres{4};
constexpr double kDomain = 0x1p50;

void expectPolyline(const std::optional<JoinResult>& result, bool source, bool closed,
                    const std::vector<PolylineVertex>& vertices) {
    if (!result) {
        ADD_FAILURE() << "nothing joined";
        return;
    }
    const auto& entity = source ? result->source : result->created;
    if (!entity) {
        ADD_FAILURE() << "missing joined polyline";
        return;
    }
    const auto* polyline = std::get_if<Polyline>(&*entity);
    ASSERT_NE(polyline, nullptr);
    EXPECT_EQ(polyline->isClosed(), closed);
    EXPECT_EQ(std::vector<PolylineVertex>(polyline->vertices().begin(), polyline->vertices().end()),
              vertices);
}

void expectBoth(const std::span<const Entity> entities, bool closed,
                const std::vector<PolylineVertex>& vertices) {
    expectPolyline(join(entities, kMillimetres), true, closed, vertices);
    expectPolyline(joinToSource(entities, kMillimetres), true, closed, vertices);
}

TEST(Join, AlignedLinesUseTheSourcesDirectionAndItsEndWinsTies) {
    const std::array<Entity, 3> entities{Line{{10, 0}, {0, 0}}, Line{{0, 5e-7}, {5, 0}},
                                         Line{{20, 0}, {30, 0}}};
    const auto interactive = join(entities, kMillimetres);
    const auto scripted = joinToSource(entities, kMillimetres);
    for (const auto& result : {interactive, scripted}) {
        if (!result) {
            ADD_FAILURE() << "aligned lines did not join";
            continue;
        }
        EXPECT_EQ(result->source, (Entity{Line{{30, 0}, {0, 0}}}));
        EXPECT_EQ(result->consumed, (std::vector<std::size_t>{1, 2}));
    }
}

TEST(Join, PrefersTheCandidatesStartAndReversesWidthsAndBulgeAtTheHead) {
    const Polyline source{{{{0, 0}}, {{10, 0}}}};
    const Polyline candidate{{{{2e-7, 0}, 0.5, 2, 3}, {{-10, 10}}, {{-2e-7, 0}}}};
    const std::array<Entity, 2> entities{source, candidate};
    expectBoth(entities, false, {{{-2e-7, 0}}, {{-10, 10}, -0.5, 3, 2}, {{0, 0}}, {{10, 0}}});
}

TEST(Join, InteractiveFallbackUsesAChainAndStopsWhenItCloses) {
    const std::array<Entity, 5> entities{Line{{0, 0}, {10, 0}}, Line{{20, 0}, {30, 0}},
                                         Line{{10, 0}, {10, 10}}, Line{{10, 10}, {0, 0}},
                                         Line{{0, 0}, {-10, 0}}};
    const auto result = join(entities, kMillimetres);
    expectPolyline(result, false, true, {{{0, 0}}, {{10, 0}}, {{10, 10}}});
    if (result) {
        EXPECT_EQ(result->consumed, (std::vector<std::size_t>{2, 3}));
    }
    const Polyline closedCandidate{{{{10, 0}}, {{20, 0}}, {{20, 10}}}, true};
    const std::array<Entity, 2> closed{entities[0], closedCandidate};
    EXPECT_FALSE(join(closed, kMillimetres));
    EXPECT_FALSE(joinToSource(closed, kMillimetres));
}

TEST(Join, ClassifiesTheTranslatedSegmentBeforeMovingItsEnd) {
    const Polyline source{{{{0, kDomain}, -9e-13}, {{10000, kDomain}}}};
    const std::array<Entity, 2> entities{source, Line{{10000, kDomain}, {10000, kDomain - 10000}}};
    expectBoth(entities, false, {{{0, kDomain}}, {{10000, kDomain}}, {{10000, kDomain - 10000}}});

    for (const double bulge : {10.0, 100.0}) {
        const Polyline input{{{{-10, 0}}, {{0, 0}, bulge}, {{1e-7, 0}}}};
        const std::array<Entity, 2> tail{input, Line{{1.05e-6, 0}, {1.05e-6, 10}}};
        const double retained = bulge == 10.0 ? 0.0 : bulge;
        expectBoth(tail, false, {{{-10, 0}}, {{0, 0}, retained}, {{1.05e-6, 0}}, {{1.05e-6, 10}}});
    }
}

TEST(Join, ClassifiesTheIncomingPiecesAtTheHeadAndAtClosure) {
    const Polyline incoming{{{{-10, 0}}, {{0, 0}, 10}, {{1e-7, 0}}}};
    const Polyline reversed{{{{1e-7, 0}, -10}, {{0, 0}}, {{-10, 0}}}};
    const Polyline source{{{{1.05e-6, 0}}, {{1.05e-6, 10}}}};
    const Line line{{1.05e-6, 0}, {1.05e-6, 10}};
    const Vec2 common{1.05e-6, 0};
    const std::vector<PolylineVertex> expected{{{-10, 0}}, {{0, 0}}, {common}, {line.end}};
    for (const auto& candidate : {incoming, reversed}) {
        expectBoth(std::array<Entity, 2>{source, candidate}, false, expected);
        const std::array<Entity, 2> mixed{line, candidate};
        expectPolyline(join(mixed, kMillimetres), false, false, expected);
        EXPECT_FALSE(joinToSource(mixed, kMillimetres));
    }

    const Polyline first{{{common}, {{10, 0}}}};
    const Polyline last{{{{0, 10}}, {{0, 0}, 10}, {{1e-7, 0}}}};
    const std::array<Entity, 3> closed{first, Line{{10, 0}, {0, 10}}, last};
    expectBoth(closed, true, {{{1.05e-6, 0}}, {{10, 0}}, {{0, 10}}, {{0, 0}}});

    const Polyline metresSource{{{{-0.01, 0}}, {{0, 0}, 10}, {{1e-10, 0}}}};
    const Line metresLine{{1.05e-9, 0}, {1.05e-9, 0.01}};
    const std::array<Entity, 2> metres{metresSource, metresLine};
    const ToleranceRule metreRule{6};
    const Vec2 start = metresLine.start;
    const Vec2 end = metresLine.end;
    const std::vector<PolylineVertex> scaled{{{-0.01, 0}}, {{0, 0}}, {start}, {end}};
    expectPolyline(join(metres, metreRule), true, false, scaled);
    expectPolyline(joinToSource(metres, metreRule), true, false, scaled);
    EXPECT_FALSE(join(std::array<Entity, 2>{source, incoming}, metreRule));
}

TEST(Join, ClassifiesAnArcAsItsIncomingSegment) {
    const Line line{{-1.85e-6, 0}, {-1.85e-6, -10}};
    const Arc arc{{0, 0}, 9.5e-7, 0, kPi};
    const std::vector<PolylineVertex> expected{{{9.5e-7, 0}}, {line.start}, {line.end}};
    expectPolyline(join(std::array<Entity, 2>{arc, line}, kMillimetres), false, false, expected);
    expectBoth(std::array<Entity, 2>{Polyline{{{line.start}, {line.end}}}, arc}, false, expected);

    const std::array<Entity, 2> boundary{Arc{{0, 0}, 1e-6, 0, kPi},
                                         Line{{-1.9e-6, 0}, {-1.9e-6, -10}}};
    const auto result = join(boundary, kMillimetres);
    if (!result || !result->created) {
        ADD_FAILURE() << "missing joined polyline in the straightness band";
        return;
    }
    const auto* polyline = std::get_if<Polyline>(&*result->created);
    ASSERT_NE(polyline, nullptr);
    const double bulge = polyline->vertices().front().bulge;
    EXPECT_TRUE(bulge == 0.0 || bulge == std::tan(kPi / 4));
    const auto repeated = join(boundary, kMillimetres);
    if (repeated) {
        EXPECT_EQ(result->created, repeated->created);
    } else {
        ADD_FAILURE() << "repeating the join changed its outcome";
    }
}

TEST(Join, DropsCollapsedPiecesWithTheirWidthsAtEitherEnd) {
    const Polyline first{{{{-10, 0}, 0, 1, 1}, {{0, 0}, 0, 3, 3}, {{5e-7, 0}}}};
    const Polyline second{{{{0, 0}}, {{0, 10}}}};
    const std::vector<PolylineVertex> expected{{{-10, 0}, 0, 1, 1}, {{0, 0}}, {{0, 10}}};
    expectBoth(std::array<Entity, 2>{first, second}, false, expected);
    expectBoth(std::array<Entity, 2>{second, first}, false, expected);
}

TEST(Join, RejectsAnAttachmentThatMovesTheBulgeOutsideTheDomain) {
    constexpr double kY = kDomain - 3000;
    const Polyline source{{{{-10000, kY}}, {{0, kY}, -8192}, {{0.5, kY}}}};
    const std::array<Entity, 2> entities{source, Line{{1, kY}, {1, kY - 10000}}};
    EXPECT_FALSE(join(entities, kMillimetres));
    EXPECT_FALSE(joinToSource(entities, kMillimetres));
}

TEST(Join, RefusesWholeCircleArcsAndEndpointsOutsideTheDomain) {
    const double end = std::nextafter(1.0, 0.0);
    const Arc whole{{0, 0}, 1, 1, end};
    const Polyline polyline{{{{10, 10}}, {{0.5403023058681398, 0.8414709848078965}}}};
    const std::array<Entity, 2> first{polyline, whole};
    const std::array<Entity, 2> second{whole, polyline};
    for (const auto& entities : {first, second}) {
        EXPECT_FALSE(join(entities, kMillimetres));
        EXPECT_FALSE(joinToSource(entities, kMillimetres));
    }

    for (const double sign : {-1.0, 1.0}) {
        const double k = sign * kDomain;
        const Arc arc{{k, 0}, kDomain, sign > 0 ? 0 : kPi, sign > 0 ? kPi / 2 : 3 * kPi / 2};
        const Line line{{k, k - sign}, {k, k}};
        EXPECT_FALSE(join(std::array<Entity, 2>{arc, line}, kMillimetres));
        EXPECT_FALSE(join(std::array<Entity, 2>{line, arc}, kMillimetres));
    }
}

TEST(Join, CoversArcsFromTheSourceAndDistinguishesCloseFromConversion) {
    const Arc source{{0, 0}, 10, 0, kPi / 2};
    const Arc spaced{{0, 0}, 10, degreesToRadians(200), degreesToRadians(300)};
    const Arc wrapping{{0, 0}, 10, degreesToRadians(300), degreesToRadians(30)};
    const std::array<Entity, 2> gap{source, spaced};
    const std::array<Entity, 2> whole{source, wrapping};
    for (const auto& result : {join(gap, kMillimetres), joinToSource(gap, kMillimetres)}) {
        if (!result || !result->source) {
            ADD_FAILURE() << "missing source arc";
            continue;
        }
        const auto* arc = std::get_if<Arc>(&*result->source);
        ASSERT_NE(arc, nullptr);
        EXPECT_NEAR(arc->endAngle, spaced.endAngle, 1e-12);
    }
    for (const auto& result : {join(whole, kMillimetres), joinToSource(whole, kMillimetres),
                               joinToSource(whole, kMillimetres, true)}) {
        if (!result) {
            ADD_FAILURE() << "missing joined circle";
            continue;
        }
        EXPECT_EQ(result->created, (Entity{Circle{{0, 0}, 10}}));
    }
    const auto converted = join(whole, kMillimetres);
    const auto closed = joinToSource(whole, kMillimetres, true);
    EXPECT_TRUE(converted && converted->formsCircle);
    EXPECT_TRUE(closed && !closed->formsCircle);
}

TEST(Join, RoundsAnEqualResultAngleToACircleOnlyWhenSomethingJoins) {
    const Arc source{{0, 0}, 10, 6, std::nextafter(6.0, 0.0)};
    const std::array<Entity, 2> entities{source, Arc{{0, 0}, 10, 1, 2}};
    const auto interactive = join(entities, kMillimetres);
    const auto scripted = joinToSource(entities, kMillimetres);
    for (const auto& result : {interactive, scripted}) {
        if (!result) {
            ADD_FAILURE() << "the near-full arc did not join";
            continue;
        }
        EXPECT_TRUE(result->formsCircle);
        EXPECT_EQ(result->consumed, (std::vector<std::size_t>{1}));
    }
    const auto alone = std::span{entities}.first(1);
    EXPECT_FALSE(join(alone, kMillimetres));
    EXPECT_FALSE(joinToSource(alone, kMillimetres));
    const auto closed = joinToSource(alone, kMillimetres, true);
    EXPECT_TRUE(closed && !closed->formsCircle);
}

// ---------------------------------------------------------------------------
// Ellipses and splines (docs/tappe/0.8.2/PT21-join.md)

constexpr double kDegree = kPi / 180;

Ellipse ellipticalArc(Vec2 center, Vec2 majorAxis, double ratio, double start, double end) {
    return Ellipse{center, majorAxis, ratio, start, end};
}

/// A cubic by control points, clamped, with the given knots.
Spline cubic(std::vector<Vec2> controls, std::vector<double> knots) {
    Spline spline;
    spline.degree = 3;
    spline.controlPoints = std::move(controls);
    spline.knots = std::move(knots);
    return spline;
}

/// A straight cubic from `from` to `to`, one span 0..1, controls at thirds.
Spline straightCubic(Vec2 from, Vec2 to) {
    const Vec2 step = (to - from) * (1.0 / 3.0);
    return cubic({from, from + step, to - step, to}, {0, 0, 0, 0, 1, 1, 1, 1});
}

/// J4 of autocad-curve-modifica: the spline by fit points, its control points.
Spline autocadJ4Spline() {
    return cubic({{310, 410},
                  {312.9166666666666, 417.0833333333332},
                  {318.75, 431.25},
                  {329.5833333333333, 420.4166666666666},
                  {335, 415}},
                 {0, 0, 0, 0, 18.02775637731994, 36.0555127546399, 36.0555127546399,
                  36.0555127546399, 36.0555127546399});
}

/// The result as a pointer, nullptr when nothing joined.
const JoinResult* got(const std::optional<JoinResult>& result) {
    return result ? &*result : nullptr;
}

/// The elliptical arc that the source becomes, or nullptr.
const Ellipse* ellipseOf(const JoinResult* result) {
    if (result == nullptr || !result->source) {
        return nullptr;
    }
    return std::get_if<Ellipse>(&*result->source);
}

const Spline* joinedSpline(const std::optional<JoinResult>& result, bool source) {
    if (!result) {
        ADD_FAILURE() << "nothing joined";
        return nullptr;
    }
    const auto& entity = source ? result->source : result->created;
    if (!entity) {
        ADD_FAILURE() << (source ? "the source is not the result" : "no new entity");
        return nullptr;
    }
    const auto* spline = std::get_if<Spline>(&*entity);
    if (spline == nullptr) {
        ADD_FAILURE() << "the result is not a spline";
    }
    return spline;
}

void expectNear(const Vec2& obtained, const Vec2& expected, double tolerance = 1e-9) {
    EXPECT_NEAR(obtained.x, expected.x, tolerance);
    EXPECT_NEAR(obtained.y, expected.y, tolerance);
}

void expectKnots(const Spline& spline, const std::vector<double>& knots) {
    ASSERT_EQ(spline.knots.size(), knots.size());
    for (std::size_t i = 0; i < knots.size(); ++i) {
        EXPECT_NEAR(spline.knots[i], knots[i], 1e-9) << "knot " << i;
    }
}

TEST(JoinCurves, ArcsOfOneEllipseCloseItOrFillTheGapWithoutTheCircleQuestion) {
    // J1 of autocad-curve-modifica-2: two arcs that close the ellipse.
    constexpr double kRatio = 9.6 / 16.6;
    const Ellipse first = ellipticalArc({24.6, 421.3}, {16.6, 0}, kRatio, 0, 3.926157543650287);
    const Ellipse second =
        ellipticalArc({24.6, 421.3}, {16.6, 0}, kRatio, 3.926157543650287, kTwoPi);
    const std::array<Entity, 2> closing{first, second};
    for (const auto& joined : {join(closing, kMillimetres), joinToSource(closing, kMillimetres)}) {
        const auto* result = got(joined);
        ASSERT_NE(result, nullptr);
        EXPECT_FALSE(result->formsCircle);
        EXPECT_FALSE(result->created);
        Ellipse whole = first;
        whole.endParameter = kTwoPi;
        EXPECT_EQ(result->source, (Entity{whole}));
        EXPECT_EQ(result->consumed, (std::vector<std::size_t>{1}));
    }

    // J2: two arcs with a gap, filled counterclockwise from the source.
    const Ellipse left = ellipticalArc({84.7, 421.3}, {16.79999999999999, 0}, 0.523809523809524,
                                       34.79359247792919 * kDegree, 121.97454928346184 * kDegree);
    const Ellipse right = ellipticalArc({84.7, 421.3}, {16.79999999999999, 0}, 0.523809523809524,
                                        161.39551970081908 * kDegree, 286.8264488927411 * kDegree);
    const std::array<Entity, 2> gap{left, right};
    const auto filled = join(gap, kMillimetres);
    const auto* arc = ellipseOf(got(filled));
    ASSERT_NE(arc, nullptr);
    EXPECT_EQ(arc->startParameter, left.startParameter);
    EXPECT_NEAR(arc->endParameter, right.endParameter, 1e-12);

    // The same ellipse with the major axis reversed: its parameters are
    // carried onto those of the source.
    const Ellipse source = ellipticalArc({100, 200}, {30, 40}, 0.5, 0, 1);
    const Ellipse reversed = ellipticalArc({100, 200}, {-30, -40}, 0.5, 1.5 + kPi, 2.5 + kPi);
    const std::array<Entity, 2> axes{source, reversed};
    const auto carried = joinToSource(axes, kMillimetres);
    const auto* carriedArc = ellipseOf(got(carried));
    ASSERT_NE(carriedArc, nullptr);
    EXPECT_EQ(carriedArc->startParameter, 0.0);
    EXPECT_NEAR(carriedArc->endParameter, 2.5, 1e-12);

    // Another ellipse joins nothing; a whole ellipse is no source.
    const std::array<Entity, 2> far{left, ellipticalArc({1000, 0}, {10, 0}, 0.5, 0, 1)};
    EXPECT_FALSE(join(far, kMillimetres));
    const std::array<Entity, 2> whole{
        ellipticalArc({84.7, 421.3}, {16.79999999999999, 0}, 0.523809523809524, 0, kTwoPi), left};
    EXPECT_FALSE(join(whole, kMillimetres));
    EXPECT_FALSE(joinToSource(whole, kMillimetres, true));
}

TEST(JoinCurves, CloseTurnsAnEllipticalArcIntoTheWholeEllipse) {
    const Ellipse arc = ellipticalArc({0, 0}, {4, 0}, 0.5, 0, kPi / 4);
    const std::array<Entity, 1> alone{arc};
    const auto closing = joinToSource(alone, kMillimetres, true);
    const auto* closed = got(closing);
    ASSERT_NE(closed, nullptr);
    EXPECT_FALSE(closed->formsCircle);
    EXPECT_EQ(closed->source, (Entity{ellipticalArc({0, 0}, {4, 0}, 0.5, 0, kTwoPi)}));
    EXPECT_TRUE(closed->consumed.empty());
    EXPECT_FALSE(joinToSource(alone, kMillimetres));
}

TEST(JoinCurves, AnEllipticalArcAndALineMakeASplineOnlyWhenChosenTogether) {
    const Ellipse arc = ellipticalArc({0, 0}, {4, 0}, 0.5, 0, kPi / 4);
    const std::array<Entity, 2> entities{
        arc, Line{{2 * std::numbers::sqrt2, std::numbers::sqrt2}, {0, 3}}};
    // As a source the elliptical arc takes only elliptical arcs (J3).
    EXPECT_FALSE(joinToSource(entities, kMillimetres));

    const auto result = join(entities, kMillimetres);
    const auto* spline = joinedSpline(result, false);
    ASSERT_NE(spline, nullptr);
    EXPECT_EQ(got(result)->consumed, (std::vector<std::size_t>{1}));
    EXPECT_EQ(spline->flags, kSplinePlanar | kSplineRational);
    EXPECT_EQ(spline->degree, 3);
    expectKnots(*spline, {0, 0, 0, 0, kPi / 4, kPi / 4, kPi / 4, 1 + kPi / 4, 1 + kPi / 4,
                          1 + kPi / 4, 1 + kPi / 4});
    ASSERT_EQ(spline->controlPoints.size(), 7U);
    ASSERT_EQ(spline->weights.size(), 7U);
    expectNear(spline->controlPoints.front(), {4, 0});
    expectNear(spline->controlPoints[3], {2 * std::numbers::sqrt2, std::numbers::sqrt2});
    expectNear(spline->controlPoints.back(), {0, 3});
    EXPECT_NEAR(spline->weights[1], 0.9492530216741911, 1e-12);
    EXPECT_TRUE(spline->fitPoints.empty());
}

TEST(JoinCurves, ASplineSourceTakesLinesEllipticalArcsSplinesAndPolylines) {
    // J2 of autocad-curve-modifica: the spline, then the line and the
    // elliptical arc, which join at its start.
    Spline source = cubic({{160, 420.0000000000001},
                           {162.9166666666666, 427.0833333333333},
                           {168.75, 441.25},
                           {179.5833333333333, 430.4166666666666},
                           {185, 425}},
                          {0, 0, 0, 0, 18.02775637731994, 36.0555127546399, 36.0555127546399,
                           36.0555127546399, 36.0555127546399});
    source.z = 7;
    source.flags = kSplinePlanar | kSplineFitMethod | kSplineKnotsChord;
    source.fitPoints = {{160, 420}, {170, 435}, {185, 425}};
    const std::array<Entity, 3> j2{source, Line{{110, 420}, {130, 420}},
                                   ellipticalArc({145, 420}, {15, 0}, 0.4, kPi, kTwoPi)};
    const auto joined = joinToSource(j2, kMillimetres);
    const auto* spline = joinedSpline(joined, true);
    ASSERT_NE(spline, nullptr);
    EXPECT_EQ(got(joined)->consumed, (std::vector<std::size_t>{2, 1}));
    EXPECT_EQ(spline->flags, kSplinePlanar | kSplineRational);
    EXPECT_TRUE(spline->fitPoints.empty());
    EXPECT_EQ(spline->z, 7.0);
    EXPECT_EQ(spline->controlPoints.front(), (Vec2{110, 420}));
    EXPECT_EQ(spline->controlPoints.back(), (Vec2{185, 425}));
    const auto multiple = join(j2, kMillimetres);
    const auto* interactive = got(multiple);
    ASSERT_NE(interactive, nullptr);
    EXPECT_EQ(interactive->source, got(joined)->source);

    // J3: two splines, a nonrational spline.
    const Spline second = cubic({{235, 415},
                                 {240.1124268425444, 422.4784903319148},
                                 {250.8717137000751, 438.2172432217839},
                                 {260.1371607479042, 421.023758204936},
                                 {265, 412}},
                                {0, 0, 0, 0, 21.213203435596427, 44.64395246331639,
                                 44.64395246331639, 44.64395246331639, 44.64395246331639});
    Spline first = autocadJ4Spline();
    for (auto& point : first.controlPoints) {
        point.x -= 100;
    }
    const std::array<Entity, 2> j3{first, second};
    const auto twoSplines = joinToSource(j3, kMillimetres);
    const auto* splines = joinedSpline(twoSplines, true);
    ASSERT_NE(splines, nullptr);
    EXPECT_EQ(splines->flags, kSplinePlanar);
    EXPECT_TRUE(splines->weights.empty());
    expectKnots(*splines, {0, 0, 0, 0, 18.02775637731994, 36.0555127546399, 36.0555127546399,
                           36.0555127546399, 57.26871619023632, 80.69946521795627,
                           80.69946521795627, 80.69946521795627, 80.69946521795627});
    EXPECT_EQ(splines->controlPoints.size(), 9U);

    // J4: a spline and a line, rational with every weight 1.
    const std::array<Entity, 2> j4{autocadJ4Spline(), Line{{335, 415}, {360, 430}}};
    const auto splineAndLine = joinToSource(j4, kMillimetres);
    const auto* withLine = joinedSpline(splineAndLine, true);
    ASSERT_NE(withLine, nullptr);
    expectKnots(*withLine, {0, 0, 0, 0, 18.02775637731994, 36.0555127546399, 36.0555127546399,
                            36.0555127546399, 37.0555127546399, 37.0555127546399, 37.0555127546399,
                            37.0555127546399});
    ASSERT_EQ(withLine->controlPoints.size(), 8U);
    expectNear(withLine->controlPoints[5], {343.3333333333333, 420});
    EXPECT_EQ(withLine->weights, std::vector<double>(8, 1.0));
}

TEST(JoinCurves, APolylineEntersPieceByPieceInEitherDirection) {
    // J4 of autocad-curve-modifica-2.
    const Spline source = cubic({{192.6, 412.3},
                                 {195.7960390094179, 420.1319290676218},
                                 {202.0982723851129, 435.5756219076011},
                                 {211.9462215851242, 422.2619406864576},
                                 {216.8, 415.7}},
                                {0, 0, 0, 0, 19.22134230484434, 37.9023487017171, 37.9023487017171,
                                 37.9023487017171, 37.9023487017171});
    const Polyline forward{{{{216.8, 415.7}}, {{229.3, 429.1}}, {{241.5, 413.6}}}};
    const Polyline backward{{{{241.5, 413.6}}, {{229.3, 429.1}}, {{216.8, 415.7}}}};
    const std::array<Entity, 2> inOrder{source, forward};
    const std::array<Entity, 2> reversed{source, backward};
    const auto first = joinToSource(inOrder, kMillimetres);
    const auto second = joinToSource(reversed, kMillimetres);
    const auto* spline = joinedSpline(first, true);
    const auto* other = joinedSpline(second, true);
    ASSERT_NE(spline, nullptr);
    ASSERT_NE(other, nullptr);
    EXPECT_EQ(*spline, *other);
    ASSERT_EQ(spline->controlPoints.size(), 11U);
    expectNear(spline->controlPoints[7], {229.3, 429.1});
    expectNear(spline->controlPoints.back(), {241.5, 413.6});
    expectKnots(*spline, {0, 0, 0, 0, 19.22134230484434, 37.9023487017171, 37.9023487017171,
                          37.9023487017171, 38.9023487017171, 38.9023487017171, 38.9023487017171,
                          39.9023487017171, 39.9023487017171, 39.9023487017171, 39.9023487017171});
}

TEST(JoinCurves, ASplineReversedAfterALineMakesANewSpline) {
    const std::array<Entity, 2> entities{Line{{360, 430}, {335, 415}}, autocadJ4Spline()};
    const auto result = join(entities, kMillimetres);
    const auto* spline = joinedSpline(result, false);
    ASSERT_NE(spline, nullptr);
    EXPECT_EQ(got(result)->consumed, (std::vector<std::size_t>{1}));
    EXPECT_EQ(spline->controlPoints.front(), (Vec2{360, 430}));
    EXPECT_EQ(spline->controlPoints.back(), (Vec2{310, 410}));
    expectKnots(*spline, {0, 0, 0, 0, 1, 1, 1, 19.02775637731996, 37.0555127546399,
                          37.0555127546399, 37.0555127546399, 37.0555127546399});
}

TEST(JoinCurves, ClosedAndRefusedSplinesNeverJoin) {
    const Line line{{10, 0}, {20, 0}};
    Spline closed = cubic({{0, 0}, {5, 5}, {5, -5}, {0, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    const Spline point = cubic({{10, 0}, {10, 0}, {10, 0}, {10, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    Spline heavy = cubic({{10, 0}, {12, 1}, {15, 1}, {20, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    heavy.flags |= kSplineRational;
    heavy.weights = {1, 2000000, 1, 1};
    const Spline straight = straightCubic({0, 0}, {10, 0});
    for (const bool flag : {false, true}) {
        closed.flags = flag ? (kSplinePlanar | kSplineClosed) : kSplinePlanar;
        const std::array<Entity, 2> entities{closed, line};
        EXPECT_FALSE(join(entities, kMillimetres));
        EXPECT_FALSE(joinToSource(entities, kMillimetres));
        EXPECT_FALSE(joinIntoSpline(entities, kMillimetres));
    }
    for (const auto& refused : {point, heavy}) {
        const std::array<Entity, 2> asSource{refused, straight};
        EXPECT_FALSE(join(asSource, kMillimetres));
        EXPECT_FALSE(joinToSource(asSource, kMillimetres));
        const std::array<Entity, 2> asOther{straight, refused};
        EXPECT_FALSE(join(asOther, kMillimetres));
        EXPECT_FALSE(joinToSource(asOther, kMillimetres));
    }
}

TEST(JoinCurves, TheFirstObjectChosenKeepsItsDirectionAndIdentity) {
    // A red line (10,0)->(0,0) chosen first, then a blue spline
    // (10,0)->(20,0): a new spline (20,0)->(0,0), consumed = {1}.
    const Line line{{10, 0}, {0, 0}};
    Spline spline = straightCubic({10, 0}, {20, 0});
    spline.z = 7;
    const std::array<Entity, 3> lineFirst{line, spline, Line{{100, 0}, {110, 0}}};
    const auto created = join(lineFirst, kMillimetres);
    const auto* fromLine = joinedSpline(created, false);
    ASSERT_NE(fromLine, nullptr);
    EXPECT_EQ(got(created)->consumed, (std::vector<std::size_t>{1}));
    EXPECT_EQ(fromLine->controlPoints.front(), (Vec2{20, 0}));
    EXPECT_EQ(fromLine->controlPoints.back(), (Vec2{0, 0}));
    EXPECT_EQ(fromLine->z, 0.0);
    expectKnots(*fromLine, {0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 2});

    // The spline chosen first stays the same entity.
    const std::array<Entity, 2> splineFirst{spline, line};
    const auto replaced = join(splineFirst, kMillimetres);
    const auto* kept = joinedSpline(replaced, true);
    ASSERT_NE(kept, nullptr);
    EXPECT_EQ(got(replaced)->consumed, (std::vector<std::size_t>{1}));
    EXPECT_EQ(kept->controlPoints.front(), (Vec2{0, 0}));
    EXPECT_EQ(kept->controlPoints.back(), (Vec2{20, 0}));
    EXPECT_EQ(kept->z, 7.0);

    // Lines alone stay a polyline, even with a spline chosen that does not
    // touch them.
    const std::array<Entity, 3> linesOnly{Line{{0, 0}, {10, 0}}, Line{{10, 0}, {10, 10}},
                                          straightCubic({50, 0}, {60, 0})};
    const auto chained = join(linesOnly, kMillimetres);
    const auto* polyline = got(chained);
    ASSERT_NE(polyline, nullptr);
    EXPECT_TRUE(polyline->created && std::holds_alternative<Polyline>(*polyline->created));
    EXPECT_EQ(polyline->consumed, (std::vector<std::size_t>{1}));
}

TEST(JoinCurves, AJunctionStaysOnTheEndOfThePieceBefore) {
    const Spline spline = straightCubic({0, 0}, {10, 0});
    const Vec2 shifted{10 + 5e-7, 0};
    const std::array<Entity, 2> forward{spline, Line{shifted, {20, 0}}};
    for (const auto& result : {join(forward, kMillimetres), joinToSource(forward, kMillimetres),
                               joinIntoSpline(forward, kMillimetres)}) {
        const auto* joined = joinedSpline(result, true);
        ASSERT_NE(joined, nullptr);
        ASSERT_EQ(joined->controlPoints.size(), 7U);
        EXPECT_EQ(joined->controlPoints[3], (Vec2{10, 0}));
        EXPECT_TRUE(kMillimetres.coincident(joined->controlPoints[3], shifted));
        EXPECT_EQ(joined->controlPoints.back(), (Vec2{20, 0}));
    }

    // In the reverse order the line comes first, and its end stays.
    const std::array<Entity, 2> backward{Line{{20, 0}, shifted}, spline};
    for (const auto& result :
         {join(backward, kMillimetres), joinIntoSpline(backward, kMillimetres)}) {
        const auto* joined = joinedSpline(result, false);
        ASSERT_NE(joined, nullptr);
        ASSERT_EQ(joined->controlPoints.size(), 7U);
        EXPECT_EQ(joined->controlPoints[3], shifted);
        EXPECT_TRUE(kMillimetres.coincident(joined->controlPoints[3], {10, 0}));
        EXPECT_EQ(joined->controlPoints.back(), (Vec2{0, 0}));
    }

    // In metres the two ends do not touch.
    const ToleranceRule metres{6};
    EXPECT_FALSE(join(forward, metres));
    EXPECT_FALSE(joinToSource(forward, metres));
}

}  // namespace
}  // namespace tg::core
