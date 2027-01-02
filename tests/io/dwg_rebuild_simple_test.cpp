// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_entities_simple.hpp"
#include "dwg/dwg_groups_in.hpp"
#include "dwg/dwg_hatches.hpp"
#include "dwg/dwg_io.hpp"
#include "dwg/dwg_types.hpp"
#include "tg/core/math.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {
namespace {

using core::RawGroups;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr std::uint64_t kHandle = 0x30;
constexpr double kTolerance = 1e-9;

const GroupsContext kNamesOut{
    .nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        return handle == 0 ? std::optional<std::string>{"0"} : std::nullopt;
    },
    .inPaperSpace = {},
};
const GroupsInContext kNamesIn{
    .handleOf = [](std::string_view table, std::string_view name) -> std::optional<std::uint64_t> {
        return table == "LAYER" && name == "0" ? std::optional<std::uint64_t>{0} : std::nullopt;
    },
    .groupsOf = {},
};

RawGroups groupsOf(const auto& object, Version version) {
    auto result = objectGroups(object, version, kNamesOut);
    EXPECT_FALSE(result.unreadableName.has_value());
    return result.groups;
}

void expectGroups(const RawGroups& result, const RawGroups& expected) {
    ASSERT_EQ(result.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        SCOPED_TRACE(i);
        ASSERT_EQ(result[i].code, expected[i].code);
        if (valueKind(expected[i].code) == ValueKind::Real) {
            const auto actual = parseNumber(result[i].value);
            const auto wanted = parseNumber(expected[i].value);
            if (!actual || !wanted) {
                ADD_FAILURE() << "Invalid real group " << result[i].code;
                return;
            }
            EXPECT_NEAR(*actual, *wanted, kTolerance);
        } else {
            EXPECT_EQ(result[i].value, expected[i].value);
        }
    }
}

template <class T>
Result<T> writeAndRead(T object, Version version) {
    EncodedObject bits;
    BitOut out(version, kHandle, bits.data, bits.strings, bits.handles);
    describe(out, object);
    const auto reader = [](const BitWriter& stream) {
        return BitReader(stream.bytes(), 0, stream.position());
    };
    auto data = reader(bits.data);
    auto strings = reader(bits.strings);
    auto handles = reader(bits.handles);
    return decodeObject<T>(version, kHandle, data, strings, handles);
}

template <class T>
void expectUpdates(const std::vector<T>& states) {
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        T object{};
        for (const auto& wanted : states) {
            T expected = wanted;
            if constexpr (requires { expected.common.object.handle; }) {
                expected.common.object.handle.value = kHandle;
            } else {
                expected.common.handle.value = kHandle;
            }
            const auto groups = groupsOf(expected, version);
            const auto error =
                fillFields(detail::describedFields(object), groups, version, kNamesIn);
            ASSERT_EQ(error, std::nullopt);
            const auto reread = writeAndRead(object, version);
            ASSERT_TRUE(reread.ok()) << reread.error().message;
            expectGroups(groupsOf(reread.value(), version), groups);
            object = reread.value();
        }
    }
}

