// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Field references: ACadSharp 4ef6c6a, DwgObjectReader.cs (POLYLINE and VERTEX).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Field references: LibreDWG 0.15 (a8f182c), src/dwg.spec (POLYLINE and VERTEX).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

#include "../dxf_entities.hpp"
#include "../dxf_entity_common.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_inserts.hpp"
#include "tg/core/layer.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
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
    static constexpr int kQuadraticSpline = 1;  ///< of splineFlags
    static constexpr int kCubicSpline = 2;
    static constexpr int kClosed = 1;  ///< of closureFlags, and of group 70
    static constexpr int kQuadraticType = 5;
    static constexpr int kCubicType = 6;

    std::uint8_t splineFlags{};
    std::uint8_t closureFlags{};

    [[nodiscard]] bool splined() const {
        return (splineFlags & (kQuadraticSpline | kCubicSpline)) != 0;
    }

    /// Group 70: the kind, the closure and the spline.
    [[nodiscard]] int flags70() const {
        constexpr int kSplineFit = 4;
        constexpr int kPolyline3d = 8;
        return kPolyline3d | (splined() ? kSplineFit : 0) | (closureFlags & kClosed);
    }

    /// Group 75: the type of the spline, 0 without one.
    [[nodiscard]] int curveType() const {
        if (!splined()) {
            return 0;
        }
        return (splineFlags & kQuadraticSpline) != 0 ? kQuadraticType : kCubicType;
    }
};

struct PolyfaceEntity : PolylineEntity {
    std::int16_t vertexCount{};
    std::int16_t faceCount{};
};

struct PolygonMeshEntity : PolylineEntity {
    static constexpr int kPolygonMesh = 16;  ///< of group 70

    /// Group 70. AutoCAD writes the 16 in the bits too: in a new mesh the DXF
    /// cannot tell, since it always has it (the POLYLINE A8 of
    /// dwg-polilinee-reti has nothing else).
    std::int16_t flags{kPolygonMesh};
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

