// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_annotations.hpp"

#include "dwg/dwg_blocks.hpp"
#include "dwg/dwg_objects.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg_build.hpp"
#include "dxf_entities.hpp"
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
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using Groups = std::span<const core::RawGroup>;

std::string readSource(std::string_view source) {
    const std::ifstream input{std::filesystem::path{TG_DWG_ANNOTATIONS_TEST_SOURCES} / source,
                              std::ios::binary};
    EXPECT_TRUE(input.is_open()) << source;
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return std::move(bytes).str();
}

Groups findObject(const GroupFile& file, std::string_view type, std::string_view handle) {
    for (Groups groups{file.groups}; !groups.empty();) {
        const auto next = std::ranges::find(groups.subspan(1), 0, &core::RawGroup::code);
        if (groups.size() >= 2 && groups[0].code == 0 && groups[0].value == type &&
            groups[1].code == 5 && groups[1].value == handle) {
            return {groups.begin() + 2, next};
        }
        groups = {next, groups.end()};
    }
    return {};
}

Groups payload(Groups object) {
    return {std::ranges::find(object, 100, &core::RawGroup::code), object.end()};
}

void expectGroups(Groups actual, Groups expected) {
    ASSERT_FALSE(expected.empty());
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(actual[i].code, expected[i].code) << i;
        if (const auto number = parseNumber(actual[i].value)) {
            std::string_view reference = expected[i].value;
            const auto start = reference.find_first_not_of(' ');
            ASSERT_NE(start, std::string_view::npos);
            reference.remove_prefix(start);
            if (const auto other = parseNumber(reference)) {
                EXPECT_NEAR(*number, *other, 1e-12) << i << ' ' << expected[i].code;
            } else {
                ADD_FAILURE() << i << ' ' << expected[i].value;
            }
        } else {
            EXPECT_EQ(actual[i].value, expected[i].value) << i;
        }
    }
}

struct Sample {
    std::string_view type;
    std::string_view handle;
};

void expectTwin(std::string_view family, std::span<const Sample> objects,
                std::span<const std::string> types) {
    for (const std::string_view version : {"2010", "2013", "2018"}) {
        const std::string name = "dwg-" + std::string{family} + "-" + std::string{version};
        SCOPED_TRACE(name);
        const std::string bytes = readSource(name);
        const auto read = readDwgFull(bytes);
        ASSERT_TRUE(read.ok()) << read.error().message;
        const auto twin = readGroups(readSource(name + "-dxf"));
        ASSERT_TRUE(twin.ok()) << twin.error().message;
        for (const auto& [type, handle] : objects) {
            SCOPED_TRACE(handle);
            expectGroups(payload(findObject(read.value().groups, type, handle)),
                         payload(findObject(twin.value(), type, handle)));
        }
        const auto recode = tg::io::recodeDwg(bytes, types);
        ASSERT_TRUE(recode.ok()) << recode.error().message;
        EXPECT_TRUE(recode.value().empty());
    }
}

void expectViewportNumbers(Groups groups, int stack, int id) {
    ASSERT_FALSE(groups.empty());
    const auto viewport = std::ranges::find(groups, "AcDbViewport", &core::RawGroup::value);
    ASSERT_NE(viewport, groups.end());
    const auto specific = Groups{viewport, groups.end()};
    const auto status = std::ranges::find(specific, 68, &core::RawGroup::code);
    const auto identifier = std::ranges::find(specific, 69, &core::RawGroup::code);
    ASSERT_NE(status, specific.end());
    ASSERT_NE(identifier, specific.end());
    EXPECT_EQ(status->value, std::to_string(stack));
    EXPECT_EQ(identifier->value, std::to_string(id));
    EXPECT_EQ(std::ranges::count(groups, 348, &core::RawGroup::code), stack == 0 ? 1 : 2);
}