TEST(DwgRebuildSimple, PointAngleKeepsItsSignAndThicknessCanDisappear) {
    struct PointAngle {
        const char* text;
        double degrees;
        bool down;
    };

    constexpr std::array kAngles{PointAngle{"30", 30, false}, PointAngle{"330", 330, false},
                                 PointAngle{"-30", -30, false}, PointAngle{"150", 150, true},
                                 PointAngle{nullptr, 0, false}};
    for (const Version version : kVersions) {
        PointEntity point;
        for (const auto& angle : kAngles) {
            SCOPED_TRACE(static_cast<int>(version));
            SCOPED_TRACE(angle.degrees);
            RawGroups groups{
                {100, "AcDbEntity"}, {100, "AcDbPoint"}, {10, "4"}, {20, "5"}, {30, "6"}};
            if (angle.text != nullptr) {
                groups.push_back({39, "2.5"});
            }
            if (angle.down) {
                groups.insert(groups.end(), {{210, "0"}, {220, "0"}, {230, "-1"}});
            }
            if (angle.text != nullptr) {
                groups.push_back({50, angle.text});
            }
            const auto error =
                fillFields(detail::describedFields(point), groups, version, kNamesIn);
            ASSERT_EQ(error, std::nullopt);
            const auto reread = writeAndRead(point, version);
            ASSERT_TRUE(reread.ok()) << reread.error().message;
            EXPECT_NEAR(reread.value().xAxisAngle, core::degreesToRadians(angle.degrees),
                        kTolerance);
            EXPECT_NEAR(reread.value().thickness, angle.text != nullptr ? 2.5 : 0.0, kTolerance);
            const auto output = groupsOf(reread.value(), version);
            const auto first = std::ranges::find(output, 100, &core::RawGroup::code);
            ASSERT_NE(first, output.end());
            const auto own = std::ranges::find(first + 1, output.end(), 100, &core::RawGroup::code);
            expectGroups(RawGroups(own, output.end()), RawGroups(groups.begin() + 1, groups.end()));
            point = reread.value();
        }
    }
}

TEST(DwgRebuildSimple, RaysAndLinesTakeTheirPointAndDirection) {
    RayEntity ray;
    ray.point = {4, 5, 6};
    ray.direction = {0, 0, -1};
    XlineEntity line;
    line.point = {-3, 5, 8};
    line.direction = {0, 1, 0};
    expectUpdates<RayEntity>({ray, {}});
    expectUpdates<XlineEntity>({line, {}});
}

TEST(DwgRebuildSimple, SolidElevationFaceFlagsAndEllipseParameters) {
    SolidEntity solid;
    solid.corners = {{{1, 2}, {4, 5}, {6, 8}, {8, 3}}};
    solid.elevation = 12.5;
    solid.thickness = 2.0;
    solid.normal = {0, 0, -1};
    expectUpdates<SolidEntity>({solid, {}});

    FaceEntity face;
    face.noFlags = false;
    face.zeroZ = false;
    face.corners = {{{1, 4, 8}, {2, 6, 8}, {3, 7, 9}, {4, 8, 10}}};
    face.invisibleEdges = 5;
    expectUpdates<FaceEntity>({face, {}});

    EllipseEntity ellipse;
    ellipse.center = {1, 2, 3};
    ellipse.majorAxis = {0, 6, 0};
    ellipse.normal = {0, 0, -1};
    ellipse.ratio = 0.4;
    ellipse.start = 0.5;
    ellipse.end = 4.0;
    auto arc = ellipse;
    arc.start = 1.0;
    arc.end = 3.0;
    arc.normal = {0, 0, 1};
    expectUpdates<EllipseEntity>({ellipse, arc});
}

TEST(DwgRebuildSimple, TriangularFaceRepeatsItsThirdCorner) {
    const RawGroups groups{{100, "AcDbEntity"}, {100, "AcDbFace"}, {10, "1"}, {20, "4"},
                           {30, "0"},           {11, "2"},         {21, "6"}, {31, "8"},
                           {12, "3"},           {22, "7"},         {32, "9"}};
    const std::array<Point3, 4> expected{{{1, 4, 0}, {2, 6, 8}, {3, 7, 9}, {3, 7, 9}}};
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        FaceEntity face;
        ASSERT_EQ(fillFields(detail::describedFields(face), groups, version, kNamesIn),
                  std::nullopt);
        const auto reread = writeAndRead(face, version);
        ASSERT_TRUE(reread.ok()) << reread.error().message;
        EXPECT_EQ(reread.value().corners, expected);
    }
}

