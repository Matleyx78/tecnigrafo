// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_types.hpp"

#include "dwg_blocks.hpp"
#include "dwg_dimensions.hpp"
#include "dwg_objects.hpp"
#include "dwg_tables.hpp"
#include "dwg_visual_styles.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace tg::io::dwg {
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
        classType<DictionaryWithDefaultObject>("ACDBDICTIONARYWDFLT", DxfSection::Objects),
        fixedType<PlaceholderObject>(FixedType::Placeholder, DxfSection::Objects),
        fixedType<AppidRecord>(FixedType::Appid, DxfSection::Tables),
        classType<ArcDimension>("ARC_DIMENSION", DxfSection::Entities),
        fixedType<BlockBegin>(FixedType::Block, DxfSection::Blocks),
        fixedType<BlockRecord>(FixedType::BlockHeader, DxfSection::Tables),
        fixedType<DictionaryObject>(FixedType::Dictionary, DxfSection::Objects),
        classType<DictionaryVarObject>("DICTIONARYVAR", DxfSection::Objects),
        fixedType<OrdinateDimension>(FixedType::DimensionOrdinate, DxfSection::Entities),
        fixedType<LinearDimension>(FixedType::DimensionLinear, DxfSection::Entities),
        fixedType<AlignedDimension>(FixedType::DimensionAligned, DxfSection::Entities),
        fixedType<Angular3PointDimension>(FixedType::DimensionAngular3Point, DxfSection::Entities),
        fixedType<Angular2LineDimension>(FixedType::DimensionAngular2Line, DxfSection::Entities),
        fixedType<RadiusDimension>(FixedType::DimensionRadius, DxfSection::Entities),
        fixedType<DiameterDimension>(FixedType::DimensionDiameter, DxfSection::Entities),
        fixedType<DimStyleRecord>(FixedType::Dimstyle, DxfSection::Tables),
        fixedType<BlockEnd>(FixedType::Endblk, DxfSection::Blocks),
        fixedType<GroupObject>(FixedType::Group, DxfSection::Objects),
        classType<LargeRadialDimension>("LARGE_RADIAL_DIMENSION", DxfSection::Entities),
        fixedType<LayerRecord>(FixedType::Layer, DxfSection::Tables),
        fixedType<LayoutObject>(FixedType::Layout, DxfSection::Objects),
        fixedType<LtypeRecord>(FixedType::Ltype, DxfSection::Tables),
        classType<MaterialObject>("MATERIAL", DxfSection::Objects),
        classType<ScaleObject>("SCALE", DxfSection::Objects),
        classType<SortentsTableObject>("SORTENTSTABLE", DxfSection::Objects),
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
        fixedType<UcsRecord>(FixedType::Ucs, DxfSection::Tables),
        classType<VisualStyleObject>("VISUALSTYLE", DxfSection::Objects),
        fixedType<VportRecord>(FixedType::Vport, DxfSection::Tables),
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

}  // namespace tg::io::dwg