    /// The widths that the DXF gives, if they are not those of the POLYLINE.
    [[nodiscard]] PolylineWidths widths() const {
        return startWidth < 0.0 ? PolylineWidths{-startWidth, -startWidth}
                                : PolylineWidths{startWidth, endWidth};
    }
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
    io.dxfOnly(70, polyline.flags70());
    io.onlyIf(polyline.splined());
    io.dxfOnly(75, polyline.curveType());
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
    io.dxfOnly(70, polyline.flags | PolygonMeshEntity::kPolygonMesh);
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
        const PolylineWidths widths = vertex.widths();
        const auto parent = io.polylineWidths(vertex.common.object.owner.value);
        io.onlyIf(!parent || widths.start != parent->start);
        io.dxfOnly(40, widths.start);
        io.onlyIf(!parent || widths.end != parent->end);
        io.dxfOnly(41, widths.end);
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

// What GroupsIn cannot match (dwg_groups_in.hpp).
//
// The fields that only the DWG has keep, in a new object, the defaults of the
// types above and of CommonEntity: they are those of every POLYLINE and VERTEX
// of dwg-polilinee and dwg-polilinee-reti (2010, 2013 and 2018), as the test
// that fills new objects with their groups proves. The only one that depends on
// the version is the material ByLayer of the vertices and the faces of a
// polyface (setNewMaterial()).

namespace detail::polylines {

inline constexpr Dxf kFlags = 70;
inline constexpr Dxf kCurveType = 75;
inline constexpr Dxf kStartWidth = 40;
inline constexpr Dxf kEndWidth = 41;

/// The kinds of a POLYLINE: each one is a type of the DWG.
enum class Kind : std::uint8_t { Flat, Spatial, Mesh, Polyface };

/// The kinds of a VERTEX.
enum class VertexKind : std::uint8_t { Flat, Spatial, Mesh, Polyface, Face };

/// Group 70, which chooses the type; 0 without it or with a wrong value, which
/// fromGroups() refuses.
[[nodiscard]] inline long long flagsOf(const core::RawGroups& groups) {
    const auto flags = std::ranges::find(groups, kFlags, &core::RawGroup::code);
    return flags == groups.end() ? 0 : dxf_groups::parseInteger(trimDxf(flags->value)).value_or(0);
}

[[nodiscard]] inline Kind kindOf(const core::RawGroups& groups) {
    constexpr long long kSpatial = 8;
    constexpr long long kMesh = 16;
    constexpr long long kPolyface = 64;
    const long long flags = flagsOf(groups);
    if ((flags & kPolyface) != 0) {
        return Kind::Polyface;
    }
    if ((flags & kMesh) != 0) {
        return Kind::Mesh;
    }
    return (flags & kSpatial) != 0 ? Kind::Spatial : Kind::Flat;
}

/// A vertex of a polyface mesh has the bit of a mesh too, a face has not.
[[nodiscard]] inline VertexKind vertexKindOf(const core::RawGroups& groups) {
    constexpr long long kSpatial = 32;
    constexpr long long kMesh = 64;
    constexpr long long kPolyface = 128;
    const long long flags = flagsOf(groups);
    if ((flags & kPolyface) != 0) {
        return (flags & kMesh) != 0 ? VertexKind::Polyface : VertexKind::Face;
    }
    if ((flags & kMesh) != 0) {
        return VertexKind::Mesh;
    }
    return (flags & kSpatial) != 0 ? VertexKind::Spatial : VertexKind::Flat;
}

/// The value of an integer group, 0 without it.
template <std::integral Integer>
[[nodiscard]] Integer integerOf(GroupsReader& groups, Dxf code, std::string_view subclass) {
    const core::RawGroup* const group = groups.first(code, subclass);
    return group == nullptr
               ? Integer{}
               : static_cast<Integer>(groups.integer(*group, std::numeric_limits<Integer>::min(),
                                                     std::numeric_limits<Integer>::max()));
}

/// The width of a group, `missing` without it.
[[nodiscard]] inline double widthOf(GroupsReader& groups, const core::RawGroup* group,
                                    double missing) {
    const double width = group == nullptr ? missing : groups.real(*group);
    if (width < 0.0) {  // in the bits of a vertex the sign says something else
        groups.fail("a width is negative");
    }
    return width;
}

/// Sets a field whose group is computed; a zero keeps its sign.
inline void setReal(double& field, double value) {
    if (field != value) {
        field = value;
    }
}

inline void cannotKeep(GroupsReader& groups, Dxf code, int value) {
    groups.fail("the value \"" + std::to_string(value) + "\" of group " + std::to_string(code) +
                " cannot be kept");
}

/// The groups of another object of the drawing, or nullptr.
[[nodiscard]] inline const core::RawGroups* objectOf(const GroupsReader& groups,
                                                     std::uint64_t handle) {
    const auto& groupsOf = groups.context().groupsOf;
    return groupsOf && handle != 0 ? groupsOf(handle) : nullptr;
}

/// The handle of a group of another object, 0 without it.
[[nodiscard]] inline std::uint64_t handleIn(const core::RawGroup* group) {
    return group == nullptr ? 0 : parseHandle(group->value).value_or(0);
}

/// The owner of another object, 0 without it.
[[nodiscard]] inline std::uint64_t ownerOf(const GroupsReader& groups, std::uint64_t handle) {
    const core::RawGroups* const object = objectOf(groups, handle);
    if (object == nullptr) {
        return 0;
    }
    const GroupsReader reader{*object, groups.version(), groups.context()};
    return handleIn(reader.firstBeforeSubclasses(330));
}

/// The object that a dictionary has with this name, 0 without it.
[[nodiscard]] inline std::uint64_t entryOf(const GroupsReader& groups, std::uint64_t dictionary,
                                           std::string_view name) {
    constexpr Dxf kEntryName = 3;
    const core::RawGroups* const entries = objectOf(groups, dictionary);
    if (entries == nullptr) {
        return 0;
    }
    for (std::size_t index = 0; index + 1 < entries->size(); ++index) {
        const core::RawGroup& entry = (*entries)[index];
        if (entry.code == kEntryName && core::sameTableName(trimDxf(entry.value), name)) {
            return handleIn(&(*entries)[index + 1]);  // 350 or 360
        }
    }
    return 0;
}

/// The handle in a group of the record `name` of a table, 0 without it.
[[nodiscard]] inline std::uint64_t handleInRecord(const GroupsReader& groups,
                                                  std::string_view table, std::string_view name,
                                                  Dxf code) {
    const auto& handleOf = groups.context().handleOf;
    const core::RawGroups* const record =
        objectOf(groups, handleOf ? handleOf(table, name).value_or(0) : 0);
    if (record == nullptr) {
        return 0;
    }
    const GroupsReader reader{*record, groups.version(), groups.context()};
    return handleIn(reader.first(code));
}

/// The MATERIAL named ByLayer, 0 if the drawing does not have it. The context
/// gives by name only the records of the tables, so the root dictionary, which
/// has ACAD_MATERIAL, is found from an object that a record names and that is in
/// a dictionary of the root: the LAYOUT of the model space, or the material or
/// the plot style of the layer 0. The model space of a DXF can be without its
/// LAYOUT, also after completeDrawing(), which does complete the layers.
[[nodiscard]] inline std::uint64_t byLayerMaterial(const GroupsReader& groups) {
    constexpr Dxf kLayout = 340;
    constexpr Dxf kLayerMaterial = 347;
    constexpr Dxf kPlotStyle = 390;
    for (const std::uint64_t object :
         {handleInRecord(groups, "BLOCK_RECORD", "*Model_Space", kLayout),
          handleInRecord(groups, "LAYER", "0", kLayerMaterial),
          handleInRecord(groups, "LAYER", "0", kPlotStyle)}) {
        const std::uint64_t root = ownerOf(groups, ownerOf(groups, object));
        const std::uint64_t material =
            entryOf(groups, entryOf(groups, root, "ACAD_MATERIAL"), "ByLayer");
        if (groups.isByLayerMaterial(material)) {
            return material;
        }
    }
    return 0;
}

/// The material of a new vertex or face of a polyface whose groups have none:
/// it is ByLayer, which AutoCAD writes in 2010 as a handle and since 2013 as a
/// flag (all those of dwg-polilinee-reti-2010, -2013 and -2018). An object that
/// comes from a DWG has its handle already, and keeps the form of its bits; in
/// a drawing without that MATERIAL the flag stays, which says the same.
inline void setNewMaterial(CommonEntity& entity, const GroupsReader& groups) {
    constexpr Dxf kMaterial = 347;
    if (groups.version() != Version::AC1024 || entity.object.handle.value != 0 ||
        entity.materialFlags != CommonEntity::kByLayer) {
        return;
    }
    if (const std::uint64_t material = byLayerMaterial(groups); material != 0) {
        entity.materialFlags = CommonEntity::kWithHandle;
        entity.material = {handleCode(kMaterial), material};
    }
}

/// The vertices and the SEQEND are not in the groups of the POLYLINE: whoever
/// writes the drawing gives them, before the groups.
inline void countVertices(PolylineEntity& polyline, GroupsReader& groups) {
    if (polyline.vertices.end.value == 0) {
        groups.fail("its vertices and their SEQEND are not known");
    }
    polyline.vertices.count = static_cast<std::int32_t>(polyline.vertices.members.size());
}

/// The widths of the POLYLINE of a vertex; std::nullopt if the drawing does
/// not have it.
[[nodiscard]] inline std::optional<PolylineWidths> parentWidths(const Vertex2dEntity& vertex,
                                                                GroupsReader& groups) {
    const core::RawGroup* const owner = groups.firstBeforeSubclasses(330);
    const std::uint64_t handle =
        owner == nullptr ? vertex.common.object.owner.value : groups.handle(*owner);
    const core::RawGroups* const parent = objectOf(groups, handle);
    if (parent == nullptr || parent->empty() || parent->front().value != "POLYLINE") {
        return std::nullopt;
    }
    const auto width = [&](Dxf code) {
        const auto found = std::ranges::find(*parent, code, &core::RawGroup::code);
        return widthOf(groups, found == parent->end() ? nullptr : &*found, 0.0);
    };
    return PolylineWidths{width(kStartWidth), width(kEndWidth)};
}

/// The DXF leaves out each width that is the one of the POLYLINE.
inline void setWidths(Vertex2dEntity& vertex, GroupsReader& groups, std::string_view subclass) {
    const core::RawGroup* const start = groups.first(kStartWidth, subclass);
    const core::RawGroup* const end = groups.first(kEndWidth, subclass);
    PolylineWidths missing;
    if (start == nullptr || end == nullptr) {
        const auto parent = parentWidths(vertex, groups);
        if (!parent) {
            groups.fail("its widths are those of its POLYLINE, which is not known");
            return;
        }
        missing = *parent;
    }
    const PolylineWidths wanted{widthOf(groups, start, missing.start),
                                widthOf(groups, end, missing.end)};
    const PolylineWidths current = vertex.widths();
    if (wanted.start == current.start && wanted.end == current.end) {
        return;
    }
    // Two equal widths are one negative number, as in every such vertex of
    // dwg-polilinee; the vertices there with two widths have two different ones.
    const bool shared = wanted.start == wanted.end && wanted.start != 0.0;
    vertex.startWidth = shared ? -wanted.start : wanted.start;
    vertex.endWidth = shared ? 0.0 : wanted.end;
}

}  // namespace detail::polylines

[[nodiscard]] inline bool isTypeOf(const Polyline2dEntity* /*type*/,
                                   const core::RawGroups& groups) {
    return detail::polylines::kindOf(groups) == detail::polylines::Kind::Flat;
}

[[nodiscard]] inline bool isTypeOf(const Polyline3dEntity* /*type*/,
                                   const core::RawGroups& groups) {
    return detail::polylines::kindOf(groups) == detail::polylines::Kind::Spatial;
}

[[nodiscard]] inline bool isTypeOf(const PolygonMeshEntity* /*type*/,
                                   const core::RawGroups& groups) {
    return detail::polylines::kindOf(groups) == detail::polylines::Kind::Mesh;
}

[[nodiscard]] inline bool isTypeOf(const PolyfaceEntity* /*type*/, const core::RawGroups& groups) {
    return detail::polylines::kindOf(groups) == detail::polylines::Kind::Polyface;
}

[[nodiscard]] inline bool isTypeOf(const Vertex2dEntity* /*type*/, const core::RawGroups& groups) {
    return detail::polylines::vertexKindOf(groups) == detail::polylines::VertexKind::Flat;
}

[[nodiscard]] inline bool isTypeOf(const Vertex3dEntity* /*type*/, const core::RawGroups& groups) {
    return detail::polylines::vertexKindOf(groups) == detail::polylines::VertexKind::Spatial;
}

[[nodiscard]] inline bool isTypeOf(const MeshVertexEntity* /*type*/,
                                   const core::RawGroups& groups) {
    return detail::polylines::vertexKindOf(groups) == detail::polylines::VertexKind::Mesh;
}

[[nodiscard]] inline bool isTypeOf(const PolyfaceVertexEntity* /*type*/,
                                   const core::RawGroups& groups) {
    return detail::polylines::vertexKindOf(groups) == detail::polylines::VertexKind::Polyface;
}

[[nodiscard]] inline bool isTypeOf(const FaceVertexEntity* /*type*/,
                                   const core::RawGroups& groups) {
    return detail::polylines::vertexKindOf(groups) == detail::polylines::VertexKind::Face;
}

inline void fromGroups(Polyline2dEntity& polyline, GroupsReader& groups) {
    namespace in = detail::polylines;
    constexpr std::string_view kSubclass = "AcDb2dPolyline";
    constexpr Dxf kThickness = 39;
    in::countVertices(polyline, groups);
    polyline.flags = in::integerOf<std::int16_t>(groups, in::kFlags, kSubclass);
    polyline.curveType = in::integerOf<std::int16_t>(groups, in::kCurveType, kSubclass);
    in::setReal(polyline.startWidth,
                in::widthOf(groups, groups.first(in::kStartWidth, kSubclass), 0.0));
    in::setReal(polyline.endWidth,
                in::widthOf(groups, groups.first(in::kEndWidth, kSubclass), 0.0));
    const core::RawGroup* const thickness = groups.first(kThickness, kSubclass);
    in::setReal(polyline.thickness, thickness == nullptr ? 0.0 : groups.real(*thickness));
}

/// The 75 says the spline, and the 70 that there is one: they must agree.
inline void fromGroups(Polyline3dEntity& polyline, GroupsReader& groups) {
    namespace in = detail::polylines;
    using Polyline = Polyline3dEntity;
    constexpr std::string_view kSubclass = "AcDb3dPolyline";
    in::countVertices(polyline, groups);
    const int flags = in::integerOf<std::int16_t>(groups, in::kFlags, kSubclass);
    const int curveType = in::integerOf<std::int16_t>(groups, in::kCurveType, kSubclass);
    if (curveType != polyline.curveType()) {
        int spline = polyline.splineFlags & ~(Polyline::kQuadraticSpline | Polyline::kCubicSpline);
        if (curveType == Polyline::kQuadraticType) {
            spline |= Polyline::kQuadraticSpline;
        } else if (curveType == Polyline::kCubicType) {
            spline |= Polyline::kCubicSpline;
        } else if (curveType != 0) {
            in::cannotKeep(groups, in::kCurveType, curveType);
        }
        polyline.splineFlags = static_cast<std::uint8_t>(spline);
    }
    polyline.closureFlags = static_cast<std::uint8_t>((polyline.closureFlags & ~Polyline::kClosed) |
                                                      (flags & Polyline::kClosed));
    if (flags != polyline.flags70()) {
        in::cannotKeep(groups, in::kFlags, flags);
    }
}

/// The 70 of a polyface mesh is always 64, and GroupsIn checks it.
inline void fromGroups(PolyfaceEntity& polyline, GroupsReader& groups) {
    detail::polylines::countVertices(polyline, groups);
}

inline void fromGroups(PolygonMeshEntity& polyline, GroupsReader& groups) {
    namespace in = detail::polylines;
    constexpr std::string_view kSubclass = "AcDbPolygonMesh";
    in::countVertices(polyline, groups);
    constexpr int kMesh = PolygonMeshEntity::kPolygonMesh;
    const int flags = in::integerOf<std::int16_t>(groups, in::kFlags, kSubclass);
    if ((flags & kMesh) == 0) {
        in::cannotKeep(groups, in::kFlags, flags);
    }
    // The 70 always has the 16, so it does not tell the one of the bits.
    polyline.flags = static_cast<std::int16_t>((flags & ~kMesh) | (polyline.flags & kMesh));
    polyline.curveType = in::integerOf<std::int16_t>(groups, in::kCurveType, kSubclass);
}

inline void fromGroups(Vertex2dEntity& vertex, GroupsReader& groups) {
    namespace in = detail::polylines;
    constexpr std::string_view kSubclass = "AcDb2dVertex";
    constexpr Dxf kTangent = 50;
    constexpr Dxf kId = 91;
    vertex.flags = in::integerOf<std::uint8_t>(groups, in::kFlags, kSubclass);
    in::setWidths(vertex, groups, kSubclass);
    vertex.id = in::integerOf<std::int32_t>(groups, kId, kSubclass);
    groups.setAngle(vertex.tangent, groups.first(kTangent, kSubclass));
}

inline void fromGroups(Vertex3dEntity& vertex, GroupsReader& groups) {
    namespace in = detail::polylines;
    vertex.flags = in::integerOf<std::uint8_t>(groups, in::kFlags, "AcDb3dPolylineVertex");
}

inline void fromGroups(MeshVertexEntity& vertex, GroupsReader& groups) {
    namespace in = detail::polylines;
    vertex.flags = in::integerOf<std::uint8_t>(groups, in::kFlags, "AcDbPolygonMeshVertex");
}

inline void fromGroups(PolyfaceVertexEntity& vertex, GroupsReader& groups) {
    namespace in = detail::polylines;
    vertex.flags = in::integerOf<std::uint8_t>(groups, in::kFlags, "AcDbPolyFaceMeshVertex");
    in::setNewMaterial(vertex.common, groups);
}

/// The 70 of a face is always 128, and GroupsIn checks it. The indices, which
/// are negative beside a hidden edge, and the colour are copied groups.
inline void fromGroups(FaceVertexEntity& vertex, GroupsReader& groups) {
    detail::polylines::setNewMaterial(vertex.common, groups);
}

}  // namespace tg::io::dwg
