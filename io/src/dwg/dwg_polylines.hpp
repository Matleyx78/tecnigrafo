// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Field references: ACadSharp 4ef6c6a, DwgObjectReader.cs (POLYLINE and VERTEX).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Field references: LibreDWG 0.15 (a8f182c), src/dwg.spec (POLYLINE and VERTEX).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

#include "dwg_inserts.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tg::io::dwg {

struct PolylineEntity {
    CommonEntity common;
    EntitySequence vertices;
};

struct Polyline2dEntity : PolylineEntity {
    std::int16_t flags{};
    std::int16_t curveType{};
    double startWidth{};
    double endWidth{};
    double thickness{};
    double elevation{};
    Point3 normal{0, 0, 1};
};

struct Polyline3dEntity : PolylineEntity {
    std::uint8_t splineFlags{};
    std::uint8_t closureFlags{};
};

struct PolyfaceEntity : PolylineEntity {
    std::int16_t vertexCount{};
    std::int16_t faceCount{};
};

struct PolygonMeshEntity : PolylineEntity {
    std::int16_t flags{};
    std::int16_t curveType{};
    std::int16_t mCount{};
    std::int16_t nCount{};
    std::int16_t mDensity{};
    std::int16_t nDensity{};
};

struct Vertex2dEntity {
    CommonEntity common;
    std::uint8_t flags{};
    Point3 position{};
    // Negative start width encodes both widths and leaves out the second field.
    double startWidth{};
    double endWidth{};
    double bulge{};
    std::int32_t id{};
    double tangent{};
};

struct SpatialVertex {
    CommonEntity common;
    std::uint8_t flags{};
    Point3 position{};
};

struct Vertex3dEntity : SpatialVertex {};

struct MeshVertexEntity : SpatialVertex {};

struct PolyfaceVertexEntity : SpatialVertex {};

struct FaceVertexEntity {
    CommonEntity common;
    std::array<std::int16_t, 4> indices{};
};

[[nodiscard]] std::vector<std::uint64_t> ownedObjects(const PolylineEntity& polyline);
[[nodiscard]] PolylineWidths polylineWidths(const Polyline2dEntity& polyline);

namespace detail {

template <class Io>
void polylineStart(Io& io, PolylineEntity& polyline, const char* subclass) {
    describe(io, polyline.common);
    io.subclass(subclass);
    io.dxfOnly(66, 1);
    io.dxfOnly(10, 0.0);
    io.dxfOnly(20, 0.0);
}

template <class Io>
void polylineEnd(Io& io, PolylineEntity& polyline) {
    io.bl(polyline.vertices.count, kNoDxf);
    describeSequenceHandles(io, polyline.vertices);
}

template <class Io>
void spatialVertex(Io& io, SpatialVertex& vertex, const char* subclass) {
    describe(io, vertex.common);
    io.subclass("AcDbVertex");
    io.subclass(subclass);
    io.rc(vertex.flags, kNoDxf);
    io.bd3(vertex.position, 10);
    io.dxfOnly(70, vertex.flags);
}

}  // namespace detail

template <class Io>
void describe(Io& io, Polyline2dEntity& polyline) {
    detail::polylineStart(io, polyline, "AcDb2dPolyline");
    io.bs(polyline.flags, kNoDxf);
    io.bs(polyline.curveType, kNoDxf);
    io.bd(polyline.startWidth, kNoDxf);
    io.bd(polyline.endWidth, kNoDxf);
    io.bt(polyline.thickness, kNoDxf);
    io.bd(polyline.elevation, 30);
    io.onlyIf(polyline.thickness != 0.0);
    io.dxfOnly(39, polyline.thickness);
    io.onlyIf(polyline.flags != 0);
    io.dxfOnly(70, polyline.flags);
    io.onlyIf(polyline.startWidth != 0.0);
    io.dxfOnly(40, polyline.startWidth);
    io.onlyIf(polyline.endWidth != 0.0);
    io.dxfOnly(41, polyline.endWidth);
    io.onlyIf(polyline.curveType != 0);
    io.dxfOnly(75, polyline.curveType);
    detail::simpleExtrusion(io, polyline.normal);
    detail::polylineEnd(io, polyline);
}

template <class Io>
void describe(Io& io, Polyline3dEntity& polyline) {
    detail::polylineStart(io, polyline, "AcDb3dPolyline");
    io.dxfOnly(30, 0.0);
    io.rc(polyline.splineFlags, kNoDxf);
    io.rc(polyline.closureFlags, kNoDxf);
    constexpr int kQuadraticSpline = 1;
    constexpr int kCubicSpline = 2;
    constexpr int kSplineFit = 4;
    constexpr int kPolyline3d = 8;
    constexpr int kClosed = 1;
    const bool quadratic = (polyline.splineFlags & kQuadraticSpline) != 0;
    const bool cubic = (polyline.splineFlags & kCubicSpline) != 0;
    const bool splined = quadratic || cubic;
    io.dxfOnly(70, kPolyline3d | (splined ? kSplineFit : 0) | (polyline.closureFlags & kClosed));
    constexpr int kQuadraticType = 5;
    constexpr int kCubicType = 6;
    io.onlyIf(splined);
    io.dxfOnly(75, quadratic ? kQuadraticType : kCubicType);
    detail::polylineEnd(io, polyline);
}

