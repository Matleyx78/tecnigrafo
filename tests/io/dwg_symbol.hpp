// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// A DWG to insert as a block (docs/tappe/0.8.3/PT28-insert-dwg.md, "Test
// richiesti"), for the tests of io and of cmd: written with the descriptions
// of the types that the reader knows, with objects that it cannot read.

#include "dwg/dwg_blocks.hpp"
#include "dwg/dwg_classes.hpp"
#include "dwg/dwg_common.hpp"
#include "dwg/dwg_dimensions.hpp"
#include "dwg/dwg_entities_simple.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_inserts.hpp"
#include "dwg/dwg_polylines.hpp"
#include "dwg/dwg_tables.hpp"
#include "dwg/dwg_texts.hpp"
#include "dwg_build.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg::testing {

class SymbolBuild {
public:
    static constexpr std::uint64_t kModel = 0x70;
    static constexpr std::uint64_t kPaper = 0x6C;
    static constexpr std::uint64_t kLayer = 0x10;
    static constexpr std::uint8_t kSoftOwner = 2;
    static constexpr std::uint8_t kHardOwner = 3;
    static constexpr std::uint8_t kSoftPointer = 4;
    static constexpr std::uint8_t kHardPointer = 5;

    /// The two spaces, empty, the layer 0 and the style ISO-25.
    SymbolBuild() {
        TableControl<FixedType::BlockControl> control;
        control.common.handle = {0, 0x1};
        control.common.owner = {kSoftPointer, 0};
        control.fixedRecords = {Handle{kHardOwner, kModel}, Handle{kHardOwner, kPaper}};
        add(FixedType::BlockControl, 0x1, control);
        LtypeRecord linetype;
        linetype.common = recordNamed(kLinetype, "Continuous");
        add(FixedType::Ltype, kLinetype, linetype);
        addLayer(kLayer, "0");
        DimStyleRecord style;
        style.common = recordNamed(kDimStyle, "ISO-25");
        add(FixedType::Dimstyle, kDimStyle, style);
        addBlock(kModel, "*Model_Space");
        addBlock(kPaper, "*Paper_Space");
    }

    void addLayer(std::uint64_t handle, std::string name) {
        LayerRecord layer;
        layer.common = recordNamed(handle, std::move(name));
        layer.color.rgb = 0xc3000007;  // the index 7
        layer.linetype = {kHardPointer, kLinetype};
        add(FixedType::Layer, handle, layer);
    }

    /// The LAYER table, with its records in the order of `layers`.
    void listLayers(const std::vector<std::uint64_t>& layers) {
        TableControl<FixedType::LayerControl> control;
        control.common.handle = {0, 0x2};
        control.common.owner = {kSoftPointer, 0};
        control.recordCount = static_cast<std::int32_t>(layers.size());
        for (const std::uint64_t layer : layers) {
            control.records.push_back({kSoftOwner, layer});
        }
        add(FixedType::LayerControl, 0x2, control);
    }

    /// The BLOCK_RECORD `handle`, its BLOCK handle + 1 and its ENDBLK
    /// handle + 2. The record of a block of a dimension is only "*D".
    void addBlock(std::uint64_t handle, const std::string& name) {
        BlockRecord record;
        record.common = recordNamed(handle, name.starts_with("*D") ? "*D" : name);
        record.anonymous = name.starts_with("*D");
        add(FixedType::BlockHeader, handle, record);
        add(FixedType::Block, handle + 1, BlockBegin{common(handle + 1, handle), name});
        add(FixedType::Endblk, handle + 2, BlockEnd{common(handle + 2, handle)});
    }

    void addLine(std::uint64_t handle, std::uint64_t owner, std::uint64_t layer = kLayer) {
        LineEntity line;
        line.common = common(handle, owner, layer);
        line.end = {10.0, 0.0, 0.0};
        add(FixedType::Line, handle, line);
    }

