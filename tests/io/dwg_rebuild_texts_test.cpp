// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_read.hpp"
#include "dwg/dwg_texts.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using core::RawGroup;
using core::RawGroups;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr std::uint64_t kHandle = 0xB7;
constexpr std::uint64_t kLayer = 0x10;
constexpr std::uint64_t kStandard = 0x11;
constexpr std::uint64_t kArial = 0x12;
constexpr std::uint64_t kByLayerLinetype = 0x13;
constexpr std::uint64_t kConsolas = 0x14;
constexpr std::uint64_t kMTextLayer = 0x15;
constexpr std::uint64_t kModelSpace = 0x70;

GroupsInContext namesIn() {
    return {[](std::string_view table, std::string_view name) -> std::optional<std::uint64_t> {
                if (table == "LAYER" && name == "0") {
                    return kLayer;
                }
                if (table == "LAYER" && name == "TT-MTESTO") {
                    return kMTextLayer;
                }
                if (table == "BLOCK_RECORD" && name == "*Model_Space") {
                    return kModelSpace;
                }
                if (table == "STYLE" && core::sameTableName(name, "Standard")) {
                    return kStandard;
                }
                if (table == "STYLE" && core::sameTableName(name, "TS-ARIAL")) {
                    return kArial;
                }
                if (table == "STYLE" && core::sameTableName(name, "TS-CONSOLAS")) {
                    return kConsolas;
                }
                if (table == "LTYPE" && core::sameTableName(name, "ByLayer")) {
                    return kByLayerLinetype;
                }
                return std::nullopt;
            },
            {}};
}

GroupsContext namesOut() {
    GroupsContext context;
    context.modelSpace = kModelSpace;
    context.nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        switch (handle) {
            case kLayer:
                return "0";
            case kStandard:
                return "Standard";
            case kArial:
                return "TS-ARIAL";
            case kConsolas:
                return "TS-CONSOLAS";
            case kMTextLayer:
                return "TT-MTESTO";
            default:
                return std::nullopt;
        }
    };
    return context;
}

RawGroups withCommon(RawGroups groups) {
    groups.insert(groups.begin(), {{5, "B7"}, {330, "70"}, {100, "AcDbEntity"}, {8, "0"}});
    return groups;
}

template <class T>
std::optional<std::string> update(T& object, const RawGroups& groups, Version version) {
    return fillFields(detail::describedFields(object), groups, version, namesIn());
}

template <class T>
Result<T> decodeBits(const auto& bits, Version version, std::uint64_t handle) {
    const auto reader = [](const BitWriter& stream) {
        return BitReader{stream.bytes(), 0, stream.position()};
    };
    auto data = reader(bits.data);
    auto strings = reader(bits.strings);
    auto handles = reader(bits.handles);
    return decodeObject<T>(version, handle, data, strings, handles);
}

template <class T>
Result<T> roundTrip(const T& object, Version version) {
    return decodeBits<T>(testing::objectOf(kHandle, 0, object, version), version, kHandle);
}

template <class T>
void expectGroups(const T& object, const RawGroups& expected, Version version) {
    const auto decoded = roundTrip(object, version);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    const auto actual = objectGroups(decoded.value(), version, namesOut());
    ASSERT_FALSE(actual.unreadableName.has_value());
    ASSERT_EQ(actual.groups.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        ASSERT_EQ(actual.groups[i].code, expected[i].code) << "group " << i;
        if (valueKind(expected[i].code) == ValueKind::Real) {
            const auto actualValue = parseNumber(actual.groups[i].value);
            const auto expectedValue = parseNumber(expected[i].value);
            if (!actualValue || !expectedValue) {
                FAIL() << "invalid real at group " << i;
            }
            EXPECT_NEAR(*actualValue, *expectedValue, 1e-9)
                << "code " << expected[i].code << " at group " << i;
        } else {
            EXPECT_TRUE(sameGroupValue(expected[i].code, actual.groups[i].value, expected[i].value))
                << "code " << expected[i].code << " at group " << i << ": "
                << actual.groups[i].value << " vs " << expected[i].value;
        }
    }
}

RawGroups simpleText() {
    return withCommon({{100, "AcDbText"},
                       {10, "1"},
                       {20, "2"},
                       {30, "0"},
                       {40, "2.5"},
                       {1, "Label"},
                       {100, "AcDbText"}});
}

