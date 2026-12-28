// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// TEXT, MTEXT, ATTDEF and ATTRIB of the DWG (docs/tappe/0.8.3/PT16-testi.md,
// "Test richiesti"). The values are those of the AutoCAD twins of
// Matleyx78/dxf-test-file at 7cd064d, unless a test says otherwise.

#include "dwg/dwg_texts.hpp"

#include "dwg/dwg_common.hpp"
#include "dwg/dwg_io.hpp"
#include "dwg_build.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using testing::objectOf;
using Groups = core::RawGroups;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr std::uint8_t kSoftPointer = 4;
constexpr std::uint8_t kHardPointer = 5;
constexpr std::uint64_t kLayer = 0x10;
constexpr std::uint64_t kStandard = 0x11;
constexpr std::uint64_t kArial = 0x12;
constexpr double kDegree = std::numbers::pi / 180.0;

std::string num(double value) {
    return formatNumber(value);
}

GroupsContext names() {
    GroupsContext context;
    context.nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        const std::map<std::uint64_t, std::string> known{
            {kLayer, "0"}, {kStandard, "Standard"}, {kArial, "TS-ARIAL"}};
        const auto found = known.find(handle);
        return found == known.end() ? std::nullopt : std::optional{found->second};
    };
    return context;
}

/// Writes the object, reads it again and checks that nothing changes and
/// nothing is left.
template <class T>
void expectRoundTrip(const T& object, Version version) {
    SCOPED_TRACE(static_cast<int>(version));
    const std::uint64_t handle = object.common.object.handle.value;
    const auto built = objectOf(handle, 0, object, version);
    const ObjectBits bits{{built.data.bytes(), 0, built.data.position()},
                          {built.strings.bytes(), 0, built.strings.position()},
                          {built.handles.bytes(), 0, built.handles.position()}};
    BitReader data{built.data.bytes(), 0, built.data.position()};
    BitReader strings{built.strings.bytes(), 0, built.strings.position()};
    BitReader handles{built.handles.bytes(), 0, built.handles.position()};
    const auto read = decodeObject<T>(version, handle, data, strings, handles);
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_EQ(read.value(), object);
    EXPECT_EQ(data.remaining() + strings.remaining() + handles.remaining(), 0U);
    EXPECT_EQ(recodeObject(read.value(), version, handle, bits), std::nullopt);
}

template <class T>
Groups groupsOf(const T& object, Version version) {
    const auto described = objectGroups(object, version, names());
    EXPECT_EQ(described.unreadableName, std::nullopt);
    return described.groups;
}

/// The groups before those of the subclass, and then `own`.
Groups withCommon(std::string_view handle, const Groups& own) {
    Groups groups{{5, std::string{handle}}, {330, "70"}, {100, "AcDbEntity"}, {8, "0"}};
    groups.insert(groups.end(), own.begin(), own.end());
    return groups;
}

template <class T>
void expectInEveryVersion(const T& object, const Groups& expected) {
    for (const Version version : kVersions) {
        expectRoundTrip(object, version);
        EXPECT_EQ(groupsOf(object, version), expected);
    }
}

CommonEntity entityOf(std::uint64_t handle) {
    CommonEntity common;
    common.object.handle = {0, handle};
    common.object.owner = {kSoftPointer, 0x70};
    common.mode = CommonEntity::kOwned;
    common.layer = {kHardPointer, kLayer};
    return common;
}

// ---------------------------------------------------------------------------
// TEXT
// ---------------------------------------------------------------------------

/// A text of one line: AutoCAD writes its default normal in full.
TextData textOf(std::string value, Point2 insertion, double height) {
    TextData text;
    text.shortNormal = false;
    text.insertion = insertion;
    text.height = height;
    text.value = std::move(value);
    text.style = {kHardPointer, kStandard};
    return text;
}

