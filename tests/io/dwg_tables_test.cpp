// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// The table records and the control objects of the DWG
// (docs/tappe/0.8.3/PT13-tabelle.md, "Test richiesti"). The values are those
// of the AutoCAD twins of Matleyx78/dxf-test-file at 7cd064d.

#include "dwg/dwg_tables.hpp"

#include "dwg/dwg_common.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_io.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using testing::DwgBuild;
using testing::objectOf;
using Groups = core::RawGroups;
using Names = std::map<std::uint64_t, std::string>;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr std::uint8_t kSoftOwner = 2;
constexpr std::uint8_t kHardOwner = 3;
constexpr std::uint8_t kSoftPointer = 4;
constexpr std::uint8_t kHardPointer = 5;

std::string num(double value) {
    return formatNumber(value);
}

GroupsContext contextWith(Names names) {
    GroupsContext context;
    context.nameOf = [names = std::move(names)](std::uint64_t handle) {
        const auto found = names.find(handle);
        return found == names.end() ? std::nullopt : std::optional{found->second};
    };
    return context;
}

/// Writes the object in each version, reads it again and checks that nothing
/// changes and nothing is left.
template <class T>
void expectRoundTrip(const T& object, std::uint64_t handle) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        const auto built = objectOf(handle, 0, object, version);
        BitReader data{built.data.bytes(), 0, built.data.position()};
        BitReader strings{built.strings.bytes(), 0, built.strings.position()};
        BitReader handles{built.handles.bytes(), 0, built.handles.position()};
        const auto read = decodeObject<T>(version, handle, data, strings, handles);
        ASSERT_TRUE(read.ok()) << read.error().message;
        EXPECT_EQ(read.value(), object);
        EXPECT_EQ(data.remaining() + strings.remaining() + handles.remaining(), 0U);
        const ObjectBits bits{{built.data.bytes(), 0, built.data.position()},
                              {built.strings.bytes(), 0, built.strings.position()},
                              {built.handles.bytes(), 0, built.handles.position()}};
        EXPECT_EQ(recodeObject(read.value(), version, handle, bits), std::nullopt);
    }
}

template <class T>
Groups groupsOf(const T& object, Names names = {}, Version version = Version::AC1032) {
    auto described = objectGroups(object, version, contextWith(std::move(names)));
    EXPECT_EQ(described.unreadableName, std::nullopt);
    return std::move(described.groups);
}

/// The first value of a group, or "none".
std::string valueOf(const Groups& groups, int code) {
    const auto found = std::ranges::find(groups, code, &core::RawGroup::code);
    return found == groups.end() ? "none" : found->value;
}

CommonTableRecord record(std::uint64_t handle, std::uint64_t owner, std::string name) {
    CommonTableRecord common;
    common.object.handle = {0, handle};
    common.object.owner = {kSoftPointer, owner};
    common.name = std::move(name);
    common.xref = {kHardPointer, 0};
    return common;
}

// ---------------------------------------------------------------------------
// The records
// ---------------------------------------------------------------------------

/// The LAYER 8F of dwg-entita-base-2018.
LayerRecord trueColorLayer() {
    LayerRecord layer;
    layer.common = record(0x8F, 0x2, "EB-VERO");
    layer.common.object.xdata = {{{kHardPointer, 0x92}, {}}};
    XdataItem transparency;
    transparency.code = XdataItem::kLong;
    transparency.longValue = 33554618;
    layer.common.object.xdata.front().items = {transparency};
    layer.flags = 304;
    layer.color.rgb = 0xc2ad2943;
    layer.plotStyle = {kHardPointer, 0xF};
    layer.material = {kHardPointer, 0x21};
    layer.linetype = {kHardPointer, 0x8D};
    return layer;
}

TEST(DwgTables, ALayerWithATrueColour) {
    const LayerRecord layer = trueColorLayer();
    LayerRecord in2010 = layer;
    in2010.visualStyle = {};
    expectRoundTrip(in2010, 0x8F);
    const Names names{{0x8D, "DASHED"}, {0x92, "AcCmTransparency"}};
    const Groups expected{{5, "8F"},
                          {330, "2"},
                          {100, "AcDbSymbolTableRecord"},
                          {100, "AcDbLayerTableRecord"},
                          {2, "EB-VERO"},
                          {70, "0"},
                          // The DWG has no index: this is the nearest one
                          // (ADR 0024, point 4), AutoCAD writes 15.
                          {62, "13"},
                          {420, "11348291"},
                          {6, "DASHED"},
                          {370, "35"},
                          {390, "F"},
                          {347, "21"},
                          {348, "0"},
                          {1001, "AcCmTransparency"},
                          {1071, "33554618"}};
    EXPECT_EQ(groupsOf(layer, names), expected);
    // The DXF 2010 has no 348.
    EXPECT_EQ(valueOf(groupsOf(layer, names, Version::AC1024), 348), "none");
}