RawGroups changedText() {
    return withCommon({{100, "AcDbText"}, {39, "1.25"}, {10, "6"},       {20, "3"},
                       {30, "7"},         {40, "4"},    {1, "Edited"},   {50, "30"},
                       {41, "0.75"},      {51, "12.5"}, {7, "TS-ARIAL"}, {71, "6"},
                       {72, "1"},         {11, "8"},    {21, "9"},       {31, "7"},
                       {210, "0"},        {220, "0"},   {230, "-1"},     {100, "AcDbText"},
                       {73, "3"}});
}

TEST(DwgRebuildTexts, TextBitsFollowNonDefaultsAndReturnToDefaults) {
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        TextEntity object;
        const auto initial = update(object, simpleText(), version);
        ASSERT_EQ(initial, std::nullopt);
        EXPECT_EQ(object.text.omitted, 0xff);
        EXPECT_FALSE(object.text.shortNormal);
        EXPECT_EQ(object.text.style.value, kStandard);
        expectGroups(object, simpleText(), version);

        const auto changed = update(object, changedText(), version);
        ASSERT_EQ(changed, std::nullopt);
        EXPECT_EQ(object.text.omitted, 0);
        expectGroups(object, changedText(), version);

        const auto reset = update(object, simpleText(), version);
        ASSERT_EQ(reset, std::nullopt);
        EXPECT_EQ(object.text.omitted, 0xff);
        expectGroups(object, simpleText(), version);
    }
}

RawGroups simpleMText() {
    return withCommon({{100, "AcDbMText"},
                       {10, "1"},
                       {20, "2"},
                       {30, "0"},
                       {40, "2.5"},
                       {41, "0"},
                       {46, "0"},
                       {71, "1"},
                       {72, "5"},
                       {1, "First line"},
                       {73, "1"},
                       {44, "1"}});
}

RawGroups columnText(std::string value = "M3 static columns") {
    return withCommon({{100, "AcDbMText"},
                       {10, "14.4"},
                       {20, "104.3"},
                       {30, "0"},
                       {40, "2.61"},
                       {41, "112.6"},
                       {46, "23.9"},
                       {71, "1"},
                       {72, "5"},
                       {1, std::move(value)},
                       {7, "TS-ARIAL"},
                       {73, "2"},
                       {44, "0.9885057471264367"},
                       {101, "Embedded Object"},
                       {70, "1"},
                       {10, "1"},
                       {20, "0"},
                       {30, "0"},
                       {11, "14.4"},
                       {21, "104.3"},
                       {31, "0"},
                       {40, "112.6"},
                       {41, "23.9"},
                       {42, "112.6"},
                       {43, "29.28"},
                       {71, "1"},
                       {72, "3"},
                       {44, "34.4"},
                       {45, "4.7"},
                       {73, "0"},
                       {74, "0"}});
}

TEST(DwgRebuildTexts, B7FromTheDxfAloneUsesTheColumnGroupsForBothPairs) {
    MTextEntity object;
    const auto error = update(object, columnText(), Version::AC1032);
    ASSERT_EQ(error, std::nullopt);
    const auto decoded = roundTrip(object, Version::AC1032);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    EXPECT_DOUBLE_EQ(decoded.value().text.extentsWidth, 112.6);
    EXPECT_DOUBLE_EQ(decoded.value().text.extentsHeight, 29.28);
    EXPECT_DOUBLE_EQ(decoded.value().text.layout.extentsWidth, 112.6);
    EXPECT_DOUBLE_EQ(decoded.value().text.layout.extentsHeight, 29.28);
    expectGroups(object, columnText(), Version::AC1032);
}