TEST(DwgRebuildSimple, PolylineReindexesSparseFieldsAcrossVertexEdits) {
    using Polyline = LwPolylineEntity;
    Polyline shortPath;
    shortPath.flags = Polyline::kWidths | Polyline::kBulges | Polyline::kVertexIds;
    shortPath.vertices = {{1, 3}, {5, 6}};
    shortPath.vertexCount = 2;
    shortPath.bulges = {0, -0.5};
    shortPath.bulgeCount = 2;
    shortPath.ids = {11, 12};
    shortPath.idCount = 2;
    shortPath.widths = {{0, 0}, {0, 2}};
    shortPath.widthCount = 2;
    auto longPath = shortPath;
    longPath.flags |= Polyline::kClosed | Polyline::kPlinegen | Polyline::kConstantWidth |
                      Polyline::kElevation | Polyline::kThickness | Polyline::kNormal;
    longPath.elevation = 5.5;
    longPath.constantWidth = 0.625;
    longPath.thickness = -4.25;
    longPath.normal = {0, 0, -1};
    longPath.vertices.insert(longPath.vertices.begin(), {7, 8});
    longPath.bulges.insert(longPath.bulges.begin(), 0.25);
    longPath.widths.insert(longPath.widths.begin(), {1.5, 0});
    longPath.ids.insert(longPath.ids.begin(), 13);
    longPath.vertexCount = longPath.bulgeCount = longPath.widthCount = longPath.idCount = 3;
    expectUpdates<Polyline>({shortPath, longPath, shortPath, {}});
}

TEST(DwgRebuildSimple, PolylineRejectsMismatchedVertexCountsAndInfersAnOmittedCount) {
    const RawGroups groups{
        {100, "AcDbEntity"}, {100, "AcDbPolyline"}, {10, "1"}, {20, "3"}, {10, "5"}, {20, "6"}};
    const std::vector<Point2> expected{{1, 3}, {5, 6}};
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        auto counted = groups;
        const auto countGroup = counted.insert(counted.begin() + 2, {90, ""});
        for (const int count : {1, 3}) {
            countGroup->value = std::to_string(count);
            LwPolylineEntity polyline;
            const auto error =
                fillFields(detail::describedFields(polyline), counted, version, kNamesIn);
            ASSERT_TRUE(error.has_value());
            EXPECT_EQ(*error, "a list of 2 items has the count " + countGroup->value);
        }

        LwPolylineEntity polyline;
        ASSERT_EQ(fillFields(detail::describedFields(polyline), groups, version, kNamesIn),
                  std::nullopt);
        ASSERT_EQ(polyline.vertexCount, 2);
        const auto reread = writeAndRead(polyline, version);
        ASSERT_TRUE(reread.ok()) << reread.error().message;
        EXPECT_EQ(reread.value().vertexCount, 2);
        EXPECT_EQ(reread.value().vertices, expected);
    }
}

TEST(DwgRebuildSimple, WipeoutPolygonsGrowShrinkAndUseAnImplicitClosingVertex) {
    WipeoutObject rectangle;
    rectangle.origin = {4, 5, 6};
    rectangle.uVector = {10, 0, 0};
    rectangle.vVector = {0, 20, 0};
    rectangle.boundary = {{-0.5, -0.5}, {0.5, 0.5}};
    auto polygon = rectangle;
    polygon.boundaryType = 2;
    polygon.polygonCount = 4;
    polygon.boundary = {{-0.5, -0.5}, {0.5, -0.5}, {0.5, 0.4}, {0, 0.5}};
    auto triangle = polygon;
    triangle.polygonCount = 3;
    triangle.boundary.erase(triangle.boundary.begin() + 1);
    auto empty = polygon;
    empty.polygonCount = 0;
    empty.boundary.clear();
    expectUpdates<WipeoutObject>({rectangle, polygon, triangle, empty, rectangle});

    WipeoutVariablesObject variables;
    variables.displayFrame = 2;
    expectUpdates<WipeoutVariablesObject>({variables, {}});
}

