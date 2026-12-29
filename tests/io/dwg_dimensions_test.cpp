// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// The dimensions of the DWG (docs/tappe/0.8.3/PT18-quote.md, "Test
// richiesti"): one of each type, with the values of dwg-quote-2018, the
// AutoCAD twin of Matleyx78/dxf-test-file at 7cd064d. The angles are those of
// the DXF in radians, so their last digit may be another one. The last two
// tests read the DWG and the DXF of AutoCAD themselves, among the public files
// of the verification cases (tests/verifica/sorgenti).

#include "dwg/dwg_dimensions.hpp"

#include "dwg/dwg_common.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_io.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "dxf_compare.hpp"
#include "saved_dimensions.hpp"
#include "tg/core/block_table.hpp"
#include "tg/core/document.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/block_import.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/file_access.hpp"
#include "tg/io/io.hpp"
#include "tg/script/compare.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using testing::objectOf;
using Groups = core::RawGroups;
using Names = std::map<std::uint64_t, std::string>;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr std::uint8_t kHardPointer = 5;
constexpr std::uint64_t kModelSpace = 0x70;
constexpr std::uint64_t kLayer = 0x8D;
constexpr std::uint64_t kStyle = 0x59;
constexpr std::uint64_t kBlock = 0x98;

std::string num(double value) {
    return formatNumber(value);
}

/// The names that the dimensions of these tests ask.
Names names() {
    return {{kLayer, "DQ-QUOTE"}, {kStyle, "ISO-25"}, {kBlock, "*D1"}};
}

GroupsContext contextWith(Names known) {
    GroupsContext context;
    context.nameOf = [known = std::move(known)](std::uint64_t handle) {
        const auto found = known.find(handle);
        return found == known.end() ? std::nullopt : std::optional{found->second};
    };
    context.modelSpace = kModelSpace;
    return context;
}

/// Writes the object in each version, reads it again and checks that nothing
/// changes and nothing is left, and that it has these groups.
template <class T>
void expectDimension(const T& object, const Groups& expected) {
    const std::uint64_t handle = object.common.object.handle.value;
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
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

        const auto described = objectGroups(read.value(), version, contextWith(names()));
        EXPECT_EQ(described.unreadableName, std::nullopt);
        EXPECT_EQ(described.groups, expected);
    }
}

/// A dimension of the model space, on its layer and with its style and block.
template <class T>
T dimensionOf(std::uint64_t handle, Point3 definitionPoint, Point2 textPoint, double measurement) {
    T dimension;
    dimension.common.object.handle = {0, handle};
    dimension.common.layer = {kHardPointer, kLayer};
    dimension.definitionPoint = definitionPoint;
    dimension.textPoint = textPoint;
    dimension.measurement = measurement;
    dimension.style = {kHardPointer, kStyle};
    dimension.block = {kHardPointer, kBlock};
    return dimension;
}

void append(Groups& groups, const Groups& more) {
    groups.insert(groups.end(), more.begin(), more.end());
}

/// The groups that dimensionOf() gives, up to the subclass of the type.
Groups commonGroups(std::string_view handle, const DimensionData& dimension,
                    std::string_view flags) {
    const Point3& point = dimension.definitionPoint;
    return {{5, std::string{handle}},
            {330, "70"},
            {100, "AcDbEntity"},
            {8, "DQ-QUOTE"},
            {100, "AcDbDimension"},
            {280, "0"},
            {2, "*D1"},
            {10, num(point[0])},
            {20, num(point[1])},
            {30, num(point[2])},
            {11, num(dimension.textPoint[0])},
            {21, num(dimension.textPoint[1])},
            {31, "0.0"},
            {70, std::string{flags}},
            {71, "5"},
            {42, num(dimension.measurement)},
            {73, "0"},
            {74, "0"},
            {75, "0"},
            {3, "ISO-25"}};
}

/// The three groups of a point.
Groups pointGroups(std::int16_t code, const Point3& point) {
    constexpr std::int16_t kY = 10;
    constexpr std::int16_t kZ = 20;
    return {{code, num(point[0])},
            {static_cast<std::int16_t>(code + kY), num(point[1])},
            {static_cast<std::int16_t>(code + kZ), num(point[2])}};
}

