// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_leaders.hpp"

#include "dwg/dwg_read.hpp"
#include "tg/core/entity_id.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {
namespace {

struct Fixture {
    std::string type;
    std::uint64_t handle;
    std::string dxfHandle;
};

const std::array kFixtures{Fixture{"MLINE", 0x92, "92"}, Fixture{"LEADER", 0x93, "93"},
                           Fixture{"MULTILEADER", 0x95, "95"}};

std::string readSource(const std::string& name) {
    const std::ifstream input{std::filesystem::path{TG_DWG_LEADERS_TEST_SOURCES} / name,
                              std::ios::binary};
    EXPECT_TRUE(input.is_open()) << name;
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return bytes.str();
}

std::span<const core::RawGroup> groupsOf(const GroupFile& file, const Fixture& fixture) {
    std::span<const core::RawGroup> groups{file.groups};
    while (!groups.empty()) {
        const auto next = std::ranges::find(groups.subspan(1), 0, &core::RawGroup::code);
        if (groups.size() >= 2 && groups[0] == core::RawGroup{0, fixture.type} &&
            groups[1] == core::RawGroup{5, fixture.dxfHandle}) {
            return {groups.begin() + 2, next};
        }
        groups = {next, groups.end()};
    }
    return {};
}

std::string_view unpad(std::string_view value) {
    const auto first = value.find_first_not_of(' ');
    return first == std::string_view::npos ? std::string_view{} : value.substr(first);
}

void expectTwin(std::span<const core::RawGroup> groups, std::span<const core::RawGroup> twin,
                bool roundTripDictionary, std::size_t expectedProxyDifferences) {
    ASSERT_FALSE(twin.empty());
    ASSERT_EQ(groups.size(), twin.size());
    std::size_t proxyDifferences = 0;
    for (std::size_t i = 0; i < twin.size(); ++i) {
        const int code = groups[i].code;
        const std::string& value = groups[i].value;
        const auto& reference = twin[i];
        SCOPED_TRACE(::testing::Message{} << "index " << i << ", group " << reference.code);
        ASSERT_EQ(code, reference.code);
        if (code == 360 && roundTripDictionary) {
            // The AC1024 twin renumbers this extension dictionary.
            EXPECT_EQ(value, "17F");
            EXPECT_EQ(reference.value, "131");
        } else if (code == 310) {
            ASSERT_EQ(value.size(), reference.value.size());
            constexpr std::size_t kHexDigitsPerByte = 2;
            for (std::size_t j = 0; j < value.size(); j += kHexDigitsPerByte) {
                if (std::string_view{value}.substr(j, kHexDigitsPerByte) !=
                    std::string_view{reference.value}.substr(j, kHexDigitsPerByte)) {
                    ++proxyDifferences;
                }
            }
        } else if (const auto actualNumber = parseNumber(unpad(value)),
                   expectedNumber = parseNumber(unpad(reference.value));
                   actualNumber && expectedNumber && code != 330 && code != 340 && code != 341 &&
                   code != 342 && code != 343 && code != 344) {
            EXPECT_NEAR(*actualNumber, *expectedNumber, 1e-9);
        } else {
            EXPECT_EQ(value, reference.value);
        }
    }
    EXPECT_EQ(proxyDifferences, expectedProxyDifferences);
}

TEST(DwgLeaders, RecodeAndCompareEveryGroupOfTheThreeTwins) {
    const std::array types{kFixtures[0].type, kFixtures[1].type, kFixtures[2].type};
    for (const std::string_view year : {"2010", "2013", "2018"}) {
        SCOPED_TRACE(year);
        const auto name = std::string{"dwg-non-gestiti-"} + std::string{year};
        const auto bytes = readSource(name);
        const auto dwg = readDwgFull(bytes);
        ASSERT_TRUE(dwg.ok()) << dwg.error().message;
        const auto dxf = readGroups(readSource(name + "-dxf"));
        ASSERT_TRUE(dxf.ok()) << dxf.error().message;
        const auto& source = dwg.value().result.document.raw().dwg;
        for (const auto& fixture : kFixtures) {
            SCOPED_TRACE(fixture.type);
            const auto* original = source ? source->find(core::EntityId{fixture.handle}) : nullptr;
            ASSERT_NE(original, nullptr);
            EXPECT_TRUE(original->decoded);
            const bool multileader = fixture.type == "MULTILEADER";
            const auto actual = groupsOf(dwg.value().groups, fixture);
            const auto expected = groupsOf(dxf.value(), fixture);
            expectTwin(actual, expected, multileader && year == "2010",
                       multileader && year != "2010" ? 3U : 0U);
            if (multileader && year != "2010") {
                ASSERT_FALSE(actual.empty());
                EXPECT_EQ(actual.back(), (core::RawGroup{295, "1"}));
            }
        }
        const auto recode = tg::io::recodeDwg(bytes, types);
        ASSERT_TRUE(recode.ok()) << recode.error().message;
        EXPECT_TRUE(recode.value().empty());
    }
}

TEST(DwgLeaders, Group75MarksAnImplicitLandingOnStraightTextLeaders) {
    struct HooklineCase {
        std::string_view name;
        std::vector<Point3> vertices;
        std::int16_t annotationType;
        std::int16_t pathType;
        bool hookline;
    };

    constexpr std::int16_t kText = 0;
    constexpr std::int16_t kNoAnnotation = 3;
    constexpr std::int16_t kStraight = 0;
    constexpr std::int16_t kSpline = 1;
    constexpr Point3 kFirst{0.0, 0.0, 0.0};
    constexpr Point3 kSecond{1.0, 1.0, 0.0};
    constexpr Point3 kSteepEnd{4.0, 2.0, 0.0};
    constexpr double kMax = std::numeric_limits<double>::max();
    const std::array cases{
        HooklineCase{"two vertices", {kFirst, kSecond}, kText, kStraight, true},
        HooklineCase{"horizontal", {kFirst, kSecond, {4.0, 1.0, 0.0}}, kText, kStraight, false},
        HooklineCase{
            "below 15 degrees", {kFirst, kSecond, {5.0, 2.0, 0.0}}, kText, kStraight, false},
        HooklineCase{"above 15 degrees", {kFirst, kSecond, kSteepEnd}, kText, kStraight, true},
        HooklineCase{"spline", {kFirst, kSecond, kSteepEnd}, kText, kSpline, false},
        HooklineCase{
            "no annotation", {kFirst, kSecond, kSteepEnd}, kNoAnnotation, kStraight, false},
        HooklineCase{"overflowing segment",
                     {kFirst, {1.0, -kMax, 0.0}, {1.0, kMax, 0.0}},
                     kText,
                     kStraight,
                     false},
    };

    GroupsContext context;
    context.nameOf = [](std::uint64_t) -> std::optional<std::string> {
        return "0";
    };
    context.mtextExtents = [](std::uint64_t) -> std::optional<MTextExtents> {
        return MTextExtents{1.0, 2.0};
    };
    for (const auto& test : cases) {
        SCOPED_TRACE(test.name);
        LeaderEntity leader;
        leader.common.mode = CommonEntity::kModelSpace;
        leader.vertices = test.vertices;
        leader.vertexCount = static_cast<std::int32_t>(leader.vertices.size());
        leader.annotationType = test.annotationType;
        leader.pathType = test.pathType;
        if (test.annotationType == kText) {
            leader.annotation = {4, 0x94};
        }

        const auto result = objectGroups(leader, Version::AC1032, context);
        EXPECT_FALSE(result.unreadableName);
        EXPECT_EQ(std::ranges::count(result.groups, 75, &core::RawGroup::code),
                  test.hookline ? 1 : 0);
        if (test.hookline) {
            EXPECT_NE(std::ranges::find(result.groups, core::RawGroup{75, "1"}),
                      result.groups.end());
        }
    }
}

TEST(DwgLeaders, BlockContentAndLineOverridesUseTheirOwnHandles) {
    constexpr auto kVersion = Version::AC1032;
    constexpr std::uint64_t kHandle = 0x95;

    MultiLeaderEntity leader;
    leader.common.object.handle = {0, kHandle};
    leader.common.mode = CommonEntity::kModelSpace;
    leader.context.hasBlock = true;
    leader.context.block.record = {4, 0x61};
    leader.attributeCount = 1;
    leader.attributes = {{{4, 0x62}, "Label", 2, 4.0}};
    leader.context.branchCount = 1;
    auto& branch = leader.context.branches.emplace_back();
    branch.lineCount = 1;
    auto& line = branch.lines.emplace_back();
    line.linetype = {5, 0x63};
    line.arrow = {5, 0x64};
    line.overrides = 4 | 32;  // Linetype and arrow symbol.
    leader.style = {5, 0x65};
    leader.linetype = {5, 0x66};
    leader.textStyle = {5, 0x67};

    BitWriter data;
    BitWriter strings;
    BitWriter handles;
    BitOut out{kVersion, kHandle, data, strings, handles};
    describe(out, leader);
    BitReader dataIn{data.bytes(), 0, data.position()};
    BitReader stringsIn{strings.bytes(), 0, strings.position()};
    BitReader handlesIn{handles.bytes(), 0, handles.position()};
    const auto decoded =
        decodeObject<MultiLeaderEntity>(kVersion, kHandle, dataIn, stringsIn, handlesIn);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    EXPECT_EQ(handlesIn.remaining(), 0U);

    GroupsContext context;
    context.nameOf = [](std::uint64_t) -> std::optional<std::string> {
        return "0";
    };
    const auto result = objectGroups(decoded.value(), kVersion, context);
    EXPECT_FALSE(result.unreadableName);
    EXPECT_NE(std::ranges::find(result.groups, core::RawGroup{341, "61"}), result.groups.end());
    const core::RawGroups expectedLine{{340, "63"}, {171, "0"}, {40, "0.0"},
                                       {341, "64"}, {93, "36"}, {305, "}"}};
    EXPECT_FALSE(std::ranges::search(result.groups, expectedLine).empty());
    const core::RawGroups expectedAttribute{{330, "62"}, {177, "2"}, {44, "4.0"}, {302, "Label"}};
    EXPECT_FALSE(std::ranges::search(result.groups, expectedAttribute).empty());
}

}  // namespace
}  // namespace tg::io::dwg