/// The TEXT A4 of dwg-testi: centred on its top.
TextEntity centred() {
    TextEntity entity{entityOf(0xA4),
                      textOf("T8 TC", {41.61031142005267, 45.643477892840366}, 1.95)};
    TextData& text = entity.text;
    text.omitted = TextData::kNoElevation | TextData::kNoGeneration;
    text.alignment = {44.7, 47.9};
    text.rotation = 5.5 * kDegree;
    text.widthFactor = 0.87;
    text.oblique = 12.5 * kDegree;
    text.horizontal = 1;
    text.vertical = 3;
    text.style.value = kArial;
    return entity;
}

TEST(DwgTexts, AnAlignedText) {
    expectInEveryVersion(centred(), withCommon("A4", {{100, "AcDbText"},
                                                      {10, num(41.61031142005267)},
                                                      {20, num(45.643477892840366)},
                                                      {30, num(0.0)},
                                                      {40, num(1.95)},
                                                      {1, "T8 TC"},
                                                      {50, num(toDegrees(5.5 * kDegree))},
                                                      {41, num(0.87)},
                                                      {51, num(toDegrees(12.5 * kDegree))},
                                                      {7, "TS-ARIAL"},
                                                      {72, "1"},
                                                      {11, num(44.7)},
                                                      {21, num(47.9)},
                                                      {31, num(0.0)},
                                                      {100, "AcDbText"},
                                                      {73, "3"}}));
}

TEST(DwgTexts, TheDefaultValuesAreNotInTheDxf) {
    // The TEXT 9A of dwg-blocchi: the groups are the same when the bits have
    // the default values.
    const Groups expected = withCommon("9A", {{100, "AcDbText"},
                                              {10, num(-0.15)},
                                              {20, num(0.25)},
                                              {30, num(0.0)},
                                              {40, num(1.75)},
                                              {1, "BASE"},
                                              {100, "AcDbText"}});
    TextEntity entity{entityOf(0x9A), textOf("BASE", {-0.15, 0.25}, 1.75)};
    expectInEveryVersion(entity, expected);
    entity.text.omitted = 0;
    entity.text.alignment = {3.0, 4.0};
    expectInEveryVersion(entity, expected);
}

TEST(DwgTexts, ElevationThicknessNormalAndMirror) {
    // No twin has a TEXT with a thickness.
    TextEntity entity{entityOf(0x9C), textOf("Up", {1.0, 2.0}, 2.5)};
    TextData& text = entity.text;
    text.omitted = 0;
    text.elevation = 7.5;
    text.alignment = {1.0, 2.0};
    text.normal = {0.0, 0.0, -1.0};
    text.thickness = 0.5;
    text.generation = 6;
    text.horizontal = 2;
    expectInEveryVersion(entity, withCommon("9C", {{100, "AcDbText"},
                                                   {39, num(0.5)},
                                                   {10, num(1.0)},
                                                   {20, num(2.0)},
                                                   {30, num(7.5)},
                                                   {40, num(2.5)},
                                                   {1, "Up"},
                                                   {71, "6"},
                                                   {72, "2"},
                                                   {11, num(1.0)},
                                                   {21, num(2.0)},
                                                   {31, num(7.5)},
                                                   {210, num(0.0)},
                                                   {220, num(0.0)},
                                                   {230, num(-1.0)},
                                                   {100, "AcDbText"}}));
}

TEST(DwgTexts, AnUnreadableStyleLeavesTheTextRaw) {
    TextEntity entity = centred();
    entity.text.style.value = 0x99;
    const auto described = objectGroups(entity, Version::AC1032, names());
    EXPECT_EQ(described.unreadableName, std::optional<std::uint64_t>{0x99});
    EXPECT_TRUE(described.groups.empty());
}

// ---------------------------------------------------------------------------
// MTEXT
// ---------------------------------------------------------------------------

MTextData mtextOf(std::string value, Point3 insertion, double height, double width) {
    MTextData text;
    text.insertion = insertion;
    text.height = height;
    text.width = width;
    text.flow = 5;
    text.value = std::move(value);
    text.style = {kHardPointer, kStandard};
    text.layout.application = {kHardPointer, 0};
    text.layout.insertion = insertion;
    text.layout.width = width;
    return text;
}