    /// An INSERT that lists `members`: its ATTRIB, and its SEQEND last.
    void addInsert(std::uint64_t handle, std::uint64_t owner, std::uint64_t block,
                   std::vector<std::uint64_t> members = {}) {
        InsertEntity insert;
        insert.common = common(handle, owner);
        insert.block = {kHardPointer, block};
        if (!members.empty()) {
            insert.hasAttributes = true;
            insert.attributes.end = {kHardOwner, members.back()};
            members.pop_back();
            insert.attributes.count = static_cast<std::int32_t>(members.size());
            for (const std::uint64_t member : members) {
                insert.attributes.members.push_back({kHardOwner, member});
            }
        }
        add(FixedType::Insert, handle, insert);
    }

    void addAttrib(std::uint64_t handle, std::uint64_t insert, std::string tag) {
        AttribEntity attrib;
        attrib.common = common(handle, insert);
        attrib.attribute.text.height = 2.5;
        attrib.attribute.text.value = "K1";
        attrib.attribute.tag = std::move(tag);
        add(FixedType::Attrib, handle, attrib);
    }

    /// A dimension with the block `block`: a linear one, which Tecnigrafo
    /// handles, or one of the types that it keeps as DXF groups.
    void addDimension(std::uint64_t handle, std::uint64_t owner, std::uint64_t block,
                      std::string_view type = "DIMENSION") {
        if (type == "DIMENSION") {
            auto dimension = dimensionOf<LinearDimension>(handle, owner, block);
            dimension.secondPoint = {40.0, 0.0, 0.0};
            add(FixedType::DimensionLinear, handle, dimension);
        } else if (type == "ARC_DIMENSION") {
            addOfClass(type, handle, dimensionOf<ArcDimension>(handle, owner, block));
        } else {
            addOfClass(type, handle, dimensionOf<LargeRadialDimension>(handle, owner, block));
        }
    }

    /// A POINT, which Tecnigrafo keeps as DXF groups.
    void addPoint(std::uint64_t handle, std::uint64_t owner) {
        PointEntity point;
        point.common = common(handle, owner);
        add(FixedType::Point, handle, point);
    }

    /// A POLYLINE, which Tecnigrafo keeps as DXF groups, with its two VERTEX,
    /// handle + 1 and handle + 2, and its SEQEND `end`.
    void addPolyline(std::uint64_t handle, std::uint64_t owner, std::uint64_t end) {
        Polyline2dEntity polyline;
        polyline.common = common(handle, owner);
        polyline.vertices.count = 2;
        for (const std::uint64_t member : {handle + 1, handle + 2}) {
            polyline.vertices.members.push_back({kHardOwner, member});
            Vertex2dEntity vertex;
            vertex.common = common(member, handle);
            add(FixedType::Vertex2d, member, vertex);
        }
        polyline.vertices.end = {kHardOwner, end};
        add(FixedType::Polyline2d, handle, polyline);
        add(FixedType::Seqend, end, SeqendEntity{common(end, handle)});
    }

    void addMText(std::uint64_t handle, std::uint64_t owner, std::uint64_t style) {
        MTextEntity text;
        text.common = common(handle, owner);
        text.text.height = 2.5;
        text.text.value = "40";
        text.text.style = {kHardPointer, style};
        add(FixedType::Mtext, handle, text);
    }

    /// An entity of which only the common data can be read.
    void addRaw(FixedType type, std::uint64_t handle, std::uint64_t owner) {
        add(type, handle, common(handle, owner));
    }

    /// An object of which nothing can be read, nor its owner.
    void addUnreadable(FixedType type, std::uint64_t handle) {
        file.objects.push_back({handle, static_cast<std::uint16_t>(type), {}, {}, {}});
    }

    /// A table record cut before its name.
    void addBrokenRecord(FixedType type, std::uint64_t handle) {
        add(type, handle, recordNamed(handle, {}).object);
    }

    void remove(std::uint64_t handle) {
        std::erase_if(file.objects,
                      [handle](const ObjectBuild& object) { return object.handle == handle; });
    }

