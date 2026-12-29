// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// Field layout: ACadSharp 4ef6c6a, DwgObjectReader.cs and DwgObjectReader.Objects.cs.
// Copyright (c) 2021 Albert Domenech (MIT).
// Field layout: LibreDWG 0.15 (a8f182c), src/dwg2.spec.
// Copyright (C) 2009-2010, 2018-2025 Free Software Foundation, Inc. (GPL-3.0-or-later).
// DXF conversion: dwg-analisi e8a419e, bench/holes/tablestyle.py (GPL-3.0-or-later).

#include "dwg_types.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace tg::io::dwg {

struct CellContentFormat {
    std::int32_t overrides{0};
    std::int32_t flags{0};
    std::int32_t dataType{0};
    std::int32_t unitType{0};
    std::string format;
    double rotation{0};
    double blockScale{0};
    std::int32_t alignment{0};
    CmColor color;
    Handle textStyle;
    double textHeight{0};
};

struct CellBorder {
    std::int32_t edge{0};
    std::int32_t overrides{0};
    std::int32_t type{0};
    CmColor color;
    std::int32_t lineweight{0};
    Handle linetype;
    std::int32_t invisible{0};
    double doubleSpacing{0};
};

struct CellStyle {
    std::int32_t type{0};
    std::int16_t hasData{0};
    std::int32_t overrides{0};
    std::int32_t merge{0};
    CmColor fill;
    std::int32_t layout{0};
    CellContentFormat content;
    std::int16_t hasMargins{0};
    // Vertical, horizontal, bottom, right, horizontal spacing, vertical spacing.
    std::array<double, 6> margins{};
    std::int32_t borderCount{0};
    std::vector<CellBorder> borders;
    std::int32_t id{0};
    std::int32_t styleClass{0};
    std::string name;
};

struct TableStyleEntry {
    std::int32_t index{0};
    CellStyle style;
};

struct TableStyleObject {
    CommonObject common;
    std::uint8_t flags{0};
    std::string description;
    std::int32_t unknown1{0};
    std::int32_t unknown2{0};
    Handle tableHandle;
    CellStyle table;
    std::int32_t styleCount{0};
    std::vector<TableStyleEntry> styles;
};

namespace table_style {

// The old DXF stores the three rows and six borders in this order.
inline constexpr std::array kLegacyRows{3, 1, 2};
inline constexpr std::array kLegacyEdges{1, 2, 4, 8, 16, 32};

enum LegacyRank {
    kTextStyleRank,
    kTextHeightRank,
    kAlignmentRank,
    kTextColorRank,
    kFillColorRank,
    kHasFillRank,
    kDataTypeRank,
    kUnitTypeRank,
    kFormatRank,
    kFirstBorderRank,
};

inline constexpr int kGroupsPerBorder = 3;
inline constexpr int kRanksPerRow =
    kFirstBorderRank + kGroupsPerBorder * static_cast<int>(kLegacyEdges.size());

// Keep the first occurrence of each row or border used by the legacy format.
inline int takeSlot(std::span<int> slots, int value) {
    if (value != 0) {
        const auto slot = std::ranges::find(slots, value);
        if (slot != slots.end()) {
            *slot = 0;
            return static_cast<int>(slot - slots.begin());
        }
    }
    return -1;
}

struct CellGroups {
    bool map{false};
    int rowSlot{-1};

    [[nodiscard]] bool legacy() const { return rowSlot >= 0; }

    [[nodiscard]] Dxf code(Dxf mapCode, Dxf rowCode = kNoDxf) const {
        if (map) {
            return mapCode;
        }
        return legacy() ? rowCode : kNoDxf;
    }

    [[nodiscard]] ColorGroups color(Dxf index = kNoDxf, Dxf rgb = kNoDxf, Dxf name = kNoDxf) const {
        return {code(62, index), code(420, rgb), code(430, name), kNoDxf};
    }

