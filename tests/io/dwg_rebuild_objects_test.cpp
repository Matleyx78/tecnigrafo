// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_annotations.hpp"
#include "dwg/dwg_blocks.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_groups_in.hpp"
#include "dwg/dwg_objects.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg/dwg_styles.hpp"
#include "dwg/dwg_visual_styles.hpp"
#include "dwg_build.hpp"
#include "tg/core/layer.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using core::RawGroup;
using core::RawGroups;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr std::uint64_t kHandle = 0x6F;
constexpr std::uint64_t kPaper = 0x6C;
constexpr std::uint64_t kLayer = 0x10;
constexpr std::uint64_t kByLayer = 0x5B;
constexpr std::uint64_t kByBlock = 0x5C;
constexpr std::uint64_t kContinuous = 0x5D;
constexpr std::uint64_t kDashed = 0x90;
constexpr std::uint64_t kView = 0xAB;
constexpr std::array kViewportHandles{std::uint64_t{0xA4}, std::uint64_t{0xAF},
                                      std::uint64_t{0xB4}, std::uint64_t{0xB9},
                                      std::uint64_t{0xBD}, std::uint64_t{0xC1}};
constexpr std::uint32_t kTrueGray = 0xc2333333;
constexpr std::uint32_t kTrueWhite = 0xc2ffffff;
constexpr std::uint32_t kByLayerColor = 0xc0000000;
constexpr std::uint32_t kByBlockColor = 0xc1000000;

struct NamedRecord {
    std::uint64_t handle;
    std::string_view table;
    std::string_view name;
};

constexpr std::array kRecords{
    NamedRecord{kLayer, "LAYER", "0"},         NamedRecord{kByLayer, "LTYPE", "ByLayer"},
    NamedRecord{kByBlock, "LTYPE", "ByBlock"}, NamedRecord{kContinuous, "LTYPE", "Continuous"},
    NamedRecord{kDashed, "LTYPE", "DASHED"},   NamedRecord{kView, "VIEW", "VISTA"},
};

GroupsInContext namesIn() {
    return {[](std::string_view table, std::string_view name) -> std::optional<std::uint64_t> {
                for (const auto& record : kRecords) {
                    if (record.table == table && core::sameTableName(record.name, name)) {
                        return record.handle;
                    }
                }
                return std::nullopt;
            },
            {}};
}

GroupsContext namesOut() {
    GroupsContext context;
    context.nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        for (const auto& record : kRecords) {
            if (record.handle == handle) {
                return std::string(record.name);
            }
        }
        return std::nullopt;
    };
    context.inPaperSpace = [](std::uint64_t owner) {
        return owner == kPaper;
    };
    context.markComputed = true;
    return context;
}

template <class T>
std::optional<std::string> fill(T& object, const RawGroups& groups, Version version) {
    return fillFields(detail::describedFields(object), groups, version, namesIn());
}

template <class T>
Result<T> decode(const testing::ObjectBuild& object, Version version) {
    const auto reader = [](const BitWriter& bits) {
        return BitReader{bits.bytes(), 0, bits.position()};
    };
    auto data = reader(object.data);
    auto strings = reader(object.strings);
    auto handles = reader(object.handles);
    return decodeObject<T>(version, object.handle, data, strings, handles);
}

template <class T>
RawGroups groupsOf(const T& object, Version version, const GroupsContext& context = namesOut()) {
    const auto described = objectGroups(object, version, context);
    EXPECT_EQ(described.unreadableName, std::nullopt);
    return described.groups;
}