TEST(DwgTables, TheStatesOfALayer) {
    LayerRecord layer = trueColorLayer();
    layer.common.object.xdata.clear();
    layer.color.rgb = 0xc300005e;
    const Names names{{0x8D, "DASHED"}};

    struct State {
        unsigned flags;
        std::string_view group70;
        std::string_view group62;
        std::string_view group290;
    };

    constexpr std::array kStates{
        State{LayerRecord::kPlotted, "0", "94", "none"},
        State{0, "0", "94", "0"},
        State{LayerRecord::kPlotted | LayerRecord::kOff, "0", "-94", "none"},
        State{LayerRecord::kPlotted | LayerRecord::kFrozen, "1", "94", "none"},
        State{LayerRecord::kPlotted | LayerRecord::kFrozenInNew, "2", "94", "none"},
        State{LayerRecord::kPlotted | LayerRecord::kLocked, "4", "94", "none"},
    };
    for (const State& state : kStates) {
        SCOPED_TRACE(state.flags);
        layer.flags = static_cast<std::int16_t>(state.flags);
        const Groups groups = groupsOf(layer, names);
        EXPECT_EQ(valueOf(groups, 70), state.group70);
        EXPECT_EQ(valueOf(groups, 62), state.group62);
        EXPECT_EQ(valueOf(groups, 290), state.group290);
        EXPECT_EQ(valueOf(groups, 370), "0");
    }
}

/// The LTYPE 9E of dwg-xref-2018, in its first two dashes.
LtypeRecord xrefLinetype() {
    LtypeRecord ltype;
    ltype.common = record(0x9E, 0x5, "dwg-xref-parte-2018|CENTER");
    ltype.common.xrefIndex = CommonTableRecord::kXrefDependentIndexBit;
    ltype.common.xref = {kHardPointer, 0x99};
    ltype.description = "Center ____ _ ____";
    ltype.patternLength = 38.1;
    ltype.dashCount = 2;
    ltype.dashes.resize(2);
    ltype.dashes[0].length = 31.75;
    ltype.dashes[1].length = -6.35;
    for (auto& dash : ltype.dashes) {
        dash.scale = 1.0;
        dash.style = {kHardPointer, 0};
    }
    return ltype;
}

TEST(DwgTables, ALinetypeOfAnXref) {
    const LtypeRecord ltype = xrefLinetype();
    expectRoundTrip(ltype, 0x9E);
    const Groups expected{{5, "9E"},
                          {330, "5"},
                          {100, "AcDbSymbolTableRecord"},
                          {100, "AcDbLinetypeTableRecord"},
                          {2, "dwg-xref-parte-2018|CENTER"},
                          {70, "48"},
                          {3, "Center ____ _ ____"},
                          {72, "65"},
                          {73, "2"},
                          {40, num(38.1)},
                          {49, num(31.75)},
                          {74, "0"},
                          {49, num(-6.35)},
                          {74, "0"}};
    EXPECT_EQ(groupsOf(ltype), expected);
}

TEST(DwgTables, ARecordOfAnXrefThatIsNotFoundIsOnlyDependent) {
    CommonTableRecord common = record(0x9E, 0x5, "A|B");
    EXPECT_EQ(recordFlags(common), 0);
    common.xrefIndex = CommonTableRecord::kXrefDependentIndexBit;
    EXPECT_EQ(recordFlags(common), 16);
    common.xref.value = 0x99;
    EXPECT_EQ(recordFlags(common), 48);
}

/// Puts an ASCII text, as UTF-16, at a byte of the texts.
void putText(LtypeRecord& ltype, std::size_t at, std::string_view text) {
    for (const char letter : text) {
        ltype.texts[at] = static_cast<std::uint8_t>(letter);
        at += 2;
    }
}

