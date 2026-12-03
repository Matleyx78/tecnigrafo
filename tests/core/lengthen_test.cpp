// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/lengthen.hpp"

#include "tg/core/arc.hpp"
#include "tg/core/line.hpp"
#include "tg/core/math.hpp"
#include "tg/core/polyline.hpp"

#include <gtest/gtest.h>

namespace tg::core {
namespace {
const ToleranceRule kRule{Document::kDefaultUnits};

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
    result =
        lengthened(polyline, EntityEnd::Start, {.kind = LengthenKind::Total, .value = 47.3}, kRule);
    ASSERT_EQ(result.outcome, LengthenOutcome::Done);
    const Entity totalEntity = result.entity.value_or(Entity{Line{}});
    EXPECT_NEAR(std::get<Polyline>(totalEntity).length(), 47.3, 1e-12);
    for (const double total : {20.0, 15.0}) {
        result = lengthened(polyline, EntityEnd::End, {.kind = LengthenKind::Total, .value = total},
                            kRule);
        EXPECT_EQ(result.outcome, LengthenOutcome::Refused);
        EXPECT_EQ(result.message, "Results in zero length geometry.");
    }
}
}  // namespace
}  // namespace tg::core
