// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_groups_in.hpp"
#include "dwg/dwg_tables.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "dxf_tables.hpp"
#include "tg/core/document.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/raw_drawing.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/core/start_handles.hpp"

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
#include <vector>

namespace tg::io::dwg {
namespace {

using core::RawGroup;
using core::RawGroups;
using testing::objectOf;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr std::array<std::pair<std::string_view, std::string_view>, 3> kNames{
    std::pair{"LTYPE", "Continuous"}, std::pair{"APPID", "ACAD"},
    std::pair{"BLOCK_RECORD", "External"}};
constexpr std::uint64_t kTableRecord = 0x40;

GroupsInContext incoming() {
    GroupsInContext context;
    context.handleOf = [](std::string_view table,
                          std::string_view name) -> std::optional<std::uint64_t> {
        for (std::size_t i = 0; i < kNames.size(); ++i) {
            const auto& [recordTable, recordName] = kNames.at(i);
            if (recordTable == table && core::sameTableName(recordName, name)) {
                return kTableRecord + i;
            }
        }
        return std::nullopt;
    };
    return context;
}

GroupsContext outgoing() {
    GroupsContext context;
    context.nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        return handle >= kTableRecord && handle - kTableRecord < kNames.size()
                   ? std::optional{std::string{kNames.at(handle - kTableRecord).second}}
                   : std::nullopt;
    };
    return context;
}

template <class T>
std::optional<std::string> fill(T& object, const RawGroups& groups, Version version) {
    return fillFields(detail::describedFields(object), groups, version, incoming());
}

template <class T>
RawGroups readGroups(const T& object, Version version, std::uint64_t handle = 0x30) {
    const auto bits = objectOf(handle, 0, object, version);
    BitReader data{bits.data.bytes(), 0, bits.data.position()};
    BitReader strings{bits.strings.bytes(), 0, bits.strings.position()};
    BitReader handles{bits.handles.bytes(), 0, bits.handles.position()};
    const auto read = decodeObject<T>(version, handle, data, strings, handles);
    EXPECT_TRUE(read.ok()) << read.error().message;
    if (!read.ok()) {
        return {};
    }
    EXPECT_EQ(read.value(), object);
    EXPECT_EQ(data.remaining() + strings.remaining() + handles.remaining(), 0U);
    const auto described = objectGroups(read.value(), version, outgoing());
    EXPECT_FALSE(described.unreadableName.has_value());
    return described.groups;
}

std::string field(const RawGroups& groups, Dxf code) {
    const auto found = std::ranges::find(groups, code, &RawGroup::code);
    return found == groups.end() ? "<missing>" : found->value;
}

void expectValue(const RawGroups& groups, Dxf code, std::string_view wanted) {
    EXPECT_TRUE(sameGroupValue(code, field(groups, code), wanted))
        << "group " << code << ": expected " << wanted << ", got " << field(groups, code);
}

RawGroups record(std::string_view subclass, std::string_view name) {
    return {{5, "30"},
            {330, "8"},
            {100, "AcDbSymbolTableRecord"},
            {100, std::string{subclass}},
            {2, std::string{name}}};
}

TEST(DwgRebuildTables, LayerFlagsLineweightColorAndPlotStyle) {
    constexpr std::int16_t kUnknownBit = 0x4000;
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        auto groups = record("AcDbLayerTableRecord", "Signs");
        groups.insert(groups.end(), {{70, "7"},
                                     {6, "Continuous"},
                                     {62, "-15"},
                                     {420, "11348291"},
                                     {290, "0"},
                                     {370, "35"},
                                     {390, "0"},
                                     {347, "21"}});
        if (version != Version::AC1024) {
            groups.push_back({348, "26"});
        }
        LayerRecord layer;
        ASSERT_EQ(fill(layer, groups, version), std::nullopt);
        EXPECT_TRUE(layer.has(LayerRecord::kOff));
        EXPECT_TRUE(layer.has(LayerRecord::kFrozenInNew));
        EXPECT_EQ(layer.plotStyle, (Handle{5, 0}));
        EXPECT_EQ(layer.linetype.value, kTableRecord);
        const auto written = readGroups(layer, version);
        for (const Dxf code : std::initializer_list<Dxf>{70, 62, 420, 290, 370, 390, 347}) {
            expectValue(written, code, field(groups, code));
        }

        // The inverse also handles removal of the optional groups.
        layer.flags = static_cast<std::int16_t>(layer.flags | kUnknownBit);
        groups = record("AcDbLayerTableRecord", "Signs");
        groups.insert(groups.end(), {{6, "Continuous"}, {62, "94"}, {390, "2D"}});
        ASSERT_EQ(fill(layer, groups, version), std::nullopt);
        const auto reset = readGroups(layer, version);
        EXPECT_TRUE(layer.has(kUnknownBit));
        expectValue(reset, 70, "0");
        expectValue(reset, 62, "94");
        expectValue(reset, 370, "-3");
        expectValue(reset, 390, "2D");
        EXPECT_EQ(field(reset, 290), "<missing>");
        EXPECT_EQ(field(reset, 420), "<missing>");
    }
}