template <class T>
void expectGroups(const T& object, const RawGroups& expected, Version version,
                  const GroupsContext& context = namesOut()) {
    const auto bits = testing::objectOf(kHandle, 0, object, version);
    const auto decoded = decode<T>(bits, version);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    const auto actual = objectGroups(decoded.value(), version, context);
    ASSERT_EQ(actual.unreadableName, std::nullopt);
    ASSERT_EQ(actual.groups.size(), expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const auto& group = expected[index];
        const auto& got = actual.groups[index];
        ASSERT_EQ(got.code, group.code) << index;
        if (group.value != got.value && actual.computed[index] &&
            valueKind(group.code) == ValueKind::Real) {
            const auto actualNumber = parseNumber(got.value);
            const auto expectedNumber = parseNumber(group.value);
            if (actualNumber && expectedNumber) {
                EXPECT_NEAR(*actualNumber, *expectedNumber, 1e-9);
            } else {
                ADD_FAILURE() << "invalid real at group " << index;
            }
        } else {
            EXPECT_TRUE(sameGroupValue(group.code, got.value, group.value))
                << "code " << group.code << " at " << index << ": " << got.value << " vs "
                << group.value;
        }
    }
}

template <class T>
void expectUpdate(T& object, const RawGroups& groups, Version version) {
    ASSERT_EQ(fill(object, groups, version), std::nullopt);
    expectGroups(object, groups, version);
}

TEST(DwgRebuildObjects, DictionaryOwnershipAndOrderedEntries) {
    const RawGroups soft{{5, "6F"},    {330, "C"},  {100, "AcDbDictionary"},
                         {281, "1"},   {3, "Zeta"}, {350, "80"},
                         {3, "Alpha"}, {350, "81"}};
    const RawGroups hard{{5, "6F"},   {330, "C"}, {100, "AcDbDictionary"}, {280, "1"}, {281, "2"},
                         {3, "Zeta"}, {360, "80"}};
    const RawGroups empty{{5, "6F"}, {330, "C"}, {100, "AcDbDictionary"}, {281, "1"}};
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        DictionaryObject object;
        expectUpdate(object, soft, version);
        expectUpdate(object, hard, version);
        EXPECT_EQ(object.entries.objects, (std::vector<Handle>{{3, 0x80}}));
        expectUpdate(object, empty, version);
        expectUpdate(object, soft, version);

        auto withDefault = hard;
        withDefault.insert(withDefault.end(), {{100, "AcDbDictionaryWithDefault"}, {340, "80"}});
        DictionaryWithDefaultObject extra;
        expectUpdate(extra, withDefault, version);
    }
}

TEST(DwgRebuildObjects, SmallObjectsAndHandleLists) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        DictionaryVarObject variable;
        expectUpdate(
            variable,
            {{5, "6F"}, {330, "C"}, {100, "DictionaryVariables"}, {280, "0"}, {1, "Value"}},
            version);
        PlaceholderObject placeholder;
        expectUpdate(placeholder, {{5, "6F"}, {330, "C"}}, version);
        ScaleObject scale;
        expectUpdate(scale,
                     {{5, "6F"},
                      {330, "C"},
                      {100, "AcDbScale"},
                      {70, "0"},
                      {300, "1:2"},
                      {140, "1.0"},
                      {141, "2.0"},
                      {290, "0"}},
                     version);

        const RawGroups group{{5, "6F"},    {330, "C"}, {100, "AcDbGroup"},
                              {300, "Set"}, {70, "0"},  {71, "1"}};
        const RawGroups sort{{5, "6F"}, {330, "C"}, {100, "AcDbSortentsTable"}, {330, "70"}};
        const RawGroups list{{5, "6F"}, {330, "C"}, {100, "AcDbIdSet"}};
        GroupObject groupObject;
        SortentsTableObject sortObject;
        FieldListObject fieldList;
        for (const int count : {1, 2, 1, 0}) {
            auto g = group;
            auto s = sort;
            auto l = list;
            l.push_back({90, std::to_string(count)});
            for (int i = 0; i < count; ++i) {
                const auto handle = std::to_string(80 + i);
                g.push_back({340, handle});
                s.insert(s.end(), {{331, handle}, {5, std::to_string(90 + count + i)}});
                l.push_back({330, handle});
            }
            l.push_back({100, "AcDbFieldList"});
            expectUpdate(groupObject, g, version);
            expectUpdate(sortObject, s, version);
            expectUpdate(fieldList, l, version);
        }
    }
}

