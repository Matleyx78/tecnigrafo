// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// The order of the objects of a DWG in the sections of its DXF
// (docs/tappe/0.8.3/PT10-read-dwg.md, point 3). PT10 gives the shape of the
// sections and an order by handle; the orders of AutoCAD arrive with the
// packages that decode the containers: PT13 (dwg_order_tables.cpp), PT14
// (dwg_order_blocks.cpp) and PT20 (dwg_order_objects.cpp).

#include "dwg_common.hpp"
#include "dwg_types.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

namespace tg::io::dwg {

/// Where an entity belongs (PT10, point 1.5).
enum class Place : std::uint8_t {
    Unknown,     ///< neither its data nor a list tell it
    ModelSpace,  ///< *Model_Space: in ENTITIES
    PaperSpace,  ///< the active layout, *Paper_Space: in ENTITIES
    Block,       ///< a block, or another layout: in BLOCKS
};

/// One object of the handle map as the orders see it.
struct DrawingObject {
    std::uint64_t handle{0};
    std::uint16_t type{0};
    std::string_view dxfName;                ///< StoredObjects::dxfNames
    const ObjectType* row{nullptr};          ///< nullptr for a type that is not decoded
    std::unique_ptr<DecodedObject> decoded;  ///< empty when its bits could not be read
    /// True for an object that gives no DXF groups: of a type that is not
    /// decoded, unreadable, or left raw by point 1.3.
    bool raw{true};
    bool entity{false};
    EntityHeader header;           ///< of an entity
    Place place{Place::Unknown};   ///< of an entity
    std::uint64_t blockRecord{0};  ///< the BLOCK_RECORD of its place, 0 if unknown
};

/// The entities of one place, as positions in Drawing::objects.
using Contents = std::vector<std::size_t>;

/// A block of the BLOCKS section: its BLOCK and its ENDBLK.
struct BlockFrame {
    const DrawingObject* begin{nullptr};
    const DrawingObject* end{nullptr};
};

/// The objects of the file, tied to each other.
struct Drawing {
    std::vector<DrawingObject> objects;  ///< in handle order
    /// The block records of *Model_Space and of the active *Paper_Space, 0 if
    /// the file does not say them.
    std::uint64_t modelSpace{0};
    std::uint64_t paperSpace{0};
    /// The dictionary of the named objects for the header, 0 if it cannot be
    /// read. It may not be the handle of a dictionary.
    std::uint64_t rootDictionary{0};
    /// The entities by place, without BLOCK, ENDBLK and the members of a
    /// sequence, in handle order.
    Contents modelEntities;
    Contents paperEntities;
    std::map<std::uint64_t, Contents> blockEntities;  ///< by block record
    Contents unknownEntities;
    /// The members of a sequence by the position of the entity that owns
    /// them: ATTRIB and SEQEND of an INSERT, VERTEX and SEQEND of a POLYLINE;
    /// in handle order, the SEQEND last.
    std::map<std::size_t, Contents> members;
    std::map<std::uint64_t, BlockFrame> frames;  ///< by block record

    /// The position of the object with this handle, or objects.size().
    [[nodiscard]] std::size_t find(std::uint64_t handle) const;
};

/// True for the INSERT and the MINSERT, whose members make one entity with
/// them (docs/adr/0044, point 4).
[[nodiscard]] bool isInsert(std::uint16_t type);

/// A table of the TABLES section.
struct TableOrder {
    std::string_view name;                  ///< "LAYER"
    const DrawingObject* control{nullptr};  ///< its control object, if it is decoded
    std::vector<const DrawingObject*> records;
};

/// The tables that have something decoded, in the fixed order of AutoCAD.
[[nodiscard]] std::vector<TableOrder> orderTables(const Drawing& drawing);

/// A block of the BLOCKS section. The entities of the model space and of the
/// active layout are not here: they go in ENTITIES.
struct BlockOrder {
    BlockFrame frame;
    std::vector<const DrawingObject*> entities;  ///< orderContents() of the block
};

/// The blocks whose BLOCK and ENDBLK are decoded.
[[nodiscard]] std::vector<BlockOrder> orderBlocks(const Drawing& drawing);

/// The entities of one place, raw ones included, in their order: each one
/// followed by its members.
[[nodiscard]] std::vector<const DrawingObject*> orderContents(
    const Drawing& drawing, std::span<const std::size_t> contents);

/// The entities of ENTITIES, raw ones included: those of the model space,
/// then those of the active layout.
[[nodiscard]] std::vector<const DrawingObject*> orderEntities(const Drawing& drawing);

/// The decoded objects of the OBJECTS section.
[[nodiscard]] std::vector<const DrawingObject*> orderObjects(const Drawing& drawing);

/// DXF-only objects linked by a dictionary, visited with its DWG entries.
using DxfDictionaryChildren = std::map<std::uint64_t, std::vector<DxfOnlyObject>>;
using OrderedDxfObject = std::variant<const DrawingObject*, const DxfOnlyObject*>;
[[nodiscard]] std::vector<OrderedDxfObject> orderObjects(const Drawing& drawing,
                                                         const DxfDictionaryChildren& children);

}  // namespace tg::io::dwg