TEST(DwgRebuildTables, ViewportAspectAnglesIconViewModeAmbientAndGrid) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        auto groups = record("AcDbViewportTableRecord", "*Active");
        groups.insert(groups.end(), {{40, "20"},
                                     {41, "2.5"},
                                     {50, "30"},
                                     {51, "-45"},
                                     {63, "106"},
                                     {421, "1122867"},
                                     {71, "31"},
                                     {74, "1"},
                                     {65, "0"},
                                     {75, "1"},
                                     {76, "1"},
                                     {77, "1"},
                                     {78, "2"},
                                     {15, "5"},
                                     {25, "7"},
                                     {60, "6"},
                                     {61, "9"},
                                     {348, "2F"}});
        VportRecord viewport;
        ASSERT_EQ(fill(viewport, groups, version), std::nullopt);
        EXPECT_DOUBLE_EQ(viewport.width, 50.0);
        EXPECT_EQ(viewport.background, (Handle{4, 0}));
        EXPECT_EQ(viewport.sun, (Handle{3, 0}));
        EXPECT_EQ(viewport.baseUcs, (Handle{5, 0}));
        const auto written = readGroups(viewport, version);
        for (const Dxf code : std::initializer_list<Dxf>{40, 41, 63, 421, 71, 74, 65, 75, 76, 77,
                                                         78, 15, 25, 60, 61, 348}) {
            expectValue(written, code, field(groups, code));
        }
        EXPECT_NEAR(std::stod(field(written, 50)), 30.0, 1e-9);
        EXPECT_NEAR(std::stod(field(written, 51)), -45.0, 1e-9);

        auto flags = record("AcDbViewportTableRecord", "*Active");
        flags.insert(flags.end(), {{40, "10"}, {41, "2.5"}, {71, "4"}, {74, "2"}});
        viewport.unknown = true;
        ASSERT_EQ(fill(viewport, flags, version), std::nullopt);
        EXPECT_TRUE(viewport.unknown);
        EXPECT_DOUBLE_EQ(viewport.width, 25.0);
        const auto reset = readGroups(viewport, version);
        expectValue(reset, 71, "4");
        expectValue(reset, 74, "2");
        expectValue(reset, 50, "0");
        expectValue(reset, 51, "0");
        expectValue(reset, 63, "250");
        EXPECT_EQ(field(reset, 348), "<missing>");
    }
}

