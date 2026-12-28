// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_entities_simple.hpp"

#include "dwg/dwg_io.hpp"
#include "dwg_build.hpp"
#include "dxf_entities.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>

namespace tg::io::dwg {
namespace {

using core::RawGroups;

template <class Entity>
void expectTwin(Entity entity, std::uint64_t handle, const RawGroups& twin) {
    entity.common.object.handle = {0, handle};
    entity.common.layer = {5, 0x10};
    GroupsContext context;
    context.modelSpace = 0x70;
    context.nameOf = [](std::uint64_t nameHandle) -> std::optional<std::string> {
        return nameHandle == 0x10 ? std::optional<std::string>{"TEST"} : std::nullopt;
    };
    for (const auto version : {Version::AC1024, Version::AC1027, Version::AC1032}) {
        SCOPED_TRACE(static_cast<int>(version));
        const auto written = testing::objectOf(handle, 0, entity, version);
        const ObjectBits bits{{written.data.bytes(), 0, written.data.position()},
                              {written.strings.bytes(), 0, written.strings.position()},
                              {written.handles.bytes(), 0, written.handles.position()}};
        BitReader data{written.data.bytes(), 0, written.data.position()};
        BitReader strings{written.strings.bytes(), 0, written.strings.position()};
        BitReader handles{written.handles.bytes(), 0, written.handles.position()};
        const auto decoded = decodeObject<Entity>(version, handle, data, strings, handles);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        EXPECT_EQ(decoded.value(), entity);
        EXPECT_EQ(data.remaining() + strings.remaining() + handles.remaining(), 0U);
        EXPECT_EQ(recodeObject(decoded.value(), version, handle, bits), std::nullopt);
        const auto groups = objectGroups(decoded.value(), version, context);
        EXPECT_EQ(groups.unreadableName, std::nullopt);
        const RawGroups prefix{
            {5, handleText(handle)}, {330, "70"}, {100, "AcDbEntity"}, {8, "TEST"}};
        ASSERT_GE(groups.groups.size(), prefix.size());
        EXPECT_EQ(RawGroups(groups.groups.begin(), groups.groups.begin() + 4), prefix);
        const RawGroups geometry(groups.groups.begin() + 4, groups.groups.end());
        ASSERT_EQ(geometry.size(), twin.size());
        for (std::size_t i = 0; i < twin.size(); ++i) {
            EXPECT_EQ(geometry[i].code, twin[i].code);
            const auto number = parseNumber(twin[i].value);
            if (number) {
                EXPECT_NEAR(parseNumber(geometry[i].value).value_or(1e100), *number, 1e-9);
            } else {
                EXPECT_EQ(geometry[i].value, twin[i].value);
            }
        }
    }
}

TEST(DwgSimpleEntities, LineKeepsBothElevationsAndDxfCoordinateOrder) {
    // dwg-quote-z, LINE 8E and LINE 8F.
    LineEntity line;
    line.zeroZ = false;
    line.start = {7.4, 6.1, 12.6};
    line.end = {33.9, 9.8, 12.6};
    expectTwin(line, 0x8E,
               {{100, "AcDbLine"},
                {10, "7.4"},
                {20, "6.1"},
                {30, "12.6"},
                {11, "33.9"},
                {21, "9.8"},
                {31, "12.6"}});
    line.start = {8.199999999999999, 18.7, -4.299999999999998};
    line.end = {29.5, 27.4, 17.9};
    expectTwin(line, 0x8F,
               {{100, "AcDbLine"},
                {10, "8.199999999999999"},
                {20, "18.7"},
                {30, "-4.299999999999998"},
                {11, "29.5"},
                {21, "27.4"},
                {31, "17.9"}});
    // dwg-entita-base, LINE 93, with implicit zero Zs.
    line.zeroZ = true;
    line.start = {12.7, 8.3, 0.0};
    line.end = {57.9, 21.4, 0.0};
    expectTwin(line, 0x93,
               {{100, "AcDbLine"},
                {10, "12.7"},
                {20, "8.3"},
                {30, "0.0"},
                {11, "57.9"},
                {21, "21.4"},
                {31, "0.0"}});
}

TEST(DwgSimpleEntities, CircleThicknessAndMirroredArc) {
    CircleEntity circle;  // dwg-quote-z, CIRCLE 92.
    circle.center = {74.1, 15.8, 0.0};
    circle.radius = 5.2;
    circle.thickness = 13.7;
    expectTwin(
        circle, 0x92,
        {{100, "AcDbCircle"}, {39, "13.7"}, {10, "74.1"}, {20, "15.8"}, {30, "0.0"}, {40, "5.2"}});

    ArcEntity arc;  // dwg-specchiati, ARC 9A.
    arc.center = {63.2, 121.4, 0.0};
    arc.radius = 9.441398201537731;
    arc.normal = {1e-16, 0, -1};
    arc.startAngle = 28.46516214265484 * (std::numbers::pi / 180.0);
    arc.endAngle = 125.4651621426548 * (std::numbers::pi / 180.0);
    expectTwin(arc, 0x9A,
               {{100, "AcDbCircle"},
                {10, "63.2"},
                {20, "121.4"},
                {30, "0.0"},
                {40, "9.441398201537731"},
                {210, "0.0000000000000001"},
                {220, "0.0"},
                {230, "-1.0"},
                {100, "AcDbArc"},
                {50, "28.46516214265484"},
                {51, "125.4651621426548"}});
}

TEST(DwgSimpleEntities, PointFaceAndConstructionLines) {
    // dwg-non-gestiti, POINT 8D, XLINE 8E, RAY 90 and 3DFACE 91.
    PointEntity point;
    point.point = {12.3, 10.4, 2.7};
    expectTwin(point, 0x8D, {{100, "AcDbPoint"}, {10, "12.3"}, {20, "10.4"}, {30, "2.7"}});

    XlineEntity xline;
    xline.point = {30.1, 10.2, 0};
    xline.direction = {0.8147908411997645, 0.5797550216229094, 0};
    expectTwin(xline, 0x8E,
               {{100, "AcDbXline"},
                {10, "30.1"},
                {20, "10.2"},
                {30, "0.0"},
                {11, "0.8147908411997645"},
                {21, "0.5797550216229094"},
                {31, "0.0"}});

    RayEntity ray;
    ray.point = {60.4, 10.6, 0};
    ray.direction = {0.932004671541296, 0.3624462611549484, 0};
    expectTwin(ray, 0x90,
               {{100, "AcDbRay"},
                {10, "60.4"},
                {20, "10.6"},
                {30, "0.0"},
                {11, "0.932004671541296"},
                {21, "0.3624462611549484"},
                {31, "0.0"}});

    FaceEntity face;
    face.noFlags = false;
    face.zeroZ = false;
    face.corners = {
        {{100.2, 10.3, 1.5}, {130.4, 11.2, 2.5}, {128.6, 35.7, 6.5}, {101.4, 33.9, 4.5}}};
    face.invisibleEdges = 4;
    expectTwin(face, 0x91,
               {{100, "AcDbFace"},
                {10, "100.2"},
                {20, "10.3"},
                {30, "1.5"},
                {11, "130.4"},
                {21, "11.2"},
                {31, "2.5"},
                {12, "128.6"},
                {22, "35.7"},
                {32, "6.5"},
                {13, "101.4"},
                {23, "33.9"},
                {33, "4.5"},
                {70, "4"}});
}

TEST(DwgSimpleEntities, SolidUsesElevationForEachCorner) {
    SolidEntity solid;  // dwg-solid, SOLID 94.
    solid.thickness = 6.349999999999998;
    solid.elevation = 4.15;
    solid.corners = {
        {{142.3, 62.6}, {183.7, 63.39999999999999}, {143.8, 92.9}, {181.6, 91.69999999999999}}};
    expectTwin(solid, 0x94,
               {{100, "AcDbTrace"},
                {10, "142.3"},
                {20, "62.6"},
                {30, "4.15"},
                {11, "183.7"},
                {21, "63.39999999999999"},
                {31, "4.15"},
                {12, "143.8"},
                {22, "92.9"},
                {32, "4.15"},
                {13, "181.6"},
                {23, "91.69999999999999"},
                {33, "4.15"},
                {39, "6.349999999999998"}});
}

TEST(DwgSimpleEntities, PolylineInterleavesSeparateArraysByVertex) {
    LwPolylineEntity polyline;  // dwg-entita-base, LWPOLYLINE 9A.
    polyline.flags = LwPolylineEntity::kBulges | LwPolylineEntity::kWidths;
    polyline.vertexCount = 4;
    polyline.bulgeCount = 4;
    polyline.widthCount = 4;
    polyline.vertices = {{12.4, 71.29999999999999},
                         {38.7, 71.29999999999999},
                         {55.2, 79.40000000000002},
                         {71.6, 88.3}};
    polyline.widths = {{0.6, 1.9}, {1.9, 1.9}, {1.1, 0.4}, {0.4, 0.4}};
    polyline.bulges = {0, -0.6808757648995099, 0, 0};
    RawGroups twin{{100, "AcDbPolyline"},
                   {90, "4"},
                   {70, "0"},
                   {10, "12.4"},
                   {20, "71.29999999999999"},
                   {40, "0.6"},
                   {41, "1.9"},
                   {10, "38.7"},
                   {20, "71.29999999999999"},
                   {40, "1.9"},
                   {41, "1.9"},
                   {42, "-0.6808757648995099"},
                   {10, "55.2"},
                   {20, "79.40000000000002"},
                   {40, "1.1"},
                   {41, "0.4"},
                   {10, "71.6"},
                   {20, "88.3"},
                   {40, "0.4"},
                   {41, "0.4"}};
    expectTwin(polyline, 0x9A, twin);
    // Exercise the optional vertex ID array on the same vertices.
    polyline.flags |= LwPolylineEntity::kVertexIds;
    polyline.idCount = 4;
    polyline.ids = {11, 12, 13, 14};
    twin.insert(twin.end(), {91, "14"});
    twin.insert(twin.begin() + 16, {91, "13"});
    twin.insert(twin.begin() + 12, {91, "12"});
    twin.insert(twin.begin() + 7, {91, "11"});
    expectTwin(polyline, 0x9A, twin);
}

TEST(DwgSimpleEntities, EllipseKeepsWcsVectorsAndRadianParameters) {
    EllipseEntity ellipse;  // dwg-ellissi, ELLIPSE A7 inside a block.
    ellipse.center = {3.400000000000001, 6.700000000000017, 0};
    ellipse.majorAxis = {11.7, 6.5, 0};
    ellipse.ratio = 0.3100643329832805;
    ellipse.end = 6.283185307179585;
    const RawGroups twin{{100, "AcDbEllipse"},
                         {10, "3.400000000000001"},
                         {20, "6.700000000000017"},
                         {30, "0.0"},
                         {11, "11.7"},
                         {21, "6.5"},
                         {31, "0.0"},
                         {210, "0.0"},
                         {220, "0.0"},
                         {230, "1.0"},
                         {40, "0.3100643329832805"},
                         {41, "0.0"},
                         {42, "6.283185307179585"}};
    expectTwin(ellipse, 0xA7, twin);
    // dwg-ellissi, ELLIPSE 9A: the twin has a unit normal.
    ellipse.center = {131.7, 18.2, 0};
    ellipse.majorAxis = {20.60000000000003, 9.699999999999999, 0};
    ellipse.normal = {0, 0, 1.0000000000000002};
    ellipse.ratio = 0.3711105233511978;
    expectTwin(ellipse, 0x9A,
               {{100, "AcDbEllipse"},
                {10, "131.7"},
                {20, "18.2"},
                {30, "0.0"},
                {11, "20.60000000000003"},
                {21, "9.699999999999999"},
                {31, "0.0"},
                {210, "0.0"},
                {220, "0.0"},
                {230, "1.0"},
                {40, "0.3711105233511978"},
                {41, "0.0"},
                {42, "6.283185307179585"}});
    // dwg-ellissi, ELLIPSE A2, a partial ellipse with normal -Z.
    ellipse.normal = {0, 0, -1};
    ellipse.center = {156.6, 71.55, 0};
    ellipse.majorAxis = {-14.70000000000001, 6.749999999999999, 0};
    ellipse.ratio = 0.3338345759814769;
    ellipse.start = 1.409390720473906;
    ellipse.end = 4.597942818449976;
    expectTwin(ellipse, 0xA2,
               {{100, "AcDbEllipse"},
                {10, "156.6"},
                {20, "71.55"},
                {30, "0.0"},
                {11, "-14.70000000000001"},
                {21, "6.749999999999999"},
                {31, "0.0"},
                {210, "0.0"},
                {220, "0.0"},
                {230, "-1.0"},
                {40, "0.3338345759814769"},
                {41, "1.409390720473906"},
                {42, "4.597942818449976"}});
}

}  // namespace
}  // namespace tg::io::dwg