TEST(DwgRebuildTexts, B7FromThePublishedDxfTwinRebuildsItsEmbeddedLayout) {
    constexpr auto kVersion = Version::AC1032;
    const auto path = std::filesystem::path{TG_DWG_WRITE_TEST_SOURCES} / "dwg-testi-2018-dxf";
    const std::ifstream input{path, std::ios::binary};
    if (!input) {
        GTEST_SKIP() << "the DXF twin was not downloaded";
    }
    std::ostringstream bytes;
    bytes << input.rdbuf();
    const auto dxf = readGroups(bytes.str());
    ASSERT_TRUE(dxf.ok()) << dxf.error().message;
    const auto& groups = dxf.value().groups;
    const auto handle = std::ranges::find(groups, RawGroup{5, "B7"});
    ASSERT_TRUE(handle != groups.end() && handle != groups.begin());
    ASSERT_EQ(*(handle - 1), (RawGroup{0, "MTEXT"}));
    const auto end =
        std::find_if(handle, groups.end(), [](const RawGroup& group) { return group.code == 0; });
    const RawGroups b7{handle, end};

    MTextEntity object;
    const auto error = update(object, b7, kVersion);
    ASSERT_EQ(error, std::nullopt);
    const auto decoded = roundTrip(object, kVersion);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    EXPECT_DOUBLE_EQ(decoded.value().text.extentsWidth, 112.6);
    EXPECT_DOUBLE_EQ(decoded.value().text.extentsHeight, 29.28);
    expectGroups(object, b7, kVersion);
}

TEST(DwgRebuildTexts, B7PreservesTheOriginalDwgExtentsUntilTheTextChanges) {
    constexpr auto kVersion = Version::AC1032;
    MTextEntity object;
    const auto error = update(object, columnText(), kVersion);
    ASSERT_EQ(error, std::nullopt);
    // Use synthetic inner extents that differ from the embedded DXF pair.
    constexpr double kOriginalWidth = 105.0;
    constexpr double kOriginalHeight = 25.0;
    object.text.extentsWidth = kOriginalWidth;
    object.text.extentsHeight = kOriginalHeight;
    const auto original = roundTrip(object, kVersion);
    ASSERT_TRUE(original.ok()) << original.error().message;

    // Exercise the same blank-and-update path as rebuildDwg.
    const detail::DescribedObject<MTextEntity> described{"MTEXT", original.value()};
    auto blank = described.blank(kVersion, namesIn());
    const auto rebuild = blank->update(columnText(), kVersion, namesIn());
    if (rebuild) {
        FAIL() << rebuild->message;
    }
    const auto decoded =
        decodeBits<MTextEntity>(blank->encode(kVersion, kHandle), kVersion, kHandle);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    EXPECT_DOUBLE_EQ(decoded.value().text.extentsWidth, kOriginalWidth);
    EXPECT_DOUBLE_EQ(decoded.value().text.extentsHeight, kOriginalHeight);
    expectGroups(decoded.value(), columnText(), kVersion);

    MTextEntity changed = original.value();
    const auto changedGroups = columnText("M3 static columns\\PSecond paragraph");
    const auto edited = update(changed, changedGroups, kVersion);
    ASSERT_EQ(edited, std::nullopt);
    const auto reread = roundTrip(changed, kVersion);
    ASSERT_TRUE(reread.ok()) << reread.error().message;
    EXPECT_DOUBLE_EQ(reread.value().text.extentsWidth, 112.6);
    EXPECT_DOUBLE_EQ(reread.value().text.extentsHeight, 29.28);
    expectGroups(changed, changedGroups, kVersion);
}

void replace(RawGroups& groups, int code, std::string value, int embedded = 0) {
    for (auto& group : groups) {
        if (group.code == 101) {
            --embedded;
        }
        if (embedded == 0 && group.code == code) {
            group.value = std::move(value);
            return;
        }
    }
    ADD_FAILURE() << "no group " << code;
}

void expectLayoutMirrorsMText(const MTextData& text) {
    ASSERT_TRUE(text.notAnnotative);
    EXPECT_EQ(text.layout.columnType, MTextLayout::kNoColumns);
    EXPECT_EQ(text.layout.insertion, text.insertion);
    EXPECT_EQ(text.layout.direction, text.direction);
    EXPECT_EQ(text.layout.attachment, text.attachment);
    EXPECT_DOUBLE_EQ(text.layout.width, text.width);
    EXPECT_DOUBLE_EQ(text.layout.height, text.columnHeight);
    EXPECT_DOUBLE_EQ(text.layout.extentsWidth, text.extentsWidth);
    EXPECT_DOUBLE_EQ(text.layout.extentsHeight, text.extentsHeight);
}