    template <class Io>
    void rank(Io& io, int offset) const {
        if (legacy()) {
            io.rank(rowSlot * kRanksPerRow + offset);
        }
    }
};

template <class Io>
void describeContent(Io& io, CellContentFormat& content, CellGroups groups) {
    io.dxfOnly(groups.code(300), "CONTENTFORMAT");
    io.dxfOnly(groups.code(1), "CONTENTFORMAT_BEGIN");
    io.bl(content.overrides, groups.code(90));
    io.bl(content.flags, groups.code(91));
    groups.rank(io, kDataTypeRank);
    io.bl(content.dataType, groups.code(92, 90));
    groups.rank(io, kUnitTypeRank);
    io.bl(content.unitType, groups.code(93, 91));
    groups.rank(io, kFormatRank);
    io.text(content.format, groups.code(300, 1));
    io.bd(content.rotation, groups.code(40));
    io.bd(content.blockScale, groups.code(140));
    groups.rank(io, kAlignmentRank);
    io.bl(content.alignment, groups.code(94, 170));
    groups.rank(io, kTextColorRank);
    io.color(content.color, groups.color(62, 420, 430));
    groups.rank(io, kTextStyleRank);
    if (groups.map) {
        io.handle(content.textStyle, 340);
    } else {
        io.name(content.textStyle, groups.code(kNoDxf, 7));
    }
    groups.rank(io, kTextHeightRank);
    io.bd(content.textHeight, groups.code(144, 140));
    io.dxfOnly(groups.code(309), "CONTENTFORMAT_END");
}

template <class Io>
void describeBorder(Io& io, CellBorder& border, CellGroups groups, int slot) {
    io.bl(border.edge, groups.code(95));
    if (border.edge != 0) {
        const auto legacyCode = [slot](Dxf base) {
            return slot >= 0 ? static_cast<Dxf>(base + slot) : kNoDxf;
        };
        const int rank = kFirstBorderRank + slot * kGroupsPerBorder;
        io.dxfOnly(groups.code(302), "GRIDFORMAT");
        io.dxfOnly(groups.code(1), "GRIDFORMAT_BEGIN");
        io.bl(border.overrides, groups.code(90));
        io.bl(border.type, groups.code(91));
        groups.rank(io, rank + 2);
        io.color(border.color, groups.color(legacyCode(64)));
        groups.rank(io, rank);
        io.bl(border.lineweight, groups.code(92, legacyCode(274)));
        io.handle(border.linetype, groups.code(340));
        io.bl(border.invisible, groups.code(93));
        groups.rank(io, rank + 1);
        io.dxfOnly(legacyCode(284), 1LL - border.invisible);
        io.bd(border.doubleSpacing, groups.code(40));
        io.dxfOnly(groups.code(309), "GRIDFORMAT_END");
    }
}

template <class Io>
void describeCell(Io& io, CellStyle& cell, CellGroups groups = {}) {
    io.dxfOnly(groups.code(300), "CELLSTYLE");
    io.dxfOnly(groups.code(1), "TABLEFORMAT_BEGIN");
    io.bl(cell.type, groups.code(90));
    io.bs(cell.hasData, groups.code(170));
    // The legacy row includes defaults even when its DWG data is absent.
    if (cell.hasData != 0 || groups.legacy()) {
        io.bl(cell.overrides, groups.code(91));
        io.bl(cell.merge, groups.code(92));
        constexpr unsigned kColorMethodShift = 24;
        constexpr unsigned kNoColorMethod = 0xC8;
        const bool noFill =
            groups.legacy() && (cell.fill.rgb >> kColorMethodShift) == kNoColorMethod;
        // The twins establish the ACI codes. PT9's true-color and name
        // groups are best-effort, and the legacy borders carry only ACI.
        groups.rank(io, kFillColorRank);
        io.onlyIf(!noFill);
        io.color(cell.fill, groups.color(63, 421, 431));
        io.dxfOnly(noFill ? 63 : kNoDxf, 7);
        groups.rank(io, kHasFillRank);
        io.dxfOnly(groups.code(kNoDxf, 283), !noFill);
        io.bl(cell.layout, groups.code(93));
        describeContent(io, cell.content, groups);
        io.bs(cell.hasMargins, groups.code(171));
        if (cell.hasMargins != 0) {
            io.dxfOnly(groups.code(301), "MARGIN");
            io.dxfOnly(groups.code(1), "CELLMARGIN_BEGIN");
            for (double& margin : cell.margins) {
                io.bd(margin, groups.code(40));
            }
            io.dxfOnly(groups.code(309), "CELLMARGIN_END");
        }
        io.bl(cell.borderCount, groups.code(94));
        constexpr std::size_t kMinBorderBits = 2;  // edge BL, possibly zero
        io.resize(cell.borders, cell.borderCount, Stream::Data, kMinBorderBits);
        auto edges = kLegacyEdges;
        for (auto& border : cell.borders) {
            const int slot = groups.legacy() ? takeSlot(edges, border.edge) : -1;
            describeBorder(io, border, groups, slot);
        }
    }
    io.dxfOnly(groups.code(309), "TABLEFORMAT_END");
    io.dxfOnly(groups.code(1), "CELLSTYLE_BEGIN");
    io.bl(cell.id, groups.code(90));
    io.bl(cell.styleClass, groups.code(91));
    io.text(cell.name, groups.code(300));
    io.dxfOnly(groups.code(309), "CELLSTYLE_END");
}

}  // namespace table_style

template <class Io>
void describe(Io& io, TableStyleObject& object) {
    constexpr int kBottomToTop = 0x10000;
    constexpr std::size_t kVerticalMargin = 0;
    constexpr std::size_t kHorizontalMargin = 1;

    describe(io, object.common);
    io.subclass("AcDbTableStyle");
    io.dxfOnly(280, 0);
    io.rc(object.flags, kNoDxf);
    io.text(object.description, 3);
    io.bl(object.unknown1, kNoDxf);
    io.bl(object.unknown2, kNoDxf);
    io.handle(object.tableHandle, kNoDxf);
    table_style::describeCell(io, object.table);
    io.dxfOnly(70, (object.table.merge & kBottomToTop) != 0);
    io.dxfOnly(71, 0);
    io.dxfOnly(40, object.table.margins.at(kHorizontalMargin));
    io.dxfOnly(41, object.table.margins.at(kVerticalMargin));
    // Suppressed title and header are DXF-only flags lost by AutoCAD in DWG.
    io.dxfOnly(280, 0);
    io.dxfOnly(281, 0);

    io.bl(object.styleCount, kNoDxf);
    // Index, type, hasData, id and class can all take the two-bit encoding.
    constexpr std::size_t kMinStyleBits = 10;
    io.resize(object.styles, object.styleCount, Stream::Data, kMinStyleBits);
    io.beginOrder();
    auto rows = table_style::kLegacyRows;
    for (auto& entry : object.styles) {
        io.bl(entry.index, kNoDxf);
        table_style::CellGroups groups;
        if constexpr (std::same_as<Io, GroupsOut>) {
            // All fields are populated, including the id that follows the row data in DWG.
            groups.rowSlot = table_style::takeSlot(rows, entry.style.id);
        }
        table_style::describeCell(io, entry.style, groups);
    }
    io.endOrder();
}

[[nodiscard]] std::vector<DxfOnlyObject> dxfOnlyObjects(const TableStyleObject& object,
                                                        Version version,
                                                        const GroupsContext& context,
                                                        NewHandles& handles);

}  // namespace tg::io::dwg
