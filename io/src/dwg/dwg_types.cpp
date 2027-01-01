// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_types.hpp"

#include "../dxf_entities.hpp"
#include "dwg_annotations.hpp"
#include "dwg_blocks.hpp"
#include "dwg_dimensions.hpp"
#include "dwg_entities_simple.hpp"
#include "dwg_hatches.hpp"
#include "dwg_inserts.hpp"
#include "dwg_leaders.hpp"
#include "dwg_objects.hpp"
#include "dwg_polylines.hpp"
#include "dwg_spline.hpp"
#include "dwg_styles.hpp"
#include "dwg_table_style.hpp"
#include "dwg_tables.hpp"
#include "dwg_texts.hpp"
#include "dwg_visual_styles.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace tg::io::dwg {

std::span<const Handle> indexedLinetypes(const TableControl<FixedType::LtypeControl>& table) {
    return table.records;
}

namespace {

/// The row of the control object of a table, a TABLE of the DXF.
template <FixedType Kind>
ObjectType controlType() {
    return fixedType<TableControl<Kind>>(Kind, DxfSection::Tables);
}

}  // namespace

std::span<const ObjectType> objectTypes() {
    // One row for each type, in alphabetical order of the DXF name, added by
    // the packages of the types from PT13 of the 0.8.3 on.
    static const std::vector<ObjectType> kTypes{
        fixedType<FaceEntity>(FixedType::Face3d, DxfSection::Entities),
        classType<DetailViewStyleObject>("ACDBDETAILVIEWSTYLE", DxfSection::Objects),
        classType<DictionaryWithDefaultObject>("ACDBDICTIONARYWDFLT", DxfSection::Objects),
        fixedType<PlaceholderObject>(FixedType::Placeholder, DxfSection::Objects),
        classType<SectionViewStyleObject>("ACDBSECTIONVIEWSTYLE", DxfSection::Objects),
        classType<TextContextObject>("ACDB_TEXTOBJECTCONTEXTDATA_CLASS", DxfSection::Objects),
        fixedType<AppidRecord>(FixedType::Appid, DxfSection::Tables),
        fixedType<ArcEntity>(FixedType::Arc, DxfSection::Entities),
        classType<ArcDimension>("ARC_DIMENSION", DxfSection::Entities),
        fixedType<AttdefEntity>(FixedType::Attdef, DxfSection::Entities),
        fixedType<AttribEntity>(FixedType::Attrib, DxfSection::Entities),
        fixedType<BlockBegin>(FixedType::Block, DxfSection::Blocks),
        fixedType<BlockRecord>(FixedType::BlockHeader, DxfSection::Tables),
        fixedType<CircleEntity>(FixedType::Circle, DxfSection::Entities),
        fixedType<DictionaryObject>(FixedType::Dictionary, DxfSection::Objects),
        classType<DictionaryVarObject>("DICTIONARYVAR", DxfSection::Objects),
        classType<DimAssocObject>("DIMASSOC", DxfSection::Objects),
        fixedType<OrdinateDimension>(FixedType::DimensionOrdinate, DxfSection::Entities),
        fixedType<LinearDimension>(FixedType::DimensionLinear, DxfSection::Entities),
        fixedType<AlignedDimension>(FixedType::DimensionAligned, DxfSection::Entities),
        fixedType<Angular3PointDimension>(FixedType::DimensionAngular3Point, DxfSection::Entities),
        fixedType<Angular2LineDimension>(FixedType::DimensionAngular2Line, DxfSection::Entities),
        fixedType<RadiusDimension>(FixedType::DimensionRadius, DxfSection::Entities),
        fixedType<DiameterDimension>(FixedType::DimensionDiameter, DxfSection::Entities),
        fixedType<DimStyleRecord>(FixedType::Dimstyle, DxfSection::Tables),
        fixedType<EllipseEntity>(FixedType::Ellipse, DxfSection::Entities),
        fixedType<BlockEnd>(FixedType::Endblk, DxfSection::Blocks),
        classType<FieldObject>("FIELD", DxfSection::Objects),
        classType<FieldListObject>("FIELDLIST", DxfSection::Objects),
        fixedType<GroupObject>(FixedType::Group, DxfSection::Objects),
        fixedType<HatchObject>(FixedType::Hatch, DxfSection::Entities),
        fixedType<InsertEntity>(FixedType::Insert, DxfSection::Entities),
        fixedType<MinsertEntity>(FixedType::Minsert, DxfSection::Entities),
        classType<LargeRadialDimension>("LARGE_RADIAL_DIMENSION", DxfSection::Entities),
        fixedType<LayerRecord>(FixedType::Layer, DxfSection::Tables),
        fixedType<LayoutObject>(FixedType::Layout, DxfSection::Objects),
        fixedType<LeaderEntity>(FixedType::Leader, DxfSection::Entities),
        fixedType<LineEntity>(FixedType::Line, DxfSection::Entities),
        fixedType<LtypeRecord>(FixedType::Ltype, DxfSection::Tables),
        fixedType<LwPolylineEntity>(FixedType::Lwpolyline, DxfSection::Entities),
        classType<MaterialObject>("MATERIAL", DxfSection::Objects),
        classType<MleaderStyleObject>("MLEADERSTYLE", DxfSection::Objects),
        fixedType<MlineEntity>(FixedType::Mline, DxfSection::Entities),
        fixedType<MlineStyleObject>(FixedType::MlineStyle, DxfSection::Objects),
        fixedType<MTextEntity>(FixedType::Mtext, DxfSection::Entities),
        classType<MultiLeaderEntity>("MULTILEADER", DxfSection::Entities),
        fixedType<PointEntity>(FixedType::Point, DxfSection::Entities),
        fixedType<Polyline2dEntity>(FixedType::Polyline2d, DxfSection::Entities),
        fixedType<Polyline3dEntity>(FixedType::Polyline3d, DxfSection::Entities),
        fixedType<PolyfaceEntity>(FixedType::PolylinePface, DxfSection::Entities),
        fixedType<PolygonMeshEntity>(FixedType::PolylineMesh, DxfSection::Entities),
        fixedType<RayEntity>(FixedType::Ray, DxfSection::Entities),
        classType<ScaleObject>("SCALE", DxfSection::Objects),
        fixedType<SeqendEntity>(FixedType::Seqend, DxfSection::Entities),
        fixedType<SolidEntity>(FixedType::Solid, DxfSection::Entities),
        classType<SortentsTableObject>("SORTENTSTABLE", DxfSection::Objects),
        fixedType<SplineEntity>(FixedType::Spline, DxfSection::Entities),
        fixedType<StyleRecord>(FixedType::Style, DxfSection::Tables),
        controlType<FixedType::AppidControl>(),
        controlType<FixedType::BlockControl>(),
        controlType<FixedType::DimstyleControl>(),
        controlType<FixedType::LayerControl>(),
        controlType<FixedType::LtypeControl>(),
        controlType<FixedType::StyleControl>(),
        controlType<FixedType::UcsControl>(),
        controlType<FixedType::ViewControl>(),
        controlType<FixedType::VportControl>(),
        classType<TableStyleObject>("TABLESTYLE", DxfSection::Objects),
        fixedType<TextEntity>(FixedType::Text, DxfSection::Entities),
        fixedType<UcsRecord>(FixedType::Ucs, DxfSection::Tables),
        fixedType<Vertex2dEntity>(FixedType::Vertex2d, DxfSection::Entities),
        fixedType<Vertex3dEntity>(FixedType::Vertex3d, DxfSection::Entities),
        fixedType<MeshVertexEntity>(FixedType::VertexMesh, DxfSection::Entities),
        fixedType<PolyfaceVertexEntity>(FixedType::VertexPface, DxfSection::Entities),
        fixedType<FaceVertexEntity>(FixedType::VertexPfaceFace, DxfSection::Entities),
        fixedType<ViewportEntity>(FixedType::Viewport, DxfSection::Entities),
        classType<VisualStyleObject>("VISUALSTYLE", DxfSection::Objects),
        fixedType<VportRecord>(FixedType::Vport, DxfSection::Tables),
        classType<WipeoutObject>("WIPEOUT", DxfSection::Entities),
        classType<WipeoutVariablesObject>("WIPEOUTVARIABLES", DxfSection::Objects),
        fixedType<XlineEntity>(FixedType::Xline, DxfSection::Entities),
        fixedType<XrecordObject>(FixedType::Xrecord, DxfSection::Objects),
    };
    return kTypes;
}