TEST(DwgRebuildSimple, WipeoutTakesImageDefaultsFromAutocadFixture) {
    const RawGroups groups{
        {100, "AcDbEntity"}, {100, "AcDbWipeout"}, {11, "10"},  {21, "0"},  {31, "0"},
        {12, "0"},           {22, "20"},           {32, "0"},   {71, "1"},  {91, "2"},
        {14, "-0.5"},        {24, "-0.5"},         {14, "0.5"}, {24, "0.5"}};
    for (const Version version : kVersions) {
        WipeoutObject wipeout;
        ASSERT_EQ(fillFields(detail::describedFields(wipeout), groups, version, kNamesIn),
                  std::nullopt);
        const auto reread = writeAndRead(wipeout, version);
        ASSERT_TRUE(reread.ok()) << reread.error().message;
        const auto& image = reread.value();
        EXPECT_EQ(image.displayFlags, 7);
        EXPECT_TRUE(image.clipping);
        EXPECT_EQ(image.imageSize, (Point2{1, 1}));
        EXPECT_EQ(image.brightness, 50);
        EXPECT_EQ(image.contrast, 50);
        EXPECT_EQ(image.fade, 0);
        EXPECT_EQ(image.definition, (Handle{5, 0}));
        EXPECT_EQ(image.reactor, (Handle{3, 0}));
    }
}

HatchObject patternHatch() {
    HatchObject hatch;
    hatch.pattern = "ANSI31";
    hatch.associative = true;
    hatch.angle = core::degreesToRadians(30);
    hatch.scale = 2;
    hatch.pixelSize = 0.25;
    HatchLoop polyline;
    polyline.flags = 7;  // External polyline with a derived boundary.
    polyline.closed = true;
    polyline.hasBulges = true;
    polyline.elementCount = 3;
    polyline.vertices = {{{1, 1}, 0}, {{5, 5}, 0.5}, {{5, 1}, 0}};
    polyline.sourceCount = 2;
    polyline.sources = {{4, 0x35}, {4, 0x36}};
    hatch.loops.push_back(polyline);
    hatch.loopCount = 1;
    HatchPatternLine line;
    line.angle = core::degreesToRadians(75);
    line.base = {2, 4};
    line.offset = {-2, 3};
    line.dashes = {1, -3};
    line.dashCount = 2;
    hatch.lines.push_back(line);
    hatch.lineCount = 1;
    hatch.seeds = {{3, 2}};
    hatch.seedCount = 1;
    return hatch;
}

TEST(DwgRebuildSimple, PatternHatchTakesDisabledGradientDefaultsFromAutocadFixture) {
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        const auto groups = groupsOf(patternHatch(), version);
        ASSERT_EQ(std::ranges::count(groups, 450, &core::RawGroup::code), 0);
        HatchObject hatch;
        ASSERT_EQ(fillFields(detail::describedFields(hatch), groups, version, kNamesIn),
                  std::nullopt);
        const auto reread = writeAndRead(hatch, version);
        ASSERT_TRUE(reread.ok()) << reread.error().message;
        const auto& gradient = reread.value().gradient;
        EXPECT_EQ(gradient.enabled, 0);
        EXPECT_EQ(gradient.reserved, 0);
        EXPECT_EQ(gradient.singleColor, 0);
        EXPECT_EQ(gradient.stopCount, 0);
        EXPECT_DOUBLE_EQ(gradient.angle, 0);
        EXPECT_DOUBLE_EQ(gradient.shift, 0);
        EXPECT_DOUBLE_EQ(gradient.tint, 0);
        EXPECT_TRUE(gradient.stops.empty());
        EXPECT_TRUE(gradient.name.empty());
    }
}