TEST(DwgTables, ALinetypeWithTextsAndAShape) {
    LtypeRecord ltype = xrefLinetype();
    ltype.dashCount = 3;
    ltype.dashes.resize(3);
    ltype.texts.resize(512);
    putText(ltype, 0, "GAS");
    // The place 8 is HOT in bytes, and LOW in UTF-16 units: the bytes count.
    putText(ltype, 8, "HOT");
    putText(ltype, 16, "LOW");
    LinetypeDash& gas = ltype.dashes[0];
    gas.flags = 2;
    gas.style = {kHardPointer, 0x55};
    gas.offsetX = -2.5;
    gas.offsetY = -1.25;
    gas.scale = 2.0;
    gas.rotation = std::numbers::pi / 2;
    LinetypeDash& water = ltype.dashes[1];
    water = gas;
    water.shapeCode = 8;
    LinetypeDash& shape = ltype.dashes[2];
    shape.flags = 4;
    shape.shapeCode = 132;
    shape.style = {kHardPointer, 0x56};
    expectRoundTrip(ltype, 0x9E);

    const Groups groups = groupsOf(ltype);
    const auto first = std::ranges::find(groups, 49, &core::RawGroup::code);
    const Groups expected{{49, num(31.75)}, {74, "2"},        {75, "0"},
                          {340, "55"},      {46, num(2.0)},   {50, num(90.0)},
                          {44, num(-2.5)},  {45, num(-1.25)}, {9, "GAS"}};
    ASSERT_GE(groups.end() - first, 26);
    EXPECT_EQ(Groups(first, first + 9), expected);
    EXPECT_EQ(*(first + 17), (core::RawGroup{9, "HOT"}));
    const Groups shapeGroups{{49, num(0.0)}, {74, "4"},      {75, "132"},    {340, "56"},
                             {46, num(0.0)}, {50, num(0.0)}, {44, num(0.0)}, {45, num(0.0)}};
    EXPECT_EQ(Groups(first + 18, groups.end()), shapeGroups);
    water.shapeCode = 16;
    EXPECT_EQ(ltype.textOf(water), "LOW");
    // A place out of the texts gives no text.
    for (const int place : {511, 512, 5000, -8}) {
        SCOPED_TRACE(place);
        water.shapeCode = static_cast<std::int16_t>(place);
        EXPECT_EQ(ltype.textOf(water), "");
    }
}

TEST(DwgTables, TooManyDashesFail) {
    const LtypeRecord ltype = xrefLinetype();
    auto built = objectOf(0x9E, 0, ltype);
    // Without the last 200 bits the two dashes cannot fit.
    BitReader data{built.data.bytes(), 0, built.data.position() - 200};
    BitReader strings{built.strings.bytes(), 0, built.strings.position()};
    BitReader handles{built.handles.bytes(), 0, built.handles.position()};
    EXPECT_FALSE(decodeObject<LtypeRecord>(Version::AC1032, 0x9E, data, strings, handles).ok());
}

TEST(DwgTables, AVerticalStyleWithABigFont) {
    // The STYLE 96 of dwg-testi-2013, with the oblique angle of 8F.
    StyleRecord style;
    style.common = record(0x96, 0x3, "TS-VERTICALE");
    style.vertical = true;
    style.widthFactor = 0.96;
    style.oblique = 12.5 * std::numbers::pi / 180.0;
    style.generation = 6;
    style.lastHeight = 2.47;
    style.font = "romans.shx";
    style.bigFont = "gbcbig.shx";
    expectRoundTrip(style, 0x96);
    Groups groups = groupsOf(style);
    const auto angle = std::ranges::find(groups, 50, &core::RawGroup::code);
    ASSERT_NE(angle, groups.end());
    EXPECT_NEAR(parseNumber(angle->value).value_or(0.0), 12.5, 1e-12);
    angle->value = "";
    const Groups expected{{5, "96"},
                          {330, "3"},
                          {100, "AcDbSymbolTableRecord"},
                          {100, "AcDbTextStyleTableRecord"},
                          {2, "TS-VERTICALE"},
                          {70, "4"},
                          {40, num(0.0)},
                          {41, num(0.96)},
                          {50, ""},
                          {71, "6"},
                          {42, num(2.47)},
                          {3, "romans.shx"},
                          {4, "gbcbig.shx"}};
    EXPECT_EQ(groups, expected);
    style.vertical = false;
    style.shapeFile = true;
    EXPECT_EQ(valueOf(groupsOf(style), 70), "1");
}