TEST(DwgRebuildTables, ComplexLinetypeWithSimpleTextAndShapeDashes) {
    const RawGroups simple{{49, "-4"}, {74, "0"}};
    const RawGroups text{{49, "2"},  {74, "3"},  {75, "0"},   {340, "3A"},  {46, "2.5"},
                         {50, "90"}, {44, "-1"}, {45, "0.3"}, {9, "GÁS 🚰"}};
    const RawGroups shape{{49, "0"}, {74, "4"}, {75, "132"}, {340, "3B"},
                          {46, "1"}, {50, "0"}, {44, "0"},   {45, "0"}};
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        LtypeRecord ltype;
        auto groups = record("AcDbLinetypeTableRecord", "External|Signs");
        groups.insert(groups.end(), {{70, "48"}, {73, "3"}, {40, "6"}});
        groups.insert(groups.end(), simple.begin(), simple.end());
        groups.insert(groups.end(), text.begin(), text.end());
        groups.insert(groups.end(), shape.begin(), shape.end());
        ASSERT_EQ(fill(ltype, groups, version), std::nullopt);
        EXPECT_EQ(ltype.common.xref.value, kTableRecord + 2);
        ASSERT_EQ(ltype.dashes.size(), 3U);
        EXPECT_DOUBLE_EQ(ltype.dashes[0].scale, 1.0);
        EXPECT_EQ(ltype.dashes[0].style, (Handle{5, 0}));
        EXPECT_EQ(ltype.textOf(ltype.dashes[1]), "GÁS 🚰");
        EXPECT_EQ(ltype.dashes[2].shapeCode, 132);
        auto written = readGroups(ltype, version);
        expectValue(written, 40, "6");
        expectValue(written, 73, "3");
        const auto dashes = std::ranges::find(written, 49, &RawGroup::code);
        ASSERT_NE(dashes, written.end());
        const auto input = std::ranges::find(groups, 49, &RawGroup::code);
        ASSERT_EQ(written.end() - dashes, groups.end() - input);
        for (std::size_t index = 0; index < static_cast<std::size_t>(written.end() - dashes);
             ++index) {
            const auto offset = static_cast<std::ptrdiff_t>(index);
            EXPECT_EQ((dashes + offset)->code, (input + offset)->code);
            EXPECT_TRUE(sameGroupValue((input + offset)->code, (input + offset)->value,
                                       (dashes + offset)->value))
                << (input + offset)->code;
        }

        // A new text does not move an unchanged string or overwrite an
        // unused byte of the original block.
        constexpr std::int16_t kOriginalOffset = 64;
        std::ranges::copy(std::span(ltype.texts).first(16), ltype.texts.begin() + kOriginalOffset);
        ltype.dashes[1].shapeCode = kOriginalOffset;
        ltype.texts.back() = 0xff;
        const auto threeDashes = groups;
        std::ranges::find(groups, 73, &RawGroup::code)->value = "4";
        auto nextText = text;
        nextText.back().value = "Water";
        groups.insert(groups.end(), nextText.begin(), nextText.end());
        ASSERT_EQ(fill(ltype, groups, version), std::nullopt);
        ASSERT_EQ(ltype.dashes.size(), 4U);
        EXPECT_EQ(ltype.dashes[1].shapeCode, kOriginalOffset);
        EXPECT_EQ(ltype.textOf(ltype.dashes[3]), "Water");
        EXPECT_EQ(ltype.texts.back(), 0xff);
        groups = threeDashes;
        ASSERT_EQ(fill(ltype, groups, version), std::nullopt);
        ASSERT_EQ(ltype.dashes.size(), 3U);

        // A DXF can omit optional fields on an earlier dash and give them
        // on a later one in the same subclass. They keep their association.
        auto sparse = threeDashes;
        const auto first74 = std::ranges::find(sparse, 74, &RawGroup::code);
        sparse.erase(first74);
        for (const int code : {44, 45, 46}) {
            sparse.erase(std::ranges::find(sparse, code, &RawGroup::code));
            std::ranges::find(sparse, code, &RawGroup::code)->value = "4";
        }
        ASSERT_EQ(fill(ltype, sparse, version), std::nullopt);
        EXPECT_FALSE(ltype.dashes[0].isText());
        EXPECT_DOUBLE_EQ(ltype.dashes[1].offsetX, 0.0);
        EXPECT_DOUBLE_EQ(ltype.dashes[1].offsetY, 0.0);
        EXPECT_DOUBLE_EQ(ltype.dashes[1].scale, 1.0);
        EXPECT_DOUBLE_EQ(ltype.dashes[2].offsetX, 4.0);
        EXPECT_DOUBLE_EQ(ltype.dashes[2].offsetY, 4.0);
        EXPECT_DOUBLE_EQ(ltype.dashes[2].scale, 4.0);
        static_cast<void>(readGroups(ltype, version));

        // Remove the shape and change the text in the remaining complex dash.
        groups.erase(groups.end() - static_cast<std::ptrdiff_t>(shape.size()), groups.end());
        std::ranges::find(groups, 73, &RawGroup::code)->value = "2";
        std::ranges::find(groups, 9, &RawGroup::code)->value = "New";
        ASSERT_EQ(fill(ltype, groups, version), std::nullopt);
        EXPECT_EQ(ltype.dashes.size(), 2U);
        EXPECT_EQ(field(readGroups(ltype, version), 9), "New");

        groups = record("AcDbLinetypeTableRecord", "External|Signs");
        groups.insert(groups.end(), {{70, "48"}, {73, "0"}, {40, "0"}});
        ASSERT_EQ(fill(ltype, groups, version), std::nullopt);
        EXPECT_TRUE(ltype.dashes.empty());
        const auto empty = readGroups(ltype, version);
        expectValue(empty, 73, "0");
        EXPECT_EQ(field(empty, 49), "<missing>");
        EXPECT_EQ(field(empty, 9), "<missing>");

        // A declared count without its elements, or an overfull text buffer,
        // must never produce a truncated pattern.
        groups.push_back({49, "2"});
        groups.insert(groups.end(), {{74, "2"}, {340, "3A"}, {9, "Still text"}});
        EXPECT_TRUE(fill(ltype, groups, version).has_value());
        std::ranges::find(groups, 73, &RawGroup::code)->value = "1";
        groups.back().value = std::string(LtypeRecord::kTextsSize, 'x');
        EXPECT_TRUE(fill(ltype, groups, version).has_value());
    }
}