TEST(DwgRebuildSimple, HatchRebuildsPatternAndBoundaryLists) {
    auto original = patternHatch();
    auto grown = original;
    auto& polyline = grown.loops.front();
    polyline.vertices.insert(polyline.vertices.begin(), {{2, 1}, 0.25});
    ++polyline.elementCount;
    polyline.sources.push_back({4, 0x37});
    ++polyline.sourceCount;
    HatchLoop edges;
    edges.flags = 1;
    HatchEdge arc;
    arc.kind = static_cast<std::uint8_t>(HatchEdge::Kind::Arc);
    arc.first = {8, 5};
    arc.radiusOrRatio = 3;
    arc.startAngle = core::degreesToRadians(-15);
    arc.endAngle = core::degreesToRadians(85);
    arc.counterClockwise = true;
    HatchEdge ellipse = arc;
    ellipse.kind = static_cast<std::uint8_t>(HatchEdge::Kind::Ellipse);
    ellipse.second = {2, 1};
    ellipse.radiusOrRatio = 0.5;
    ellipse.startAngle = core::degreesToRadians(170);
    ellipse.endAngle = core::degreesToRadians(350);
    edges.edges = {arc, ellipse};
    edges.elementCount = 2;
    grown.loops.push_back(edges);
    ++grown.loopCount;
    grown.angle = core::degreesToRadians(60);
    grown.pixelSize = 0.4;
    grown.scale = 3;
    auto line = grown.lines.front();
    line.angle = core::degreesToRadians(110);
    line.dashes.push_back(4);
    ++line.dashCount;
    grown.lines.push_back(line);
    ++grown.lineCount;
    grown.seeds.push_back({8, 5});
    ++grown.seedCount;
    auto empty = original;
    empty.loops.clear();
    empty.lines.clear();
    empty.seeds.clear();
    empty.loopCount = 0;
    empty.lineCount = 0;
    empty.seedCount = 0;
    expectUpdates<HatchObject>({original, grown, original, empty, grown});
}

TEST(DwgRebuildSimple, HatchSplineSeparatesFitPointsFromAssociativeHandles) {
    auto hatch = patternHatch();
    HatchEdge edge;
    edge.kind = static_cast<std::uint8_t>(HatchEdge::Kind::Spline);
    auto& spline = edge.spline;
    spline.degree = 2;
    spline.rational = true;
    spline.knotCount = 6;
    spline.knots = {0, 0, 0, 1, 1, 1};
    spline.controlCount = 3;
    spline.controls = {{{1, 2}, 1}, {{2, 4}, 0.5}, {{4, 3}, 1}};
    spline.fitCount = 2;
    spline.fits = {{1, 2}, {4, 3}};
    spline.startTangent = {1, 1};
    spline.endTangent = {1, -0.5};

    HatchLoop boundary;
    boundary.flags = 1;
    boundary.edges = {edge};
    boundary.elementCount = 1;
    boundary.sourceCount = 1;
    boundary.sources = {{4, 0x37}};
    hatch.loops.push_back(boundary);
    ++hatch.loopCount;

    auto withoutFits = hatch;
    auto& stripped = withoutFits.loops.back().edges.front().spline;
    stripped.fitCount = 0;
    stripped.fits.clear();
    expectUpdates<HatchObject>({hatch, withoutFits, hatch});
}

TEST(DwgRebuildSimple, HatchGradientColorsStayAtTheirStops) {
    HatchObject hatch;
    hatch.solid = true;
    hatch.pattern = "SOLID";
    hatch.gradient.enabled = 1;
    hatch.gradient.angle = 0.25;  // Gradient rotation already uses radians in DXF.
    hatch.gradient.shift = 1;
    hatch.gradient.tint = 0.4;
    hatch.gradient.name = "LINEAR";
    hatch.gradient.stops = {{0, {0, 0xC3000005, 0, {}, {}}}, {1, {0, 0xC2FFFF00, 0, {}, {}}}};
    hatch.gradient.stopCount = 2;
    auto grown = hatch;
    grown.gradient.singleColor = 1;
    grown.gradient.angle = 0.75;
    grown.gradient.stops.insert(grown.gradient.stops.begin() + 1,
                                {0.6, {6, 0xC2FF00FF, 0, u"Magenta", u"Book"}});
    ++grown.gradient.stopCount;
    auto empty = hatch;
    empty.gradient = {};
    expectUpdates<HatchObject>({hatch, grown, hatch, empty, patternHatch()});
}

}  // namespace
}  // namespace tg::io::dwg
