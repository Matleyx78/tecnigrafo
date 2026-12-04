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

void expectRoundTrip(std::string_view expected) {
    auto result = readUnchecked(expected);
    ASSERT_TRUE(std::holds_alternative<core::Entity>(result));
    const auto& spline = std::get<core::Spline>(std::get<core::Entity>(result));
    EXPECT_EQ(roundTrip(spline), spline);
    EXPECT_EQ(written(spline), expected);
}

TEST(SplineFormat, RoundTripsSplinesCopiedFromTheAutoCadTestFiles) {
    // S1: fit points with Chord parameterization.
    expectRoundTrip(
        "SPLINE degree=3 closed=no method=fit knots-from=chord "
        "knots=0;0;0;0;23.2845442300252;44.25905256752861;68.52528424861168;"
        "94.90576946022219;94.90576946022219;94.90576946022219;94.90576946022219 "
        "control=11.3,12.7 control=15.37605064250071,23.0529565688385 "
        "control=23.12377109913396,42.73176344102557 "
        "control=42.79342043770851,5.184076247216859 "
        "control=58.57494784841378,49.99421936553621 "
        "control=68.38842763580745,26.9191634863213 control=73.5,14.9 "
        "fit=11.3,12.7 fit=24.9,31.6 fit=41.2,18.4 fit=57.8,36.1 fit=73.5,14.9");

    // S2: explicitly stored start and end tangents.
    expectRoundTrip(
        "SPLINE degree=3 closed=no method=fit knots-from=chord "
        "knots=0;0;0;0;24.48040032352411;46.48608140818949;71.35875717900274;"
        "71.35875717900274;71.35875717900274;71.35875717900274 "
        "control=11.6,52.3 control=9.604109185529648,44.3877185569211 "
        "control=27.19662087371466,92.31384074854263 "
        "control=44.6086756707811,38.21256629136583 "
        "control=55.09837901631634,83.51231248690384 control=60.1,76.90000000000002 "
        "fit=11.6,52.3 fit=26.4,71.79999999999998 fit=43.7,58.2 "
        "fit=60.1,76.90000000000002 "
        "start-tangent=-0.2445904627489805,-0.9696264773263154 "
        "end-tangent=0.6032669379568075,-0.7975393417056102");

    // S5: non-default fit tolerance.
    expectRoundTrip(
        "SPLINE degree=3 closed=no method=fit knots-from=chord "
        "knots=0;0;0;0;24.75279522798464;46.58171172812276;70.82357830861056;"
        "97.36615348299367;97.36615348299367;97.36615348299367;97.36615348299367 "
        "control=101.4,12.2 control=106.8231517825816,22.39781106764911 "
        "control=116.4286406845368,42.31435982156821 "
        "control=135.7169570012571,3.057768984416485 "
        "control=152.0183982643586,48.1384768672459 "
        "control=161.8484320249399,24.92078351550981 control=167.2,13.1 "
        "fit=101.4,12.2 fit=117.9,29.8 fit=134.6,15.7 fit=151.3,33.4 fit=167.2,13.1 "
        "fit-tolerance=0.85");

    // R1: rational weights.
    expectRoundTrip(
        "SPLINE degree=3 closed=no rational=yes knots=0;0;0;0;1;2;2;2;2 "
        "control=11.7,13.4 weight=1 control=25.2,32.1 weight=2.7 "
        "control=39.8,16.9 weight=1 control=54.1,35.3 weight=0.45 "
        "control=68.6,12.4 weight=1");

    // VC: closed and periodic control-vertex spline.
    expectRoundTrip(
        "SPLINE degree=3 closed=yes periodic=yes knots=0;0;0;0;1;2;3;4;5;5;5;5 "
        "control=132.0166666666667,17.08333333333333 "
        "control=137.1,20.56666666666667 control=141.6999999999999,33.5 "
        "control=122.3,41.79999999999998 control=107.6,29.4 control=111.2,12.6 "
        "control=126.9333333333333,13.6 control=132.0166666666667,17.08333333333333");

    // G1: degree-one control-vertex spline.
    expectRoundTrip(
        "SPLINE degree=1 closed=no knots=0;0;1;2;3;4;4 control=101.7,12.4 "
        "control=118.3,33.9 control=136.2,16.8 control=152.9,35.2 control=169.4,14.6");

    // K2: Square root parameterization, whose DXF deliberately has no fit points.
    expectRoundTrip(
        "SPLINE degree=3 closed=no method=fit knots-from=square-root "
        "knots=0;0;0;0;4.825406120734832;9.405199602705764;14.331276305426;"
        "19.46746995555354;19.46746995555354;19.46746995555354;19.46746995555354 "
        "control=11.3,52.7 control=15.49453625632919,62.93989787806291 "
        "control=23.67010733666647,82.89848396280028 "
        "control=42.01136314913499,44.88929220021304 "
        "control=58.30709532406316,89.61757418429924 "
        "control=68.36568507789579,66.63251349862207 control=73.5,54.9");
}

TEST(SplineFormat, RoundTripsZ) {
    expectRoundTrip(
        "SPLINE degree=1 closed=no knots=0;0;1;2;3;4;4 control=101.7,12.4 "
        "control=118.3,33.9 control=136.2,16.8 control=152.9,35.2 "
        "control=169.4,14.6 z=7.5");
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
    const auto expectError = [](std::string_view line, std::string_view expected) {
        const auto result = readUnchecked(line);
        ASSERT_TRUE(std::holds_alternative<EntityError>(result)) << line;
        EXPECT_EQ(std::get<EntityError>(result).message, expected) << line;
    };
    expectError("SPLINE degree=1 knots=0;0;1 control=0,0 weight=1", "weight needs rational=yes");
    expectError("SPLINE degree=1 rational=yes knots=0;0;1 control=0,0",
                "the number of weights differs from the number of controls");
    expectError("SPLINE degree=1 rational=yes knots=0;0;1 control=0,0 weight=1 weight=2",
                "each weight follows its control");
    expectError("SPLINE degree=1 knots=0;not-a-number;1 control=0,0",
                "knots needs numbers separated by ';', found '0;not-a-number;1'");
    expectError("SPLINE degree=2 degree=3 knots=0;1 control=0,0", "degree is given more than once");
}

TEST(SplineFormat, RejectsMissingRequiredProperties) {
    const auto expectError = [](std::string_view line, std::string_view expected) {
        const auto result = readUnchecked(line);
        ASSERT_TRUE(std::holds_alternative<EntityError>(result)) << line;
        EXPECT_EQ(std::get<EntityError>(result).message, expected) << line;
    };
    expectError("SPLINE knots=0;0;1 control=0,0", "missing property degree of SPLINE");
    expectError("SPLINE degree=1 control=0,0", "missing property knots of SPLINE");
    expectError("SPLINE degree=1 knots=0;0;1", "missing property control of SPLINE");
}

TEST(SplineFormat, ValidUnsupportedSplineIsRefusedAfterValidation) {
    const auto result = readEntity("SPLINE degree=11 closed=no knots=0;1 control=0,0 control=1,1");
    ASSERT_TRUE(std::holds_alternative<EntityError>(result));
    const auto& error = std::get<EntityError>(result);
    EXPECT_EQ(error.message, "SPLINE is not supported yet.");
    EXPECT_TRUE(error.notImplemented);
}

}  // namespace
}  // namespace tg::script
