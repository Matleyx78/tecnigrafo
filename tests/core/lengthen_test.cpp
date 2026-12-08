// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/lengthen.hpp"

#include "tg/core/arc.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/line.hpp"
#include "tg/core/math.hpp"
#include "tg/core/polyline.hpp"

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

TEST(Lengthen, MeasuresAndChangesEllipseArcsAtBothEnds) {
    const Entity ellipse =
        Ellipse{{0, 0}, {10, 0}, 0.5, degreesToRadians(50), degreesToRadians(160)};
    ASSERT_TRUE(lengthOf(ellipse));
    EXPECT_FALSE(includedAngleOf(ellipse));

    auto result = lengthened(ellipse, EntityEnd::Start,
                             {LengthenKind::DeltaAngle, degreesToRadians(23)}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    ASSERT_TRUE(result.entity);
    EXPECT_NEAR(std::get<Ellipse>(*result.entity).startParameter, degreesToRadians(27), 1e-12);

    result = lengthened(ellipse, EntityEnd::End, {LengthenKind::DeltaAngle, degreesToRadians(250)},
                        kRule);
    EXPECT_EQ(result.outcome, LengthenOutcome::Refused);
    EXPECT_EQ(result.message, "Invalid angle.");
}
}  // namespace
}  // namespace tg::core