constexpr std::array kViewports{
    Sample{"VIEWPORT", "A4"}, Sample{"VIEWPORT", "AF"}, Sample{"VIEWPORT", "B4"},
    Sample{"VIEWPORT", "B9"}, Sample{"VIEWPORT", "BD"}, Sample{"VIEWPORT", "C1"},
    Sample{"VIEWPORT", "D0"}, Sample{"VIEWPORT", "D8"},
};

TEST(DwgAnnotations, ViewportsMatchTheirTwinsInBothLayouts) {
    const std::array types{std::string{"VIEWPORT"}};
    expectTwin("layout", kViewports, types);

    const auto drawing = readDwgFull(readSource("dwg-layout-2018"));
    ASSERT_TRUE(drawing.ok()) << drawing.error().message;
    constexpr std::array kStacks{1, 2, 3, 4, 5, 0, 0, 0};
    constexpr std::array kIds{1, 2, 3, 4, 5, 6, 1, 0};
    for (std::size_t i = 0; i < kViewports.size(); ++i) {
        SCOPED_TRACE(kViewports.at(i).handle);
        expectViewportNumbers(
            findObject(drawing.value().groups, "VIEWPORT", kViewports.at(i).handle), kStacks.at(i),
            kIds.at(i));
    }
}

TEST(DwgAnnotations, FieldsAndTextScalesMatchTheirTwins) {
    constexpr std::array kSamples{
        Sample{"FIELD", "A5"},
        Sample{"FIELD", "A6"},
        Sample{"FIELD", "AB"},
        Sample{"FIELD", "AC"},
        Sample{"FIELDLIST", "A7"},
        Sample{"ACDB_TEXTOBJECTCONTEXTDATA_CLASS", "B5"},
        Sample{"ACDB_TEXTOBJECTCONTEXTDATA_CLASS", "B6"},
    };
    const std::array types{std::string{"FIELD"}, std::string{"FIELDLIST"},
                           std::string{"ACDB_TEXTOBJECTCONTEXTDATA_CLASS"}};
    expectTwin("non-gestiti", kSamples, types);
}

constexpr std::uint16_t kFieldClass = 500;
constexpr Handle kFieldChild{3, 0xA1};
constexpr Handle kFieldReferencedObject{4, 0xB2};
constexpr Handle kFieldValueObject{4, 0xC3};

// Set the wire order independently of describe(FieldObject), so a change to
// both reading and writing cannot swap a child, an object and the value handle.
testing::ObjectBuild cachedField(std::uint64_t handle, std::int32_t type,
                                 const BitWriter& valueData) {
    CommonObject common;
    common.handle = {0, handle};
    auto built = testing::objectOf(handle, kFieldClass, common);
    built.strings.writeTV(u"AcObjProp");
    built.strings.writeTV(u"Test field code");
    built.data.writeBL(1);  // Child count.
    built.handles.writeH(kFieldChild);
    built.data.writeBL(1);  // Object count.
    built.handles.writeH(kFieldReferencedObject);
    for (int i = 0; i < 5; ++i) {
        built.data.writeBL(0);  // Evaluation options through error code.
    }
    built.strings.writeTV(u"");  // Error message.
    built.data.writeBL(0);       // Value flags.
    built.data.writeBL(type);
    testing::appendBits(built.data, valueData);
    if (type == static_cast<std::int32_t>(FieldValueType::Object)) {
        built.handles.writeH(kFieldValueObject);
    }
    built.data.writeBL(0);  // Units.
    built.strings.writeTV(u"%lu2");
    built.strings.writeTV(u"formatted");
    built.strings.writeTV(u"displayed");
    built.data.writeBL(9);  // Displayed string length including terminator.
    built.data.writeBL(0);  // Named entry count.
    return built;
}