/// The group of `code` of an MTEXT with these data, or "" without it.
std::string groupOf(const MTextData& text, int code) {
    const Groups groups = groupsOf(MTextEntity{entityOf(0xB2), text}, Version::AC1032);
    const auto found = std::ranges::find(groups, code, &core::RawGroup::code);
    return found == groups.end() ? "" : found->value;
}

/// The groups of the MTEXT B7 of dwg-testi up to its columns.
Groups columnText() {
    return withCommon("B7", {{100, "AcDbMText"},
                             {10, num(14.4)},
                             {20, num(104.3)},
                             {30, num(0.0)},
                             {40, num(2.61)},
                             {41, num(112.6)},
                             {46, num(23.9)},
                             {71, "1"},
                             {72, "5"},
                             {1, "M3 static columns"},
                             {7, "TS-ARIAL"},
                             {73, "2"},
                             {44, num(0.9885057471264367)}});
}

MTextEntity withColumns() {
    MTextEntity entity{entityOf(0xB7),
                       mtextOf("M3 static columns", {14.4, 104.3, 0.0}, 2.61, 112.6)};
    MTextData& text = entity.text;
    text.columnHeight = 23.9;
    text.extentsHeight = 23.9;
    text.extentsWidth = 107.2;
    text.style.value = kArial;
    text.spacingStyle = 2;
    text.spacing = 0.9885057471264367;
    MTextLayout& layout = text.layout;
    layout.height = 23.9;
    layout.extentsWidth = 112.6;
    layout.extentsHeight = 29.28;
    layout.columnType = 1;
    layout.columnCount = 3;
    layout.columnWidth = 34.4;
    layout.gutter = 4.7;
    return entity;
}

TEST(DwgTexts, AnMTextWithStaticColumns) {
    const MTextEntity entity = withColumns();
    expectRoundTrip(entity, Version::AC1032);
    Groups expected = columnText();
    const Groups columns{{101, "Embedded Object"},
                         {70, "1"},
                         {10, num(1.0)},
                         {20, num(0.0)},
                         {30, num(0.0)},
                         {11, num(14.4)},
                         {21, num(104.3)},
                         {31, num(0.0)},
                         {40, num(112.6)},
                         {41, num(23.9)},
                         {42, num(112.6)},
                         {43, num(29.28)},
                         {71, "1"},
                         {72, "3"},
                         {44, num(34.4)},
                         {45, num(4.7)},
                         {73, "0"},
                         {74, "0"}};
    expected.insert(expected.end(), columns.begin(), columns.end());
    EXPECT_EQ(groupsOf(entity, Version::AC1032), expected);
}

TEST(DwgTexts, WithoutColumnsTheEmbeddedObjectIsNotInTheDxf) {
    MTextEntity entity = withColumns();
    entity.text.layout = {};
    expectInEveryVersion(entity, columnText());
}

TEST(DwgTexts, DynamicColumnsWithTheirHeights) {
    // No twin has them.
    MTextEntity entity = withColumns();
    MTextLayout& layout = entity.text.layout;
    layout.columnType = MTextLayout::kDynamicColumns;
    layout.columnCount = 2;
    layout.reversed = true;
    layout.columnHeights = {20.0, 12.5};
    expectRoundTrip(entity, Version::AC1032);
    const Groups groups = groupsOf(entity, Version::AC1032);
    ASSERT_GE(groups.size(), 4U);
    EXPECT_EQ(Groups(groups.end() - 4, groups.end()),
              (Groups{{73, "0"}, {74, "1"}, {46, num(20.0)}, {46, num(12.5)}}));

    layout.autoHeight = true;
    layout.columnHeights.clear();
    expectRoundTrip(entity, Version::AC1032);
    EXPECT_EQ(groupsOf(entity, Version::AC1032).back(), (core::RawGroup{74, "1"}));
}