TEST(DwgTables, ANamedUcs) {
    // The UCS 98 of dwg-solid-2018.
    UcsRecord ucs;
    ucs.common = record(0x98, 0x7, "SD-UCS");
    ucs.origin = {25.4, 18.7, 0.0};
    ucs.xAxis = {0.9238795325112867, 0.3826834323650897, 0.0};
    ucs.yAxis = {-0.3826834323650897, 0.9238795325112867, 0.0};
    ucs.baseUcs = {kHardPointer, 0};
    ucs.namedUcs = {kHardPointer, 0};
    expectRoundTrip(ucs, 0x98);
    Groups expected{{5, "98"},
                    {330, "7"},
                    {100, "AcDbSymbolTableRecord"},
                    {100, "AcDbUCSTableRecord"},
                    {2, "SD-UCS"},
                    {70, "0"},
                    {10, num(25.4)},
                    {20, num(18.7)},
                    {30, num(0.0)},
                    {11, num(0.9238795325112867)},
                    {21, num(0.3826834323650897)},
                    {31, num(0.0)},
                    {12, num(-0.3826834323650897)},
                    {22, num(0.9238795325112867)},
                    {32, num(0.0)},
                    {79, "0"},
                    {146, num(0.0)}};
    EXPECT_EQ(groupsOf(ucs), expected);

    ucs.originCount = 1;
    ucs.origins = {{3, {1.0, 2.0, 3.0}}};
    ucs.baseUcs.value = 0x97;
    expectRoundTrip(ucs, 0x98);
    expected.insert(expected.end(),
                    {{346, "97"}, {71, "3"}, {13, num(1.0)}, {23, num(2.0)}, {33, num(3.0)}});
    EXPECT_EQ(groupsOf(ucs), expected);
}

TEST(DwgTables, AnApplication) {
    AppidRecord application;
    application.common = record(0x5E, 0x9, "AcadAnnotative");
    expectRoundTrip(application, 0x5E);
    const Groups expected{{5, "5E"},
                          {330, "9"},
                          {100, "AcDbSymbolTableRecord"},
                          {100, "AcDbRegAppTableRecord"},
                          {2, "AcadAnnotative"},
                          {70, "0"}};
    EXPECT_EQ(groupsOf(application), expected);
}

/// The VPORT 57 of dwg-solid-2018, without its XDATA.
VportRecord activeViewport() {
    VportRecord vport;
    vport.common = record(0x57, 0x8, "*Active");
    vport.height = 100.0;
    vport.width = 176.5;
    vport.viewCenter = {122.4572762666005, 78.05223144445591};
    vport.ambient.rgb = 0xc2333333;
    vport.circleZoom = 1000;
    vport.gridOn = true;
    vport.gridSpacing = {7.5, 12.5};
    vport.snapOn = true;
    vport.snapRotation = std::numbers::pi / 2;
    vport.snapBase = {3.15, 4.35};
    vport.snapSpacing = {2.5, 4.25};
    vport.gridFlags = 6;
    vport.gridMajor = 7;
    vport.background = {kSoftPointer, 0};
    vport.visualStyle = {kHardPointer, 0x2F};
    vport.sun = {kHardOwner, 0};
    vport.namedUcs = {kHardPointer, 0};
    vport.baseUcs = {kHardPointer, 0};
    return vport;
}

TEST(DwgTables, TheActiveViewport) {
    const VportRecord vport = activeViewport();
    expectRoundTrip(vport, 0x57);
    const Groups expected{{5, "57"},
                          {330, "8"},
                          {100, "AcDbSymbolTableRecord"},
                          {100, "AcDbViewportTableRecord"},
                          {2, "*Active"},
                          {70, "0"},
                          {10, num(0.0)},
                          {20, num(0.0)},
                          {11, num(1.0)},
                          {21, num(1.0)},
                          {12, num(122.4572762666005)},
                          {22, num(78.05223144445591)},
                          {13, num(3.15)},
                          {23, num(4.35)},
                          {14, num(2.5)},
                          {24, num(4.25)},
                          {15, num(7.5)},
                          {25, num(12.5)},
                          {16, num(0.0)},
                          {26, num(0.0)},
                          {36, num(1.0)},
                          {17, num(0.0)},
                          {27, num(0.0)},
                          {37, num(0.0)},
                          {40, num(100.0)},
                          {41, num(1.765)},
                          {42, num(50.0)},
                          {43, num(0.0)},
                          {44, num(0.0)},
                          {50, num(90.0)},
                          {51, num(0.0)},
                          {71, "0"},
                          {72, "1000"},
                          {73, "1"},
                          {74, "3"},
                          {75, "1"},
                          {76, "1"},
                          {77, "0"},
                          {78, "0"},
                          {281, "0"},
                          {65, "1"},
                          {110, num(0.0)},
                          {120, num(0.0)},
                          {130, num(0.0)},
                          {111, num(1.0)},
                          {121, num(0.0)},
                          {131, num(0.0)},
                          {112, num(0.0)},
                          {122, num(1.0)},
                          {132, num(0.0)},
                          {79, "0"},
                          {146, num(0.0)},
                          {348, "2F"},
                          {60, "6"},
                          {61, "7"},
                          {292, "1"},
                          {282, "1"},
                          {141, num(0.0)},
                          {142, num(0.0)},
                          {63, "250"},
                          {421, "3355443"}};
    EXPECT_EQ(groupsOf(vport), expected);
}