TEST(DwgRebuildTables, TextStyleKeepsItsFontMetadataAndReadsChangedFlags) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        StyleRecord style;
        auto groups = record("AcDbTextStyleTableRecord", "Heading");
        groups.insert(groups.end(), {{70, "5"},
                                     {40, "0"},
                                     {41, "0.9"},
                                     {50, "12.5"},
                                     {71, "6"},
                                     {42, "2.47"},
                                     {3, "arial.ttf"},
                                     {4, ""},
                                     {1001, "ACAD"},
                                     {1000, "Arial"},
                                     {1071, "33554466"}});
        ASSERT_EQ(fill(style, groups, version), std::nullopt);
        EXPECT_TRUE(style.shapeFile);
        EXPECT_TRUE(style.vertical);
        const auto written = readGroups(style, version);
        for (const Dxf code : std::initializer_list<Dxf>{70, 71, 42, 3, 1001, 1000, 1071}) {
            expectValue(written, code, field(groups, code));
        }
        EXPECT_NEAR(std::stod(field(written, 50)), 12.5, 1e-9);

        groups = record("AcDbTextStyleTableRecord", "Heading");
        groups.insert(groups.end(), {{70, "0"}, {71, "2"}, {3, "txt"}});
        ASSERT_EQ(fill(style, groups, version), std::nullopt);
        const auto reset = readGroups(style, version);
        expectValue(reset, 70, "0");
        expectValue(reset, 71, "2");
        expectValue(reset, 42, "0");
        expectValue(reset, 50, "0");
        EXPECT_EQ(field(reset, 1001), "<missing>");
    }
}

