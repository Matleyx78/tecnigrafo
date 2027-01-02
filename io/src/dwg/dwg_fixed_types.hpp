// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/Types/ObjectType.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

// The object types with a fixed number in every DWG. The other types have a
// number from kFirstClassType on, given by the classes of the file
// (dwg_classes.hpp). Internal to io.
namespace tg::io::dwg {

/// The fixed numbers of the object types, with the names of the DWG.
enum class FixedType : std::uint16_t {
    Text = 0x01,
    Attrib = 0x02,
    Attdef = 0x03,
    Block = 0x04,
    Endblk = 0x05,
    Seqend = 0x06,
    Insert = 0x07,
    Minsert = 0x08,
    Vertex2d = 0x0A,
    Vertex3d = 0x0B,
    VertexMesh = 0x0C,
    VertexPface = 0x0D,
    VertexPfaceFace = 0x0E,
    Polyline2d = 0x0F,
    Polyline3d = 0x10,
    Arc = 0x11,
    Circle = 0x12,
    Line = 0x13,
    DimensionOrdinate = 0x14,
    DimensionLinear = 0x15,
    DimensionAligned = 0x16,
    DimensionAngular3Point = 0x17,
    DimensionAngular2Line = 0x18,
    DimensionRadius = 0x19,
    DimensionDiameter = 0x1A,
    Point = 0x1B,
    Face3d = 0x1C,
    PolylinePface = 0x1D,
    PolylineMesh = 0x1E,
    Solid = 0x1F,
    Trace = 0x20,
    Shape = 0x21,
    Viewport = 0x22,
    Ellipse = 0x23,
    Spline = 0x24,
    Region = 0x25,
    Solid3d = 0x26,
    Body = 0x27,
    Ray = 0x28,
    Xline = 0x29,
    Dictionary = 0x2A,
    OleFrame = 0x2B,
    Mtext = 0x2C,
    Leader = 0x2D,
    Tolerance = 0x2E,
    Mline = 0x2F,
    BlockControl = 0x30,
    BlockHeader = 0x31,
    LayerControl = 0x32,
    Layer = 0x33,
    StyleControl = 0x34,
    Style = 0x35,
    LtypeControl = 0x38,
    Ltype = 0x39,
    ViewControl = 0x3C,
    View = 0x3D,
    UcsControl = 0x3E,
    Ucs = 0x3F,
    VportControl = 0x40,
    Vport = 0x41,
    AppidControl = 0x42,
    Appid = 0x43,
    DimstyleControl = 0x44,
    Dimstyle = 0x45,
    VxControl = 0x46,
    Vx = 0x47,
    Group = 0x48,
    MlineStyle = 0x49,
    Ole2Frame = 0x4A,
    Dummy = 0x4B,
    LongTransaction = 0x4C,
    Lwpolyline = 0x4D,
    Hatch = 0x4E,
    Xrecord = 0x4F,
    Placeholder = 0x50,
    VbaProject = 0x51,
    Layout = 0x52,
    ProxyEntity = 0x1F2,
    ProxyObject = 0x1F3,
};

/// The first type number that belongs to a class of the file.
inline constexpr std::uint16_t kFirstClassType = 500;

/// The DXF name (group 0) of the objects of a fixed type; std::nullopt for a
/// number that no fixed type has. Several types share a name: every
/// DIMENSION, VERTEX and POLYLINE, the MINSERT (an INSERT with rows and
/// columns), and the control objects of the tables, which are the TABLE of
/// the DXF.
[[nodiscard]] std::optional<std::string_view> fixedTypeName(std::uint16_t type);

/// True for a fixed type whose objects are entities; a class says it of
/// itself (DwgClass::isEntity).
[[nodiscard]] bool isFixedEntity(std::uint16_t type);

}  // namespace tg::io::dwg