TEST(DwgDimensions, Linear) {
    // B4: vertical.
    auto dimension =
        dimensionOf<LinearDimension>(0xB4, {74.1, 47.9, 0.0}, {72.01666666666669, 28.1}, 39.6);
    dimension.firstPoint = {82.7, 8.3, 0.0};
    dimension.secondPoint = {82.7, 47.9, 0.0};
    dimension.rotation = std::numbers::pi / 2;
    Groups expected = commonGroups("B4", dimension, "32");
    append(expected, {{100, "AcDbAlignedDimension"}});
    append(expected, pointGroups(13, dimension.firstPoint));
    append(expected, pointGroups(14, dimension.secondPoint));
    append(expected, {{50, "90.0"}, {100, "AcDbRotatedDimension"}});
    expectDimension(dimension, expected);
}

TEST(DwgDimensions, Aligned) {
    // CC.
    auto dimension =
        dimensionOf<AlignedDimension>(0xCC, {134.7673406531399, 46.2036700914584, 0.0},
                                      {114.761133182967, 34.55229933784415}, 46.11561557650511);
    dimension.firstPoint = {104.2, 9.6, 0.0};
    dimension.secondPoint = {141.8, 36.3, 0.0};
    Groups expected = commonGroups("CC", dimension, "33");
    append(expected, {{100, "AcDbAlignedDimension"}});
    append(expected, pointGroups(13, dimension.firstPoint));
    append(expected, pointGroups(14, dimension.secondPoint));
    expectDimension(dimension, expected);
}

TEST(DwgDimensions, Angular2Line) {
    // E4: 16 is the first point of the bits and the last of the DXF.
    auto dimension = dimensionOf<Angular2LineDimension>(
        0xE4, {141.8, 36.3, 0.0}, {132.7616118471924, 18.70935231221142}, 0.6174766168606372);
    dimension.firstStart = {108.5, 9.6, 0.0};
    dimension.firstEnd = {149.3, 9.6, 0.0};
    dimension.secondStart = {104.2, 9.6, 0.0};
    dimension.arcPoint = {131.7108878645233, 15.34378350093609};
    Groups expected = commonGroups("E4", dimension, "34");
    append(expected, {{100, "AcDb2LineAngularDimension"}});
    append(expected, pointGroups(13, dimension.firstStart));
    append(expected, pointGroups(14, dimension.firstEnd));
    append(expected, pointGroups(15, dimension.secondStart));
    append(expected, pointGroups(16, {131.7108878645233, 15.34378350093609, 0.0}));
    expectDimension(dimension, expected);
}

TEST(DwgDimensions, Angular3Point) {
    // 157.
    auto dimension = dimensionOf<Angular3PointDimension>(
        0x157, {163.6095790696919, 80.99112637765086, 0.0}, {158.4540678875182, 86.23618804004223},
        2.469640891571978);
    dimension.firstPoint = {163.65, 68.9, 0.0};
    dimension.secondPoint = {143.5956582354103, 75.90328966217322, 0.0};
    dimension.vertex = {152.4, 68.9, 0.0};
    Groups expected = commonGroups("157", dimension, "37");
    append(expected, {{100, "AcDb3PointAngularDimension"}});
    append(expected, pointGroups(13, dimension.firstPoint));
    append(expected, pointGroups(14, dimension.secondPoint));
    append(expected, pointGroups(15, dimension.vertex));
    expectDimension(dimension, expected);
}

TEST(DwgDimensions, RadiusWithAnOverrideOfItsStyle) {
    // FD, with the first application of its extended data.
    constexpr std::uint64_t kAcad = 0x12;
    auto dimension = dimensionOf<RadiusDimension>(0xFD, {178.3, 24.1, 0.0},
                                                  {192.2852385344576, 45.06664792847304}, 13.45);
    dimension.arcPoint = {186.6628643471814, 34.63399259116129, 0.0};
    XdataItem name;
    name.text = "DSTYLE";
    XdataItem open;
    open.code = XdataItem::kBrace;
    XdataItem code;
    code.code = XdataItem::kShort;
    code.shortValue = 288;
    XdataItem value = code;
    value.shortValue = 1;
    XdataItem close = open;
    close.closing = true;
    dimension.common.object.xdata = {{{kHardPointer, kAcad}, {name, open, code, value, close}}};
    Groups expected = commonGroups("FD", dimension, "36");
    append(expected, {{100, "AcDbRadialDimension"}});
    append(expected, pointGroups(15, dimension.arcPoint));
    append(expected, {{40, "0.0"},
                      {1001, "ACAD"},
                      {1000, "DSTYLE"},
                      {1002, "{"},
                      {1070, "288"},
                      {1070, "1"},
                      {1002, "}"}});
    for (const Version version : kVersions) {
        Names known = names();
        known.emplace(kAcad, "ACAD");
        const auto described = objectGroups(dimension, version, contextWith(known));
        EXPECT_EQ(described.groups, expected);
        const auto built = objectOf(0xFD, 0, dimension, version);
        BitReader data{built.data.bytes(), 0, built.data.position()};
        BitReader strings{built.strings.bytes(), 0, built.strings.position()};
        BitReader handles{built.handles.bytes(), 0, built.handles.position()};
        const auto read = decodeObject<RadiusDimension>(version, 0xFD, data, strings, handles);
        ASSERT_TRUE(read.ok()) << read.error().message;
        EXPECT_EQ(read.value(), dimension);
    }
}