TEST(DwgRebuildTexts, SimpleMTextFromGroupsWritesTheDefault2018Layout) {
    constexpr auto kVersion = Version::AC1032;
    auto groups = simpleMText();
    replace(groups, 41, "20");
    replace(groups, 46, "15");
    replace(groups, 71, "5");
    MTextEntity object;
    ASSERT_EQ(update(object, groups, kVersion), std::nullopt);
    const auto decoded = roundTrip(object, kVersion);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    const auto& text = decoded.value().text;
    EXPECT_EQ(text.layout.version, 4);
    EXPECT_EQ(text.layout.application, (Handle{5, 0}));
    EXPECT_TRUE(text.layout.isDefault);
    EXPECT_GT(text.extentsWidth, 0.0);
    EXPECT_GT(text.extentsHeight, 0.0);
    expectLayoutMirrorsMText(text);
}

void checkB2Layout(const DecodedDrawing& drawing, bool move) {
    constexpr std::uint64_t kB2 = 0xB2;
    constexpr auto kTarget = Version::AC1032;
    const auto entry = std::ranges::find(drawing.objects, kB2, &DecodedEntry::handle);
    ASSERT_NE(entry, drawing.objects.end());
    ASSERT_EQ(entry->type->dxfName, "MTEXT");
    const auto before =
        decodeBits<MTextEntity>(entry->object->encode(drawing.version, kB2), drawing.version, kB2);
    ASSERT_TRUE(before.ok()) << before.error().message;
    const GroupsInContext context{
        [&](std::string_view table, std::string_view name) -> std::optional<std::uint64_t> {
            for (const auto& candidate : drawing.objects) {
                if (candidate.type->dxfName == table) {
                    const auto recordName = drawing.context.nameOf(candidate.handle);
                    if (recordName && core::sameTableName(*recordName, name)) {
                        return candidate.handle;
                    }
                }
            }
            return std::nullopt;
        },
        {}};
    auto groups = entry->object->groups(drawing.version, drawing.context);
    ASSERT_FALSE(groups.unreadableName.has_value());
    if (move) {
        replace(groups.groups, 10, formatNumber(before.value().text.insertion[0] + 100.0));
    }

    detail::DescribedObject<MTextEntity> updated{"MTEXT", before.value()};
    ASSERT_EQ(updated.update(groups.groups, kTarget, context), std::nullopt);
    const auto after = decodeBits<MTextEntity>(updated.encode(kTarget, kB2), kTarget, kB2);
    ASSERT_TRUE(after.ok()) << after.error().message;
    const auto& text = after.value().text;
    EXPECT_DOUBLE_EQ(text.insertion[0], before.value().text.insertion[0] + (move ? 100.0 : 0.0));
    EXPECT_DOUBLE_EQ(text.extentsWidth, before.value().text.extentsWidth);
    EXPECT_DOUBLE_EQ(text.extentsHeight, before.value().text.extentsHeight);
    EXPECT_EQ(text.layout.version, 4);
    EXPECT_EQ(text.layout.application, (Handle{5, 0}));
    expectLayoutMirrorsMText(text);
}

TEST(DwgRebuildTexts, B2UpdatesThe2018LayoutWhenMovedOrConvertedFrom2010) {
    const std::filesystem::path sources{TG_DWG_WRITE_TEST_SOURCES};
    if (!std::filesystem::exists(sources / "dwg-testi-2010") ||
        !std::filesystem::exists(sources / "dwg-testi-2018")) {
        GTEST_SKIP() << "the DWG fixtures were not downloaded";
    }
    for (const bool move : {false, true}) {
        const char* const name = move ? "dwg-testi-2018" : "dwg-testi-2010";
        SCOPED_TRACE(name);
        const std::ifstream input{sources / name, std::ios::binary};
        ASSERT_TRUE(input.is_open());
        std::ostringstream bytes;
        bytes << input.rdbuf();
        const auto error = withDecodedDrawing(
            bytes.str(), objectTypes(),
            [move](const DecodedDrawing& drawing) { checkB2Layout(drawing, move); });
        ASSERT_EQ(error, std::nullopt);
    }
}