TEST(DwgRebuildObjects, XrecordReadsTypedItemsInOrder) {
    const RawGroups common{{5, "6F"}, {330, "C"}, {100, "AcDbXrecord"}, {280, "2"}};
    auto data = common;
    data.insert(data.end(), {{1, "Città"},
                             {10, "1.0"},
                             {20, "2.0"},
                             {30, "3.0"},
                             {40, "0.5"},
                             {70, "-7"},
                             {90, "-100000"},
                             {160, "-4294967297"},
                             {280, "3"},
                             {281, "4"},
                             {290, "1"},
                             {310, std::string(254, 'A')},
                             {310, "BEEF"},
                             {310, "CAFE"},
                             {330, "ABCDEF1234"}});
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        XrecordObject object;
        expectUpdate(object, data, version);
        ASSERT_EQ(object.items.size(), 12U);
        EXPECT_EQ(object.items[9].data.size(), 129U);
        EXPECT_EQ(object.items[10].data, (std::vector<std::uint8_t>{0xCA, 0xFE}));
        auto cleared = withoutGroups(object, version, namesIn());
        expectUpdate(cleared, data, version);
        auto edited = data;
        edited[3].value = "0";
        edited[11].value = "4294967298";
        edited[13].value = "7";
        edited.back().value = "123456789A";
        object.objects = {{4, 0x65}};  // DWG-only stream, as in dwg-vuoto-2018.
        expectUpdate(object, edited, version);
        EXPECT_EQ(object.objects, (std::vector<Handle>{{4, 0x65}}));
        edited.push_back({162, "-8"});
        expectUpdate(object, edited, version);
        edited.pop_back();
        expectUpdate(object, edited, version);
        expectUpdate(object, common, version);
        EXPECT_EQ(object.size, 0);
        auto invalid = common;
        invalid.insert(invalid.end(), {{10, "1.0"}, {20, "2.0"}});
        EXPECT_TRUE(fill(object, invalid, version).has_value());
        invalid = common;
        invalid.insert(invalid.begin() + 2, {1, "unexpected common data"});
        EXPECT_TRUE(fill(object, invalid, version).has_value());
    }
}

LayoutObject paperLayout() {
    LayoutObject layout;
    layout.common.handle = {0, kHandle};
    layout.blockRecord = {4, kPaper};
    layout.name = "Layout1";
    layout.flags = 1;
    layout.plot.flags = 688;  // The paper layout of dwg-vuoto-2018.
    layout.plot.shadeResolution = 2;
    return layout;
}

RawGroups viewportGroups(const DwgRead& dwg, std::uint64_t handle) {
    const auto text = handleText(handle);
    const auto& groups = dwg.groups.groups;
    for (auto it = groups.begin(); it != groups.end(); ++it) {
        if (*it == RawGroup{0, "VIEWPORT"} && it + 1 != groups.end() &&
            *(it + 1) == RawGroup{5, text}) {
            return {it + 1, std::find_if(it + 1, groups.end(),
                                         [](const RawGroup& group) { return group.code == 0; })};
        }
    }
    return {};
}

std::string firstValue(const RawGroups& groups, int code) {
    const auto found = std::ranges::find(groups, code, &RawGroup::code);
    return found == groups.end() ? std::string{} : found->value;
}