TEST(DwgTexts, ACountOfColumnsBeyondTheBitsIsRefused) {
    MTextEntity entity = withColumns();
    entity.text.layout.columnType = MTextLayout::kDynamicColumns;
    entity.text.layout.columnHeights.assign(3, 1.0);
    auto built = objectOf(0xB7, 0, entity, Version::AC1032);
    // Without the last bits of the data.
    BitReader data{built.data.bytes(), 0, built.data.position() - 8};
    BitReader strings{built.strings.bytes(), 0, built.strings.position()};
    BitReader handles{built.handles.bytes(), 0, built.handles.position()};
    EXPECT_FALSE(decodeObject<MTextEntity>(Version::AC1032, 0xB7, data, strings, handles).ok());
}

TEST(DwgTexts, TheDirectionOfARotatedMText) {
    // The MTEXT B6 of dwg-testi.
    MTextData text = mtextOf("M2", {171.8, 118.6, 0.0}, 2.83, 51.7);
    EXPECT_EQ(groupOf(text, 11), "");
    text.direction = {0.953716950748227, 0.30070579950427306, 0.0};
    const Groups groups = groupsOf(MTextEntity{entityOf(0xB6), text}, Version::AC1032);
    const Groups expected{{1, "M2"},
                          {11, num(0.953716950748227)},
                          {21, num(0.30070579950427306)},
                          {31, num(0.0)},
                          {73, "1"},
                          {44, num(1.0)}};
    ASSERT_GE(groups.size(), expected.size());
    EXPECT_EQ(Groups(groups.end() - 6, groups.end()), expected);
}

TEST(DwgTexts, TheBackgroundOfAnMText) {
    // No twin has it: the order is that of the DXF reference.
    constexpr std::uint32_t kIndexThree = 0xc3000003;
    MTextEntity entity{entityOf(0xB2), mtextOf("M", {}, 2.5, 10.0)};
    entity.text.layout = {};
    entity.text.backgroundFlags = MTextData::kFill;
    entity.text.background.scale = 1.25;
    entity.text.background.color.rgb = kIndexThree;
    for (const Version version : kVersions) {
        expectRoundTrip(entity, version);
        const Groups groups = groupsOf(entity, version);
        ASSERT_GE(groups.size(), 4U);
        EXPECT_EQ(Groups(groups.end() - 4, groups.end()),
                  (Groups{{90, "1"}, {63, "3"}, {45, num(1.25)}, {441, "0"}}));
    }
    // The frame brings the same fields, only in the last version.
    entity.text.backgroundFlags = MTextData::kFrame;
    expectRoundTrip(entity, Version::AC1032);
    EXPECT_EQ(groupsOf(entity, Version::AC1032).back(), (core::RawGroup{441, "0"}));
    entity.text.background = {};
    expectRoundTrip(entity, Version::AC1027);
    EXPECT_EQ(groupsOf(entity, Version::AC1027).back(), (core::RawGroup{90, "16"}));
}

TEST(DwgTexts, TheCharactersOfAText) {
    // B2 and B8 of dwg-testi; a control character would break the line.
    EXPECT_EQ(groupOf(mtextOf("\\S5^9; ⌀中文", {}, 1.0, 0.0), 1), "\\S5^ 9; ⌀中文");
    EXPECT_EQ(groupOf(mtextOf("a\nb\tc", {}, 1.0, 0.0), 1), "a^Jb^Ic");
    // 2B2 of dwg-quote, as readGroups() reads it from the twin.
    EXPECT_EQ(groupOf(mtextOf("142\\U+00B0", {}, 1.0, 0.0), 1), "142°");
    // An escape that is a control character, or a caret, is written as one.
    EXPECT_EQ(groupOf(mtextOf("A\\U+000AB\\U+000D", {}, 1.0, 0.0), 1), "A^JB^M");
    EXPECT_EQ(groupOf(mtextOf("\\U+005EJ", {}, 1.0, 0.0), 1), "^ J");
}

