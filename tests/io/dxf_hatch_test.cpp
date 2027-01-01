// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dxf_entity_common.hpp"
#include "tg/core/block_table.hpp"
#include "tg/core/document.hpp"
#include "tg/core/entity_properties.hpp"
#include "tg/core/hatch.hpp"
#include "tg/core/hatch_boundary.hpp"
#include "tg/core/math.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io {
namespace {
constexpr double kTolerance = 1e-12;

EntityReadContext readContext(int units = 4) {
    return {"AC1032", "ANSI_1252", {0x20}, {0x51}, 1, units};
}

core::RawGroups entity(const core::RawGroups& body) {
    core::RawGroups groups{{5, "51"}, {330, "20"}, {100, "AcDbEntity"}, {8, "0"}};
    groups.insert(groups.end(), body.begin(), body.end());
    return groups;
}

std::optional<core::EntityRecord> decode(const core::RawGroups& body, int units = 4) {
    auto context = readContext(units);
    return decodeEntity(&kHatchCodec, entity(body), context);
}

core::EntityRecord handled(const core::RawGroups& body, int units = 4) {
    const auto record = decode(body, units);
    EXPECT_TRUE(record.has_value());
    return record.value_or(core::EntityRecord{});
}

core::RawGroups written(const core::EntityRecord& record) {
    EntityWriteContext context{"AC1032", "ANSI_1252", {0x20}};
    core::RawGroups groups;
    kHatchCodec.write(record, context, groups);
    return groups;
}

core::RawGroups prefix(std::string_view pattern, bool solid, int loops) {
    return {{100, "AcDbHatch"},
            {10, "0"},
            {20, "0"},
            {30, "0"},
            {210, "0"},
            {220, "0"},
            {230, "1"},
            {2, std::string{pattern}},
            {70, solid ? "1" : "0"},
            {71, "0"},
            {91, std::to_string(loops)}};
}

void appendSolidTail(core::RawGroups& groups) {
    groups.insert(groups.end(), {{75, "0"}, {76, "1"}, {98, "0"}});
}

core::RawGroups edgeLoopWithGap(std::string_view lastY) {
    auto groups = prefix("SOLID", true, 1);
    groups.insert(groups.end(), {{92, "0"},         {93, "4"},
                                 {72, "1"},         {10, "0"},
                                 {20, "0"},         {11, "10"},
                                 {21, "0"},         {72, "1"},
                                 {10, "10"},        {20, "0"},
                                 {11, "10"},        {21, "8"},
                                 {72, "1"},         {10, "10"},
                                 {20, "8"},         {11, "0"},
                                 {21, "8"},         {72, "1"},
                                 {10, "0"},         {20, "8"},
                                 {11, "0.0000005"}, {21, std::string{lastY}},
                                 {97, "0"}});
    appendSolidTail(groups);
    return groups;
}

TEST(DxfHatch, TheCodecIsRegistered) {
    const EntityCodec* codec = findCodec(std::string_view{"HATCH"});
    ASSERT_NE(codec, nullptr);
    EXPECT_EQ(codec, findCodec(core::Entity{core::Hatch{}}));
}

TEST(DxfHatch, SolidLoopsAndTheirAssociatedHandlesGoRoundInPlace) {
    auto groups = prefix("SOLID", true, 2);
    const core::RawGroups loops{
        {92, "2"},  {72, "0"},   {73, "1"}, {93, "4"}, {10, "0"}, {20, "0"}, {10, "4"},
        {20, "0"},  {10, "4"},   {20, "4"}, {10, "0"}, {20, "4"}, {97, "2"}, {330, "A"},
        {330, "B"}, {92, "0"},   {93, "1"}, {72, "2"}, {10, "2"}, {20, "2"}, {40, "1"},
        {50, "0"},  {51, "360"}, {73, "1"}, {97, "1"}, {330, "C"}};
    groups.insert(groups.end(), loops.begin(), loops.end());
    appendSolidTail(groups);

    const core::EntityRecord record = handled(groups);
    const auto& hatch = std::get<core::Hatch>(record.entity);
    ASSERT_EQ(hatch.loops.size(), 2U);
    EXPECT_EQ(hatch.loops[0].extras, (core::RawGroups{{97, "2"}, {330, "A"}, {330, "B"}}));
    EXPECT_EQ(hatch.loops[1].extras, (core::RawGroups{{97, "1"}, {330, "C"}}));

    const core::RawGroups output = written(record);
    const core::RawGroups first{{97, "2"}, {330, "A"}, {330, "B"}, {92, "0"}};
    const core::RawGroups second{{97, "1"}, {330, "C"}, {75, "0"}};
    EXPECT_NE(std::ranges::search(output, first).begin(), output.end());
    EXPECT_NE(std::ranges::search(output, second).begin(), output.end());
    auto context = readContext();
    const auto again = decodeEntity(&kHatchCodec, output, context);
    ASSERT_TRUE(again.has_value());
    const auto roundTrip = again.value_or(core::EntityRecord{});
    EXPECT_EQ(roundTrip.entity, record.entity);
    EXPECT_EQ(roundTrip.extras, record.extras);
}

TEST(DxfHatch, Ansi31EdgeLoopAndTwoSeedsGoRound) {
    auto groups = prefix("ANSI31", false, 1);
    groups.insert(groups.end(),
                  {{92, "0"},     {93, "4"},  {72, "1"},   {10, "0"},   {20, "0"},   {11, "2"},
                   {21, "0"},     {72, "1"},  {10, "2"},   {20, "0"},   {11, "2"},   {21, "2"},
                   {72, "1"},     {10, "2"},  {20, "2"},   {11, "0"},   {21, "2"},   {72, "1"},
                   {10, "0"},     {20, "2"},  {11, "0"},   {21, "0"},   {97, "0"},   {75, "1"},
                   {76, "1"},     {52, "45"}, {41, "2"},   {77, "0"},   {78, "1"},   {53, "45"},
                   {43, "0"},     {44, "0"},  {45, "1"},   {46, "1"},   {79, "2"},   {49, "0.5"},
                   {49, "-0.25"}, {98, "2"},  {10, "0.5"}, {20, "0.5"}, {10, "1.5"}, {20, "1.5"}});
    const core::EntityRecord record = handled(groups);
    const auto& hatch = std::get<core::Hatch>(record.entity);
    EXPECT_EQ(hatch.seeds, (std::vector<core::Vec2>{{0.5, 0.5}, {1.5, 1.5}}));
    auto context = readContext();
    const auto again = decodeEntity(&kHatchCodec, written(record), context);
    ASSERT_TRUE(again.has_value());
    EXPECT_EQ(again.value_or(core::EntityRecord{}).entity, record.entity);
}

TEST(DxfHatch, EllipseBoundaryAndPaddedGradientStayUnhandled) {
    auto ellipse = prefix("SOLID", true, 1);
    ellipse.insert(ellipse.end(), {{92, "0"}, {93, "1"}, {72, "3"}, {97, "0"}});
    appendSolidTail(ellipse);
    EXPECT_FALSE(decode(ellipse).has_value());

    auto gradient = prefix("SOLID", true, 0);
    appendSolidTail(gradient);
    gradient.push_back({450, "        1"});
    EXPECT_FALSE(decode(gradient).has_value());
}

TEST(DxfHatch, DownwardExtrusionIsMirroredAndRestored) {
    auto groups = prefix("SOLID", true, 1);
    std::ranges::replace(groups, core::RawGroup{230, "1"}, core::RawGroup{230, "-1"});
    groups.insert(groups.end(), {{92, "2"},
                                 {72, "0"},
                                 {73, "1"},
                                 {93, "3"},
                                 {10, "1"},
                                 {20, "2"},
                                 {10, "3"},
                                 {20, "2"},
                                 {10, "2"},
                                 {20, "4"},
                                 {97, "0"}});
    appendSolidTail(groups);
    const core::EntityRecord record = handled(groups);
    EXPECT_TRUE(record.extras.flippedExtrusion);
    const auto polyline =
        std::get<core::Hatch>(record.entity).loops[0].polyline.value_or(core::Polyline{});
    const auto& vertices = polyline.vertices();
    EXPECT_EQ(vertices[0].position, (core::Vec2{-1, 2}));
    auto context = readContext();
    const core::RawGroups output = written(record);
    const auto again = decodeEntity(&kHatchCodec, output, context);
    ASSERT_TRUE(again.has_value());
    EXPECT_EQ(again.value_or(core::EntityRecord{}).entity, record.entity);
    // The normal read stays, and no other one is added.
    const core::RawGroups normal{{30, "0"}, {210, "0"}, {220, "0"}, {230, "-1"}, {2, "SOLID"}};
    EXPECT_NE(std::ranges::search(output, normal).begin(), output.end());
}

// The groups AutoCAD wants and Tecnigrafo did not write up to 0.8.3
// (docs/tappe/fuori-tappa/F14-dxf-che-autocad-apre.md).

core::RawGroups without(core::RawGroups groups, std::initializer_list<int> codes) {
    std::erase_if(groups, [codes](const core::RawGroup& group) {
        return std::ranges::find(codes, group.code) != codes.end();
    });
    return groups;
}

TEST(DxfHatch, AHatchWithoutTheGroupsOfAutocadIsHandledAndCompleted) {
    const core::RawGroups complete = edgeLoopWithGap("0");
    const core::RawGroups expected = written(handled(complete));
    using Codes = std::initializer_list<int>;
    for (const Codes codes :
         {Codes{71}, Codes{97}, Codes{71, 97}, Codes{210, 220, 230}, Codes{210}, Codes{220},
          Codes{230}, Codes{210, 230}, Codes{210, 220, 230, 71, 97}}) {
        const core::EntityRecord record = handled(without(complete, codes));
        EXPECT_FALSE(record.extras.flippedExtrusion);
        EXPECT_EQ(written(record), expected) << *codes.begin() << " and " << codes.size() - 1;
    }
    // Without the 30 the normal follows the 20.
    const core::RawGroups output = written(handled(without(complete, {30, 210, 220, 230})));
    const core::RawGroups normal{{20, "0"}, {210, "0"}, {220, "0"}, {230, "1"}, {2, "SOLID"}};
    EXPECT_NE(std::ranges::search(output, normal).begin(), output.end());
}

TEST(DxfHatch, AWrongCountOrAGroupOutOfPlaceStaysUnhandled) {
    // 97 says two associated objects and one follows.
    core::RawGroups groups = edgeLoopWithGap("0");
    const auto count = std::ranges::find(groups, 97, &core::RawGroup::code);
    ASSERT_NE(count, groups.end());
    count->value = "2";
    groups.insert(count + 1, {330, "A"});
    EXPECT_FALSE(decode(groups).has_value());
    // A 97 that is not a count.
    core::RawGroups negative = edgeLoopWithGap("0");
    std::ranges::replace(negative, core::RawGroup{97, "0"}, core::RawGroup{97, "-1"});
    EXPECT_FALSE(decode(negative).has_value());
    // The 71, the 97 and the 47 are there, but not where they are read.
    for (const int code : {71, 97, 47}) {
        core::RawGroups moved = without(edgeLoopWithGap("0"), {code});
        moved.push_back({static_cast<std::int16_t>(code), "0"});
        EXPECT_FALSE(decode(moved).has_value()) << code;
        // Nor beside the right one: the writer could not tell them apart.
        core::RawGroups twice = edgeLoopWithGap("0");
        twice.push_back({static_cast<std::int16_t>(code), "0"});
        EXPECT_FALSE(decode(twice).has_value()) << code;
    }
}

/// Decodes `body` with `more` in the common part, right before AcDbHatch, or
/// before AcDbEntity.
std::optional<core::EntityRecord> decodeWithCommon(const core::RawGroups& body,
                                                   const core::RawGroups& more, bool common) {
    core::RawGroups groups = entity(body);
    const core::RawGroup marker{100, common ? "AcDbHatch" : "AcDbEntity"};
    groups.insert(std::ranges::find(groups, marker), more.begin(), more.end());
    auto context = readContext();
    return decodeEntity(&kHatchCodec, groups, context);
}

TEST(DxfHatch, AGroupBeforeItsSubclassIsOutOfPlaceToo) {
    const core::RawGroups complete = edgeLoopWithGap("0");
    for (const int code : {71, 97, 47}) {
        for (const bool common : {true, false}) {
            SCOPED_TRACE(std::to_string(code) + (common ? " common" : " before"));
            const core::RawGroup group{static_cast<std::int16_t>(code), "1"};
            const core::RawGroups block{{102, "{MYAPP"}, group, {102, "}"}};
            for (const core::RawGroups& body : {complete, without(complete, {71, 97})}) {
                EXPECT_FALSE(decodeWithCommon(body, {group}, common).has_value());
                // In a 102 block it is not a group of the hatch.
                const auto record = decodeWithCommon(body, block, common);
                ASSERT_TRUE(record.has_value());
                const core::RawGroups output = written(record.value_or(core::EntityRecord{}));
                EXPECT_NE(std::ranges::search(output, block).begin(), output.end());
            }
        }
    }
}

TEST(DxfHatch, ANormalInTheCommonPartIsNotGivenTwice) {
    // Read as the normal of the hatch: an added 230 = 1 would turn it over.
    const core::RawGroups body = without(edgeLoopWithGap("0"), {210, 220, 230});
    const auto record = decodeWithCommon(body, {{230, "-1"}}, true);
    ASSERT_TRUE(record.has_value());
    const core::EntityRecord hatch = record.value_or(core::EntityRecord{});
    EXPECT_TRUE(hatch.extras.flippedExtrusion);
    const core::RawGroups output = written(hatch);
    EXPECT_EQ(std::ranges::count(output, 230, &core::RawGroup::code), 1);
    auto context = readContext();
    const auto again = decodeEntity(&kHatchCodec, output, context);
    ASSERT_TRUE(again.has_value());
    EXPECT_EQ(again.value_or(core::EntityRecord{}).entity, hatch.entity);
}

TEST(DxfHatch, TheAssociativeFlagIsZeroOrOne) {
    for (const bool counted : {true, false}) {
        const auto withFlag = [counted](std::string_view flag) {
            core::RawGroups groups = edgeLoopWithGap("0");
            std::ranges::replace(groups, core::RawGroup{71, "0"},
                                 core::RawGroup{71, std::string{flag}});
            return counted ? groups : without(groups, {97});
        };
        for (const std::string_view flag : {"2", "-1", "0.5"}) {
            EXPECT_FALSE(decode(withFlag(flag)).has_value()) << flag;
        }
        for (const std::string_view flag : {"0", "1", "     1"}) {
            const core::RawGroups output = written(handled(withFlag(flag)));
            const core::RawGroups expected{{70, "1"}, {71, std::string{flag}}, {91, "1"}};
            EXPECT_NE(std::ranges::search(output, expected).begin(), output.end()) << flag;
        }
    }
}

TEST(DxfHatch, AThicknessGoesBackWhereItWas) {
    // The model does not use a 39 of a HATCH, but its groups are kept
    // (docs/adr/0018, points 4 and 5), also when others are added there.
    const auto withThickness = [](core::RawGroups groups, int after) {
        const auto at = std::ranges::find(groups, after, &core::RawGroup::code);
        EXPECT_NE(at, groups.end());
        groups.insert(at + 1, {39, "7.5"});
        return groups;
    };
    const core::RawGroups complete = edgeLoopWithGap("0");
    const core::RawGroups bare = without(complete, {210, 220, 230, 71, 97});
    const core::RawGroups expected = written(handled(complete));
    // Where the file has it, and what it follows once the hatch is complete.
    using Places = std::pair<int, int>;
    for (const auto& [read, completed] :
         {Places{30, 230}, Places{2, 2}, Places{70, 71}, Places{98, 98}}) {
        SCOPED_TRACE(read);
        const core::RawGroups output = written(handled(withThickness(bare, read)));
        EXPECT_EQ(output, withThickness(expected, completed));
        auto context = readContext();
        const auto again = decodeEntity(&kHatchCodec, output, context);
        ASSERT_TRUE(again.has_value());
        EXPECT_EQ(written(again.value_or(core::EntityRecord{})), output);
        // A complete hatch keeps it in place too.
        EXPECT_EQ(written(handled(withThickness(complete, read))), withThickness(expected, read));
    }
}

/// A path of three vertices with the bulges `bulges`, "" for one left out.
core::RawGroups bulgedPath(const std::array<std::string_view, 3>& bulges) {
    core::RawGroups groups{{92, "3"}, {72, "1"}, {73, "1"}, {93, "3"}};
    constexpr std::array<std::array<std::string_view, 2>, 3> kVertices{
        {{"0", "0"}, {"4", "0"}, {"4", "3"}}};
    for (std::size_t i = 0; i < bulges.size(); ++i) {
        groups.push_back({10, std::string{kVertices.at(i)[0]}});
        groups.push_back({20, std::string{kVertices.at(i)[1]}});
        if (!bulges.at(i).empty()) {
            groups.push_back({42, std::string{bulges.at(i)}});
        }
    }
    groups.push_back({97, "0"});
    return groups;
}

/// How many vertices and edges begin before the 39 of `groups`.
std::ptrdiff_t pointsBeforeThickness(const core::RawGroups& groups) {
    const auto thickness = std::ranges::find(groups, 39, &core::RawGroup::code);
    EXPECT_NE(thickness, groups.end());
    EXPECT_EQ(std::ranges::count(groups, 39, &core::RawGroup::code), 1);
    return std::count_if(groups.begin(), thickness,
                         [](const core::RawGroup& group) { return group.code == 20; });
}

TEST(DxfHatch, AThicknessStaysAmongVerticesWhoseBulgesAreLeftOutOrAdded) {
    // The writer gives a bulge to every vertex of a path or to none.
    using Bulges = std::array<std::string_view, 3>;
    constexpr Bulges kOther{"0.5", "0", "0"};
    for (const Bulges& bulges : {Bulges{"0", "0", "0"}, Bulges{"", "0.5", "0"},
                                 Bulges{"0.5", "", ""}, Bulges{"", "0", ""}, Bulges{"", "", ""}}) {
        for (const bool first : {true, false}) {
            core::RawGroups groups = prefix("SOLID", true, 2);
            const core::RawGroups one = bulgedPath(first ? bulges : kOther);
            const core::RawGroups two = bulgedPath(first ? kOther : bulges);
            groups.insert(groups.end(), one.begin(), one.end());
            groups.insert(groups.end(), two.begin(), two.end());
            appendSolidTail(groups);
            const core::RawGroups plain = written(handled(groups));
            const auto paths = std::ranges::find(groups, 92, &core::RawGroup::code);
            const auto islands = std::ranges::find(groups, 75, &core::RawGroup::code);
            for (auto at = paths + 1; at != islands + 1; ++at) {
                core::RawGroups thick = groups;
                thick.insert(thick.begin() + (at - groups.begin()), {39, "7.5"});
                SCOPED_TRACE(at - groups.begin());
                const core::RawGroups output = written(handled(thick));
                EXPECT_EQ(pointsBeforeThickness(output), pointsBeforeThickness(thick));
                EXPECT_EQ(without(output, {39}), plain);
                auto context = readContext();
                const auto again = decodeEntity(&kHatchCodec, output, context);
                ASSERT_TRUE(again.has_value());
                EXPECT_EQ(written(again.value_or(core::EntityRecord{})), output);
            }
        }
    }
    // Nor is the pattern of a solid hatch written.
    core::RawGroups solid = prefix("SOLID", true, 0);
    solid.insert(
        solid.end(),
        {{75, "0"}, {76, "1"}, {52, "0"}, {41, "1"}, {39, "7.5"}, {77, "0"}, {78, "0"}, {98, "0"}});
    const core::RawGroups output = written(handled(solid));
    const core::RawGroups expected{{76, "1"}, {39, "7.5"}, {98, "0"}};
    EXPECT_NE(std::ranges::search(output, expected).begin(), output.end());
}

TEST(DxfHatch, TheGroupsOfAnApplicationAreNotThoseOfTheHatch) {
    // Every code that the reader or the writer looks for in a hatch.
    const core::RawGroups application{{102, "{MYAPP"},    {210, "9"}, {230, "-1"}, {47, "0.25"},
                                      {71, "2"},          {97, "1"},  {450, "1"},  {39, "3"},
                                      {100, "AcDbText"},  {10, "1"},  {20, "2"},   {30, "5"},
                                      {100, "AcDbHatch"}, {70, "1"},  {98, "4"},   {102, "}"}};
    core::RawGroups complete = edgeLoopWithGap("0");
    std::ranges::replace(complete, core::RawGroup{92, "0"}, core::RawGroup{92, "4"});
    for (const core::RawGroups& body : {complete, without(complete, {210, 220, 230, 71, 97})}) {
        const core::EntityRecord plain = handled(body);
        // A thickness of the hatch after the block stays there too.
        const auto withBlock = [&application](core::RawGroups groups) {
            groups.insert(groups.end(), application.begin(), application.end());
            groups.push_back({39, "7.5"});
            return groups;
        };
        EXPECT_EQ(std::ranges::count(written(plain), 47, &core::RawGroup::code), 1);
        const core::RawGroups expected = withBlock(written(plain));
        const core::EntityRecord record = handled(withBlock(body));
        EXPECT_EQ(record.entity, plain.entity);
        EXPECT_EQ(std::ranges::count(record.extras.placement, 39, &core::RawGroup::code), 1);
        EXPECT_EQ(written(record), expected);
        EXPECT_EQ(written(handled(
                      core::RawGroups(std::ranges::find(expected, body.front()), expected.end()))),
                  expected);

        // With other paths the block is still whole, and not in the geometry.
        core::EntityRecord changed = record;
        auto& hatch = std::get<core::Hatch>(changed.entity);
        hatch.loops.insert(hatch.loops.end(), 3, hatch.loops.front());
        hatch.seeds = {{1, 1}, {2, 2}};
        const core::RawGroups output = written(changed);
        ASSERT_GT(output.size(), application.size());
        EXPECT_TRUE(std::ranges::equal(
            application, std::span{output}.last(application.size() + 1).first(application.size())));
        EXPECT_EQ(output.back(), (core::RawGroup{39, "7.5"}));
    }
}

/// `groups` with `more` right before their 98.
core::RawGroups beforeSeeds(core::RawGroups groups, const core::RawGroups& more) {
    const auto seeds = std::ranges::find(groups, 98, &core::RawGroup::code);
    EXPECT_NE(seeds, groups.end());
    groups.insert(seeds, more.begin(), more.end());
    return groups;
}

TEST(DxfHatch, ThePixelSizeIsAddedOnlyToAPathFromAnInternalPoint) {
    const auto withFlags = [](std::string_view flags) {
        core::RawGroups groups = edgeLoopWithGap("0");
        std::ranges::replace(groups, core::RawGroup{92, "0"},
                             core::RawGroup{92, std::string{flags}});
        return groups;
    };
    for (const std::string_view flags : {"0", "1", "16"}) {
        const core::RawGroups output = written(handled(withFlags(flags)));
        EXPECT_EQ(std::ranges::count(output, 47, &core::RawGroup::code), 0) << flags;
    }
    const core::RawGroups added{{76, "1"}, {47, "1.0"}, {98, "0"}};
    for (const std::string_view flags : {"4", "5", "20"}) {
        SCOPED_TRACE(flags);
        const core::RawGroups groups = withFlags(flags);
        const core::RawGroups output = written(handled(groups));
        EXPECT_NE(std::ranges::search(output, added).begin(), output.end());
        EXPECT_EQ(written(handled(beforeSeeds(groups, {{47, "1.0"}}))), output);
        auto context = readContext();
        const auto again = decodeEntity(&kHatchCodec, output, context);
        ASSERT_TRUE(again.has_value());
        EXPECT_EQ(written(again.value_or(core::EntityRecord{})), output);
        // One that is there stays as it is; two, or one that is not a number,
        // leave the entity unhandled.
        const core::RawGroups own{{76, "1"}, {47, "0.25"}, {98, "0"}};
        const core::RawGroups kept = written(handled(beforeSeeds(groups, {{47, "0.25"}})));
        EXPECT_NE(std::ranges::search(kept, own).begin(), kept.end());
        EXPECT_EQ(std::ranges::count(kept, 47, &core::RawGroup::code), 1);
        EXPECT_FALSE(decode(beforeSeeds(groups, {{47, "1.0"}, {47, "1.0"}})).has_value());
        EXPECT_FALSE(decode(beforeSeeds(groups, {{47, "x"}})).has_value());
        core::RawGroups early = groups;
        early.insert(std::ranges::find(early, 75, &core::RawGroup::code), {47, "1.0"});
        EXPECT_FALSE(decode(early).has_value());
    }
}

/// The group before the 98 of every HATCH of a DXF, in its order.
core::RawGroups groupsBeforeSeeds(std::string_view text) {
    const auto read = readGroups(text);
    EXPECT_TRUE(read.ok());
    core::RawGroups found;
    bool hatch = false;
    if (read.ok()) {
        const core::RawGroups& groups = read.value().groups;
        for (std::size_t i = 1; i < groups.size(); ++i) {
            if (groups[i].code == 0) {
                hatch = groups[i].value == "HATCH";
            } else if (hatch && groups[i].code == 98) {
                found.push_back(groups[i - 1]);
            }
        }
    }
    return found;
}

TEST(DxfHatch, HatchesFromAPointAndFromObjectsInTheModelAndInABlock) {
    core::Document document = core::Document::newDrawing();
    const std::array<core::EntityId, 2> objects{
        document.add(
            core::Polyline{{{{0, 0}, 0.0}, {{10, 0}, 0.0}, {{10, 10}, 0.0}, {{0, 10}, 0.0}}, true}),
        document.add(core::Circle{{5, 5}, 2})};
    core::Hatch picked;
    picked.pattern = "SOLID";
    picked.solid = true;
    picked.loops = core::detectHatchBoundary(document, {1, 1}).loops;
    picked.seeds = {{1, 1}};
    core::Hatch chosen = picked;
    chosen.loops = core::chosenHatchContours(document, objects).loops;
    chosen.seeds.clear();
    ASSERT_EQ(picked.loops.size(), 2U);
    ASSERT_EQ(chosen.loops.size(), 2U);
    core::BlockDefinition block{"PIN"};
    block.entities.push_back({{}, picked, {}, 1});
    block.entities.push_back({{}, chosen, {}, 2});
    document.replaceBlock("PIN", block);
    document.add(picked);
    document.add(chosen);

    const Result<std::string> dxf = writeDxf(document, DxfVersion::R2018);
    ASSERT_TRUE(dxf.ok()) << dxf.error().message;
    // The BLOCKS section comes before ENTITIES.
    EXPECT_EQ(groupsBeforeSeeds(dxf.value()),
              (core::RawGroups{{47, "1.0"}, {76, "1"}, {47, "1.0"}, {76, "1"}}));
    const Result<ReadResult> read = readDxf(dxf.value());
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_TRUE(read.value().document.rawEntities().empty());
    const auto definitions = read.value().document.blocks().definitions();
    ASSERT_EQ(definitions.size(), 1U);
    EXPECT_EQ(definitions[0].entities.size(), 2U);
    const Result<std::string> again = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(again.ok());
    EXPECT_EQ(again.value(), dxf.value());
}

core::HatchLoop polylineLoop(double low, double high) {
    core::HatchLoop loop;
    loop.flags = 3;
    loop.polyline =
        core::Polyline{{{{low, low}, 0.0}, {{high, low}, 0.5}, {{high, high}, 0.0}}, true};
    return loop;
}

/// A half disc of radius 2: a line and an arc.
core::HatchLoop halfDisc() {
    core::HatchLoop loop;
    loop.flags = 1;
    loop.edges = {{core::Line{{-2, 0}, {2, 0}}}, {core::Arc{{0, 0}, 2, 0, core::kPi}}};
    return loop;
}

core::HatchLoop circleLoop() {
    core::HatchLoop loop;
    loop.edges = {{core::Arc{{5, 4}, 0.5, 0, core::kTwoPi}}};
    return loop;
}

TEST(DxfHatch, HatchesOfTheModelAreSavedAndReopened) {
    core::Hatch solid;
    solid.pattern = "SOLID";
    solid.solid = true;
    solid.loops = {polylineLoop(0, 10)};
    core::Hatch arcs;
    arcs.pattern = "ANSI31";
    arcs.scale = 2.0;
    arcs.patternLines = {{0.0, {0, 0}, {0, 3.175}, {1.0, -0.5}}};
    arcs.seeds = {{0, 1}};
    arcs.loops = {halfDisc()};
    core::Hatch islands = arcs;
    islands.seeds = {{1, 0.5}, {9, 8}};
    islands.loops = {polylineLoop(0, 10), circleLoop(), polylineLoop(6, 8)};
    const std::vector<core::Hatch> hatches{solid, arcs, islands};

    core::Document document = core::Document::newDrawing();
    for (const core::Hatch& hatch : hatches) {
        const core::EntityId id = document.add(hatch);
        const core::RawGroups groups = written(*document.find(id));
        const core::RawGroups start{{100, "AcDbHatch"}, {10, "0"},  {20, "0"},
                                    {210, "0"},         {220, "0"}, {230, "1"}};
        EXPECT_NE(std::ranges::search(groups, start).begin(), groups.end());
        const core::RawGroups associative{{70, hatch.solid ? "1" : "0"}, {71, "0"}};
        EXPECT_NE(std::ranges::search(groups, associative).begin(), groups.end());
        EXPECT_EQ(std::ranges::count(groups, core::RawGroup{97, "0"}),
                  static_cast<std::ptrdiff_t>(hatch.loops.size()));
    }

    const Result<std::string> dxf = writeDxf(document, DxfVersion::R2018);
    const Result<std::string> cadx = writeCadx(document);
    ASSERT_TRUE(dxf.ok());
    ASSERT_TRUE(cadx.ok());
    for (const Result<ReadResult>& read : {readDxf(dxf.value()), readCadx(cadx.value())}) {
        ASSERT_TRUE(read.ok()) << read.error().message;
        EXPECT_TRUE(read.value().document.rawEntities().empty());
        ASSERT_EQ(read.value().document.entityCount(), hatches.size());
        for (std::size_t i = 0; i < hatches.size(); ++i) {
            SCOPED_TRACE(i);
            auto hatch = std::get<core::Hatch>(read.value().document.entities()[i].entity);
            for (core::HatchLoop& loop : hatch.loops) {
                EXPECT_EQ(loop.extras, (core::RawGroups{{97, "0"}}));
                loop.extras.clear();
            }
            EXPECT_EQ(hatch, hatches[i]);
        }
        const Result<std::string> again = writeDxf(read.value().document, DxfVersion::R2018);
        ASSERT_TRUE(again.ok());
        EXPECT_EQ(again.value(), dxf.value());
    }
}

TEST(DxfHatch, ClosureToleranceUsesDocumentUnits) {
    const core::RawGroups smallGap = edgeLoopWithGap("0");
    EXPECT_TRUE(decode(smallGap, 4).has_value());
    EXPECT_TRUE(decode(smallGap, 0).has_value());
    EXPECT_FALSE(decode(smallGap, 6).has_value());
    for (const int units : {4, 0, 6}) {
        EXPECT_FALSE(decode(edgeLoopWithGap("1"), units).has_value());
    }
}

TEST(DxfHatch, PatternAnglesAreReducedAndWrittenInDegrees) {
    for (const auto& values :
         {std::array{"3600", "3600", "3690"}, std::array{"-3600", "-3600", "-3510"}}) {
        auto groups = prefix("NET", false, 0);
        groups.insert(groups.end(), {{75, "0"},
                                     {76, "1"},
                                     {52, values[0]},
                                     {41, "1"},
                                     {77, "0"},
                                     {78, "2"},
                                     {53, values[1]},
                                     {43, "0"},
                                     {44, "0"},
                                     {45, "1"},
                                     {46, "0"},
                                     {79, "0"},
                                     {53, values[2]},
                                     {43, "0"},
                                     {44, "0"},
                                     {45, "0"},
                                     {46, "1"},
                                     {79, "0"},
                                     {98, "0"}});
        const core::EntityRecord record = handled(groups);
        const auto& hatch = std::get<core::Hatch>(record.entity);
        EXPECT_EQ(hatch.angle, 0.0);
        EXPECT_EQ(hatch.patternLines[0].angle, 0.0);
        EXPECT_NEAR(hatch.patternLines[1].angle, core::degreesToRadians(90), kTolerance);
        const core::RawGroups output = written(record);
        EXPECT_NE(std::ranges::search(output, core::RawGroups{{52, "0.0"}, {41, "1.0"}}).begin(),
                  output.end());
        EXPECT_NE(std::ranges::search(output, core::RawGroups{{53, "0.0"}, {43, "0.0"}}).begin(),
                  output.end());
        EXPECT_NE(std::ranges::search(output, core::RawGroups{{53, "90.0"}, {43, "0.0"}}).begin(),
                  output.end());
    }
}

TEST(DxfHatch, AChangedPatternOriginIsSavedAndReadBack) {
    // CC of autocad-hatchedit, its origin brought back from 245,5 to 0,0
    // (docs/tappe/0.8.1/PT23-proprieta-retini-quote.md, "Test richiesti").
    auto groups = prefix("ANSI31", false, 1);
    groups.insert(groups.end(), {{92, "7"},
                                 {72, "0"},
                                 {73, "1"},
                                 {93, "4"},
                                 {10, "300.0"},
                                 {20, "40.0"},
                                 {10, "240.0"},
                                 {20, "40.0"},
                                 {10, "240.0"},
                                 {20, "0.0"},
                                 {10, "300.0"},
                                 {20, "0.0"},
                                 {97, "0"},
                                 {75, "0"},
                                 {76, "1"},
                                 {52, "0.0"},
                                 {41, "1.0"},
                                 {77, "0"},
                                 {78, "1"},
                                 {53, "45.0"},
                                 {43, "245.0"},
                                 {44, "5.0"},
                                 {45, "-2.245064030267288"},
                                 {46, "2.245064030267288"},
                                 {79, "0"},
                                 {47, "0.3215508088757433"},
                                 {98, "1"},
                                 {10, "245.0"},
                                 {20, "5.0"},
                                 {1001, "GradientColor1ACI"},
                                 {1070, "     5"},
                                 {1001, "ACAD"},
                                 {1010, "245.0"},
                                 {1020, "5.0"},
                                 {1030, "0.0"}});
    const core::EntityRecord record = handled(groups);
    EXPECT_EQ(core::patternOrigin(record.extras), (core::Vec2{245, 5}));

    const core::PropertyChange change =
        core::withOwnProperty(core::Document::newDrawing(), record, "origin", core::Vec2{0, 0});
    EXPECT_TRUE(change.entity);
    EXPECT_TRUE(change.extras);
    core::EntityRecord moved = record;
    moved.entity = change.entity.value_or(record.entity);
    moved.extras = change.extras.value_or(record.extras);

    const core::RawGroups before = written(record);
    const core::RawGroups after = written(moved);
    ASSERT_EQ(after.size(), before.size());
    for (std::size_t i = 0; i < after.size(); ++i) {
        SCOPED_TRACE(i);
        EXPECT_EQ(after[i].code, before[i].code);
        const bool origin = after[i].code == 43 || after[i].code == 44 || after[i].code == 1010 ||
                            after[i].code == 1020;
        if (origin) {
            EXPECT_EQ(after[i].value, "0.0");
        } else {
            EXPECT_EQ(after[i].value, before[i].value);
        }
    }
    auto context = readContext();
    const auto again = decodeEntity(&kHatchCodec, after, context);
    ASSERT_TRUE(again.has_value());
    const core::EntityRecord reread = again.value_or(core::EntityRecord{});
    EXPECT_EQ(core::patternOrigin(reread.extras), (core::Vec2{0, 0}));
    EXPECT_EQ(std::get<core::Hatch>(reread.entity).patternLines.at(0).origin, (core::Vec2{0, 0}));
    EXPECT_EQ(reread.extras, moved.extras);
}

}  // namespace
}  // namespace tg::io