void expectViewportNumbers(const LayoutObject& layout, Version version, std::array<int, 6> stacks,
                           std::array<int, 6> ids) {
    testing::DwgBuild file;
    constexpr std::array<std::string_view, 3> kVersionNames{"AC1024", "AC1027", "AC1032"};
    file.version = kVersionNames.at(static_cast<std::size_t>(version));
    BlockRecord block;
    block.common.object.handle = {0, kPaper};
    block.common.name = "*Paper_Space";
    block.layout = {5, kHandle};
    setOwnedObjects(block, 0, kViewportHandles, 0);
    LayerRecord layer;
    layer.common.object.handle = {0, kLayer};
    layer.common.name = "0";
    layer.color.rgb = 0xc3000007;
    layer.linetype = {5, kContinuous};
    LtypeRecord linetype;
    linetype.common.object.handle = {0, kContinuous};
    linetype.common.name = "Continuous";
    constexpr std::uint64_t kBlockControl = 1;
    TableControl<FixedType::BlockControl> control;
    control.common.handle = {0, kBlockControl};
    control.fixedRecords[1] = {5, kPaper};
    file.objects = {
        testing::objectOf(kHandle, static_cast<std::uint16_t>(FixedType::Layout), layout, version),
        testing::objectOf(kPaper, static_cast<std::uint16_t>(FixedType::BlockHeader), block,
                          version),
        testing::objectOf(kLayer, static_cast<std::uint16_t>(FixedType::Layer), layer, version),
        testing::objectOf(kContinuous, static_cast<std::uint16_t>(FixedType::Ltype), linetype,
                          version),
        testing::objectOf(kBlockControl, static_cast<std::uint16_t>(FixedType::BlockControl),
                          control, version),
    };
    for (std::size_t i = 0; i < kViewportHandles.size(); ++i) {
        const auto handle = kViewportHandles.at(i);
        ViewportEntity original;
        original.common.object.handle = {0, handle};
        original.common.object.owner = {4, kPaper};
        original.common.mode = CommonEntity::kOwned;
        original.common.layer = {5, kLayer};
        original.width = 300.0;
        original.height = 200.0;
        original.snapAngle = 0.125;
        original.twist = -0.75;
        original.ambient.rgb = kTrueGray;
        if (i == kViewportHandles.size() - 1) {
            original.status = ViewportEntity::kOff;
        }
        original.frozenLayers = {{4, kLayer}, {4, 0x11}};
        original.frozenCount = 2;
        auto groups = groupsOf(original, version);
        for (auto& group : groups) {
            if (group.code == 68 || group.code == 69) {
                group.value = "42";  // The output follows LAYOUT and the off bit.
            }
            if (group.code == 63) {
                group.value = "7";  // Explicit ACI fallback for the DWG true colour.
            }
        }
        ViewportEntity rebuilt;
        ASSERT_EQ(fill(rebuilt, groups, version), std::nullopt);
        EXPECT_EQ(rebuilt.ambient.rgb, kTrueGray);
        EXPECT_EQ(rebuilt.ambient.index, 7);
        EXPECT_EQ(rebuilt.frozenLayers.size(), 2U);
        file.objects.push_back(testing::objectOf(
            handle, static_cast<std::uint16_t>(FixedType::Viewport), rebuilt, version));
    }
    const auto again = readDwgFull(file.build());
    ASSERT_TRUE(again.ok()) << again.error().message;
    for (std::size_t i = 0; i < kViewportHandles.size(); ++i) {
        SCOPED_TRACE(i);
        const auto handle = kViewportHandles.at(i);
        const auto output = viewportGroups(again.value(), handle);
        ASSERT_FALSE(output.empty()) << handleText(handle);
        EXPECT_EQ(firstValue(output, 68), std::to_string(stacks.at(i)));
        EXPECT_EQ(firstValue(output, 69), std::to_string(ids.at(i)));
        EXPECT_EQ(firstValue(output, 63), "7");
        EXPECT_NEAR(parseNumber(firstValue(output, 50)).value_or(0.0), toDegrees(0.125), 1e-9);
        EXPECT_NEAR(parseNumber(firstValue(output, 51)).value_or(0.0), toDegrees(-0.75), 1e-9);
    }
}