TEST(DwgTexts, ALongMTextIsSplit) {
    // No twin has more than 250 characters: as writeDxf() does.
    const auto textGroups = [](const std::string& value) {
        const Groups groups =
            groupsOf(MTextEntity{entityOf(0xB2), mtextOf(value, {}, 1.0, 0.0)}, Version::AC1032);
        Groups texts;
        std::ranges::copy_if(groups, std::back_inserter(texts), [](const core::RawGroup& group) {
            return group.code == 1 || group.code == 3;
        });
        return texts;
    };
    const auto repeated = [](std::string_view piece, std::size_t count) {
        std::string text;
        for (std::size_t index = 0; index < count; ++index) {
            text += piece;
        }
        return text;
    };
    EXPECT_EQ(textGroups(""), (Groups{{1, ""}}));
    EXPECT_EQ(textGroups(repeated("è", 250)), (Groups{{1, repeated("è", 250)}}));
    EXPECT_EQ(textGroups(repeated("è", 501)),
              (Groups{{3, repeated("è", 250)}, {3, repeated("è", 250)}, {1, "è"}}));
}

// ---------------------------------------------------------------------------
// ATTDEF and ATTRIB
// ---------------------------------------------------------------------------

TEST(DwgTexts, AnAttributeOfOneLine) {
    // The ATTRIB E2 of dwg-blocchi.
    AttribEntity entity{entityOf(0xE2), {}};
    AttributeData& attribute = entity.attribute;
    attribute.text = textOf("S-31", {44.09398885455024, 65.96277834359387}, 2.75);
    attribute.text.omitted = static_cast<std::uint8_t>(
        ~(TextData::kNoAlignment | TextData::kNoHorizontal | TextData::kNoVertical));
    attribute.text.alignment = {48.35, 68.15};
    attribute.text.horizontal = 1;
    attribute.text.vertical = 2;
    attribute.tag = "SIGLA";
    attribute.lockedPosition = true;
    expectInEveryVersion(entity, withCommon("E2", {{100, "AcDbText"},
                                                   {10, num(44.09398885455024)},
                                                   {20, num(65.96277834359387)},
                                                   {30, num(0.0)},
                                                   {40, num(2.75)},
                                                   {1, "S-31"},
                                                   {72, "1"},
                                                   {11, num(48.35)},
                                                   {21, num(68.15)},
                                                   {31, num(0.0)},
                                                   {100, "AcDbAttribute"},
                                                   {280, "0"},
                                                   {2, "SIGLA"},
                                                   {70, "0"},
                                                   {74, "2"},
                                                   {280, "1"}}));
}

TEST(DwgTexts, ADefinitionOfOneLine) {
    // The ATTDEF CB of dwg-blocchi, with a field length that no twin has.
    AttdefEntity entity{entityOf(0xCB), {}, 0, "Position"};
    entity.attribute.text = textOf("Q7", {23.95, 18.85}, 2.05);
    entity.attribute.tag = "POSIZIONE";
    entity.attribute.flags = 8;
    entity.attribute.fieldLength = 12;
    expectInEveryVersion(entity, withCommon("CB", {{100, "AcDbText"},
                                                   {10, num(23.95)},
                                                   {20, num(18.85)},
                                                   {30, num(0.0)},
                                                   {40, num(2.05)},
                                                   {1, "Q7"},
                                                   {100, "AcDbAttributeDefinition"},
                                                   {280, "0"},
                                                   {3, "Position"},
                                                   {2, "POSIZIONE"},
                                                   {70, "8"},
                                                   {73, "12"},
                                                   {280, "0"}}));
}