TEST(DwgRebuildTables, UcsOrthographicOriginsGrowShrinkAndClear) {
    const RawGroups first{{71, "4"}, {13, "7"}, {23, "8"}, {33, "9"}};
    const RawGroups second{{71, "5"}, {13, "1"}, {23, "2"}, {33, "3"}};
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        UcsRecord ucs;
        auto groups = record("AcDbUCSTableRecord", "External|Ortho");
        groups.insert(groups.end(), {{70, "16"}, {346, "3C"}});
        groups.insert(groups.end(), first.begin(), first.end());
        ASSERT_EQ(fill(ucs, groups, version), std::nullopt);
        EXPECT_EQ(ucs.namedUcs, (Handle{5, 0}));
        EXPECT_EQ(ucs.origins.size(), 1U);

        groups.insert(groups.end(), second.begin(), second.end());
        ASSERT_EQ(fill(ucs, groups, version), std::nullopt);
        ASSERT_EQ(ucs.origins.size(), 2U);
        EXPECT_EQ(ucs.origins[1].origin, (Point3{1.0, 2.0, 3.0}));
        const auto written = readGroups(ucs, version);
        expectValue(written, 346, "3C");
        expectValue(written, 70, "16");
        EXPECT_EQ(std::ranges::count(written, 71, &RawGroup::code), 2);

        groups.erase(groups.end() - static_cast<std::ptrdiff_t>(second.size()), groups.end());
        ASSERT_EQ(fill(ucs, groups, version), std::nullopt);
        EXPECT_EQ(ucs.origins.size(), 1U);

        groups = record("AcDbUCSTableRecord", "Ortho");
        ASSERT_EQ(fill(ucs, groups, version), std::nullopt);
        const auto empty = readGroups(ucs, version);
        expectValue(empty, 70, "0");
        EXPECT_EQ(field(empty, 346), "<missing>");
        EXPECT_EQ(field(empty, 71), "<missing>");
    }
}

TEST(DwgRebuildTables, AppidFlagsKeepTheDwgOnlyByte) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        AppidRecord appid;
        auto groups = record("AcDbRegAppTableRecord", "Application");
        ASSERT_EQ(fill(appid, groups, version), std::nullopt);
        EXPECT_EQ(appid.unknown, 0);
        appid.unknown = 17;

        groups.push_back({70, "16"});
        ASSERT_EQ(fill(appid, groups, version), std::nullopt);
        expectValue(readGroups(appid, version), 70, "16");
        groups.back().value = "0";
        ASSERT_EQ(fill(appid, groups, version), std::nullopt);
        EXPECT_EQ(appid.unknown, 17);
        expectValue(readGroups(appid, version), 70, "0");
    }
}

TEST(DwgRebuildTables, TableControlDispatchAndCallerOwnedRecords) {
    constexpr std::array kControlKinds{
        FixedType::AppidControl, FixedType::BlockControl, FixedType::DimstyleControl,
        FixedType::LayerControl, FixedType::LtypeControl, FixedType::StyleControl,
        FixedType::UcsControl,   FixedType::ViewControl,  FixedType::VportControl};
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        for (const auto kind : kControlKinds) {
            RawGroups header{{2, std::string{tableName(kind)}},
                             {5, "30"},
                             {330, "0"},
                             {100, "AcDbSymbolTable"},
                             {70, "0"}};
            if (kind == FixedType::DimstyleControl) {
                header.insert(header.end(), {{100, "AcDbDimStyleTable"}, {71, "0"}});
            }
            const auto* type = typeToWrite(objectTypes(), "TABLE", header);
            ASSERT_NE(type, nullptr) << tableName(kind);
            EXPECT_EQ(type->fixed, kind);
            const auto created = type->create();
            ASSERT_EQ(created->update(header, version, incoming()), std::nullopt);
            constexpr std::uint64_t kHandle = 0x30;
            const auto bits = created->encode(version, kHandle);
            const auto reader = [](const BitWriter& stream) {
                return BitReader{stream.bytes(), 0, stream.position()};
            };
            const auto decoded =
                type->decode(version, kHandle,
                             ObjectStreams{0,
                                           bits.data.position() + bits.strings.position(),
                                           reader(bits.data),
                                           reader(bits.strings),
                                           reader(bits.handles),
                                           {}});
            ASSERT_TRUE(decoded.ok()) << decoded.error().message;
            EXPECT_EQ(decoded.value()->groups(version, outgoing()).groups, header);
        }

        TableControl<FixedType::DimstyleControl> control;
        RawGroups header{{2, "DIMSTYLE"}, {5, "30"},
                         {330, "0"},      {100, "AcDbSymbolTable"},
                         {70, "1"},       {100, "AcDbDimStyleTable"},
                         {71, "1"},       {340, "21"}};
        control.records = {{2, 0x21}};
        ASSERT_EQ(fill(control, header, version), std::nullopt);
        EXPECT_EQ(readGroups(control, version), header);

        control.records.push_back({2, 0x22});
        header[4].value = "2";
        header[6].value = "2";
        header.push_back({340, "22"});
        ASSERT_EQ(fill(control, header, version), std::nullopt);
        EXPECT_EQ(readGroups(control, version), header);

        control.records.pop_back();
        header[4].value = "1";
        header[6].value = "1";
        header.pop_back();
        ASSERT_EQ(fill(control, header, version), std::nullopt);
        EXPECT_EQ(readGroups(control, version), header);

        control.records.clear();
        header[4].value = "0";
        header[6].value = "0";
        header.pop_back();
        ASSERT_EQ(fill(control, header, version), std::nullopt);
        EXPECT_EQ(readGroups(control, version), header);
        EXPECT_TRUE(control.extra.empty());
    }
    const auto* ltype =
        typeToWrite(objectTypes(), "TABLE", {{0, "TABLE"}, {2, "ltype"}, {100, "AcDbSymbolTable"}});
    ASSERT_NE(ltype, nullptr);
    EXPECT_EQ(ltype->fixed, FixedType::LtypeControl);
    EXPECT_EQ(typeToWrite(objectTypes(), "TABLE", {{2, "UNKNOWN"}}), nullptr);
}