TEST(DwgRebuildObjects, LayoutListsAreSuppliedAndNumberViewportsOnRead) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        auto wanted = paperLayout();
        wanted.plot.plotView = {5, kView};
        wanted.plot.shadeStyle = {4, 0x2F};
        wanted.plot.scaleNumerator = 2.0;
        wanted.activeViewport = {4, kViewportHandles.front()};
        LayoutObject rebuilt;
        const auto input = groupsOf(wanted, version);
        expectUpdate(rebuilt, input, version);
        EXPECT_TRUE(rebuilt.viewports.empty());
        EXPECT_EQ(rebuilt.activeViewport, wanted.activeViewport);
        EXPECT_EQ(rebuilt.plot.shadeCustomDpi, 300);

        // A 331 that comes from the first handle of the supplied list leaves
        // the null active viewport untouched.
        rebuilt.activeViewport = {4, 0};
        constexpr std::uint8_t kRelativeForward = 0xA;
        rebuilt.viewports = {{kRelativeForward, kViewportHandles.front()}};
        setLayoutViewports(rebuilt, kViewportHandles);
        expectUpdate(rebuilt, input, version);
        EXPECT_EQ(rebuilt.activeViewport, (Handle{4, 0}));
        EXPECT_EQ(rebuilt.viewports.front().code, kRelativeForward);
        expectViewportNumbers(rebuilt, version, {1, 2, 3, 4, 5, 0}, {1, 2, 3, 4, 5, 6});

        auto edited = kViewportHandles;
        const auto kept = std::span(edited);
        const auto removed = std::ranges::remove(kept, kViewportHandles[2]);
        setLayoutViewports(rebuilt, std::span{kept.begin(), removed.begin()});
        expectUpdate(rebuilt, input, version);
        expectViewportNumbers(rebuilt, version, {1, 2, 0, 3, 4, 0}, {1, 2, 0, 3, 4, 5});
        setLayoutViewports(rebuilt, kViewportHandles);
        expectUpdate(rebuilt, input, version);
        expectViewportNumbers(rebuilt, version, {1, 2, 3, 4, 5, 0}, {1, 2, 3, 4, 5, 6});
        setLayoutViewports(rebuilt, {});
        ASSERT_EQ(fill(rebuilt, groupsOf(paperLayout(), version), version), std::nullopt);
        EXPECT_EQ(rebuilt.viewportCount, 0);
        expectViewportNumbers(rebuilt, version, {0, 0, 0, 0, 0, 0}, {1, 0, 0, 0, 0, 0});
    }
}

