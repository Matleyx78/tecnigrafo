// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/lengthen.hpp"

#include "tg/core/arc.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/line.hpp"
#include "tg/core/math.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <array>

namespace tg::core {
namespace {
const ToleranceRule kRule{Document::kDefaultUnits};

const Polyline& changedPolyline(const Entity& entity) {
    return std::get<Polyline>(entity);
}

void expectRefusedUnchanged(const Entity& entity, EntityEnd end, LengthenChange change,
                            const char* message) {
    const LengthenResult result = lengthened(entity, end, change, kRule);
    EXPECT_EQ(result.outcome, LengthenOutcome::Refused);
    EXPECT_EQ(result.message, message);
    EXPECT_FALSE(result.entity);
}

TEST(Lengthen, MeasuresSupportedCurvesAndChangesEitherLineEnd) {
    const Entity line = Line{.start = {0, 0}, .end = {10, 0}};
    EXPECT_EQ(lengthOf(line), 10.0);
    EXPECT_FALSE(includedAngleOf(line));
    auto result =
        lengthened(line, EntityEnd::End, {.kind = LengthenKind::Delta, .value = 5.0}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    const Entity longer = Line{.start = {0, 0}, .end = {15, 0}};
    EXPECT_EQ(result.entity, longer);
    result =
        lengthened(line, EntityEnd::Start, {.kind = LengthenKind::Percent, .value = 50.0}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    const Entity shorter = Line{.start = {5, 0}, .end = {10, 0}};
    EXPECT_EQ(result.entity, shorter);
}

TEST(Lengthen, ChangesArcAndRejectsInvalidResults) {
    const Entity arc = Arc{.center = {0, 0}, .radius = 10, .startAngle = 0, .endAngle = kPi / 2.0};
    auto result = lengthened(arc, EntityEnd::End,
                             {.kind = LengthenKind::DeltaAngle, .value = kPi / 2.0}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    const Entity changedEnd = result.entity.value_or(Entity{Polyline{}});
    EXPECT_DOUBLE_EQ(std::get<Arc>(changedEnd).endAngle, kPi);
    result = lengthened(arc, EntityEnd::Start,
                        {.kind = LengthenKind::TotalAngle, .value = kPi / 4.0}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    const Entity changedStart = result.entity.value_or(Entity{Polyline{}});
    EXPECT_DOUBLE_EQ(std::get<Arc>(changedStart).startAngle, kPi / 4.0);
    EXPECT_EQ(lengthened(arc, EntityEnd::End, {LengthenKind::TotalAngle, kTwoPi}, kRule).message,
              "Invalid angle.");
    EXPECT_EQ(lengthened(arc, EntityEnd::End, {LengthenKind::Delta, -20.0}, kRule).message,
              "Results in zero length geometry.");
    const std::optional<double> arcLength = lengthOf(arc);
    ASSERT_TRUE(arcLength);
    expectRefusedUnchanged(arc, EntityEnd::End, {LengthenKind::Delta, -arcLength.value_or(0.0)},
                           "Results in zero length geometry.");
}

TEST(Lengthen, AppliesReferenceDeltaToLineArcAndPolyline) {
    const Entity line = Line{.start = {5, 600}, .end = {35, 608}};
    const auto lineResult = lengthened(line, EntityEnd::End, {LengthenKind::Delta, 4.2}, kRule);
    ASSERT_EQ(lineResult.outcome, LengthenOutcome::Done);
    ASSERT_TRUE(lineResult.entity);
    const Entity changedLineEntity = lineResult.entity.value_or(Entity{Polyline{}});
    const auto& changedLine = std::get<Line>(changedLineEntity);
    EXPECT_NEAR(changedLine.end.x, 39.05818674632524, 1e-12);
    EXPECT_NEAR(changedLine.end.y, 609.0821831323534, 1e-12);

    const Entity arc = Arc{.center = {62, 600}, .radius = 12, .startAngle = 0, .endAngle = kPi};
    const auto arcResult = lengthened(arc, EntityEnd::Start, {LengthenKind::Delta, 4.2}, kRule);
    ASSERT_EQ(arcResult.outcome, LengthenOutcome::Done);
    ASSERT_TRUE(arcResult.entity);
    const Entity changedArc = arcResult.entity.value_or(Entity{Polyline{}});
    EXPECT_NEAR(std::get<Arc>(changedArc).startAngle, degreesToRadians(339.9464771704212), 1e-12);

    Polyline polyline;
    polyline.addVertex({90, 600});
    polyline.addVertex({110, 600});
    polyline.addVertex({110, 614});
    const auto polylineResult =
        lengthened(polyline, EntityEnd::End, {LengthenKind::Delta, 4.2}, kRule);
    ASSERT_EQ(polylineResult.outcome, LengthenOutcome::Done);
    ASSERT_TRUE(polylineResult.entity);
    const Entity changedPolylineEntity = polylineResult.entity.value_or(Entity{Line{}});
    EXPECT_EQ(changedPolyline(changedPolylineEntity).vertices().back().position,
              (Vec2{110, 618.2}));
}

TEST(Lengthen, UsesWholePolylineLengthButOnlyChangesTheEndSegment) {
    Polyline polyline;
    polyline.addVertex({0, 0});
    polyline.addVertex({20, 0});
    polyline.addVertex({20, 14});
    auto result = lengthened(polyline, EntityEnd::End,
                             {.kind = LengthenKind::Percent, .value = 117.0}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    const Entity percent = result.entity.value_or(Entity{Line{}});
    EXPECT_NEAR(std::get<Polyline>(percent).length(), 39.78, 1e-12);
    result = lengthened(polyline, EntityEnd::Start, {.kind = LengthenKind::Percent, .value = 117.0},
                        kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    ASSERT_TRUE(result.entity);
    const Entity percentStart = result.entity.value_or(Entity{Line{}});
    EXPECT_NEAR(changedPolyline(percentStart).length(), 39.78, 1e-12);
    result =
        lengthened(polyline, EntityEnd::Start, {.kind = LengthenKind::Total, .value = 47.3}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    const Entity totalEntity = result.entity.value_or(Entity{Line{}});
    EXPECT_NEAR(std::get<Polyline>(totalEntity).length(), 47.3, 1e-12);
    result =
        lengthened(polyline, EntityEnd::End, {.kind = LengthenKind::Total, .value = 47.3}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    ASSERT_TRUE(result.entity);
    const Entity totalEnd = result.entity.value_or(Entity{Line{}});
    EXPECT_NEAR(changedPolyline(totalEnd).length(), 47.3, 1e-12);
    for (const double total : {20.0, 15.0}) {
        result = lengthened(polyline, EntityEnd::End, {.kind = LengthenKind::Total, .value = total},
                            kRule);
        EXPECT_EQ(result.outcome, LengthenOutcome::Refused);
        EXPECT_EQ(result.message, "Results in zero length geometry.");
    }
    expectRefusedUnchanged(polyline, EntityEnd::End, {LengthenKind::Percent, 50.0},
                           "Results in zero length geometry.");
    expectRefusedUnchanged(polyline, EntityEnd::Start, {LengthenKind::Total, 14.0},
                           "Results in zero length geometry.");
}

TEST(Lengthen, ChangesCurvedSegmentsAtBothPolylineEnds) {
    Polyline polyline;
    polyline.addVertex({0, 0}, 1.0);
    polyline.addVertex({2, 0});
    polyline.addVertex({4, 0}, -1.0);
    polyline.addVertex({6, 0});

    auto result = lengthened(polyline, EntityEnd::Start, {LengthenKind::Delta, 1.0}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    ASSERT_TRUE(result.entity);
    const Entity changedStartEntity = result.entity.value_or(Entity{Line{}});
    const Polyline& changedStart = changedPolyline(changedStartEntity);
    EXPECT_GT(changedStart.vertices()[0].bulge, 1.0);
    EXPECT_EQ(changedStart.vertices()[2].bulge, -1.0);

    result = lengthened(polyline, EntityEnd::End, {LengthenKind::Delta, 1.0}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    ASSERT_TRUE(result.entity);
    const Entity changedEndEntity = result.entity.value_or(Entity{Line{}});
    const Polyline& changedEnd = changedPolyline(changedEndEntity);
    EXPECT_EQ(changedEnd.vertices()[0].bulge, 1.0);
    EXPECT_LT(changedEnd.vertices()[2].bulge, -1.0);
}

TEST(Lengthen, RejectsArcSweepsAtOrBeyondFullCircleAtBothEnds) {
    const Entity arc =
        Arc{.center = {0, 0}, .radius = 10, .startAngle = 0, .endAngle = degreesToRadians(300)};
    const std::array changes = {
        LengthenChange{LengthenKind::Total, 70.0}, LengthenChange{LengthenKind::Percent, 125.0},
        LengthenChange{LengthenKind::Delta, 20.0}, LengthenChange{LengthenKind::Percent, 120.0}};
    for (const EntityEnd end : {EntityEnd::Start, EntityEnd::End}) {
        for (const LengthenChange change : changes) {
            expectRefusedUnchanged(arc, end, change, "Invalid angle.");
        }
    }
}

// L3, L4, L8 and L9 of autocad-break-lengthen, as recorded by RT22.
Ellipse measuredArc() {
    return {{88.3, 85.4}, {19.29999999999999, 0}, 0.4093264248704664, 0, 2.187519862270923};
}

Ellipse measuredEllipse() {
    return {{279.6, 87.3}, {15.79999999999994, 0}, 0.3924050632911404, 0, kTwoPi};
}

Spline measuredSpline(bool closed = false) {
    Spline spline;
    if (closed) {
        spline.flags |= kSplineClosed | kSplinePeriodic;
        const double inner1 = 22.2793626479754;
        const double inner2 = 42.57443594175781;
        const double last = 72.53474301628563;
        spline.knots = {0, 0, 0, 0, inner1, inner2, last, last, last, last};
        spline.controlPoints = {{309.2, 81.3},
                                {309.7507620605282, 88.7060031984131},
                                {322.2372139968228, 105.9928760255288},
                                {354.5898285846773, 76.97232563543268},
                                {308.4593594027285, 71.34073260419075},
                                {309.2, 81.3}};
    } else {
        const double inner1 = 18.38613608129777;
        const double inner2 = 35.58206583225921;
        const double last = 53.19598078606775;
        spline.knots = {0, 0, 0, 0, inner1, inner2, last, last, last, last};
        spline.controlPoints = {{121.4, 80.6},
                                {125.0922012897677, 88.20814332050263},
                                {132.2375932730297, 102.9319251577727},
                                {146.9705815474059, 76.09413461284541},
                                {155.1574255362783, 89.24540615194444},
                                {159.3, 95.9}};
    }
    return spline;
}

TEST(Lengthen, MeasuresEllipsesAndSplinesFromTheAutoCadCases) {
    // Corpus: ellisse-lunghezza-autocad-l3-arco / -l8-intera and lunghezza-spline-l4 / -l9.
    const std::array<Entity, 4> entities = {measuredArc(), measuredSpline(), measuredEllipse(),
                                            measuredSpline(true)};
    const std::array expected = {33.6047, 55.4623, 72.4463, 82.57845806905125};
    for (std::size_t i = 0; i < entities.size(); ++i) {
        const auto length = lengthOf(entities.at(i));
        ASSERT_TRUE(length);
        EXPECT_NEAR(length.value_or(0.0), expected.at(i), i == 3 ? 4e-10 : 5e-5);
        EXPECT_FALSE(includedAngleOf(entities.at(i)));
    }
    for (const Entity& entity : {Entity{measuredEllipse()}, Entity{measuredSpline(true)}}) {
        EXPECT_EQ(lengthened(entity, EntityEnd::End, {LengthenKind::Delta, 1}, kRule).outcome,
                  LengthenOutcome::NotHandled);
    }
}

TEST(Lengthen, EllipticalArcLengthModesChangeEitherEndAndKeepTheOtherFixed) {
    const Ellipse arc{{0, 0}, {10, 0}, 0.5, degreesToRadians(50), degreesToRadians(160)};
    const auto oldLength = lengthOf(arc);
    ASSERT_TRUE(oldLength);
    const std::array changes = {LengthenChange{LengthenKind::Delta, 2},
                                LengthenChange{LengthenKind::Percent, 80},
                                LengthenChange{LengthenKind::Total, 5}};
    const double oldLengthValue = oldLength.value_or(0.0);
    const std::array expected = {oldLengthValue + 2, oldLengthValue * 0.8, 5.0};
    for (const EntityEnd end : {EntityEnd::Start, EntityEnd::End}) {
        for (std::size_t i = 0; i < changes.size(); ++i) {
            const auto result = lengthened(arc, end, changes.at(i), kRule);
            ASSERT_EQ(result.outcome, LengthenOutcome::Done);
            ASSERT_TRUE(result.entity);
            const Entity changedEntity = result.entity.value_or(Entity{Line{}});
            const auto measured = lengthOf(changedEntity);
            ASSERT_TRUE(measured);
            EXPECT_NEAR(measured.value_or(0.0), expected.at(i), 1e-9);
            const auto& changed = std::get<Ellipse>(changedEntity);
            if (end == EntityEnd::Start) {
                EXPECT_DOUBLE_EQ(changed.endParameter, arc.endParameter);
            } else {
                EXPECT_DOUBLE_EQ(changed.startParameter, arc.startParameter);
            }
        }
    }
}

TEST(Lengthen, EllipticalArcAngleModesUseParametersAtEitherEnd) {
    const Ellipse arc{{0, 0}, {10, 0}, 0.5, degreesToRadians(50), degreesToRadians(160)};
    for (const EntityEnd end : {EntityEnd::Start, EntityEnd::End}) {
        for (const double delta : {23.0, -23.0}) {
            const auto result =
                lengthened(arc, end, {LengthenKind::DeltaAngle, degreesToRadians(delta)}, kRule);
            ASSERT_EQ(result.outcome, LengthenOutcome::Done);
            ASSERT_TRUE(result.entity);
            const Entity changedEntity = result.entity.value_or(Entity{Line{}});
            const auto& changed = std::get<Ellipse>(changedEntity);
            EXPECT_NEAR(changed.startParameter,
                        degreesToRadians(end == EntityEnd::Start ? 50 - delta : 50), 1e-12);
            EXPECT_NEAR(changed.endParameter,
                        degreesToRadians(end == EntityEnd::End ? 160 + delta : 160), 1e-12);
        }
        const auto result = lengthened(arc, end, {LengthenKind::TotalAngle, kPi / 2}, kRule);
        ASSERT_EQ(result.outcome, LengthenOutcome::Done);
        ASSERT_TRUE(result.entity);
        const Entity changedEntity = result.entity.value_or(Entity{Line{}});
        const auto& changed = std::get<Ellipse>(changedEntity);
        const double expectedStart = degreesToRadians(end == EntityEnd::Start ? 70 : 50);
        const double expectedEnd = degreesToRadians(end == EntityEnd::End ? 140 : 160);
        EXPECT_NEAR(changed.startParameter, expectedStart, 1e-12);
        EXPECT_NEAR(changed.endParameter, expectedEnd, 1e-12);
        // The exact full turn omitted by RT22: preserve this arithmetic order.
        for (const double delta : {250.0, 260.0, 360.0, 400.0}) {
            const LengthenChange change{LengthenKind::DeltaAngle, degreesToRadians(delta)};
            expectRefusedUnchanged(arc, end, change, "Invalid angle.");
        }
        expectRefusedUnchanged(arc, end, {LengthenKind::DeltaAngle, degreesToRadians(-120)},
                               "Results in zero length geometry.");
    }
}

TEST(Lengthen, EllipticalArcLengthBeyondOneTurnIsSilentAndCrossingZeroKeepsEndAboveTwoPi) {
    const Ellipse arc{{0, 0}, {10, 0}, 0.5, 5, 7};
    for (const EntityEnd end : {EntityEnd::Start, EntityEnd::End}) {
        // Its whole ellipse is shorter than 50: L5 applies to length modes only.
        const LengthenChange total{LengthenKind::Total, 50};
        const LengthenChange delta{LengthenKind::Delta, 50};
        const LengthenChange percent{LengthenKind::Percent, 1000};
        for (const LengthenChange change : {total, delta, percent}) {
            const auto result = lengthened(arc, end, change, kRule);
            EXPECT_EQ(result.outcome, LengthenOutcome::Done);
            EXPECT_EQ(result.entity, Entity{arc});
            EXPECT_TRUE(result.message.empty());
        }
        expectRefusedUnchanged(arc, end, {LengthenKind::Total, 0},
                               "Results in zero length geometry.");
    }
    const auto result = lengthened(arc, EntityEnd::End, {LengthenKind::Total, 15}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    ASSERT_TRUE(result.entity);
    const Entity changedEntity = result.entity.value_or(Entity{Line{}});
    const auto& changed = std::get<Ellipse>(changedEntity);
    EXPECT_GT(changed.endParameter, kTwoPi);
    EXPECT_DOUBLE_EQ(changed.startParameter, 5);
    const auto length = lengthOf(changed);
    ASSERT_TRUE(length);
    EXPECT_NEAR(length.value_or(0.0), 15, 1e-9);
}

TEST(Lengthen, SplineTotalShortensEitherEndAndDropsFitData) {
    Spline spline;
    spline.degree = 2;
    spline.knots = {0, 0, 0, 1, 1, 1};
    spline.controlPoints = {{0, 0}, {5, 10}, {10, 0}};
    spline.flags = kSplinePlanar | kSplineKnotsChord | kSplineFitMethod;
    spline.fitPoints = {{0, 0}, {5, 5}, {10, 0}};
    spline.fitTolerance = 0;
    const auto oldLength = lengthOf(spline);
    ASSERT_TRUE(oldLength);
    for (const EntityEnd end : {EntityEnd::Start, EntityEnd::End}) {
        const auto result = lengthened(spline, end, {LengthenKind::Total, 5}, kRule);
        ASSERT_EQ(result.outcome, LengthenOutcome::Done);
        ASSERT_TRUE(result.entity);
        const Entity changedEntity = result.entity.value_or(Entity{Line{}});
        const auto& changed = std::get<Spline>(changedEntity);
        const auto length = lengthOf(changed);
        ASSERT_TRUE(length);
        EXPECT_NEAR(length.value_or(0.0), 5, 1e-9);
        EXPECT_EQ(changed.flags, 1288U);
        EXPECT_TRUE(changed.fitPoints.empty());
        EXPECT_FALSE(changed.fitTolerance);
        if (end == EntityEnd::Start) {
            EXPECT_EQ(changed.controlPoints.back(), spline.controlPoints.back());
        } else {
            EXPECT_EQ(changed.controlPoints.front(), spline.controlPoints.front());
        }
        expectRefusedUnchanged(spline, end, {LengthenKind::Total, 0},
                               "Results in zero length geometry.");
        expectRefusedUnchanged(spline, end, {LengthenKind::Total, oldLength.value_or(0.0) + 1},
                               "Cannot LENGTHEN this object.");
        expectRefusedUnchanged(spline, end, {LengthenKind::Delta, -1},
                               "Cannot LENGTHEN this object.");
        expectRefusedUnchanged(spline, end, {LengthenKind::Percent, 80},
                               "Cannot LENGTHEN this object.");
        EXPECT_EQ(
            lengthened(spline, end, {LengthenKind::Total, oldLength.value_or(0.0)}, kRule).entity,
            Entity{spline});
    }
}

TEST(Lengthen, SplineRejectedBySolidSpaceHasNoLength) {
    Spline spline;
    spline.degree = 1;
    spline.knots = {0, 0, 1, 1, 2, 2};
    spline.controlPoints = {{0, 0}, {1, 0}, {2, 0}, {3, 0}};
    ASSERT_TRUE(supported(spline));
    ASSERT_FALSE(acceptedBySolidSpace(spline));
    EXPECT_EQ(lengthOf(spline), std::nullopt);
}

}  // namespace
}  // namespace tg::core
