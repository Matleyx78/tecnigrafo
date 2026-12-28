// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// The standard styles and their groups come from dwg-vuoto in the RT22 twins.
// The verification cases also decode the original AutoCAD bits in each version.

#include "dwg/dwg_styles.hpp"

#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_io.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg/dwg_tables.hpp"
#include "dwg_build.hpp"
#include "tg/core/raw_group.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <utility>

namespace tg::io::dwg {
namespace {

using core::RawGroup;
using core::RawGroups;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr int kByLayerIndex = 32767;
constexpr std::uint32_t kByLayerWord = 0xC0000000;
constexpr std::uint32_t kLeaderColorWord = 0xC1000000;
constexpr std::uint32_t kNoColorWord = 0xC8000000;

CommonObject common(std::uint64_t handle, std::uint64_t owner) {
    CommonObject object;
    object.handle = {0, handle};
    object.owner = {4, owner};
    return object;
}

GroupsContext context() {
    GroupsContext context;
    context.nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        if (handle == 0x5B) {
            return "ByLayer";
        }
        if (handle == 0x90) {
            return "DASHED";
        }
        return std::nullopt;
    };
    return context;
}

template <class Style>
void expectRoundTrip(Style style, Version version, const GroupsContext& groupsContext,
                     const RawGroups& expected) {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
    const auto handle = style.common.handle.value;
    BitOut out(version, handle, data, strings, handles);
    describe(out, style);

    BitReader dataIn{data.bytes(), 0, data.position()};
    BitReader stringsIn{strings.bytes(), 0, strings.position()};
    BitReader handlesIn{handles.bytes(), 0, handles.position()};
    const auto decoded = decodeObject<Style>(version, handle, dataIn, stringsIn, handlesIn);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    EXPECT_EQ(dataIn.remaining(), 0U);
    EXPECT_EQ(stringsIn.remaining(), 0U);
    EXPECT_EQ(handlesIn.remaining(), 0U);
    const ObjectBits original{{data.bytes(), 0, data.position()},
                              {strings.bytes(), 0, strings.position()},
                              {handles.bytes(), 0, handles.position()}};
    EXPECT_EQ(recodeObject(decoded.value(), version, handle, original), std::nullopt);
    const auto result = objectGroups(decoded.value(), version, groupsContext);
    EXPECT_EQ(result.unreadableName, std::nullopt);
    const auto first = std::ranges::find(result.groups, 100, &RawGroup::code);
    const RawGroups body{first, result.groups.end()};
    ASSERT_EQ(body.size(), expected.size());
    for (std::size_t index = 0; index < body.size(); ++index) {
        SCOPED_TRACE(index);
        EXPECT_EQ(body[index].code, expected[index].code);
        EXPECT_EQ(body[index].value, expected[index].value);
    }
}

TEST(DwgStyles, MleaderKeepsPackedColorsAndVersionedFields) {
    MleaderStyleObject style;
    style.common = common(0x67, 0x66);
    style.version = 2;
    style.contentType = 2;
    style.multileaderOrder = 1;
    style.maxPoints = 2;
    style.leaderType = 1;
    style.lineColor.rgb = style.textColor.rgb = style.blockColor.rgb = kLeaderColorWord;
    style.linetype = {5, 0x5B};
    style.lineweight = -2;
    style.landing = style.dogleg = true;
    style.landingGap = 0.09;
    style.doglegLength = 0.36;
    style.description = "Standard";
    style.arrowheadSize = style.textHeight = style.alignmentSpace = 0.18;
    style.textStyle = {5, 0x55};
    style.leftAttachment = 1;
    style.rightAttachment = 6;
    style.textAngleType = 1;
    style.blockScaleX = style.blockScaleY = style.blockScaleZ = style.scale = 1.0;
    style.useBlockScale = style.useBlockRotation = true;
    style.breakSize = 0.125;
    style.topAttachment = style.bottomAttachment = 9;
    style.extendedText = true;
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        RawGroups expected{{100, "AcDbMLeaderStyle"},
                           {179, "2"},
                           {170, "2"},
                           {171, "1"},
                           {172, "0"},
                           {90, "2"},
                           {40, "0.0"},
                           {41, "0.0"},
                           {173, "1"},
                           {91, "-1056964608"},
                           {340, "5B"},
                           {92, "-2"},
                           {290, "1"},
                           {42, "0.09"},
                           {291, "1"},
                           {43, "0.36"},
                           {3, "Standard"},
                           {44, "0.18"},
                           {300, ""},
                           {342, "55"},
                           {174, "1"},
                           {178, "6"},
                           {175, "1"},
                           {176, "0"},
                           {93, "-1056964608"},
                           {45, "0.18"},
                           {292, "0"},
                           {297, "0"},
                           {46, "0.18"},
                           {94, "-1056964608"},
                           {47, "1.0"},
                           {49, "1.0"},
                           {140, "1.0"},
                           {293, "1"},
                           {141, "0.0"},
                           {294, "1"},
                           {177, "0"},
                           {142, "1.0"},
                           {295, "0"},
                           {296, "0"},
                           {143, "0.125"},
                           {271, "0"},
                           {272, "9"},
                           {273, "9"}};
        if (version >= Version::AC1027) {
            expected.push_back({298, "1"});
        }
        expectRoundTrip(style, version, context(), expected);
    }
}