TEST(DwgAnnotations, CachedFieldValuesEmitGroupsOrKeepTheirOriginalBits) {
    BitWriter date;
    date.writeBL(8);
    date.writeRL(0x03020100);
    date.writeRL(0x07060504);
    BitWriter point2;
    point2.writeBL(16);
    point2.write2RD({1.25, -2.5});
    BitWriter point3;
    point3.writeBL(24);
    point3.write3RD({3.5, 4.25, -5.75});
    BitWriter general;
    general.writeBL(4);
    general.writeRS(0x00E8);  // UTF-16LE payload with a terminator.
    general.writeRS(0);
    BitWriter opaque;
    opaque.writeRL(0x78563412);

    testing::DwgBuild file;
    file.classes.push_back({kFieldClass, "FIELD", "AcDbField", "ObjectDBX Classes"});
    file.objects = {cachedField(0x20, 8, date),      cachedField(0x21, 16, point2),
                    cachedField(0x22, 32, point3),   cachedField(0x23, 64, {}),
                    cachedField(0x24, 512, general), cachedField(0x25, 128, opaque),
                    cachedField(0x26, 256, opaque)};

    const std::string bytes = file.build();
    const auto drawing = readDwgFull(bytes);
    ASSERT_TRUE(drawing.ok()) << drawing.error().message;
    const std::array<core::RawGroups, 5> values{{
        {{90, "8"}, {92, "8"}, {310, "0001020304050607"}},
        {{90, "16"}, {92, "16"}, {11, "1.25"}, {21, "-2.5"}},
        {{90, "32"}, {92, "24"}, {11, "3.5"}, {21, "4.25"}, {31, "-5.75"}},
        {{90, "64"}, {330, "C3"}},
        {{90, "512"}, {92, "4"}, {310, "E8000000"}},
    }};
    const core::RawGroups suffix{
        {94, "0"},          {300, "%lu2"}, {302, "formatted"}, {304, "ACVALUE_END"},
        {301, "displayed"}, {98, "9"},
    };
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto handle = handleText(file.objects.at(i).handle);
        SCOPED_TRACE(handle);
        core::RawGroups expected{
            {100, "AcDbField"}, {1, "AcObjProp"}, {2, "Test field code"},
            {90, "1"},          {360, "A1"},      {97, "1"},
            {331, "B2"},        {91, "0"},        {92, "0"},
            {94, "0"},          {95, "0"},        {96, "0"},
            {300, ""},          {93, "0"},        {7, "ACFD_FIELD_VALUE"},
            {93, "0"},
        };
        const auto& value = values.at(i);
        expected.insert(expected.end(), value.begin(), value.end());
        expected.insert(expected.end(), suffix.begin(), suffix.end());
        const auto actual = payload(findObject(drawing.value().groups, "FIELD", handle));
        EXPECT_EQ(core::RawGroups(actual.begin(), actual.end()), expected);
    }

    const auto& result = drawing.value().result;
    const auto& dwgSource = result.document.raw().dwg;
    const auto* source = dwgSource ? &*dwgSource : nullptr;
    if (source == nullptr) {
        FAIL() << "the document has no DWG source";
    }
    const auto raw = result.report.raw.find("FIELD");
    ASSERT_NE(raw, result.report.raw.end());
    EXPECT_EQ(raw->second, 2);
    for (const auto& built : std::span{file.objects}.subspan(values.size())) {
        const auto handle = handleText(built.handle);
        SCOPED_TRACE(handle);
        const auto* object = source->find(core::EntityId{built.handle});
        ASSERT_NE(object, nullptr);
        EXPECT_FALSE(object->decoded);
        EXPECT_EQ(object->bytes, testing::storedBytes(built));
        EXPECT_TRUE(findObject(drawing.value().groups, "FIELD", handle).empty());
        const std::string warning =
            "object " + handle + " (FIELD) kept as DWG data: unsupported FIELD value type";
        EXPECT_TRUE(std::ranges::any_of(result.report.warnings, [&warning](const auto& message) {
            return message.starts_with(warning);
        }));
    }
    const std::array types{std::string{"FIELD"}};
    const auto recode = tg::io::recodeDwg(bytes, types);
    ASSERT_TRUE(recode.ok()) << recode.error().message;
    EXPECT_TRUE(recode.value().empty());
}