TEST(DwgDimensions, Diameter) {
    // 10F; with the text where the user put it, as D7 of autocad-quote.
    auto dimension =
        dimensionOf<DiameterDimension>(0x10F, {218.7562201632438, 30.38507747860965, 0.0},
                                       {244.5527427518134, 14.70409181997496}, 19.7);
    dimension.arcPoint = {234.8437798367561, 19.01492252139034, 0.0};
    const auto expectFlags = [&dimension](std::string_view flags) {
        Groups expected = commonGroups("10F", dimension, flags);
        append(expected, {{100, "AcDbDiametricDimension"}});
        append(expected, pointGroups(15, dimension.arcPoint));
        append(expected, {{40, "0.0"}});
        expectDimension(dimension, expected);
    };
    expectFlags("35");
    dimension.flags = DimensionData::kOwnBlock;
    expectFlags("163");
    dimension.flags = DimensionData::kDefaultTextPlace;
    expectFlags("3");
}

TEST(DwgDimensions, Ordinate) {
    // 1BE measures the X and 1CE the Y.
    auto dimension = dimensionOf<OrdinateDimension>(0x1BE, {0.0, 0.0, 0.0},
                                                    {10.31666666666667, -10.96666666666667}, 12.4);
    dimension.feature = {12.4, 14.6, 0.0};
    dimension.leaderEnd = {12.4, -6.8, 0.0};
    const auto expectFlags = [&dimension](std::string_view flags) {
        Groups expected = commonGroups("1BE", dimension, flags);
        append(expected, {{100, "AcDbOrdinateDimension"}});
        append(expected, pointGroups(13, dimension.feature));
        append(expected, pointGroups(14, dimension.leaderEnd));
        expectDimension(dimension, expected);
    };
    expectFlags("38");
    dimension.ordinateFlags = OrdinateDimension::kMeasuresX;
    expectFlags("102");
}

/// Puts these proxy graphics in the entity, and their groups before 100
/// AcDbDimension.
void addGraphics(CommonEntity& entity, Groups& groups) {
    entity.hasGraphics = true;
    entity.graphics = {0x08, 0x00, 0xAB};
    entity.graphicsSize = entity.graphics.size();
    const Groups added{{160, "3"}, {310, "0800AB"}};
    groups.insert(groups.begin() + 4, added.begin(), added.end());
}

TEST(DwgDimensions, Arc) {
    // 125, with shorter proxy graphics.
    auto dimension =
        dimensionOf<ArcDimension>(0x125, {123.8452765796373, 85.51854599922247, 0.0},
                                  {123.044492991269, 90.55677620943935}, 28.15085183772954);
    dimension.firstPoint = {118.45, 70.6, 0.0};
    dimension.secondPoint = {102.5857108420942, 91.46259931196668, 0.0};
    dimension.vertex = {96.8, 70.6, 0.0};
    dimension.endAngle = 1.300270292735774;
    dimension.firstLeaderPoint = dimension.secondPoint;
    Groups expected = commonGroups("125", dimension, "37");
    addGraphics(dimension.common, expected);
    append(expected, {{100, "AcDbArcDimension"}});
    append(expected, pointGroups(13, dimension.firstPoint));
    append(expected, pointGroups(14, dimension.secondPoint));
    append(expected, pointGroups(15, dimension.vertex));
    append(expected, {{70, "0"}, {40, "0.0"}, {41, num(1.300270292735774)}, {71, "0"}});
    append(expected, pointGroups(16, dimension.firstLeaderPoint));
    append(expected, pointGroups(17, dimension.secondLeaderPoint));
    expectDimension(dimension, expected);
}