TEST(DwgRebuildTexts, SimpleMTextRemeasuresOnlyWhenItsTextGeometryChanges) {
    constexpr auto kVersion = Version::AC1032;
    auto groups = simpleMText();
    replace(groups, 1, "First line\\PSecond line");
    MTextEntity original;
    ASSERT_EQ(update(original, groups, kVersion), std::nullopt);
    // The original DWG can store different extents from the document's layout.
    original.text.extentsWidth = 50.0;
    original.text.extentsHeight = 20.0;

    constexpr std::array kChanges{std::pair{40, "5"}, std::pair{41, "7"}, std::pair{44, "1.5"},
                                  std::pair{73, "2"}, std::pair{7, "TS-ARIAL"}};
    for (const auto& [code, value] : kChanges) {
        SCOPED_TRACE(code);
        auto edited = groups;
        if (code == 7) {
            edited.push_back({7, value});
        } else {
            replace(edited, code, value);
        }
        MTextEntity fresh;
        ASSERT_EQ(update(fresh, edited, kVersion), std::nullopt);
        auto changed = original;
        ASSERT_EQ(update(changed, edited, kVersion), std::nullopt);
        const auto decoded = roundTrip(changed, kVersion);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        const auto& text = decoded.value().text;
        EXPECT_DOUBLE_EQ(text.extentsWidth, fresh.text.extentsWidth);
        EXPECT_DOUBLE_EQ(text.extentsHeight, fresh.text.extentsHeight);
        expectLayoutMirrorsMText(text);
    }

    groups.push_back({50, "90"});
    ASSERT_EQ(update(original, groups, kVersion), std::nullopt);
    const auto rotated = roundTrip(original, kVersion);
    ASSERT_TRUE(rotated.ok()) << rotated.error().message;
    const auto& text = rotated.value().text;
    EXPECT_NEAR(text.direction[0], 0.0, 1e-12);
    EXPECT_DOUBLE_EQ(text.direction[1], 1.0);
    EXPECT_DOUBLE_EQ(text.direction[2], 0.0);
    EXPECT_DOUBLE_EQ(text.extentsWidth, 50.0);
    EXPECT_DOUBLE_EQ(text.extentsHeight, 20.0);
    expectLayoutMirrorsMText(text);
}

TEST(DwgRebuildTexts, DynamicColumnsResizeWithoutConfusingTheOuterGroup46) {
    constexpr auto kVersion = Version::AC1032;
    MTextEntity object;
    RawGroups groups = columnText();
    replace(groups, 71, "2", 1);
    replace(groups, 70, "2", 1);
    replace(groups, 10, "0.6", 1);
    replace(groups, 20, "0.8", 1);
    replace(groups, 11, "15.5", 1);
    replace(groups, 40, "150", 1);
    replace(groups, 41, "0", 1);
    replace(groups, 42, "150", 1);
    replace(groups, 43, "30", 1);
    replace(groups, 44, "45", 1);
    replace(groups, 45, "7.5", 1);
    replace(groups, 74, "1", 1);
    replace(groups, 72, "2", 1);
    groups.insert(groups.end(), {{46, "10"}, {46, "11"}});
    const auto initial = update(object, groups, kVersion);
    ASSERT_EQ(initial, std::nullopt);
    EXPECT_EQ(object.text.layout.columnHeights, (std::vector{10.0, 11.0}));
    EXPECT_DOUBLE_EQ(object.text.extentsWidth, 150.0);
    EXPECT_DOUBLE_EQ(object.text.extentsHeight, 30.0);
    expectGroups(object, groups, kVersion);

    replace(groups, 72, "3", 1);
    groups.push_back({46, "12"});
    const auto grown = update(object, groups, kVersion);
    ASSERT_EQ(grown, std::nullopt);
    EXPECT_EQ(object.text.layout.columnHeights, (std::vector{10.0, 11.0, 12.0}));
    expectGroups(object, groups, kVersion);

    groups.pop_back();
    auto invalid = object;
    EXPECT_TRUE(update(invalid, groups, kVersion));
    replace(groups, 72, "2", 1);
    const auto shrunk = update(object, groups, kVersion);
    ASSERT_EQ(shrunk, std::nullopt);
    EXPECT_EQ(object.text.layout.columnHeights, (std::vector{10.0, 11.0}));
    expectGroups(object, groups, kVersion);

    replace(groups, 73, "1", 1);
    groups.resize(groups.size() - 2);
    const auto automatic = update(object, groups, kVersion);
    ASSERT_EQ(automatic, std::nullopt);
    EXPECT_TRUE(object.text.layout.columnHeights.empty());
    expectGroups(object, groups, kVersion);

    const auto noColumns = update(object, simpleMText(), kVersion);
    ASSERT_EQ(noColumns, std::nullopt);
    expectGroups(object, simpleMText(), kVersion);
}