TEST(DwgRebuildTables, RebuildsViewportAndDimstyleControlFromNewDrawingSkeleton) {
    const auto skeleton = makeStartSkeleton(core::Document::newDrawing());
    ASSERT_TRUE(skeleton.ok()) << skeleton.error().message;
    const auto& sections = skeleton.value().raw.sections;
    const auto tables = std::ranges::find(sections, "TABLES", &core::RawSection::name);
    ASSERT_NE(tables, sections.end());
    const auto& groups = tables->groups;

    const auto viewportMarker = std::ranges::find(groups, RawGroup{0, "VPORT"});
    ASSERT_NE(viewportMarker, groups.end());
    const auto viewportEnd = std::find(viewportMarker + 1, groups.end(), RawGroup{0, "ENDTAB"});
    ASSERT_NE(viewportEnd, groups.end());
    const RawGroups viewportGroups(viewportMarker + 1, viewportEnd);
    EXPECT_EQ(field(viewportGroups, 2), "*Active");
    EXPECT_EQ(field(viewportGroups, 72), "<missing>");

    const std::array dimstyleStart{RawGroup{0, "TABLE"}, RawGroup{2, "DIMSTYLE"}};
    const auto dimstyleMarker = std::ranges::search(groups, dimstyleStart);
    ASSERT_FALSE(dimstyleMarker.empty());
    const auto dimstyleEnd = std::find(dimstyleMarker.end(), groups.end(), RawGroup{0, "DIMSTYLE"});
    ASSERT_NE(dimstyleEnd, groups.end());
    const RawGroups dimstyleGroups(dimstyleMarker.begin() + 1, dimstyleEnd);
    EXPECT_EQ(field(dimstyleGroups, 71), "1");
    EXPECT_EQ(field(dimstyleGroups, 340), "<missing>");

    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        VportRecord viewport;
        ASSERT_EQ(fill(viewport, viewportGroups, version), std::nullopt);
        const auto writtenViewport =
            readGroups(viewport, version, core::start_handles::kVportActive);
        expectValue(writtenViewport, 72, "1000");

        TableControl<FixedType::DimstyleControl> control;
        control.records = {{kTableHardOwner, core::start_handles::kDimstyleStandard}};
        ASSERT_EQ(fill(control, dimstyleGroups, version), std::nullopt);
        const auto writtenControl =
            readGroups(control, version, core::start_handles::kTableDimstyle);
        expectValue(writtenControl, 70, "1");
        expectValue(writtenControl, 71, "0");
        EXPECT_EQ(field(writtenControl, 340), "<missing>");
    }
}

}  // namespace
}  // namespace tg::io::dwg
