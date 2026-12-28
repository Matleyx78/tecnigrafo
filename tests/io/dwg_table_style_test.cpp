// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_table_style.hpp"

#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg_build.hpp"
#include "dxf_compare.hpp"
#include "tg/core/entity_id.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/script/compare.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {
namespace {

const std::array<std::string, 2> kStyleTypes{"TABLESTYLE", "CELLSTYLEMAP"};
const std::array<std::string, 1> kTableStyleType{"TABLESTYLE"};

std::string fixture(std::string_view name) {
    const auto path = std::filesystem::path{TG_DWG_TABLE_STYLE_TEST_DATA} / name;
    std::ifstream file{path, std::ios::binary};
    EXPECT_TRUE(file.is_open()) << path;
    std::ostringstream bytes;
    bytes << file.rdbuf();
    EXPECT_TRUE(bytes) << path;
    return bytes.str();
}

TEST(DwgTableStyle, LegacyAndMapGroupsMatchTheAutoCadTwins) {
    for (const std::string kind : {"base", "cella"}) {
        SCOPED_TRACE(kind);
        const auto name = "dwg-stile-tabella-" + kind + "-2018";
        const std::string bytes = fixture(name);
        const auto read = readDwgFull(bytes);
        ASSERT_TRUE(read.ok()) << read.error().message;
        const auto twin = readGroups(fixture(name + "-dxf"));
        ASSERT_TRUE(twin.ok()) << twin.error().message;
        const auto& document = read.value().result.document;
        const auto& source = document.raw().dwg;
        if (!source) {
            FAIL() << "The document has no DWG source";
        }
        const auto* prova = source->find(core::EntityId{0x8D});
        const auto* standard = source->find(core::EntityId{0x65});
        ASSERT_NE(prova, nullptr);
        ASSERT_NE(standard, nullptr);
        EXPECT_TRUE(prova->decoded);
        EXPECT_TRUE(standard->decoded);

        EXPECT_EQ(script::detail::compareWithTwin(
                      {read.value().groups, twin.value(), document, kStyleTypes, {}}),
                  std::vector<std::string>{});
        const auto recode = tg::io::recodeDwg(bytes, kTableStyleType);
        ASSERT_TRUE(recode.ok()) << recode.error().message;
        EXPECT_TRUE(recode.value().empty());
    }
}

TEST(DwgTableStyle, CreatesTheExtensionDictionaryWhenMissing) {
    constexpr std::uint16_t kTableStyleClass = 500;
    constexpr std::uint64_t kStyleHandle = 0xA;
    testing::DwgBuild file;
    DwgClass tableStyle;
    tableStyle.number = kTableStyleClass;
    tableStyle.dxfName = "TABLESTYLE";
    file.classes = {tableStyle};

    TableStyleObject style;
    style.common.handle = {0, kStyleHandle};
    file.objects = {testing::objectOf(kStyleHandle, kTableStyleClass, style)};

    const auto read = readDwgFull(file.build());
    ASSERT_TRUE(read.ok()) << read.error().message;
    const auto& groups = read.value().groups.groups;
    const auto styleGroups = std::ranges::find(groups, core::RawGroup{0, "TABLESTYLE"});
    ASSERT_NE(styleGroups, groups.end());
    const core::RawGroups expected{{0, "TABLESTYLE"},
                                   {5, "A"},
                                   {102, "{ACAD_XDICTIONARY"},
                                   {360, "B"},
                                   {102, "}"},
                                   {330, "0"},
                                   {100, "AcDbTableStyle"},
                                   {280, "0"},
                                   {3, ""},
                                   {70, "0"},
                                   {71, "0"},
                                   {40, "0.0"},
                                   {41, "0.0"},
                                   {280, "0"},
                                   {281, "0"},
                                   {0, "DICTIONARY"},
                                   {5, "B"},
                                   {330, "A"},
                                   {100, "AcDbDictionary"},
                                   {280, "1"},
                                   {281, "1"},
                                   {3, "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP"},
                                   {360, "C"},
                                   {0, "CELLSTYLEMAP"},
                                   {5, "C"},
                                   {102, "{ACAD_REACTORS"},
                                   {330, "B"},
                                   {102, "}"},
                                   {330, "B"},
                                   {100, "AcDbCellStyleMap"},
                                   {90, "0"},
                                   {0, "ENDSEC"},
                                   {0, "EOF"}};
    EXPECT_EQ((core::RawGroups{styleGroups, groups.end()}), expected);
    const auto handseed = std::ranges::find(groups, core::RawGroup{9, "$HANDSEED"});
    ASSERT_NE(handseed, groups.end());
    EXPECT_EQ(*(handseed + 1), (core::RawGroup{5, "D"}));
}

TEST(DwgTableStyle, KeepsTheStyleAsDwgDataWhenItsExtensionDictionaryCannotBeRead) {
    constexpr std::uint16_t kTableStyleClass = 500;
    constexpr std::uint64_t kStyleHandle = 0xA;
    constexpr std::uint64_t kDictionaryHandle = 0xB;
    testing::DwgBuild file;
    DwgClass tableStyle;
    tableStyle.number = kTableStyleClass;
    tableStyle.dxfName = "TABLESTYLE";
    file.classes = {tableStyle};

    TableStyleObject style;
    style.common.handle = {0, kStyleHandle};
    style.common.noXdictionary = false;
    style.common.xdictionary = {3, kDictionaryHandle};
    const auto builtStyle = testing::objectOf(kStyleHandle, kTableStyleClass, style);
    // The dictionary has a valid frame but no body to decode.
    const testing::ObjectBuild brokenDictionary{
        kDictionaryHandle, static_cast<std::uint16_t>(FixedType::Dictionary), {}, {}, {}};
    file.objects = {builtStyle, brokenDictionary};

    const auto read = readDwgFull(file.build());
    ASSERT_TRUE(read.ok()) << read.error().message;
    const auto& groups = read.value().groups.groups;
    EXPECT_EQ(std::ranges::find(groups, core::RawGroup{0, "TABLESTYLE"}), groups.end());
    EXPECT_EQ(std::ranges::find(groups, core::RawGroup{0, "CELLSTYLEMAP"}), groups.end());
    const auto& warnings = read.value().result.report.warnings;
    EXPECT_NE(std::ranges::find(
                  warnings,
                  "object A (TABLESTYLE) kept as DWG data: extension dictionary B cannot be read"),
              warnings.end());

    const auto& source = read.value().result.document.raw().dwg;
    if (!source) {
        FAIL() << "The document has no DWG source";
    }
    for (const auto& built : file.objects) {
        SCOPED_TRACE(built.handle);
        const auto* object = source->find(core::EntityId{built.handle});
        ASSERT_NE(object, nullptr);
        EXPECT_FALSE(object->decoded);
        EXPECT_EQ(object->bytes, testing::storedBytes(built));
    }
}

TEST(DwgTableStyle, ConvertsTheFourColorMethods) {
    struct ColorCase {
        std::uint32_t methodAndIndex;
        const char* legacyFill;
        const char* hasFill;
        const char* mapFill;
    };

    constexpr std::array kCases{
        ColorCase{0xC0000000, "256", "1", "256"},
        ColorCase{0xC1000000, "0", "1", "0"},
        ColorCase{0xC3000022, "34", "1", "34"},
        ColorCase{0xC8000000, "7", "0", "257"},
    };
    for (const auto& test : kCases) {
        SCOPED_TRACE(test.methodAndIndex);
        TableStyleObject style;
        style.common.noXdictionary = false;
        style.common.xdictionary = {3, 0x99};
        style.styles.resize(1);
        auto& cell = style.styles.front().style;
        cell.id = 3;
        cell.hasData = 1;
        cell.fill.rgb = test.methodAndIndex;
        const GroupsContext context{
            .nameOf = [](std::uint64_t) { return std::optional<std::string>{"Standard"}; },
            .inPaperSpace = {}};
        const auto legacy = objectGroups(style, Version::AC1032, context);
        EXPECT_NE(std::ranges::find(legacy.groups, core::RawGroup{63, test.legacyFill}),
                  legacy.groups.end());
        EXPECT_NE(std::ranges::find(legacy.groups, core::RawGroup{283, test.hasFill}),
                  legacy.groups.end());

        NewHandles handles{0x200};
        const auto maps = dxfOnlyObjects(style, Version::AC1032, context, handles);
        ASSERT_EQ(maps.size(), 1U);
        const auto fill = std::ranges::find(maps.front().groups, 62, &core::RawGroup::code);
        ASSERT_NE(fill, maps.front().groups.end());
        EXPECT_EQ(fill->value, test.mapFill);
        EXPECT_EQ(maps.front().entry.handle, 0x200U);
        EXPECT_EQ(handles.next(), 0x201U);
    }
}

}  // namespace
}  // namespace tg::io::dwg