TEST(DwgStyles, MlineKeepsItsElementsAndNames) {
    MlineStyleObject style;
    style.common = common(0x60, 0x5F);
    style.name = "STANDARD";
    style.fillColor.rgb = kByLayerWord;
    style.startAngle = style.endAngle = std::numbers::pi / 2.0;
    style.elementCount = 2;
    style.elements = {{0.5, style.fillColor, kByLayerIndex, {5, 0x5B}},
                      {-0.5, style.fillColor, kByLayerIndex, {5, 0x5B}}};
    const RawGroups expected{{100, "AcDbMlineStyle"},
                             {2, "STANDARD"},
                             {70, "0"},
                             {3, ""},
                             {62, "256"},
                             {51, "90.0"},
                             {52, "90.0"},
                             {71, "2"},
                             {49, "0.5"},
                             {62, "256"},
                             {6, "BYLAYER"},
                             {49, "-0.5"},
                             {62, "256"},
                             {6, "BYLAYER"}};
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        expectRoundTrip(style, version, context(), expected);
    }

    // A named linetype uses its exact table slot, even after an empty entry.
    const std::array<Handle, 3> indices{{{5, 0x5D}, {5, 0}, {5, 0x90}}};
    auto indexedContext = context();
    indexedContext.linetypeIndices = indices;
    style.elements.back().linetypeIndex = 2;
    RawGroups named = expected;
    named.back().value = "DASHED";
    expectRoundTrip(style, Version::AC1027, indexedContext, named);

    style.elements.front().linetypeIndex = 0;
    const auto unreadable = objectGroups(style, Version::AC1027, indexedContext);
    EXPECT_EQ(unreadable.unreadableName, 0x5DU);
    EXPECT_TRUE(unreadable.groups.empty());
}

