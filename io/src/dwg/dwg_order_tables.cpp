// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_order.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <unordered_map>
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

/// Puts the records in the order of the list of their control object; those it
/// does not name go last, in handle order.
void sortAsListed(std::vector<const DrawingObject*>& records, const DrawingObject& control) {
    const auto listed = control.decoded->owned();
    std::unordered_map<std::uint64_t, std::size_t> places;
    places.reserve(listed.size());
    for (std::size_t index = 0; index < listed.size(); ++index) {
        places.try_emplace(listed[index], index);
    }
    std::ranges::stable_sort(records, {}, [&places, &listed](const DrawingObject* record) {
        const auto found = places.find(record->handle);
        return found == places.end() ? listed.size() : found->second;
    });
}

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
    for (TableOrder& table : tables) {
        if (table.control != nullptr) {
            sortAsListed(table.records, *table.control);
        }
    }
    std::erase_if(tables, [](const TableOrder& table) {
        return table.control == nullptr && table.records.empty();
    });
    return tables;
}

}  // namespace tg::io::dwg