    DwgBuild file;

private:
    static constexpr std::uint64_t kLinetype = 0x5D;
    static constexpr std::uint64_t kDimStyle = 0x59;

    static CommonTableRecord recordNamed(std::uint64_t handle, std::string name) {
        CommonTableRecord record;
        record.object.handle = {0, handle};
        record.object.owner = {kSoftPointer, 0};
        record.name = std::move(name);
        record.xref = {kHardPointer, 0};
        return record;
    }

    /// The common data of an entity of `owner`: a space is in the mode.
    static CommonEntity common(std::uint64_t handle, std::uint64_t owner,
                               std::uint64_t layer = kLayer) {
        CommonEntity entity;
        entity.object.handle = {0, handle};
        entity.layer = {kHardPointer, layer};
        if (owner == kModel || owner == kPaper) {
            entity.mode = owner == kModel ? CommonEntity::kModelSpace : CommonEntity::kPaperSpace;
        } else {
            entity.mode = CommonEntity::kOwned;
            entity.object.owner = {kSoftPointer, owner};
        }
        return entity;
    }

    template <class T>
    static T dimensionOf(std::uint64_t handle, std::uint64_t owner, std::uint64_t block) {
        T dimension;
        dimension.common = common(handle, owner);
        dimension.definitionPoint = {40.0, 10.0, 0.0};
        dimension.textPoint = {20.0, 11.875};
        dimension.measurement = 40.0;
        dimension.style = {kHardPointer, kDimStyle};
        dimension.block = {kHardPointer, block};
        return dimension;
    }

    template <class T>
    void add(FixedType type, std::uint64_t handle, T object) {
        file.objects.push_back(
            objectOf(handle, static_cast<std::uint16_t>(type), std::move(object)));
    }

    /// An entity of the class `name`, which the file lists.
    template <class T>
    void addOfClass(std::string_view name, std::uint64_t handle, T object) {
        constexpr std::uint16_t kFirstClass = 500;
        auto found = std::ranges::find(file.classes, name, &DwgClass::dxfName);
        if (found == file.classes.end()) {
            DwgClass added;
            added.number = static_cast<std::uint16_t>(kFirstClass + file.classes.size());
            added.dxfName = std::string{name};
            added.isEntity = true;
            found = file.classes.insert(found, std::move(added));
        }
        file.objects.push_back(objectOf(handle, found->number, std::move(object)));
    }
};

/// Adds the INSERT DF of the block 40 in `owner`, with its ATTRIB E1 and E2,
/// which cannot be read, and its SEQEND E3, as in dwg-blocchi-2013. If not
/// `listed`, nothing tells that E2 is of the INSERT.
inline void addBrokenInsert(SymbolBuild& symbol, std::uint64_t owner, bool listed = true) {
    if (listed) {
        symbol.addInsert(0xDF, owner, 0x40, {0xE1, 0xE2, 0xE3});
        symbol.addAttrib(0xE1, 0xDF, "A");
    } else {
        symbol.addInsert(0xDF, owner, 0x40);
    }
    symbol.addUnreadable(FixedType::Attrib, 0xE2);
    if (listed) {
        // Its common data are its only ones.
        symbol.addRaw(FixedType::Seqend, 0xE3, 0xDF);
    }
}

/// Adds the block *D1 (50), with a LINE and a MTEXT whose style cannot be
/// read, and its dimension 60 in `owner`, of a type of addDimension().
inline void addBrokenDimension(SymbolBuild& symbol, std::uint64_t owner,
                               std::string_view type = "DIMENSION") {
    symbol.addBrokenRecord(FixedType::Style, 0x56);
    symbol.addBlock(0x50, "*D1");
    symbol.addLine(0x53, 0x50);
    symbol.addMText(0x54, 0x50, 0x56);
    symbol.addDimension(0x60, owner, 0x50, type);
}

}  // namespace tg::io::dwg::testing