TEST(DwgDimensions, LargeRadial) {
    // 141, with shorter proxy graphics: 15 and 40 are before 13 and 14 in the
    // bits.
    auto dimension =
        dimensionOf<LargeRadialDimension>(0x141, {36.2, 72.4, 0.0}, {47.3, 90.6}, 15.3);
    dimension.flags = DimensionData::kOwnBlock;
    dimension.centerOverride = {63.4, 95.1, 0.0};
    dimension.jogPoint = {53.55121861635967, 89.90064674033749, 0.0};
    dimension.arcPoint = {44.16656961863838, 85.46230333866835, 0.0};
    Groups expected = commonGroups("141", dimension, "169");
    addGraphics(dimension.common, expected);
    append(expected, {{100, "AcDbRadialDimensionLarge"}});
    append(expected, pointGroups(13, dimension.centerOverride));
    append(expected, pointGroups(14, dimension.jogPoint));
    append(expected, pointGroups(15, dimension.arcPoint));
    append(expected, {{40, "0.0"}});
    expectDimension(dimension, expected);

    // The order in the bits: a round trip alone does not see two points
    // exchanged, as LibreDWG has 13 and 14.
    const auto built = objectOf(0x141, 0, dimension);
    BitReader data{built.data.bytes(), 0, built.data.position()};
    BitReader strings{built.strings.bytes(), 0, built.strings.position()};
    BitReader handles{built.handles.bytes(), 0, built.handles.position()};
    BitIn in(Version::AC1032, 0x141, data, strings, handles);
    DimensionData start;
    describeDimensionStart(in, start, 0);
    std::array<Point3, 4> points{};
    double jogAngle = 1.0;
    in.bd3(points[0], kNoDxf);
    in.bd3(points[1], kNoDxf);
    in.bd(jogAngle, kNoDxf);
    in.bd3(points[2], kNoDxf);
    in.bd3(points[3], kNoDxf);
    ASSERT_TRUE(in.ok()) << in.error().message;
    EXPECT_EQ(points, (std::array{dimension.definitionPoint, dimension.arcPoint,
                                  dimension.centerOverride, dimension.jogPoint}));
    EXPECT_EQ(jogAngle, 0.0);
}

TEST(DwgDimensions, TheGroupsThatAutoCadLeavesOutAtTheirDefault) {
    // No twin has them all: 1 and 53 are those of 22C.
    auto dimension = dimensionOf<LinearDimension>(0x22C, {187.9, 135.4, 2.5}, {168.1, 135.4}, 39.6);
    dimension.firstPoint = {148.3, 128.1, 2.5};
    dimension.secondPoint = {187.9, 128.1, 2.5};
    dimension.oblique = std::numbers::pi / 4;
    dimension.rotation = std::numbers::pi / 2;
    dimension.elevation = 2.5;
    dimension.text = "<> mm";
    dimension.textRotation = std::numbers::pi / 6;
    dimension.horizontalDirection = std::numbers::pi / 3;
    dimension.extrusion = {0.0, 0.0, -1.0};
    dimension.insertionScale = {2.0, 3.0, 4.0};
    dimension.insertionRotation = std::numbers::pi;
    dimension.lineSpacingStyle = 2;
    dimension.lineSpacingFactor = 1.5;
    dimension.flipFirstArrow = true;
    dimension.clonePoint = {7.0, 8.0};
    expectDimension(dimension, {{5, "22C"},
                                {330, "70"},
                                {100, "AcDbEntity"},
                                {8, "DQ-QUOTE"},
                                {100, "AcDbDimension"},
                                {280, "0"},
                                {2, "*D1"},
                                {10, num(187.9)},
                                {20, num(135.4)},
                                {30, num(2.5)},
                                {11, num(168.1)},
                                {21, num(135.4)},
                                {31, num(2.5)},
                                {70, "32"},
                                {1, "<> mm"},
                                {71, "5"},
                                {72, "2"},
                                {41, num(1.5)},
                                {42, num(39.6)},
                                {73, "0"},
                                {74, "1"},
                                {75, "0"},
                                {12, num(7.0)},
                                {22, num(8.0)},
                                {32, num(2.5)},
                                {43, num(4.0)},
                                {54, num(180.0)},
                                {53, num(toDegrees(std::numbers::pi / 6))},
                                {51, num(toDegrees(std::numbers::pi / 3))},
                                {210, num(0.0)},
                                {220, num(0.0)},
                                {230, num(-1.0)},
                                {3, "ISO-25"},
                                {100, "AcDbAlignedDimension"},
                                {13, num(148.3)},
                                {23, num(128.1)},
                                {33, num(2.5)},
                                {14, num(187.9)},
                                {24, num(128.1)},
                                {34, num(2.5)},
                                {50, num(90.0)},
                                {52, num(45.0)},
                                {100, "AcDbRotatedDimension"}});
}