TEST(DwgAnnotations, DimensionAssociationsMatchTheirTwins) {
    constexpr std::array kSamples{
        Sample{"DIMASSOC", "B3"},
        Sample{"DIMASSOC", "FB"},
        Sample{"DIMASSOC", "10E"},
        Sample{"DIMASSOC", "140"},
    };
    const std::array types{std::string{"DIMASSOC"}};
    expectTwin("quote", kSamples, types);
}

template <class T>
void add(testing::DwgBuild& file, FixedType type, T object) {
    const std::uint64_t handle = [&object] {
        if constexpr (requires { object.common.object; }) {
            return object.common.object.handle.value;
        } else {
            return object.common.handle.value;
        }
    }();
    file.objects.push_back(
        testing::objectOf(handle, static_cast<std::uint16_t>(type), std::move(object)));
}

TEST(DwgAnnotations, AViewportThatIsOffDoesNotTakeAStackNumber) {
    constexpr std::uint64_t kPaper = 0x6C;
    constexpr std::uint64_t kLayer = 0x10;
    constexpr std::uint64_t kLinetype = 0x11;
    constexpr std::uint64_t kStyle = 0x2F;
    constexpr std::uint8_t kSoftPointer = 4;
    constexpr std::uint8_t kHardPointer = 5;
    constexpr std::array<std::uint64_t, 6> kHandles{0xA4, 0xAF, 0xB4, 0xB9, 0xBD, 0xC1};
    constexpr std::array kStacks{1, 0, 2, 3, 4, 0};

    testing::DwgBuild file;
    LtypeRecord linetype;
    linetype.common.object.handle = {0, kLinetype};
    linetype.common.name = "Continuous";
    add(file, FixedType::Ltype, std::move(linetype));
    LayerRecord layer;
    layer.common.object.handle = {0, kLayer};
    layer.common.name = "0";
    layer.linetype = {kHardPointer, kLinetype};
    add(file, FixedType::Layer, std::move(layer));
    BlockRecord block;
    block.common.object.handle = {0, kPaper};
    block.common.name = "*Paper_Space";
    add(file, FixedType::BlockHeader, std::move(block));
    TableControl<FixedType::BlockControl> control;
    control.common.handle = {0, 1};
    control.fixedRecords[1] = {kHardPointer, kPaper};
    add(file, FixedType::BlockControl, std::move(control));

    LayoutObject layout;
    layout.common.handle = {0, 0x6F};
    layout.blockRecord = {kHardPointer, kPaper};
    layout.viewportCount = static_cast<std::int32_t>(kHandles.size());
    for (std::size_t i = 0; i < kHandles.size(); ++i) {
        const auto handle = kHandles.at(i);
        layout.viewports.push_back({kSoftPointer, handle});
        ViewportEntity viewport;
        auto& common = viewport.common;
        common.object.handle = {0, handle};
        common.mode = CommonEntity::kPaperSpace;
        common.layer = {kHardPointer, kLayer};
        common.hasFullVisualStyle = true;
        common.fullVisualStyle = {kHardPointer, kStyle};
        viewport.visualStyle = common.fullVisualStyle;
        viewport.status = kStacks.at(i) == 0 ? ViewportEntity::kOff : 0;
        add(file, FixedType::Viewport, std::move(viewport));
    }
    add(file, FixedType::Layout, std::move(layout));

    const auto drawing = readDwgFull(file.build());
    ASSERT_TRUE(drawing.ok()) << drawing.error().message;
    for (std::size_t i = 0; i < kHandles.size(); ++i) {
        SCOPED_TRACE(kViewports.at(i).handle);
        expectViewportNumbers(
            findObject(drawing.value().groups, "VIEWPORT", kViewports.at(i).handle), kStacks.at(i),
            static_cast<int>(i + 1));
    }
}

}  // namespace
}  // namespace tg::io::dwg