TEST(DwgTables, TheIndexOfTheAmbientLight) {
    VportRecord vport = activeViewport();
    // An index in the bits stays.
    for (const int index : {1, 27, 255}) {
        vport.ambient.index = static_cast<std::int16_t>(index);
        EXPECT_EQ(valueOf(groupsOf(vport), 63), std::to_string(index));
    }
    // Another true colour has the nearest one.
    vport.ambient.index = 0;
    vport.ambient.rgb = 0xc2ad2943;
    EXPECT_EQ(valueOf(groupsOf(vport), 63), "13");
    EXPECT_EQ(valueOf(groupsOf(vport), 421), "11348291");
}

TEST(DwgTables, TheViewModeOfAViewport) {
    VportRecord vport = activeViewport();
    vport.perspective = true;
    vport.backClipping = true;
    vport.ucsFollow = true;
    EXPECT_EQ(vport.viewMode(), 13);
    vport.frontClipping = true;
    vport.frontClipAtEye = false;
    EXPECT_EQ(vport.viewMode(), 31);
    // No height: a finite number all the same.
    vport.height = 0.0;
    EXPECT_EQ(valueOf(groupsOf(vport), 41), num(0.0));
}

// ---------------------------------------------------------------------------
// The control objects
// ---------------------------------------------------------------------------

template <FixedType Kind>
TableControl<Kind> control(std::uint64_t handle, const std::vector<std::uint64_t>& records,
                           std::array<std::uint64_t, 2> fixed = {}) {
    TableControl<Kind> result;
    result.common.handle = {0, handle};
    result.common.owner = {kSoftPointer, 0};
    result.recordCount = static_cast<std::int32_t>(records.size());
    for (const std::uint64_t each : records) {
        result.records.push_back({kSoftOwner, each});
    }
    if constexpr (Kind == FixedType::LtypeControl || Kind == FixedType::BlockControl) {
        result.fixedRecords = {Handle{kHardOwner, fixed[0]}, Handle{kHardOwner, fixed[1]}};
    }
    return result;
}

Groups tableGroups(std::string_view name, std::string_view handle, std::string_view count) {
    return {{2, std::string{name}},
            {5, std::string{handle}},
            {330, "0"},
            {100, "AcDbSymbolTable"},
            {70, std::string{count}}};
}

TEST(DwgTables, TheControlObjectsOfTheTables) {
    const auto linetypes = control<FixedType::LtypeControl>(0x5, {0x5D, 0x8C}, {0x5B, 0x5C});
    expectRoundTrip(linetypes, 0x5);
    EXPECT_EQ(groupsOf(linetypes), tableGroups("LTYPE", "5", "2"));
    EXPECT_EQ(ownedObjects(linetypes), (std::vector<std::uint64_t>{0x5B, 0x5C, 0x5D, 0x8C}));

    // dwg-xref-2018: the records deleted leave null handles, and count.
    const auto styles = control<FixedType::StyleControl>(0x3, {0x55, 0x5A, 0, 0, 0, 0});
    expectRoundTrip(styles, 0x3);
    EXPECT_EQ(groupsOf(styles), tableGroups("STYLE", "3", "6"));
    EXPECT_EQ(ownedObjects(styles), (std::vector<std::uint64_t>{0x55, 0x5A}));

    // Two records, as in dwg-entita-base.
    auto dimensions = control<FixedType::DimstyleControl>(0xA, {0x58, 0x59});
    dimensions.extraCount = 1;
    dimensions.extra = {{kHardPointer, 0x58}};
    expectRoundTrip(dimensions, 0xA);
    Groups expected = tableGroups("DIMSTYLE", "A", "2");
    expected.insert(expected.end(), {{100, "AcDbDimStyleTable"}, {71, "1"}, {340, "58"}});
    for (const auto version : kVersions) {
        EXPECT_EQ(groupsOf(dimensions, {}, version), expected);
    }
}