std::string repeat(std::string_view piece, std::size_t count) {
    std::string result;
    for (std::size_t i = 0; i < count; ++i) {
        result += piece;
    }
    return result;
}

TEST(DwgRebuildTexts, MTextRejoinsAndSplitsUnicodeChunksAndWritesDirectionAndBackground) {
    const auto part = repeat("è", 250);
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        MTextEntity object;
        RawGroups groups = simpleMText();
        const auto value = std::ranges::find(groups, 1, &RawGroup::code);
        value->value = "x^Jy";
        groups.insert(value, {{3, part}, {3, part}});
        const auto spacing = std::ranges::find(groups, 73, &RawGroup::code);
        groups.insert(spacing, {50, "90"});
        const char* const flags = version == Version::AC1032 ? "17" : "1";
        groups.insert(groups.end(), {{90, flags},
                                     {63, "3"},
                                     {421, "658188"},
                                     {431, "Book$Blue"},
                                     {45, "1.25"},
                                     {441, "12"}});
        const auto error = update(object, groups, version);
        ASSERT_EQ(error, std::nullopt);
        EXPECT_EQ(object.text.value, part + part + "x\ny");
        EXPECT_GT(object.text.extentsWidth, 0.0);
        EXPECT_GT(object.text.extentsHeight, 0.0);
        auto direction = groups.erase(std::ranges::find(groups, 50, &RawGroup::code));
        groups.insert(direction, {{11, "0"}, {21, "1"}, {31, "0"}});
        expectGroups(object, groups, version);

        replace(groups, 11, "0.6");
        replace(groups, 21, "0.8");
        replace(groups, 45, "1.75");
        replace(groups, 441, "4");
        const auto changed = update(object, groups, version);
        ASSERT_EQ(changed, std::nullopt);
        expectGroups(object, groups, version);

        const auto reset = update(object, simpleMText(), version);
        ASSERT_EQ(reset, std::nullopt);
        expectGroups(object, simpleMText(), version);

        RawGroups empty = simpleMText();
        replace(empty, 1, "");
        const auto cleared = update(object, empty, version);
        ASSERT_EQ(cleared, std::nullopt);
        EXPECT_DOUBLE_EQ(object.text.extentsWidth, 2.5);
        EXPECT_DOUBLE_EQ(object.text.extentsHeight, 2.5);
        expectGroups(object, empty, version);
    }
}

RawGroups singleAttribute(std::string_view subclass, bool locked) {
    const bool definition = subclass == "AcDbAttributeDefinition";
    auto groups = withCommon({{100, "AcDbText"},
                              {10, "1"},
                              {20, "2"},
                              {30, "3"},
                              {40, "2.5"},
                              {1, "Label"},
                              {50, "15"},
                              {41, "0.8"},
                              {51, "10"},
                              {71, "2"},
                              {72, "1"},
                              {11, "4"},
                              {21, "5"},
                              {31, "3"},
                              {100, std::string{subclass}},
                              {280, "1"}});
    if (definition) {
        groups.push_back({3, "Enter label"});
    }
    groups.insert(groups.end(), {{2, "LABEL"}, {70, "0"}, {74, "2"}, {280, locked ? "1" : "0"}});
    return groups;
}

template <class T>
void checkSingleAttribute(std::string_view subclass) {
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        T object;
        const auto initial = update(object, singleAttribute(subclass, false), version);
        ASSERT_EQ(initial, std::nullopt);
        expectGroups(object, singleAttribute(subclass, false), version);
        RawGroups groups = singleAttribute(subclass, true);
        replace(groups, 74, "3");
        replace(groups, 50, "25");
        replace(groups, 31, "6");
        replace(groups, 30, "6");
        const auto changed = update(object, groups, version);
        ASSERT_EQ(changed, std::nullopt);
        EXPECT_TRUE(object.attribute.lockedPosition);
        expectGroups(object, groups, version);

        // A DXF can omit the version and still specify the lock after the tag.
        const auto versionGroup = std::ranges::find(groups, 280, &RawGroup::code);
        const auto versionIndex = versionGroup - groups.begin();
        groups.erase(versionGroup);
        const auto noVersion = update(object, groups, version);
        ASSERT_EQ(noVersion, std::nullopt);
        EXPECT_TRUE(object.attribute.lockedPosition);
        groups.insert(groups.begin() + versionIndex, {280, "0"});
        expectGroups(object, groups, version);
    }
}