template <class Io>
void describe(Io& io, PolyfaceEntity& polyline) {
    detail::polylineStart(io, polyline, "AcDbPolyFaceMesh");
    io.dxfOnly(30, 0.0);
    constexpr int kPolyface = 64;
    io.dxfOnly(70, kPolyface);
    io.bs(polyline.vertexCount, 71);
    io.bs(polyline.faceCount, 72);
    detail::polylineEnd(io, polyline);
}

template <class Io>
void describe(Io& io, PolygonMeshEntity& polyline) {
    detail::polylineStart(io, polyline, "AcDbPolygonMesh");
    io.dxfOnly(30, 0.0);
    io.bs(polyline.flags, kNoDxf);
    io.bs(polyline.curveType, kNoDxf);
    constexpr int kPolygonMesh = 16;
    io.dxfOnly(70, polyline.flags | kPolygonMesh);
    io.bs(polyline.mCount, 71);
    io.bs(polyline.nCount, 72);
    io.onlyIf(polyline.mDensity != 0);
    io.bs(polyline.mDensity, 73);
    io.onlyIf(polyline.nDensity != 0);
    io.bs(polyline.nDensity, 74);
    io.onlyIf(polyline.curveType != 0);
    io.dxfOnly(75, polyline.curveType);
    detail::polylineEnd(io, polyline);
}

template <class Io>
void describe(Io& io, Vertex2dEntity& vertex) {
    describe(io, vertex.common);
    io.subclass("AcDbVertex");
    io.subclass("AcDb2dVertex");
    io.rc(vertex.flags, kNoDxf);
    io.bd3(vertex.position, 10);
    io.bd(vertex.startWidth, kNoDxf);
    if (vertex.startWidth >= 0.0) {
        io.bd(vertex.endWidth, kNoDxf);
    }
    if constexpr (std::same_as<Io, GroupsOut>) {
        const bool sharedWidth = vertex.startWidth < 0.0;
        const double startWidth = sharedWidth ? -vertex.startWidth : vertex.startWidth;
        const double endWidth = sharedWidth ? startWidth : vertex.endWidth;
        const auto parent = io.polylineWidths(vertex.common.object.owner.value);
        io.onlyIf(!parent || startWidth != parent->start);
        io.dxfOnly(40, startWidth);
        io.onlyIf(!parent || endWidth != parent->end);
        io.dxfOnly(41, endWidth);
    }
    io.onlyIf(vertex.bulge != 0.0);
    io.bd(vertex.bulge, 42);
    io.onlyIf(vertex.flags != 0);
    io.dxfOnly(70, vertex.flags);
    io.bl(vertex.id, kNoDxf);
    io.bd(vertex.tangent, kNoDxf);
    constexpr int kHasTangent = 2;
    io.onlyIf((vertex.flags & kHasTangent) != 0 || vertex.tangent != 0.0);
    io.dxfOnly(50, [&] { return detail::angleInDegrees(vertex.tangent); });
    io.onlyIf(vertex.id != 0);
    io.dxfOnly(91, vertex.id);
}

template <class Io>
void describe(Io& io, Vertex3dEntity& vertex) {
    detail::spatialVertex(io, vertex, "AcDb3dPolylineVertex");
}

template <class Io>
void describe(Io& io, MeshVertexEntity& vertex) {
    detail::spatialVertex(io, vertex, "AcDbPolygonMeshVertex");
}

template <class Io>
void describe(Io& io, PolyfaceVertexEntity& vertex) {
    detail::spatialVertex(io, vertex, "AcDbPolyFaceMeshVertex");
}

template <class Io>
void describe(Io& io, FaceVertexEntity& vertex) {
    describe(io, vertex.common);
    io.subclass("AcDbFaceRecord");
    io.dxfOnly(10, 0.0);
    io.dxfOnly(20, 0.0);
    io.dxfOnly(30, 0.0);
    constexpr int kFace = 128;
    io.dxfOnly(70, kFace);
    for (std::size_t i = 0; i < vertex.indices.size(); ++i) {
        io.onlyIf(i + 1 != vertex.indices.size() || vertex.indices[i] != 0);
        io.bs(vertex.indices[i], static_cast<Dxf>(71 + i));
    }
}

}  // namespace tg::io::dwg