TEST(DwgStyles, MlineReadsNamedLinetypeFromDwg) {
    constexpr std::uint64_t kControl = 0x5;
    constexpr std::uint64_t kContinuous = 0x5D;
    constexpr std::uint64_t kDashed = 0x90;
    constexpr std::uint64_t kStyle = 0x60;
    constexpr std::int16_t kDashedIndex = 2;

    TableControl<FixedType::LtypeControl> table;
    table.common = common(kControl, 0);
    // A null handle takes up an index even though it emits no table record.
    table.records = {{5, kContinuous}, {5, 0}, {5, kDashed}};
    table.recordCount = static_cast<std::int32_t>(table.records.size());

    LtypeRecord continuous;
    continuous.common.object = common(kContinuous, kControl);
    continuous.common.name = "Continuous";
    LtypeRecord dashed = continuous;
    dashed.common.object = common(kDashed, kControl);
    dashed.common.name = "DASHED";

    MlineStyleObject style;
    style.common = common(kStyle, 0);
    style.name = "NamedLinetype";
    style.elementCount = 1;
    style.elements = {{0.5, style.fillColor, kDashedIndex, {5, kDashed}}};

    for (const auto& [name, version] :
         {std::pair{"AC1024", Version::AC1024}, std::pair{"AC1027", Version::AC1027},
          std::pair{"AC1032", Version::AC1032}}) {
        SCOPED_TRACE(name);
        testing::DwgBuild file;
        file.version = name;
        file.objects = {
            testing::objectOf(kControl, static_cast<std::uint16_t>(FixedType::LtypeControl), table,
                              version),
            testing::objectOf(kContinuous, static_cast<std::uint16_t>(FixedType::Ltype), continuous,
                              version),
            testing::objectOf(kDashed, static_cast<std::uint16_t>(FixedType::Ltype), dashed,
                              version),
            testing::objectOf(kStyle, static_cast<std::uint16_t>(FixedType::MlineStyle), style,
                              version),
        };

        const auto read = readDwgFull(file.build());
        ASSERT_TRUE(read.ok()) << read.error().message;
        const auto& groups = read.value().groups.groups;
        const auto start = std::ranges::find(groups, RawGroup{0, "MLINESTYLE"});
        ASSERT_NE(start, groups.end());
        const auto end = std::ranges::find(start + 1, groups.end(), 0, &RawGroup::code);
        const auto linetype = std::ranges::find(start + 1, end, 6, &RawGroup::code);
        ASSERT_NE(linetype, end);
        EXPECT_EQ(linetype->value, "DASHED");
    }
}

TEST(DwgStyles, MlineMapsEachDwgFlagToDxf) {
    struct FlagCase {
        std::int16_t dwg;
        const char* dxf;
    };

    // ACadSharp's mapping, including the square caps that keep their bits.
    constexpr std::array<FlagCase, 8> kFlags{{
        {1, "2"},
        {2, "1"},
        {16, "16"},
        {32, "64"},
        {64, "32"},
        {256, "256"},
        {512, "1024"},
        {1024, "512"},
    }};

    MlineStyleObject style;
    style.common = common(0x60, 0);
    for (const auto& [dwg, dxf] : kFlags) {
        SCOPED_TRACE(dwg);
        style.flags = dwg;
        const auto result = objectGroups(style, Version::AC1032, context());
        const auto flag = std::ranges::find(result.groups, 70, &RawGroup::code);
        ASSERT_NE(flag, result.groups.end());
        EXPECT_EQ(flag->value, dxf);
    }
}

RawGroups viewPrefix(Version version, const char* subclass, const char* flags) {
    RawGroups groups{{100, "AcDbModelDocViewStyle"}, {70, "0"}, {3, "Metric50"}, {290, "0"}};
    if (version == Version::AC1032) {
        groups.insert(groups.end(), {{300, "Metric50"}, {90, "0"}});
    }
    groups.insert(groups.end(), {{100, subclass}, {70, "0"}, {71, "0"}, {90, flags}, {71, "1"}});
    return groups;
}

ViewStyleIdentifier identifier() {
    ViewStyleIdentifier value;
    value.textStyle = {5, 0x55};
    value.color.rgb = kByLayerWord;
    value.height = 5.0;
    return value;
}

ViewStyleLabel label(std::string pattern) {
    return {{5, 0x55}, identifier().color, 5.0, 0, 15.0, 1, std::move(pattern)};
}

