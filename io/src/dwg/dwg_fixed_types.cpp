// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/Types/ObjectType.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).
//
// The DXF names are those of the DXF Reference; it does not have the VX table
// (viewport entity headers), DUMMY and LONG_TRANSACTION, whose names are the
// ones LibreDWG 0.15 uses (src/out_dxf.c, src/objects.inc).

#include "dwg_fixed_types.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace tg::io::dwg {

std::optional<std::string_view> fixedTypeName(std::uint16_t type) {
    // No default: the compiler reports a type of the enumeration left out.
    switch (static_cast<FixedType>(type)) {
        case FixedType::Text:
            return "TEXT";
        case FixedType::Attrib:
            return "ATTRIB";
        case FixedType::Attdef:
            return "ATTDEF";
        case FixedType::Block:
            return "BLOCK";
        case FixedType::Endblk:
            return "ENDBLK";
        case FixedType::Seqend:
            return "SEQEND";
        case FixedType::Insert:
        case FixedType::Minsert:
            return "INSERT";
        case FixedType::Vertex2d:
        case FixedType::Vertex3d:
        case FixedType::VertexMesh:
        case FixedType::VertexPface:
        case FixedType::VertexPfaceFace:
            return "VERTEX";
        case FixedType::Polyline2d:
        case FixedType::Polyline3d:
        case FixedType::PolylinePface:
        case FixedType::PolylineMesh:
            return "POLYLINE";
        case FixedType::Arc:
            return "ARC";
        case FixedType::Circle:
            return "CIRCLE";
        case FixedType::Line:
            return "LINE";
        case FixedType::DimensionOrdinate:
        case FixedType::DimensionLinear:
        case FixedType::DimensionAligned:
        case FixedType::DimensionAngular3Point:
        case FixedType::DimensionAngular2Line:
        case FixedType::DimensionRadius:
        case FixedType::DimensionDiameter:
            return "DIMENSION";
        case FixedType::Point:
            return "POINT";
        case FixedType::Face3d:
            return "3DFACE";
        case FixedType::Solid:
            return "SOLID";
        case FixedType::Trace:
            return "TRACE";
        case FixedType::Shape:
            return "SHAPE";
        case FixedType::Viewport:
            return "VIEWPORT";
        case FixedType::Ellipse:
            return "ELLIPSE";
        case FixedType::Spline:
            return "SPLINE";
        case FixedType::Region:
            return "REGION";
        case FixedType::Solid3d:
            return "3DSOLID";
        case FixedType::Body:
            return "BODY";
        case FixedType::Ray:
            return "RAY";
        case FixedType::Xline:
            return "XLINE";
        case FixedType::Dictionary:
            return "DICTIONARY";
        case FixedType::OleFrame:
            return "OLEFRAME";
        case FixedType::Mtext:
            return "MTEXT";
        case FixedType::Leader:
            return "LEADER";
        case FixedType::Tolerance:
            return "TOLERANCE";
        case FixedType::Mline:
            return "MLINE";
        case FixedType::BlockControl:
        case FixedType::LayerControl:
        case FixedType::StyleControl:
        case FixedType::LtypeControl:
        case FixedType::ViewControl:
        case FixedType::UcsControl:
        case FixedType::VportControl:
        case FixedType::AppidControl:
        case FixedType::DimstyleControl:
        case FixedType::VxControl:
            return "TABLE";
        case FixedType::BlockHeader:
            return "BLOCK_RECORD";
        case FixedType::Layer:
            return "LAYER";
        case FixedType::Style:
            return "STYLE";
        case FixedType::Ltype:
            return "LTYPE";
        case FixedType::View:
            return "VIEW";
        case FixedType::Ucs:
            return "UCS";
        case FixedType::Vport:
            return "VPORT";
        case FixedType::Appid:
            return "APPID";
        case FixedType::Dimstyle:
            return "DIMSTYLE";
        case FixedType::Vx:
            return "VX";
        case FixedType::Group:
            return "GROUP";
        case FixedType::MlineStyle:
            return "MLINESTYLE";
        case FixedType::Ole2Frame:
            return "OLE2FRAME";
        case FixedType::Dummy:
            return "DUMMY";
        case FixedType::LongTransaction:
            return "LONG_TRANSACTION";
        case FixedType::Lwpolyline:
            return "LWPOLYLINE";
        case FixedType::Hatch:
            return "HATCH";
        case FixedType::Xrecord:
            return "XRECORD";
        case FixedType::Placeholder:
            return "ACDBPLACEHOLDER";
        case FixedType::VbaProject:
            return "VBA_PROJECT";
        case FixedType::Layout:
            return "LAYOUT";
        case FixedType::ProxyEntity:
            return "ACAD_PROXY_ENTITY";
        case FixedType::ProxyObject:
            return "ACAD_PROXY_OBJECT";
    }
    return std::nullopt;
}

bool isFixedEntity(std::uint16_t type) {
    const auto number = [](FixedType fixed) {
        return static_cast<std::uint16_t>(fixed);
    };
    if (type >= number(FixedType::Text) && type <= number(FixedType::Xline)) {
        return fixedTypeName(type).has_value();
    }
    constexpr std::array kOthers{
        FixedType::OleFrame,   FixedType::Mtext, FixedType::Leader,
        FixedType::Tolerance,  FixedType::Mline, FixedType::Ole2Frame,
        FixedType::Lwpolyline, FixedType::Hatch, FixedType::ProxyEntity,
    };
    return std::ranges::any_of(kOthers,
                               [type, number](FixedType other) { return number(other) == type; });
}

}  // namespace tg::io::dwg
