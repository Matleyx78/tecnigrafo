// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_table_style.hpp"

#include "dwg_objects.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {

namespace table_style {
namespace {

// Legacy DXF row order and, separately, the DXF slots of the six edge masks.
constexpr std::array kLegacyRows{3, 1, 2};
constexpr std::array kLegacyEdges{1, 2, 4, 8, 16, 32};
constexpr unsigned kColorMethodShift = 24;
constexpr unsigned kNoColorMethod = 0xC8;

// Use the PT9 translation for true and named colors. The twins only
// establish the ACI codes, so the extra true-color and name groups are
// best-effort, and the legacy border slots carry only the ACI fallback.
void writeLegacyRow(GroupsOut& io, CellStyle& style) {
    auto& content = style.content;
    io.name(content.textStyle, 7);
    io.dxfOnly(140, content.textHeight);
    io.dxfOnly(170, content.alignment);
    io.color(content.color, {62, 420, 430, kNoDxf});
    const bool filled = (style.fill.rgb >> kColorMethodShift) != kNoColorMethod;
    if (filled) {
        io.color(style.fill, {63, 421, 431, kNoDxf});
    } else {
        io.dxfOnly(63, 7);
    }
    io.dxfOnly(283, static_cast<int>(filled));
    io.dxfOnly(90, content.dataType);
    io.dxfOnly(91, content.unitType);
    io.text(content.format, 1);
    for (std::size_t offset = 0; offset < kLegacyEdges.size(); ++offset) {
        auto border = std::ranges::find(style.borders, kLegacyEdges.at(offset), &CellBorder::edge);
        if (border == style.borders.end()) {
            continue;
        }
        const auto slot = static_cast<Dxf>(offset);
        io.dxfOnly(static_cast<Dxf>(274 + slot), border->lineweight);
        io.dxfOnly(static_cast<Dxf>(284 + slot), 1LL - border->invisible);
        io.color(border->color, {static_cast<Dxf>(64 + slot), kNoDxf, kNoDxf, kNoDxf});
    }
}

}  // namespace

void legacyGroups(GroupsOut& io, TableStyleObject& object) {
    constexpr int kBottomToTop = 0x10000;
    constexpr std::size_t kVerticalMargin = 0;
    constexpr std::size_t kHorizontalMargin = 1;

    io.subclass("AcDbTableStyle");
    io.dxfOnly(280, 0);
    io.text(object.description, 3);
    io.dxfOnly(70, (object.table.merge & kBottomToTop) != 0);
    io.dxfOnly(71, 0);
    io.dxfOnly(40, object.table.margins.at(kHorizontalMargin));
    io.dxfOnly(41, object.table.margins.at(kVerticalMargin));
    // Suppressed title and header are DXF-only flags lost by AutoCAD in DWG.
    io.dxfOnly(280, 0);
    io.dxfOnly(281, 0);
    for (const int id : kLegacyRows) {
        for (auto& entry : object.styles) {
            if (entry.style.id == id) {
                writeLegacyRow(io, entry.style);
                break;
            }
        }
    }
}

}  // namespace table_style

std::vector<DxfOnlyObject> dxfOnlyObjects(const TableStyleObject& object, Version version,
                                          const GroupsContext& context, NewHandles& handles) {
    constexpr std::string_view kMapEntry = "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";
    const bool needsDictionary =
        object.common.noXdictionary || object.common.xdictionary.value == 0;
    const auto owner = needsDictionary ? handles.take() : object.common.xdictionary.value;
    const auto handle = handles.take();

    CommonObject common;
    common.handle.value = handle;
    common.owner.value = owner;
    common.reactors = {common.owner};
    common.reactorCount = 1;
    GroupsOut io{version, context};
    describe(io, common);
    io.subclass("AcDbCellStyleMap");
    io.dxfOnly(90, object.styles.size());
    for (const auto& entry : object.styles) {
        auto cell = entry.style;
        table_style::describeCell(io, cell, {.map = true});
    }
    DxfOnlyObject map{
        "CELLSTYLEMAP", std::move(io).finish().groups, {owner, std::string{kMapEntry}, handle}};
    if (needsDictionary) {
        DictionaryObject dictionary;
        dictionary.common.handle.value = owner;
        dictionary.common.owner = object.common.handle;
        dictionary.entries.hardOwner = 1;
        dictionary.entries.count = 1;
        dictionary.entries.names.emplace_back(kMapEntry);
        dictionary.entries.objects.push_back({3, handle});
        map.newDictionary = objectGroups(dictionary, version, context).groups;
    }
    std::vector<DxfOnlyObject> created;
    created.push_back(std::move(map));
    return created;
}

}  // namespace tg::io::dwg