TEST(DwgRebuildTexts, SingleLineAttributeAndDefinitionKeepLockAndTextFieldsSeparate) {
    checkSingleAttribute<AttribEntity>("AcDbAttribute");
    checkSingleAttribute<AttdefEntity>("AcDbAttributeDefinition");
}

template <class T>
void checkMultiline(std::string_view subclass, std::string type) {
    constexpr auto kVersion = Version::AC1032;
    T object;
    RawGroups groups = singleAttribute(subclass, true);
    groups.insert(groups.end(), {{71, std::move(type)},
                                 {72, "0"},
                                 {11, "4"},
                                 {21, "5"},
                                 {31, "3"},
                                 {101, "Embedded Object"},
                                 {10, "4"},
                                 {20, "5"},
                                 {30, "3"},
                                 {40, "3"},
                                 {41, "22"},
                                 {46, "0"},
                                 {71, "1"},
                                 {72, "5"},
                                 {1, "Embedded\\PText"},
                                 {73, "1"},
                                 {44, "1"}});
    const auto error = update(object, groups, kVersion);
    ASSERT_EQ(error, std::nullopt);
    EXPECT_EQ(object.attribute.lines.common.layer.value, kLayer);
    EXPECT_EQ(object.attribute.lines.common.mode, CommonEntity::kOwned);
    EXPECT_EQ(object.attribute.lines.common.linetype.value, kByLayerLinetype);
    EXPECT_EQ(object.attribute.lines.common.plotStyleFlags, CommonEntity::kByLayer);
    EXPECT_EQ(object.attribute.lines.annotativeSize, 0);
    EXPECT_GT(object.attribute.lines.text.extentsWidth, 0.0);
    EXPECT_EQ(object.attribute.lines.text.layout.version, 4);
    EXPECT_DOUBLE_EQ(object.attribute.lines.text.layout.extentsWidth,
                     object.attribute.lines.text.extentsWidth);
    expectGroups(object, groups, kVersion);

    // The annotative payload survives edits to both the contents and plot style.
    auto& lines = object.attribute.lines;
    lines.annotativeSize = 2;
    lines.annotativeData = {1, 2};
    lines.annotativeApplication = {5, 0x55};
    replace(groups, 1, "Edited\\PEmbedded text", 1);
    replace(groups, 10, "6", 1);
    replace(groups, 40, "4", 1);
    auto withPlotStyle = groups;
    withPlotStyle.insert(withPlotStyle.end(), {{380, "3"}, {390, "56"}});
    const auto changed = update(object, withPlotStyle, kVersion);
    ASSERT_EQ(changed, std::nullopt);
    const auto decoded = roundTrip(object, kVersion);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    EXPECT_EQ(decoded.value().attribute.lines.annotativeData, lines.annotativeData);
    EXPECT_EQ(decoded.value().attribute.lines.annotativeApplication, lines.annotativeApplication);
    EXPECT_EQ(decoded.value().attribute.lines.common.plotStyleFlags, CommonEntity::kWithHandle);
    EXPECT_EQ(decoded.value().attribute.lines.common.plotStyle.value, 0x56U);
    expectLayoutMirrorsMText(decoded.value().attribute.lines.text);
    expectGroups(object, groups, kVersion);

    const auto unchanged = update(object, groups, kVersion);
    ASSERT_EQ(unchanged, std::nullopt);
    EXPECT_EQ(lines.common.plotStyle.value, 0x56U);

    const auto single = update(object, singleAttribute(subclass, false), kVersion);
    ASSERT_EQ(single, std::nullopt);
    expectGroups(object, singleAttribute(subclass, false), kVersion);
}

TEST(DwgRebuildTexts, MultilineAttributeAndDefinitionWriteTheirEmbeddedText) {
    checkMultiline<AttribEntity>("AcDbAttribute", "2");
    checkMultiline<AttdefEntity>("AcDbAttributeDefinition", "4");
}

}  // namespace
}  // namespace tg::io::dwg
