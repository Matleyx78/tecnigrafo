// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_order.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

// The tables in the fixed order of AutoCAD's DXF, with the type of their
// control object; the DXF name of the records is the name of the table.
constexpr std::array<std::pair<std::string_view, FixedType>, 9> kTables{{
    {"VPORT", FixedType::VportControl},
    {"LTYPE", FixedType::LtypeControl},
    {"LAYER", FixedType::LayerControl},
    {"STYLE", FixedType::StyleControl},
    {"VIEW", FixedType::ViewControl},
    {"UCS", FixedType::UcsControl},
    {"APPID", FixedType::AppidControl},
    {"DIMSTYLE", FixedType::DimstyleControl},
    {"BLOCK_RECORD", FixedType::BlockControl},
}};

}  // namespace

std::vector<TableOrder> orderTables(const Drawing& drawing) {
    std::vector<TableOrder> tables;
    tables.reserve(kTables.size());
    for (const auto& [name, control] : kTables) {
        tables.push_back({name, nullptr, {}});
    }
    for (const DrawingObject& object : drawing.objects) {
        if (object.raw || object.row->section != DxfSection::Tables) {
            continue;
        }
        for (std::size_t index = 0; index < kTables.size(); ++index) {
            const auto& [name, control] = kTables.at(index);
            TableOrder& table = tables[index];
            if (object.type == static_cast<std::uint16_t>(control)) {
                if (table.control == nullptr) {
                    table.control = &object;
                }
            } else if (object.dxfName == name) {
                table.records.push_back(&object);
            }
        }
    }
    std::erase_if(tables, [](const TableOrder& table) {
        return table.control == nullptr && table.records.empty();
    });
    return tables;
}

}  // namespace tg::io::dwg
