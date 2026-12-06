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

TEST(DxfSpline, CodecReadsAPlanarRationalQuadraticAndWritesItBack) {
    auto groups = body();
    groups.insert(groups.begin() + 24, {{41, "1"}, {41, "0.7071067811865476"}, {41, "1"}});
    const auto record = decode(groups);
    ASSERT_TRUE(record.has_value());
    const core::EntityRecord decoded = record.value_or(core::EntityRecord{});
    const auto& spline = std::get<core::Spline>(decoded.entity);
    EXPECT_EQ(spline.degree, 2);
    EXPECT_EQ(spline.z, 7.5);
    EXPECT_EQ(spline.weights.size(), 3U);
    EXPECT_NEAR(core::pointAt(spline, 0.5).x, 0.7071067811865476, 1e-15);
    EXPECT_NEAR(core::pointAt(spline, 0.5).y, 0.7071067811865476, 1e-15);
    EXPECT_TRUE(decode(written(decoded)).has_value());
}

TEST(DxfSpline, InvalidCountsCoordinatesAndNormalsRemainUnhandled) {
    auto missingZ = body();
    std::erase_if(missingZ, [](const core::RawGroup& group) {
        return group.code == 30 && trimDxf(group.value) == "7.5";
    });
    EXPECT_FALSE(decode(missingZ).has_value());

    auto duplicateZ = body();
    duplicateZ.insert(duplicateZ.begin() + 25, {30, "7.5"});
    EXPECT_FALSE(decode(duplicateZ).has_value());

    auto wrongNormal = body();
    for (auto& group : wrongNormal) {
        if (group.code == 230) {
            group.value = "-1";
        }
    }
    EXPECT_FALSE(decode(wrongNormal).has_value());
}

TEST(DxfSpline, WriterOmitsFitDataWhenAutoCadWouldRebuildIt) {
    const auto record =
        decode(body(core::kSplinePlanar | core::kSplineFitMethod | core::kSplineKnotsSquareRoot));
    ASSERT_TRUE(record.has_value());
    const auto groups = written(record.value_or(core::EntityRecord{}));
    EXPECT_EQ(occurrences(groups, 74), 1U);
    EXPECT_EQ(occurrences(groups, 11), 0U);
    EXPECT_EQ(occurrences(groups, 12), 0U);
    EXPECT_EQ(occurrences(groups, 44), 0U);
}

TEST(DxfSpline, NewSplineGetsTheDefaultNormalAndNoFitTolerance) {
    core::Spline spline;
    spline.degree = 2;
    spline.knots = {0, 0, 0, 1, 1, 1};
    spline.controlPoints = {{0, 0}, {1, 1}, {2, 0}};
    const core::EntityRecord record{{0x51}, spline, {}, 1};
    const auto groups = written(record);
    EXPECT_EQ(occurrences(groups, 210), 1U);
    EXPECT_EQ(occurrences(groups, 220), 1U);
    EXPECT_EQ(occurrences(groups, 230), 1U);
    EXPECT_EQ(occurrences(groups, 44), 0U);
}

}  // namespace
}  // namespace tg::io