TEST(DwgTables, TheControlObjectsOfDwgSolid) {
    // The values of dwg-solid-2018, where every table has all its records.
    auto viewports = control<FixedType::VportControl>(0x8, {0x57});
    // The version that saved the drawing: 56 is the APPID ACAD.
    XdataItem saveName;
    saveName.text = "DbSaveVer";
    XdataItem saveVersion;
    saveVersion.code = XdataItem::kLong;
    saveVersion.longValue = 224;
    viewports.common.xdata = {{{kHardPointer, 0x56}, {saveName, saveVersion}}};
    Groups viewportGroups = tableGroups("VPORT", "8", "1");
    viewportGroups.insert(viewportGroups.end(),
                          {{1001, "ACAD"}, {1000, "DbSaveVer"}, {1071, "224"}});
    const auto systems = control<FixedType::UcsControl>(0x7, {0x98});
    const auto applications = control<FixedType::AppidControl>(0x9, {0x56, 0x5E, 0x7D});
    const auto blocks = control<FixedType::BlockControl>(0x1, {0x74}, {0x70, 0x6C});
    auto layers = control<FixedType::LayerControl>(0x2, {0x54, 0x8C});
    layers.common.noXdictionary = false;
    layers.common.xdictionary = {kHardOwner, 0x9C};
    const Groups layerGroups{{2, "LAYER"}, {5, "2"},   {102, "{ACAD_XDICTIONARY"}, {360, "9C"},
                             {102, "}"},   {330, "0"}, {100, "AcDbSymbolTable"},   {70, "2"}};

    expectRoundTrip(viewports, 0x8);
    expectRoundTrip(layers, 0x2);
    expectRoundTrip(systems, 0x7);
    expectRoundTrip(applications, 0x9);
    expectRoundTrip(blocks, 0x1);
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        EXPECT_EQ(groupsOf(viewports, {{0x56, "ACAD"}}, version), viewportGroups);
        EXPECT_EQ(groupsOf(layers, {}, version), layerGroups);
        EXPECT_EQ(groupsOf(systems, {}, version), tableGroups("UCS", "7", "1"));
        EXPECT_EQ(groupsOf(applications, {}, version), tableGroups("APPID", "9", "3"));
        // The two layouts out of the list are not in the count.
        EXPECT_EQ(groupsOf(blocks, {}, version), tableGroups("BLOCK_RECORD", "1", "1"));
    }
    EXPECT_EQ(ownedObjects(viewports), (std::vector<std::uint64_t>{0x57}));
    EXPECT_EQ(ownedObjects(layers), (std::vector<std::uint64_t>{0x54, 0x8C}));
    EXPECT_EQ(ownedObjects(systems), (std::vector<std::uint64_t>{0x98}));
    EXPECT_EQ(ownedObjects(applications), (std::vector<std::uint64_t>{0x56, 0x5E, 0x7D}));
    EXPECT_EQ(ownedObjects(blocks), (std::vector<std::uint64_t>{0x70, 0x6C, 0x74}));
}

TEST(DwgTables, AViewTableWithoutViewsCountsOneLess) {
    struct Case {
        std::vector<std::uint64_t> records;
        std::string_view group70;
    };

    // 6, 4 and 2 are dwg-entita-base in 2018, 2013 and 2010.
    const std::vector<Case> cases{
        {{0, 0, 0, 0, 0, 0}, "5"}, {{0, 0, 0, 0}, "3"}, {{0, 0}, "1"}, {{0}, "0"}, {{}, "0"},
        {{0, 0x9A, 0}, "3"}};
    for (const Case& each : cases) {
        SCOPED_TRACE(each.records.size());
        const auto views = control<FixedType::ViewControl>(0x6, each.records);
        expectRoundTrip(views, 0x6);
        EXPECT_EQ(groupsOf(views), tableGroups("VIEW", "6", each.group70));
    }
}