TEST(DwgStyles, DetailViewKeepsTheNullArrowAndDxfOrder) {
    DetailViewStyleObject style;
    style.common = common(0x6B, 0x6A);
    style.modelDoc.description = style.modelDoc.displayName = "Metric50";
    style.flags = 3;
    style.identifier = identifier();
    style.identifierOffset = 0.36;
    style.identifierPlacement = 1;
    style.arrowColor = style.identifier.color;
    style.arrowSize = 5.0;
    style.boundary = style.connection = style.border = {{5, 0x5D}, 25, style.identifier.color};
    style.label = label(R"(%<\AcVar ViewDetailId>% (%<\AcVar ViewScale \f "%sn">%))");
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        RawGroups expected = viewPrefix(version, "AcDbDetailViewStyle", "3");
        expected.insert(expected.end(), {{340, "55"},  {62, "256"},  {40, "5.0"},
                                         {340, "0"},   {62, "256"},  {40, "5.0"},
                                         {300, ""},    {40, "0.36"}, {280, "1"},
                                         {71, "2"},    {340, "5D"},  {90, "25"},
                                         {62, "256"},  {71, "3"},    {340, "55"},
                                         {62, "256"},  {40, "5.0"},  {90, "0"},
                                         {40, "15.0"}, {90, "1"},    {300, style.label.pattern},
                                         {71, "4"},    {340, "5D"},  {90, "25"},
                                         {62, "256"},  {340, "5D"},  {90, "25"},
                                         {62, "256"},  {280, "0"}});
        expectRoundTrip(style, version, context(), expected);
    }
}

TEST(DwgStyles, SectionViewKeepsLineSettingsAndHatchAnglesInDxfOrder) {
    SectionViewStyleObject style;
    style.common = common(0x69, 0x68);
    style.modelDoc.description = style.modelDoc.displayName = "Metric50";
    style.flags = 102;
    style.identifier = identifier();
    style.arrowColor = style.identifier.color;
    style.arrowSize = 5.0;
    style.excludedCharacters = "I, O, Q, S, X, Z";
    style.arrowExtension = 10.0;
    style.identifierOffset = style.endOvershoot = 2.5;
    style.plane = {{5, 0x5D}, 25, style.identifier.color};
    style.bend = {{5, 0x5D}, 50, style.identifier.color};
    style.bendLength = style.endLength = 5.0;
    style.label = label(
        R"(%<\AcVar ViewSectionStartId>%-%<\AcVar ViewSectionEndId>% (%<\AcVar ViewScale \f "%sn">%))");
    style.hatchColor = style.identifier.color;
    style.hatchBackground.rgb = kNoColorWord;
    style.hatchPattern = "ANSI31";
    style.hatchScale = 1.0;
    // Use exactly representable angles to compare the group strings here.
    style.hatchAngleCount = 3;
    style.hatchAngles = {0.0, 0.25, -0.25};
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        RawGroups expected = viewPrefix(version, "AcDbSectionViewStyle", "102");
        expected.insert(expected.end(), {{340, "55"},  {62, "256"},
                                         {40, "5.0"},  {340, "0"},
                                         {340, "0"},   {62, "256"},
                                         {40, "5.0"},  {300, "I, O, Q, S, X, Z"},
                                         {40, "10.0"}, {90, "0"},
                                         {40, "2.5"},  {90, "0"},
                                         {71, "2"},    {340, "5D"},
                                         {90, "25"},   {62, "256"},
                                         {340, "5D"},  {90, "50"},
                                         {62, "256"},  {40, "5.0"},
                                         {40, "2.5"},  {40, "5.0"},
                                         {71, "3"},    {340, "55"},
                                         {62, "256"},  {40, "5.0"},
                                         {90, "0"},    {40, "15.0"},
                                         {90, "1"},    {300, style.label.pattern},
                                         {71, "4"},    {62, "256"},
                                         {62, "257"},  {300, "ANSI31"},
                                         {40, "1.0"},  {90, "0"},
                                         {290, "0"},   {290, "0"},
                                         {90, "3"},    {40, "0.0"},
                                         {40, "0.25"}, {40, "-0.25"}});
        expectRoundTrip(style, version, context(), expected);
    }
}

}  // namespace
}  // namespace tg::io::dwg
