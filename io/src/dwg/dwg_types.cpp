// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_types.hpp"

#include "dwg_blocks.hpp"
#include "dwg_tables.hpp"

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
        fixedType<AppidRecord>(FixedType::Appid, DxfSection::Tables),
        fixedType<BlockBegin>(FixedType::Block, DxfSection::Blocks),
        fixedType<BlockRecord>(FixedType::BlockHeader, DxfSection::Tables),
        fixedType<DimStyleRecord>(FixedType::Dimstyle, DxfSection::Tables),
        fixedType<BlockEnd>(FixedType::Endblk, DxfSection::Blocks),
        fixedType<LayerRecord>(FixedType::Layer, DxfSection::Tables),
        fixedType<LtypeRecord>(FixedType::Ltype, DxfSection::Tables),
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
        fixedType<VportRecord>(FixedType::Vport, DxfSection::Tables),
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