TEST(DwgTables, EveryTableHasItsName) {
    EXPECT_EQ(tableName(FixedType::VportControl), "VPORT");
    EXPECT_EQ(tableName(FixedType::LayerControl), "LAYER");
    EXPECT_EQ(tableName(FixedType::ViewControl), "VIEW");
    EXPECT_EQ(tableName(FixedType::UcsControl), "UCS");
    EXPECT_EQ(tableName(FixedType::AppidControl), "APPID");
    EXPECT_EQ(tableName(FixedType::BlockControl), "BLOCK_RECORD");
    EXPECT_EQ(tableName(FixedType::Layer), "");
}

// ---------------------------------------------------------------------------
// The registry and the order
// ---------------------------------------------------------------------------

TEST(DwgTables, TheRegistryIsInAlphabeticalOrder) {
    EXPECT_TRUE(std::ranges::is_sorted(objectTypes(), {}, &ObjectType::dxfName));
}

constexpr std::uint16_t number(FixedType type) {
    return static_cast<std::uint16_t>(type);
}

LtypeRecord linetype(std::uint64_t handle, std::string name) {
    LtypeRecord ltype;
    ltype.common = record(handle, 0x5, std::move(name));
    return ltype;
}

template <FixedType Kind>
void addControl(DwgBuild& file, const TableControl<Kind>& table) {
    file.objects.push_back(objectOf(table.common.handle.value, number(Kind), table));
}

template <class T>
void addRecord(DwgBuild& file, FixedType type, const T& object) {
    file.objects.push_back(objectOf(object.common.object.handle.value, number(type), object));
}

TEST(DwgTables, TheTablesAndTheirRecordsAreInAutoCadsOrder) {
    DwgBuild file;
    addControl(file, control<FixedType::BlockControl>(0x1, {}));
    addControl(file, control<FixedType::LayerControl>(0x2, {0x54, 0x12, 0x11}));
    addControl(file, control<FixedType::StyleControl>(0x3, {}));
    addControl(file, control<FixedType::LtypeControl>(0x5, {0x10, 0x0F}, {0x5B, 0x5C}));
    addControl(file, control<FixedType::ViewControl>(0x6, {}));
    addControl(file, control<FixedType::UcsControl>(0x7, {}));
    addControl(file, control<FixedType::VportControl>(0x8, {0x57}));
    addControl(file, control<FixedType::AppidControl>(0x9, {}));
    addControl(file, control<FixedType::DimstyleControl>(0xA, {}));
    addRecord(file, FixedType::Ltype, linetype(0x5B, "ByBlock"));
    addRecord(file, FixedType::Ltype, linetype(0x5C, "ByLayer"));
    addRecord(file, FixedType::Ltype, linetype(0x10, "Continuous"));
    addRecord(file, FixedType::Ltype, linetype(0x0F, "CENTER"));
    for (const std::uint64_t handle : {0x11U, 0x12U, 0x13U, 0x54U}) {
        LayerRecord layer = trueColorLayer();
        layer.common = record(handle, 0x2, handle == 0x54 ? "0" : "L" + std::to_string(handle));
        layer.linetype.value = 0x10;
        addRecord(file, FixedType::Layer, layer);
    }
    addRecord(file, FixedType::Vport, activeViewport());

    const auto read = readDwgFull(file.build());
    ASSERT_TRUE(read.ok()) << read.error().message;
    std::string order;
    const Groups& groups = read.value().groups.groups;
    for (std::size_t index = 0; index + 1 < groups.size(); ++index) {
        const auto& group = groups[index];
        if (group == core::RawGroup{0, "TABLE"}) {
            order += groups[index + 1].value + ":";
        } else if (group == core::RawGroup{0, "ENDTAB"}) {
            order += " ";
        } else if (group.code == 0 && groups[index + 1].code == 5) {
            order += groups[index + 1].value + ",";
        }
    }
    // The LAYER 13, which its table does not name, goes last.
    EXPECT_EQ(order,
              "VPORT:57, LTYPE:5B,5C,10,F, LAYER:54,12,11,13, STYLE: VIEW: UCS: APPID: DIMSTYLE: "
              "BLOCK_RECORD: ");
    EXPECT_TRUE(read.value().result.report.raw.empty());
    EXPECT_EQ(read.value().result.document.layers().size(), 4U);
}

}  // namespace
}  // namespace tg::io::dwg