TEST(DwgRebuildObjects, MultilineResolvesNamesInTargetOrder) {
    const RawGroups base{{5, "6F"},     {330, "C"},   {100, "AcDbMlineStyle"},
                         {2, "Edited"}, {70, "337"},  {3, ""},
                         {62, "256"},   {51, "45.0"}, {52, "100.0"}};
    constexpr std::array<Handle, 3> kTable{{{5, kContinuous}, {5, 0}, {5, kDashed}}};
    constexpr std::array<Handle, 2> kReversed{{{5, kDashed}, {5, kContinuous}}};
    const RawGroups elements{{49, "0.5"},    {62, "256"},   {6, "Continuous"}, {49, "-0.5"},
                             {62, "256"},    {6, "DASHED"}, {49, "0.0"},       {62, "0"},
                             {6, "BYLAYER"}, {49, "1.0"},   {62, "0"},         {6, "BYBLOCK"}};
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        auto context = namesOut();
        context.linetypeIndices = kTable;
        MlineStyleObject style;
        for (const int count : {1, 2, 4, 3, 0}) {
            auto input = base;
            input.push_back({71, std::to_string(count)});
            constexpr std::ptrdiff_t kGroupsPerElement = 3;
            input.insert(input.end(), elements.begin(),
                         elements.begin() + kGroupsPerElement * count);
            ASSERT_EQ(fill(style, input, version), std::nullopt);
            ASSERT_EQ(setMlineLinetypeIndices(style, version, kTable), std::nullopt);
            expectGroups(style, input, version, context);
            if (count < 2) {
                continue;
            }
            EXPECT_EQ(style.elements[0].linetype.value, kContinuous);
            EXPECT_EQ(style.elements[1].linetype.value, kDashed);
            if (version < Version::AC1032) {
                EXPECT_EQ(style.elements[0].linetypeIndex, 0);
                EXPECT_EQ(style.elements[1].linetypeIndex, 2);
                EXPECT_TRUE(setMlineLinetypeIndices(style, version, {}).has_value());
                EXPECT_EQ(style.elements[1].linetypeIndex, 2);
                ASSERT_EQ(setMlineLinetypeIndices(style, version, kReversed), std::nullopt);
                EXPECT_EQ(style.elements[0].linetypeIndex, 1);
                if (count >= 3) {
                    EXPECT_EQ(style.elements[2].linetypeIndex, 32767);
                }
                if (count == 4) {
                    EXPECT_EQ(style.elements[3].linetypeIndex, 32766);
                }
            } else {
                EXPECT_EQ(setMlineLinetypeIndices(style, version, {}), std::nullopt);
            }
        }
        auto byLayer = base;
        byLayer.insert(byLayer.end(), {{71, "1"}, {49, "0.5"}, {62, "256"}, {6, "BYLAYER"}});
        auto named = byLayer;
        named.back().value = "Continuous";
        for (const auto& input : {byLayer, named, byLayer}) {
            ASSERT_EQ(fill(style, input, version), std::nullopt);
            ASSERT_EQ(setMlineLinetypeIndices(style, version, kTable), std::nullopt);
            expectGroups(style, input, version, context);
        }
        named.back().value = "Unknown";
        EXPECT_TRUE(fill(style, named, version).has_value());
    }
}

TEST(DwgRebuildObjects, ViewStylesAndMleaderVersionedGroups) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        MleaderStyleObject source;
        source.common.handle = {0, kHandle};
        source.version = 2;
        source.lineColor.rgb = kByLayerColor;
        source.textColor.rgb = kByBlockColor;
        source.blockColor.rgb = kTrueGray;
        source.alwaysAlignLeft = true;
        source.textAngleType = 1;
        MleaderStyleObject leader;
        expectUpdate(leader, groupsOf(source, version), version);
        EXPECT_TRUE(leader.alwaysAlignLeft);
        source.version = 1;
        expectUpdate(leader, groupsOf(source, version), version);
        auto impossible = groupsOf(source, version);
        std::ranges::find(impossible, 297, &RawGroup::code)->value = "1";
        EXPECT_TRUE(fill(leader, impossible, version).has_value());

        DetailViewStyleObject detail;
        detail.common.handle = {0, kHandle};
        detail.border.color.rgb = kTrueGray;
        detail.border.color.name = u"Grey";
        DetailViewStyleObject fresh;
        expectUpdate(fresh, groupsOf(detail, version), version);
        auto invalid = groupsOf(detail, version);
        std::ranges::find(invalid, 71, &RawGroup::code)->value = "5";
        EXPECT_TRUE(fill(fresh, invalid, version).has_value());

        SectionViewStyleObject section;
        section.common.handle = {0, kHandle};
        SectionViewStyleObject changed;
        for (const int count : {1, 2, 1, 0}) {
            section.hatchAngles.resize(static_cast<std::size_t>(count), 0.25);
            section.hatchAngleCount = count;
            expectUpdate(changed, groupsOf(section, version), version);
        }
    }
}

template <class T>
void expectNewNullReferences(const T& source, Version version,
                             std::initializer_list<std::pair<Handle T::*, Handle>> references) {
    T object;
    ASSERT_EQ(fill(object, groupsOf(source, version), version), std::nullopt);
    const auto decoded = decode<T>(testing::objectOf(kHandle, 0, object, version), version);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    for (const auto& [member, expected] : references) {
        EXPECT_EQ(decoded.value().*member, expected);
    }
}

