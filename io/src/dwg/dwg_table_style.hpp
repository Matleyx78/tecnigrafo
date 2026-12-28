// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// Field layout: ACadSharp 4ef6c6a, DwgObjectReader.cs and DwgObjectReader.Objects.cs.
// Copyright (c) 2021 Albert Domenech (MIT).
// Field layout: LibreDWG 0.15 (a8f182c), src/dwg2.spec.
// Copyright (C) 2009-2010, 2018-2025 Free Software Foundation, Inc. (GPL-3.0-or-later).
// DXF conversion: dwg-analisi e8a419e, bench/holes/tablestyle.py (GPL-3.0-or-later).

#include "dwg_types.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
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

// The cell fields have DXF codes only in the synthetic CELLSTYLEMAP.
struct CellGroups {
    bool map{false};

    [[nodiscard]] Dxf code(Dxf group) const { return map ? group : kNoDxf; }

    [[nodiscard]] ColorGroups color() const { return {code(62), code(420), code(430), kNoDxf}; }
};

template <class Io>
void describeContent(Io& io, CellContentFormat& content, CellGroups groups) {
    io.dxfOnly(groups.code(300), "CONTENTFORMAT");
    io.dxfOnly(groups.code(1), "CONTENTFORMAT_BEGIN");
    io.bl(content.overrides, groups.code(90));
    io.bl(content.flags, groups.code(91));
    io.bl(content.dataType, groups.code(92));
    io.bl(content.unitType, groups.code(93));
    io.text(content.format, groups.code(300));
    io.bd(content.rotation, groups.code(40));
    io.bd(content.blockScale, groups.code(140));
    io.bl(content.alignment, groups.code(94));
    io.color(content.color, groups.color());
    io.handle(content.textStyle, groups.code(340));
    io.bd(content.textHeight, groups.code(144));
    io.dxfOnly(groups.code(309), "CONTENTFORMAT_END");
}

template <class Io>
void describeBorder(Io& io, CellBorder& border, CellGroups groups) {
    io.bl(border.edge, groups.code(95));
    if (border.edge != 0) {
        io.dxfOnly(groups.code(302), "GRIDFORMAT");
        io.dxfOnly(groups.code(1), "GRIDFORMAT_BEGIN");
        io.bl(border.overrides, groups.code(90));
        io.bl(border.type, groups.code(91));
        io.color(border.color, groups.color());
        io.bl(border.lineweight, groups.code(92));
        io.handle(border.linetype, groups.code(340));
        io.bl(border.invisible, groups.code(93));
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
    if (cell.hasData != 0) {
        io.bl(cell.overrides, groups.code(91));
        io.bl(cell.merge, groups.code(92));
        io.color(cell.fill, groups.color());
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
        for (auto& border : cell.borders) {
            describeBorder(io, border, groups);
        }
    }
    io.dxfOnly(groups.code(309), "TABLEFORMAT_END");
    io.dxfOnly(groups.code(1), "CELLSTYLE_BEGIN");
    io.bl(cell.id, groups.code(90));
    io.bl(cell.styleClass, groups.code(91));
    io.text(cell.name, groups.code(300));
    io.dxfOnly(groups.code(309), "CELLSTYLE_END");
}

void legacyGroups(GroupsOut& io, TableStyleObject& object);

}  // namespace table_style

template <class Io>
void describe(Io& io, TableStyleObject& object) {
    describe(io, object.common);
    if constexpr (std::same_as<Io, GroupsOut>) {
        table_style::legacyGroups(io, object);
    } else {
        io.rc(object.flags, kNoDxf);
        io.text(object.description, kNoDxf);
        io.bl(object.unknown1, kNoDxf);
        io.bl(object.unknown2, kNoDxf);
        io.handle(object.tableHandle, kNoDxf);
        table_style::describeCell(io, object.table);
        io.bl(object.styleCount, kNoDxf);
        // Index, type, hasData, id and class can all take the two-bit encoding.
        constexpr std::size_t kMinStyleBits = 10;
        io.resize(object.styles, object.styleCount, Stream::Data, kMinStyleBits);
        for (auto& entry : object.styles) {
            io.bl(entry.index, kNoDxf);
            table_style::describeCell(io, entry.style);
        }
    }
}

[[nodiscard]] std::vector<DxfOnlyObject> dxfOnlyObjects(const TableStyleObject& object,
                                                        Version version,
                                                        const GroupsContext& context,
                                                        NewHandles& handles);

}  // namespace tg::io::dwg