TEST(DwgDimensions, AStyleOrABlockThatCannotBeRead) {
    const auto dimension = dimensionOf<AlignedDimension>(0xCC, {}, {}, 1.0);
    for (const std::uint64_t missing : {kStyle, kBlock}) {
        Names known = names();
        known.erase(missing);
        const auto described = objectGroups(dimension, Version::AC1032, contextWith(known));
        EXPECT_EQ(described.unreadableName, missing);
        EXPECT_TRUE(described.groups.empty());
    }
}

TEST(DwgDimensions, WithoutABlock) {
    // The DXF of a dimension that names no block has no group 2.
    auto dimension = dimensionOf<AlignedDimension>(0xCC, {}, {}, 1.0);
    dimension.block.value = 0;
    const auto described = objectGroups(dimension, Version::AC1032, contextWith(names()));
    EXPECT_EQ(described.unreadableName, std::nullopt);
    ASSERT_FALSE(described.groups.empty());
    for (const auto& group : described.groups) {
        EXPECT_NE(group.code, 2);
    }
}

TEST(DwgDimensions, TheRegistryHasEveryType) {
    for (auto type = static_cast<std::uint16_t>(FixedType::DimensionOrdinate);
         type <= static_cast<std::uint16_t>(FixedType::DimensionDiameter); ++type) {
        const ObjectType* row = findObjectType(objectTypes(), type, "DIMENSION");
        ASSERT_NE(row, nullptr) << type;
        EXPECT_EQ(row->dxfName, "DIMENSION");
        EXPECT_EQ(row->section, DxfSection::Entities);
    }
    constexpr std::uint16_t kSomeClass = 510;
    for (const std::string_view name : {"ARC_DIMENSION", "LARGE_RADIAL_DIMENSION"}) {
        const ObjectType* row = findObjectType(objectTypes(), kSomeClass, name);
        ASSERT_NE(row, nullptr) << name;
        EXPECT_EQ(row->section, DxfSection::Entities);
    }
}

/// The groups of the object with this handle, from its group 5 to the next
/// group 0.
template <class AnyGroups>
auto groupsOf(AnyGroups& groups, std::string_view handle) {
    const auto first = std::ranges::find_if(groups, [handle](const core::RawGroup& group) {
        return group.code == 5 && group.value == handle;
    });
    const auto last = std::find_if(first, groups.end(),
                                   [](const core::RawGroup& group) { return group.code == 0; });
    return std::span{first, last};
}

/// Gives the object the proxy graphics (310) of its twin, which must be as long
/// and in the same place: nothing else changes.
void takeProxyGraphics(Groups& ours, const Groups& twin, std::string_view handle) {
    const auto object = groupsOf(ours, handle);
    const auto expected = groupsOf(twin, handle);
    ASSERT_FALSE(object.empty());
    ASSERT_EQ(object.size(), expected.size());
    int chunks = 0;
    for (std::size_t i = 0; i < object.size(); ++i) {
        core::RawGroup& group = object[i];
        const core::RawGroup& reference = expected[i];
        ASSERT_EQ(group.code, reference.code) << i;
        if (group.code == 310) {
            ASSERT_EQ(group.value.size(), reference.value.size()) << i;
            group.value = reference.value;
            ++chunks;
        }
    }
    EXPECT_GT(chunks, 0);
}