TEST(DwgRebuildObjects, NewObjectsUseTypedNullReferences) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        ViewportEntity viewport;
        viewport.common.object.handle = {0, kHandle};
        viewport.common.layer = {5, kLayer};
        expectNewNullReferences(viewport, version,
                                {{&ViewportEntity::clipBoundary, {5, 0}},
                                 {&ViewportEntity::namedUcs, {5, 0}},
                                 {&ViewportEntity::baseUcs, {5, 0}},
                                 {&ViewportEntity::background, {4, 0}},
                                 {&ViewportEntity::visualStyle, {5, 0}},
                                 {&ViewportEntity::shadePlot, {4, 0}},
                                 {&ViewportEntity::sun, {3, 0}}});

        MleaderStyleObject leader;
        leader.common.handle = {0, kHandle};
        expectNewNullReferences(
            leader, version,
            {{&MleaderStyleObject::arrowhead, {5, 0}}, {&MleaderStyleObject::block, {5, 0}}});

        DetailViewStyleObject detail;
        detail.common.handle = {0, kHandle};
        expectNewNullReferences(detail, version, {{&DetailViewStyleObject::arrowSymbol, {5, 0}}});

        SectionViewStyleObject section;
        section.common.handle = {0, kHandle};
        expectNewNullReferences(section, version,
                                {{&SectionViewStyleObject::startArrow, {5, 0}},
                                 {&SectionViewStyleObject::endArrow, {5, 0}}});
    }
}

TEST(DwgRebuildObjects, VisualStylesKeepEachColorsValueAndOperation) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        VisualStyleObject source;
        source.common.handle = {0, kHandle};
        source.faceColor.value.rgb = kTrueWhite;
        source.faceColor.operation = 2;
        source.obscuredColor.value.rgb = kTrueGray;
        source.obscuredColor.operation = 3;
        source.edgeColor.value.rgb = kByBlockColor;
        source.tintColor.value.rgb = 0xc200ff00;
        VisualStyleObject object;
        expectUpdate(object, groupsOf(source, version), version);
        EXPECT_EQ(object.format, 2);
        EXPECT_EQ(object.obscuredColor.operation, 3);
        EXPECT_EQ(object.obscuredColor.value.rgb, kTrueGray);
        source.faceColor.value.rgb = kByLayerColor;
        source.obscuredColor.value.rgb = kTrueWhite;
        source.obscuredColor.operation = 1;
        source.silhouetteColor.value.rgb = 0xc2aa9933;
        expectUpdate(object, groupsOf(source, version), version);
        auto wrong = groupsOf(source, version);
        std::ranges::find(wrong, 177, &RawGroup::code)->value = "1";
        EXPECT_TRUE(fill(object, wrong, version).has_value());
    }
}

TEST(DwgRebuildObjects, VisualStylesKeepAnExplicitWhiteIndexAndDefaultToZero) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        VisualStyleObject source;
        source.common.handle = {0, kHandle};
        source.faceColor.value.rgb = kTrueWhite;
        const auto whiteGroups = groupsOf(source, version);
        const auto expectWhiteIndex = [&](const VisualStyleObject& object, std::int16_t index) {
            const auto bits = testing::objectOf(kHandle, 0, object, version);
            const auto decoded = decode<VisualStyleObject>(bits, version);
            ASSERT_TRUE(decoded.ok()) << decoded.error().message;
            EXPECT_EQ(decoded.value().faceColor.value.rgb, kTrueWhite);
            EXPECT_EQ(decoded.value().faceColor.value.index, index);
        };

        VisualStyleObject object;
        ASSERT_EQ(fill(object, whiteGroups, version), std::nullopt);
        expectWhiteIndex(object, 0);

        source.faceColor.value.rgb = kTrueGray;
        ASSERT_EQ(fill(object, groupsOf(source, version), version), std::nullopt);
        ASSERT_EQ(object.faceColor.value.rgb, kTrueGray);
        ASSERT_EQ(fill(object, whiteGroups, version), std::nullopt);
        expectWhiteIndex(object, 0);

        source.faceColor.value.rgb = kTrueWhite;
        source.faceColor.value.index = 7;
        auto original =
            decode<VisualStyleObject>(testing::objectOf(kHandle, 0, source, version), version);
        ASSERT_TRUE(original.ok()) << original.error().message;
        ASSERT_EQ(fill(original.value(), whiteGroups, version), std::nullopt);
        expectWhiteIndex(original.value(), 7);
    }
}