/// The ATTRIB E9 of dwg-blocchi-2018, on two lines and rotated.
AttribEntity multiline() {
    AttribEntity entity{entityOf(0xE9), {}};
    AttributeData& attribute = entity.attribute;
    attribute.text = textOf("", {76.27158114935808, 65.24949147305203}, 1.665);
    attribute.text.shortNormal = true;
    attribute.text.omitted =
        static_cast<std::uint8_t>(~(TextData::kNoAlignment | TextData::kNoVertical));
    attribute.text.alignment = {76.0398579362596, 66.89828780750676};
    attribute.text.vertical = 3;
    attribute.type = 2;
    attribute.tag = "DESCRIZIONE";
    EmbeddedMText& lines = attribute.lines;
    lines.common.layer = {kHardPointer, kLayer};
    lines.text = mtextOf("first line\\Psecond line", {76.0398579362596, 66.89828780750676, 0.0},
                         1.665, 22.05);
    lines.text.direction = {0.9902680687415703, 0.1391731009600654, 0.0};
    return entity;
}

TEST(DwgTexts, AnAttributeOnMoreLines) {
    AttribEntity entity = multiline();
    expectRoundTrip(entity, Version::AC1032);
    const Groups expected = withCommon("E9", {{100, "AcDbText"},
                                              {10, num(76.27158114935808)},
                                              {20, num(65.24949147305203)},
                                              {30, num(0.0)},
                                              {40, num(1.665)},
                                              {1, ""},
                                              {11, num(76.0398579362596)},
                                              {21, num(66.89828780750676)},
                                              {31, num(0.0)},
                                              {100, "AcDbAttribute"},
                                              {280, "0"},
                                              {2, "DESCRIZIONE"},
                                              {70, "0"},
                                              {74, "3"},
                                              {280, "0"},
                                              {71, "2"},
                                              {72, "0"},
                                              {11, num(76.0398579362596)},
                                              {21, num(66.89828780750676)},
                                              {31, num(0.0)},
                                              {101, "Embedded Object"},
                                              {10, num(76.0398579362596)},
                                              {20, num(66.89828780750676)},
                                              {30, num(0.0)},
                                              {40, num(1.665)},
                                              {41, num(22.05)},
                                              {46, num(0.0)},
                                              {71, "1"},
                                              {72, "5"},
                                              {1, "first line\\Psecond line"},
                                              {11, num(0.9902680687415703)},
                                              {21, num(0.1391731009600654)},
                                              {31, num(0.0)},
                                              {73, "1"},
                                              {44, num(1.0)}});
    EXPECT_EQ(groupsOf(entity, Version::AC1032), expected);

    // The common data and the annotative data of the embedded MTEXT, which no
    // twin has, are only in the bits.
    EmbeddedMText& lines = entity.attribute.lines;
    lines.annotativeSize = 3;
    lines.annotativeData = {1, 2, 3};
    lines.annotativeApplication = {kHardPointer, 0x55};
    CommonEntity& common = lines.common;
    common.mode = CommonEntity::kOwned;
    common.object.owner = {kSoftPointer, 0xE9};
    common.object.reactorCount = 1;
    common.object.reactors = {{kSoftPointer, 0x56}};
    common.object.noXdictionary = false;
    common.object.xdictionary = {3, 0x57};
    common.linetypeFlags = CommonEntity::kWithHandle;
    common.linetype = {kHardPointer, 0x58};
    common.materialFlags = CommonEntity::kWithHandle;
    common.material = {kHardPointer, 0x59};
    common.plotStyleFlags = CommonEntity::kWithHandle;
    common.plotStyle = {kHardPointer, 0x5A};
    common.hasFullVisualStyle = true;
    common.fullVisualStyle = {kHardPointer, 0x5B};
    expectRoundTrip(entity, Version::AC1032);
    EXPECT_EQ(groupsOf(entity, Version::AC1032), expected);
}

TEST(DwgTexts, TheOlderVersionsHaveOnlyTheFirstLine) {
    AttribEntity entity = multiline();
    entity.attribute.type = AttributeData::kSingleLine;
    entity.attribute.lines = {};
    for (const Version version : {Version::AC1024, Version::AC1027}) {
        expectRoundTrip(entity, version);
        EXPECT_EQ(groupsOf(entity, version).back(), (core::RawGroup{280, "0"}));
    }
}

}  // namespace
}  // namespace tg::io::dwg