TEST(DwgDimensions, EveryGroupOfTheTwinsAlsoAfterTheProxyGraphics) {
    // The cases dwg/quote-* expect a difference on 310 where the DXF has
    // leftover memory of AutoCAD in the padding of a string, and `twin` says
    // only the first difference of an object. Here those bytes are made equal,
    // so that the groups after them (2 and 3 among them) are compared too.
    struct Drawing {
        std::string_view name;
        DxfVersion version;
        std::vector<std::string> differences;      ///< what `twin` answers
        std::vector<std::string_view> graphicsOf;  ///< the objects they are of
    };

    const std::array drawings{
        Drawing{"dwg-quote-2010",
                DxfVersion::R2010,
                {"different 125 ARC_DIMENSION 310", "different 141 LARGE_RADIAL_DIMENSION 310"},
                {"125", "141"}},
        Drawing{"dwg-quote-2013",
                DxfVersion::R2013,
                {"different 141 LARGE_RADIAL_DIMENSION 310"},
                {"141"}},
        Drawing{"dwg-quote-2018", DxfVersion::R2018, {}, {}},
    };
    const std::vector<std::string> types{"DIMENSION", "ARC_DIMENSION", "LARGE_RADIAL_DIMENSION"};
    const script::Tolerances tolerances;
    DiskFiles files;
    for (const Drawing& drawing : drawings) {
        SCOPED_TRACE(drawing.name);
        const std::string path = TG_DWG_DIMENSIONS_TEST_SOURCES "/" + std::string{drawing.name};
        const auto bytes = files.read(path);
        const auto twinBytes = files.read(path + "-dxf");
        ASSERT_TRUE(bytes.ok()) << bytes.error().message;
        ASSERT_TRUE(twinBytes.ok()) << twinBytes.error().message;
        const auto read = readDwg(bytes.value());
        ASSERT_TRUE(read.ok()) << read.error().message;
        const core::Document& document = read.value().document;
        const auto written = writeDxf(document, drawing.version);
        ASSERT_TRUE(written.ok()) << written.error().message;
        auto ours = readGroups(written.value());
        const auto twin = readGroups(twinBytes.value());
        ASSERT_TRUE(ours.ok()) << ours.error().message;
        ASSERT_TRUE(twin.ok()) << twin.error().message;

        const auto differences = [&] {
            return script::detail::compareWithTwin(
                {ours.value(), twin.value(), document, types, tolerances});
        };
        EXPECT_EQ(differences(), drawing.differences);
        for (const std::string_view handle : drawing.graphicsOf) {
            SCOPED_TRACE(handle);
            ASSERT_NO_FATAL_FAILURE(
                takeProxyGraphics(ours.value().groups, twin.value().groups, handle));
        }
        EXPECT_EQ(differences(), std::vector<std::string>{});
    }
}

TEST(DwgDimensions, EveryDimensionKeepsItsGraphicsInABlock) {
    // The drawing of AutoCAD as a block (docs/tappe/0.8.3/PT28-insert-dwg.md),
    // twice, so that the second time every name *D… is taken.
    DiskFiles files;
    const std::string path = TG_DWG_DIMENSIONS_TEST_SOURCES "/dwg-quote-2018";
    const auto twin = files.read(path + "-dxf");
    ASSERT_TRUE(twin.ok()) << twin.error().message;
    const std::vector<std::string> graphics = io::testing::dimensionGraphics(twin.value());
    ASSERT_FALSE(graphics.empty());
    core::Document document = core::Document::newDrawing();
    std::vector<std::string> expected;
    for (const std::string_view name : {"First", "Second"}) {
        SCOPED_TRACE(name);
        auto read = importBlock(std::filesystem::path{path}, document, files, name);
        ASSERT_TRUE(read.ok()) << read.error().message;
        BlockImport import = std::move(read).value();
        EXPECT_TRUE(import.leftOut.empty());
        for (core::Linetype& linetype : import.linetypes) {
            document.addLinetype(std::move(linetype));
        }
        for (core::Layer& layer : import.layers) {
            document.addLayer(std::move(layer));
        }
        for (core::BlockDefinition& block : import.nested) {
            const std::string nested = block.name;
            document.replaceBlock(nested, std::move(block));
        }
        document.replaceBlock(std::string{name}, std::move(import.definition));
        document.setNextId(import.nextId);

        const auto written = writeDxf(document, DxfVersion::R2018);
        ASSERT_TRUE(written.ok()) << written.error().message;
        expected.insert(expected.end(), graphics.begin(), graphics.end());
        EXPECT_EQ(io::testing::dimensionGraphics(written.value()), expected);
        const auto again = readDxf(written.value());
        ASSERT_TRUE(again.ok()) << again.error().message;
    }
}

}  // namespace
}  // namespace tg::io::dwg
