// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/document.hpp"
#include "tg/core/entity_properties.hpp"
#include "tg/core/entity_record.hpp"
#include "tg/core/generated.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/vec2.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <functional>
#include <type_traits>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

// The skeleton of the SPLINE (docs/tappe/0.8.2/PT5-scheletro.md): the type
// and its place in the variants. Since docs/tappe/0.8.2/PT6-spline-core.md
// the type is supported (spline_test.cpp).

/// A spline with every field set to a value other than its default.
Spline everyFieldSet() {
    Spline spline;
    spline.degree = 2;
    spline.flags = kSplinePlanar | kSplineRational;
    spline.knots = {0, 0, 0, 1, 1, 1};
    spline.controlPoints = {{1, 0}, {1, 1}, {0, 1}};
    spline.weights = {1, 0.5, 1};
    spline.fitPoints = {{1, 0}, {0, 1}};
    spline.startTangent = Vec2{0, 1};
    spline.endTangent = Vec2{-1, 0};
    spline.knotTolerance = 1e-8;
    spline.controlTolerance = 1e-9;
    spline.fitTolerance = 0.5;
    spline.z = 3;
    spline.fitByTecnigrafo = true;
    return spline;
}

TEST(SplineSkeleton, TheDefaultsAreThoseOfTheCard) {
    const Spline spline;
    EXPECT_EQ(spline.degree, 3);
    EXPECT_EQ(spline.flags, kSplinePlanar);
    EXPECT_TRUE(spline.knots.empty());
    EXPECT_TRUE(spline.controlPoints.empty());
    EXPECT_TRUE(spline.weights.empty());
    EXPECT_TRUE(spline.fitPoints.empty());
    EXPECT_FALSE(spline.startTangent.has_value());
    EXPECT_FALSE(spline.endTangent.has_value());
    EXPECT_EQ(spline.knotTolerance, 1e-9);
    EXPECT_EQ(spline.controlTolerance, 1e-10);
    EXPECT_FALSE(spline.fitTolerance.has_value());
    EXPECT_EQ(spline.z, 0.0);
    EXPECT_FALSE(spline.fitByTecnigrafo);
}

TEST(SplineSkeleton, TheFlagsAreTheBitsOfGroup70) {
    EXPECT_EQ(kSplineClosed, 1U);
    EXPECT_EQ(kSplinePeriodic, 2U);
    EXPECT_EQ(kSplineRational, 4U);
    EXPECT_EQ(kSplinePlanar, 8U);
    EXPECT_EQ(kSplineLinear, 16U);
    EXPECT_EQ(kSplineKnotsChord, 32U);
    EXPECT_EQ(kSplineKnotsSquareRoot, 64U);
    EXPECT_EQ(kSplineKnotsUniform, 128U);
    EXPECT_EQ(kSplineFitMethod, 1024U);
}

TEST(SplineSkeleton, ADefaultSplineIsNotSupported) {
    const Spline spline;
    EXPECT_FALSE(supported(spline));
    EXPECT_FALSE(isSupported(Entity{spline}));
}

TEST(SplineSkeleton, ASplineWithEveryFieldSetIsSupported) {
    // docs/tappe/0.8.2/PT6-spline-core.md, point 6: the type is realized.
    const Spline spline = everyFieldSet();
    EXPECT_TRUE(supported(spline));
    EXPECT_TRUE(isSupported(Entity{spline}));
}

TEST(SplineSkeleton, EqualityComparesEveryField) {
    const Spline base = everyFieldSet();
    EXPECT_EQ(base, everyFieldSet());
    // One change per field: each one alone makes the splines differ.
    const std::vector<std::function<void(Spline&)>> changes{
        [](Spline& s) { s.degree = 3; },
        [](Spline& s) { s.flags = kSplinePlanar; },
        [](Spline& s) { s.knots.back() = 2; },
        [](Spline& s) { s.controlPoints.back() = Vec2{0, 2}; },
        [](Spline& s) { s.weights.at(1) = 0.75; },
        [](Spline& s) { s.fitPoints.pop_back(); },
        [](Spline& s) { s.startTangent.reset(); },
        [](Spline& s) { s.endTangent = Vec2{1, 0}; },
        [](Spline& s) { s.knotTolerance = 1e-9; },
        [](Spline& s) { s.controlTolerance = 1e-10; },
        [](Spline& s) { s.fitTolerance.reset(); },
        [](Spline& s) { s.z = 0; },
        [](Spline& s) { s.fitByTecnigrafo = false; },
    };
    for (std::size_t i = 0; i < changes.size(); ++i) {
        Spline changed = base;
        changes.at(i)(changed);
        EXPECT_NE(changed, base) << "field " << i;
        EXPECT_FALSE(changed == base) << "field " << i;
    }
}

TEST(SplineSkeleton, TheTypeNameIsTheDxfOne) {
    EXPECT_EQ(entityTypeName(Entity{Spline{}}), "SPLINE");
}

TEST(SplineSkeleton, TheEntityHasTheTypeAfterHatch) {
    // Hatch is the twelfth alternative, Spline the thirteenth and last.
    static_assert(std::is_same_v<std::variant_alternative_t<11, Entity>, Hatch>);
    static_assert(std::is_same_v<std::variant_alternative_t<12, Entity>, Spline>);
    static_assert(std::variant_size_v<Entity> == 13);
    EXPECT_EQ(Entity{Spline{}}.index(), Entity{Hatch{}}.index() + 1);
}

TEST(SplineSkeleton, TheGeneratedShapeHasTheTypeAfterEllipse) {
    static_assert(std::is_same_v<std::variant_alternative_t<3, GeneratedShape>, Ellipse>);
    static_assert(std::is_same_v<std::variant_alternative_t<4, GeneratedShape>, Spline>);
    EXPECT_EQ(GeneratedShape{Spline{}}.index(), GeneratedShape{Ellipse{}}.index() + 1);
}

}  // namespace
}  // namespace tg::core