TEST(DwgRebuildObjects, MaterialGlossAndProceduralMapSelectors) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        MaterialObject source;
        source.common.handle = {0, kHandle};
        source.name = "Test material";
        source.ambient = {1, 0.75, 0xABCDEF};
        source.diffuseMap.source = 2;
        source.diffuseMap.firstColor = {1, 0.25, 0x112233};
        source.specularMap.fileName = "texture.png";
        source.opacityMap.source = 2;
        source.opacityMap.textureType = 1;
        source.opacityMap.secondColor = {1, 0.5, 0x112244};
        source.gloss = 0.75;
        MaterialObject object;
        expectUpdate(object, groupsOf(source, version), version);
        source.gloss = 0.5;
        source.diffuseMap.source = 0;
        source.specularMap.fileName.clear();
        source.opacityMap.textureType = 0;
        expectUpdate(object, groupsOf(source, version), version);
    }
}

TEST(DwgRebuildObjects, FieldValuesAndDimassocReferencesChooseTheirShape) {
    constexpr auto kString = static_cast<std::int32_t>(FieldValueType::String);
    constexpr auto kReal = static_cast<std::int32_t>(FieldValueType::Real);
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        FieldObject source;
        source.common.handle = {0, kHandle};
        source.evaluator = "AcVar";
        source.value.type = kString;
        source.value.bytes = {'A', 0, 0xE8, 0, 0, 0};
        source.value.byteCount = 6;
        source.entries.resize(1);
        source.entryCount = 1;
        source.entries.front().key = "Value";
        source.entries.front().value.type = kReal;
        source.entries.front().value.real = 1.75;
        FieldObject field;
        expectUpdate(field, groupsOf(source, version), version);
        EXPECT_EQ(field.value.bytes, source.value.bytes);
        source.entries.clear();
        source.entryCount = 0;
        source.value.bytes.front() = 'B';
        expectUpdate(field, groupsOf(source, version), version);

        DimAssocObject dimension;
        dimension.common.handle = {0, kHandle};
        dimension.dimension = {4, 0xBB};
        dimension.associativity = 1;
        auto& point = dimension.points[0];
        point.className = "AcDbOsnapPointRef";
        point.snapType = OsnapReference::kIntersection;
        point.mainObjects = {{4, 0x90}, {4, 0x91}};
        point.mainCount = 2;
        point.mainPaths = {"90|17"};
        point.mainPathCount = 1;
        point.intersectionObjects = {{4, 0x92}};
        point.intersectionCount = 1;
        DimAssocObject assoc;
        expectUpdate(assoc, groupsOf(dimension, version), version);
        point.mainObjects.resize(1);
        point.mainCount = 1;
        expectUpdate(assoc, groupsOf(dimension, version), version);
        dimension.associativity = 0;
        expectUpdate(assoc, groupsOf(dimension, version), version);

        TextContextObject text;
        text.common.handle = {0, kHandle};
        text.classVersion = 4;
        text.scale = {5, 0x43};
        text.rotation = 0.125;
        TextContextObject context;
        expectUpdate(context, groupsOf(text, version), version);
        text.rotation = -0.75;
        expectUpdate(context, groupsOf(text, version), version);
    }
}

}  // namespace
}  // namespace tg::io::dwg
