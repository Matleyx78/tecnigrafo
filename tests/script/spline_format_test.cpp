// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "new_entities_format.hpp"
#include "text.hpp"
#include "tg/core/spline.hpp"
#include "tg/script/entity_reader.hpp"
#include "tg/script/report.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace tg::script {
namespace {

std::string written(const core::Spline& spline) {
    std::string line;
    writeEntity(core::Entity{spline}, line);
    return line;
}

std::variant<core::Entity, EntityError> readUnchecked(std::string_view line) {
    const std::optional<std::vector<std::string_view>> tokens = detail::splitTokens(line);
    if (!tokens || tokens->empty()) {
        return EntityError{"invalid test line"};
    }
    auto result = detail::readNewEntity(tokens->front(), {tokens->begin() + 1, tokens->end()});
    if (!result) {
        return EntityError{"unknown entity type in test"};
    }
    return std::move(result).value();
}

core::Spline roundTrip(const core::Spline& spline) {
    auto result = readUnchecked(written(spline));
    if (const auto* error = std::get_if<EntityError>(&result)) {
        ADD_FAILURE() << error->message;
        return {};
    }
    return std::get<core::Spline>(std::get<core::Entity>(std::move(result)));
}

TEST(SplineFormat, WritesAndReadsFitDataTangentsTolerancesAndZ) {
    core::Spline spline;
    spline.degree = 3;
    spline.flags |= core::kSplineFitMethod | core::kSplineKnotsChord;
    spline.knots = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    spline.controlPoints = {{11.3, 12.7}, {15.38, 23.05}, {23.12, 42.73}};
    spline.fitPoints = {{11.3, 12.7}, {24.9, 31.6}, {41.2, 18.4}};
    spline.startTangent = core::Vec2{1.0, 0.0};
    spline.endTangent = core::Vec2{0.0, -1.0};
    spline.knotTolerance = 0.85;
    spline.controlTolerance = 0.85;
    spline.fitTolerance = 0.85;
    spline.z = 7.5;
    EXPECT_EQ(roundTrip(spline), spline);
    EXPECT_EQ(written(spline),
              "SPLINE degree=3 closed=no method=fit knots-from=chord knots=0;0;0;1;1;1 "
              "control=11.3,12.7 control=15.38,23.05 control=23.12,42.73 "
              "fit=11.3,12.7 fit=24.9,31.6 fit=41.2,18.4 start-tangent=1,0 "
              "end-tangent=0,-1 knot-tolerance=0.85 control-tolerance=0.85 "
              "fit-tolerance=0.85 z=7.5");
}

TEST(SplineFormat, WritesRationalClosedPeriodicLinearAndKnotSource) {
    core::Spline spline;
    spline.degree = 1;
    spline.flags |= core::kSplineClosed | core::kSplinePeriodic | core::kSplineRational |
                    core::kSplineLinear | core::kSplineKnotsSquareRoot;
    spline.controlPoints = {{0.0, 0.0}, {1.0, 2.0}};
    spline.weights = {0.5, 2.0};
    EXPECT_EQ(roundTrip(spline), spline);
    EXPECT_EQ(written(spline),
              "SPLINE degree=1 closed=yes periodic=yes rational=yes linear=yes "
              "knots-from=square-root knots= control=0,0 weight=0.5 control=1,2 weight=2");

    spline.weights.clear();
    EXPECT_NE(written(spline).find("control=0,0 weight=1 control=1,2 weight=1"), std::string::npos);
}

TEST(SplineFormat, ReadsFieldsInAnotherOrderAndKeepsRepeatedFieldOrder) {
    const auto result = readUnchecked(
        "SPLINE fit=3,4 control=0,0 weight=2 knots=0;1 closed=yes degree=2 "
        "rational=yes control=1,1 weight=3 method=fit");
    ASSERT_TRUE(std::holds_alternative<core::Entity>(result));
    const auto& spline = std::get<core::Spline>(std::get<core::Entity>(result));
    EXPECT_EQ(spline.controlPoints, (std::vector<core::Vec2>{{0.0, 0.0}, {1.0, 1.0}}));
    EXPECT_EQ(spline.weights, (std::vector<double>{2.0, 3.0}));
    EXPECT_EQ(spline.fitPoints, (std::vector<core::Vec2>{{3.0, 4.0}}));
    EXPECT_EQ(spline.flags, core::kSplinePlanar | core::kSplineClosed | core::kSplineRational |
                                core::kSplineFitMethod);
}

TEST(SplineFormat, RejectsInvalidWeightsKnotsAndDuplicates) {
    for (const std::string_view line : {
             "SPLINE control=0,0 weight=1",
             "SPLINE rational=yes control=0,0",
             "SPLINE rational=yes weight=1 control=0,0 weight=1",
             "SPLINE knots=0;not-a-number;1",
             "SPLINE degree=2 degree=3",
         }) {
        EXPECT_TRUE(std::holds_alternative<EntityError>(readUnchecked(line))) << line;
    }
}

TEST(SplineFormat, ValidUnsupportedSplineIsRefusedAfterValidation) {
    const auto result = readEntity("SPLINE degree=11 closed=no knots=0;1");
    ASSERT_TRUE(std::holds_alternative<EntityError>(result));
    const auto& error = std::get<EntityError>(result);
    EXPECT_EQ(error.message, "SPLINE is not supported yet.");
    EXPECT_TRUE(error.notImplemented);
}

}  // namespace
}  // namespace tg::script
