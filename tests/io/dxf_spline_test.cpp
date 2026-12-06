// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dxf_entity_common.hpp"
#include "tg/core/spline.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string_view>
#include <variant>

namespace tg::io {
namespace {

core::RawGroups body(std::uint32_t flags = core::kSplinePlanar) {
    return {
        {100, "AcDbSpline"}, {210, "0"},    {220, "0"},  {230, "1"},  {70, std::to_string(flags)},
        {71, "2"},           {72, "6"},     {73, "3"},   {74, "2"},   {42, "1e-9"},
        {43, "1e-10"},       {44, "1e-10"}, {12, "1"},   {22, "0"},   {32, "0"},
        {40, "0"},           {40, "0"},     {40, "0"},   {40, "1"},   {40, "1"},
        {40, "1"},           {10, "1"},     {20, "0"},   {30, "7.5"}, {10, "1"},
        {20, "1"},           {30, "7.5"},   {10, "0"},   {20, "1"},   {30, "7.5"},
        {11, "1"},           {21, "0"},     {31, "7.5"}, {11, "0"},   {21, "1"},
        {31, "7.5"}};
}

std::optional<core::EntityRecord> decode(const core::RawGroups& splineBody) {
    core::RawGroups groups{{5, "51"}, {100, "AcDbEntity"}, {8, "0"}};
    groups.insert(groups.end(), splineBody.begin(), splineBody.end());
    EntityReadContext context{"AC1032", "ANSI_1252", {0x20}, {0x51}, 1, 4};
    return decodeEntity(findCodec(std::string_view{"SPLINE"}), groups, context);
}

core::RawGroups written(const core::EntityRecord& record) {
    EntityWriteContext context{"AC1032", "ANSI_1252", {0x20}};
    core::RawGroups groups;
    findCodec(record.entity)->write(record, context, groups);
    return groups;
}

std::size_t occurrences(const core::RawGroups& groups, int code) {
    return static_cast<std::size_t>(std::ranges::count_if(
        groups, [code](const core::RawGroup& group) { return group.code == code; }));
}

TEST(DxfSpline, PreservesPlacementAndRejectsLaterSubclassWithoutLosingIt) {
    auto groups = body();
    groups.insert(groups.begin() + 1, {{38, "4.25"}, {39, "2.5"}});
    const auto record = decode(groups);
    ASSERT_TRUE(record.has_value());
    const auto output = written(record.value_or(core::EntityRecord{}));
    const auto elevation = std::ranges::find(output, 38, &core::RawGroup::code);
    const auto thickness = std::ranges::find(output, 39, &core::RawGroup::code);
    ASSERT_NE(elevation, output.end());
    ASSERT_NE(thickness, output.end());
    EXPECT_EQ(elevation->value, "4.25");
    EXPECT_EQ(thickness->value, "2.5");

    auto laterSubclass = body();
    laterSubclass.insert(laterSubclass.end(),
                         {{100, "AcDbTecnigrafoProbe"}, {1, "hello"}, {10, "5"}});
    EXPECT_FALSE(decode(laterSubclass).has_value());
}

TEST(DxfSpline, RationalQuadraticPreservesWeightsAndRationalFlagOff) {
    auto groups = body();
    const auto at = std::ranges::find(groups, 10, &core::RawGroup::code);
    groups.insert(at, {{41, "1"}, {41, "0.7071067811865476"}, {41, "1"}});
    const auto record = decode(groups);
    ASSERT_TRUE(record.has_value());
    const core::EntityRecord decoded = record.value_or(core::EntityRecord{});
    const auto& spline = std::get<core::Spline>(decoded.entity);
    EXPECT_EQ(spline.degree, 2);
    EXPECT_EQ(spline.z, 7.5);
    EXPECT_EQ(spline.weights.size(), 3U);
    EXPECT_EQ(spline.flags & core::kSplineRational, 0U);
    EXPECT_NEAR(core::pointAt(spline, 0.5).x, 0.7071067811865476, 1e-15);
    EXPECT_NEAR(core::pointAt(spline, 0.5).y, 0.7071067811865476, 1e-15);
    const auto output = written(decoded);
    EXPECT_EQ(occurrences(output, 41), 3U);
    const auto flags = std::ranges::find(output, 70, &core::RawGroup::code);
    ASSERT_NE(flags, output.end());
    EXPECT_EQ(std::stoul(flags->value) & core::kSplineRational, 0U);
}

TEST(DxfSpline, InvalidValuesCountsWeightsCoordinatesNormalsAndShapeStayUnhandled) {
    const auto expectUnhandled = [](const core::RawGroups& groups) {
        EXPECT_FALSE(decode(groups).has_value());
    };
    auto notNumber = body();
    std::ranges::find(notNumber, 42, &core::RawGroup::code)->value = "bad";
    expectUnhandled(notNumber);
    auto missing = body();
    std::erase_if(missing, [](const core::RawGroup& group) { return group.code == 43; });
    expectUnhandled(missing);
    for (const int code : {72, 73, 74}) {
        auto wrongCount = body();
        std::ranges::find(wrongCount, code, &core::RawGroup::code)->value = "99";
        expectUnhandled(wrongCount);
    }
    auto weights = body();
    weights.insert(std::ranges::find(weights, 10, &core::RawGroup::code), {{41, "1"}, {41, "1"}});
    expectUnhandled(weights);
    auto pointZ = body();
    std::ranges::find(pointZ, 31, &core::RawGroup::code)->value = "8";
    expectUnhandled(pointZ);
    auto tangentZ = body();
    std::ranges::find(tangentZ, 32, &core::RawGroup::code)->value = "1";
    expectUnhandled(tangentZ);
    auto normal = body();
    std::ranges::find(normal, 230, &core::RawGroup::code)->value = "-1";
    expectUnhandled(normal);
    auto unsupported = body();
    std::ranges::find(unsupported, 71, &core::RawGroup::code)->value = "0";
    expectUnhandled(unsupported);
}

TEST(DxfSpline, CoordinatesAreValidatedPerPointInsteadOfOnlyByCount) {
    auto groups = body();
    groups.erase(std::ranges::find(groups, 30, &core::RawGroup::code));
    const auto secondZ = std::ranges::find(groups, 30, &core::RawGroup::code);
    groups.insert(secondZ, {30, "7.5"});
    EXPECT_EQ(occurrences(groups, 30), 3U);
    EXPECT_FALSE(decode(groups).has_value());
}

TEST(DxfSpline, NormalAbsenceRoundTripsAndNewSplineGetsDefaultNormal) {
    auto groups = body();
    std::erase_if(groups, [](const core::RawGroup& group) {
        return group.code == 210 || group.code == 220 || group.code == 230;
    });
    const auto record = decode(groups);
    ASSERT_TRUE(record.has_value());
    const auto output = written(record.value_or(core::EntityRecord{}));
    EXPECT_EQ(occurrences(output, 210), 0U);
    EXPECT_EQ(occurrences(output, 220), 0U);
    EXPECT_EQ(occurrences(output, 230), 0U);

    core::Spline spline;
    spline.degree = 2;
    spline.knots = {0, 0, 0, 1, 1, 1};
    spline.controlPoints = {{0, 0}, {1, 1}, {2, 0}};
    const core::EntityRecord created{{0x51}, spline, {}, 1};
    const auto createdGroups = written(created);
    EXPECT_EQ(occurrences(createdGroups, 210), 1U);
    EXPECT_EQ(occurrences(createdGroups, 220), 1U);
    EXPECT_EQ(occurrences(createdGroups, 230), 1U);
    EXPECT_EQ(occurrences(createdGroups, 44), 0U);
}

TEST(DxfSpline, FitDataRulesCoverD7D11D14AndThe1067Exception) {
    const auto kept = decode(body(1067));
    ASSERT_TRUE(kept.has_value());
    EXPECT_EQ(occurrences(written(kept.value_or(core::EntityRecord{})), 11), 2U);

    for (const std::uint32_t flags : {1096U, 3115U}) {
        const auto record = decode(body(flags));
        ASSERT_TRUE(record.has_value());
        const auto output = written(record.value_or(core::EntityRecord{}));
        EXPECT_EQ(occurrences(output, 11), 0U);
        EXPECT_EQ(occurrences(output, 12), 0U);
        EXPECT_EQ(occurrences(output, 44), 0U);
        const auto reread = decode(core::RawGroups(output.begin() + 3, output.end()));
        ASSERT_TRUE(reread.has_value());
        EXPECT_TRUE(
            std::get<core::Spline>(reread.value_or(core::EntityRecord{}).entity).fitPoints.empty());
    }

    core::EntityRecord generated = kept.value_or(core::EntityRecord{});
    std::get<core::Spline>(generated.entity).fitByTecnigrafo = true;
    const auto output = written(generated);
    EXPECT_EQ(occurrences(output, 11), 0U);
    const auto reread = decode(core::RawGroups(output.begin() + 3, output.end()));
    ASSERT_TRUE(reread.has_value());
    EXPECT_FALSE(
        std::get<core::Spline>(reread.value_or(core::EntityRecord{}).entity).fitByTecnigrafo);
}

TEST(DxfSpline, ControlVertexSplineWithoutFitToleranceRoundTrips) {
    auto groups = body();
    std::erase_if(groups, [](const core::RawGroup& group) {
        return group.code == 11 || group.code == 21 || group.code == 31 || group.code == 12 ||
               group.code == 22 || group.code == 32 || group.code == 44;
    });
    std::ranges::find(groups, 74, &core::RawGroup::code)->value = "0";
    const auto record = decode(groups);
    ASSERT_TRUE(record.has_value());
    const auto output = written(record.value_or(core::EntityRecord{}));
    EXPECT_EQ(occurrences(output, 44), 0U);
    EXPECT_TRUE(decode(core::RawGroups(output.begin() + 3, output.end())).has_value());
}

}  // namespace
}  // namespace tg::io