const ObjectType* findObjectType(std::span<const ObjectType> types, std::uint16_t type,
                                 std::string_view dxfName) {
    const auto found = std::ranges::find_if(types, [type, dxfName](const ObjectType& row) {
        return row.fixed ? static_cast<std::uint16_t>(*row.fixed) == type
                         : type >= kFirstClassType && row.dxfName == dxfName;
    });
    return found == types.end() ? nullptr : &*found;
}

const ObjectType* typeToWrite(std::span<const ObjectType> types, std::string_view dxfName,
                              const core::RawGroups& groups) {
    const ObjectType* chosen = nullptr;
    const ObjectType* other = nullptr;  // without isTypeOf()
    int others = 0;
    for (const ObjectType& row : types) {
        if (row.dxfName != dxfName) {
            continue;
        }
        if (!row.isTypeOf) {
            other = &row;
            ++others;
        } else if (chosen == nullptr && row.isTypeOf(groups)) {
            chosen = &row;
        }
    }
    if (chosen == nullptr && others == 1) {
        chosen = other;
    }
    return chosen != nullptr && chosen->ready ? chosen : nullptr;
}

Error detail::updateError(std::string_view dxfName, std::uint64_t handle,
                          const core::RawGroups& groups, std::string_view reason) {
    if (handle == 0) {
        constexpr int kHandle = 5;
        constexpr int kDimstyleHandle = 105;
        const auto found = std::ranges::find_if(groups, [](const core::RawGroup& group) {
            return group.code == kHandle || group.code == kDimstyleHandle;
        });
        handle = found == groups.end() ? 0 : parseHandle(found->value).value_or(0);
    }
    return {Error::Kind::Unsupported, 0,
            std::string(dxfName) + " " + handleText(handle) + ": " + std::string(reason)};
}

}  // namespace tg::io::dwg
