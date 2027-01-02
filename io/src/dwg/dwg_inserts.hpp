// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Field references: ACadSharp 4ef6c6a, DwgObjectReader.cs (INSERT, MINSERT, SEQEND).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Field references: LibreDWG 0.15 (a8f182c), src/dwg.spec and src/insert.spec.
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_entities_simple.hpp"
#include "dwg_groups_in.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tg::io::dwg {

namespace detail {

/// How an object refers to one that it owns: the BLOCK, the entities and the
/// ENDBLK of the BLOCK_RECORD 70 of dwg-entita-base-2018, the attributes and
/// the SEQEND of the INSERT 9F of dwg-simbolo-2010.
inline constexpr std::uint8_t kHardOwner = 3;

/// Changes a reference to an owned object, which keeps its bits if it already
/// is that one.
inline void setOwned(Handle& reference, std::uint64_t handle) {
    if (reference.value != handle) {
        reference = {kHardOwner, handle};
    }
}

/// The references to the objects `handles`: those of `old` keep their bits.
[[nodiscard]] inline std::vector<Handle> ownedHandles(const std::vector<Handle>& old,
                                                      std::span<const std::uint64_t> handles) {
    std::unordered_map<std::uint64_t, Handle> known;
    known.reserve(old.size());
    for (const Handle& reference : old) {
        known.try_emplace(reference.value, reference);
    }
    std::vector<Handle> references;
    references.reserve(handles.size());
    for (const std::uint64_t handle : handles) {
        const auto found = known.find(handle);
        references.push_back(found == known.end() ? Handle{kHardOwner, handle} : found->second);
    }
    return references;
}

}  // namespace detail

struct EntitySequence {
    std::int32_t count{};
    std::vector<Handle> members;
    Handle end;
};

[[nodiscard]] std::vector<std::uint64_t> sequenceHandles(const EntitySequence& sequence);

/// Gives a sequence its members in their order and its SEQEND. The DXF has them
/// after the entity, not in its groups: the caller takes them from the drawing,
/// before the groups. A reference that the sequence already had keeps its bits.
inline void setSequence(EntitySequence& sequence, std::span<const std::uint64_t> members,
                        std::uint64_t end) {
    sequence.members = detail::ownedHandles(sequence.members, members);
    sequence.count = static_cast<std::int32_t>(members.size());
    detail::setOwned(sequence.end, end);
}

template <class Io>
void describeSequenceHandles(Io& io, EntitySequence& sequence) {
    io.resize(sequence.members, sequence.count, Stream::Handles, kMinHandleBits);
    for (auto& member : sequence.members) {
        io.handle(member, kNoDxf);
    }
    io.handle(sequence.end, kNoDxf);
}

struct InsertEntity {
    /// How the scale is in the bits: each factor; the first one is 1 and the
    /// others are there; one for the three; none, since they are all 1.
    static constexpr std::uint8_t kIndependent = 0;
    static constexpr std::uint8_t kUnitX = 1;
    static constexpr std::uint8_t kUniform = 2;
    static constexpr std::uint8_t kNoScale = 3;

    CommonEntity common;
    Point3 insertion{};
    std::uint8_t scaleMode{kNoScale};
    Point3 scale{1, 1, 1};
    double rotation{};
    Point3 normal{0, 0, 1};
    bool hasAttributes{};
    Handle block;
    EntitySequence attributes;
};

struct MinsertEntity : InsertEntity {
    std::int16_t columns{1};
    std::int16_t rows{1};
    double columnSpacing{};
    double rowSpacing{};
};

struct SeqendEntity {
    CommonEntity common;
};

[[nodiscard]] std::vector<std::uint64_t> ownedObjects(const InsertEntity& insert);

namespace detail {

inline constexpr const char* kInsertSubclass = "AcDbBlockReference";
inline constexpr const char* kMinsertSubclass = "AcDbMInsertBlock";

/// The three factors of the DXF.
[[nodiscard]] inline Point3 dxfScale(const InsertEntity& insert) {
    return insert.scaleMode == InsertEntity::kUniform
               ? Point3{insert.scale[0], insert.scale[0], insert.scale[0]}
               : insert.scale;
}

template <class Io>
void describeInsert(Io& io, InsertEntity& insert, const char* subclass) {
    describe(io, insert.common);
    io.subclass(subclass);
    if (insert.hasAttributes) {
        io.dxfOnly(66, 1);
    }
    if constexpr (std::same_as<Io, GroupsOut>) {
        io.name(insert.block, 2);
    }
    io.bd3(insert.insertion, 10);
    io.bb(insert.scaleMode, kNoDxf);
    if (insert.scaleMode == InsertEntity::kIndependent ||
        insert.scaleMode == InsertEntity::kUniform) {
        io.rd(insert.scale[0], kNoDxf);
    }
    if (insert.scaleMode == InsertEntity::kIndependent ||
        insert.scaleMode == InsertEntity::kUnitX) {
        io.dd(insert.scale[1], insert.scale[0], kNoDxf);
        io.dd(insert.scale[2], insert.scale[0], kNoDxf);
    }
    if constexpr (std::same_as<Io, GroupsOut>) {
        const Point3 scale = dxfScale(insert);
        for (std::size_t axis = 0; axis < scale.size(); ++axis) {
            io.onlyIf(scale[axis] != 1.0);
            io.dxfOnly(static_cast<Dxf>(41 + axis), scale[axis]);
        }
    }
    io.bd(insert.rotation, kNoDxf);
    io.onlyIf(insert.rotation != 0.0);
    io.dxfOnly(50, [&] { return angleInDegrees(insert.rotation); });
    io.bd3(insert.normal, kNoDxf);
    if (hasExtrusion(insert.normal)) {
        io.dxfOnly(210, insert.normal[0]);
        io.dxfOnly(220, insert.normal[1]);
        io.dxfOnly(230, insert.normal[2]);
    }
    io.b(insert.hasAttributes, kNoDxf);
    if (insert.hasAttributes) {
        io.bl(insert.attributes.count, kNoDxf);
    }
}

template <class Io>
void describeInsertHandles(Io& io, InsertEntity& insert) {
    io.handle(insert.block, kNoDxf);
    if (insert.hasAttributes) {
        describeSequenceHandles(io, insert.attributes);
    }
}

}  // namespace detail

template <class Io>
void describe(Io& io, InsertEntity& insert) {
    detail::describeInsert(io, insert, detail::kInsertSubclass);
    detail::describeInsertHandles(io, insert);
}

template <class Io>
void describe(Io& io, MinsertEntity& insert) {
    detail::describeInsert(io, insert, detail::kMinsertSubclass);
    io.onlyIf(insert.columns != 1);
    io.bs(insert.columns, 70);
    io.onlyIf(insert.rows != 1);
    io.bs(insert.rows, 71);
    io.onlyIf(insert.columnSpacing != 0.0);
    io.bd(insert.columnSpacing, 44);
    io.onlyIf(insert.rowSpacing != 0.0);
    io.bd(insert.rowSpacing, 45);
    detail::describeInsertHandles(io, insert);
}

template <class Io>
void describe(Io& io, SeqendEntity& end) {
    describe(io, end.common);
}

// What GroupsIn cannot match (dwg_groups_in.hpp).

namespace detail {

/// The groups of three axes, `missing` where one is not there.
[[nodiscard]] inline Point3 axesFromGroups(GroupsReader& groups, std::string_view subclass,
                                           const std::array<Dxf, 3>& codes, const Point3& missing) {
    Point3 value = missing;
    for (std::size_t axis = 0; axis < value.size(); ++axis) {
        if (const auto* const group = groups.first(codes.at(axis), subclass)) {
            value.at(axis) = groups.real(*group);
        }
    }
    return value;
}

inline void insertFromGroups(InsertEntity& insert, GroupsReader& groups,
                             std::string_view subclass) {
    if (groups.first(2, subclass) == nullptr) {
        groups.fail("it names no block");
    }

    const Point3 scale = axesFromGroups(groups, subclass, {41, 42, 43}, {1.0, 1.0, 1.0});
    if (scale != dxfScale(insert)) {
        insert.scale = scale;
        // The shortest form, as in the test drawings: no factor in the INSERT 97
        // of dwg-xref-parte-2010, one in its INSERT 98, three in the INSERT A1 of
        // dwg-xref-2013. None of them has only the first factor 1: for that form
        // the readers that the fields come from are the only source.
        if (scale[0] == scale[1] && scale[1] == scale[2]) {
            insert.scaleMode = scale[0] == 1.0 ? InsertEntity::kNoScale : InsertEntity::kUniform;
        } else {
            insert.scaleMode = scale[0] == 1.0 ? InsertEntity::kUnitX : InsertEntity::kIndependent;
        }
    }

    groups.setAngle(insert.rotation, groups.first(50, subclass));
    const Point3 normal = axesFromGroups(groups, subclass, {210, 220, 230}, kDefaultNormal);
    if (normal != insert.normal) {  // a zero keeps its sign
        insert.normal = normal;
    }

    constexpr std::int64_t kHighest = 32767;
    const core::RawGroup* const follow = groups.first(66, subclass);
    insert.hasAttributes = follow != nullptr && groups.integer(*follow, 0, kHighest) != 0;
    if (!insert.hasAttributes) {
        insert.attributes = {};
    } else if (insert.attributes.end.value == 0) {
        groups.fail("its attributes and their SEQEND are not known");
    }
}

/// The columns (70) or the rows (71) of an INSERT: none and 0 are one.
[[nodiscard]] inline std::int16_t countFromGroups(GroupsReader& groups, Dxf code) {
    constexpr std::int64_t kHighest = 32767;
    const core::RawGroup* const group = groups.first(code, kInsertSubclass);
    const std::int64_t count = group == nullptr ? 1 : groups.integer(*group, 0, kHighest);
    return static_cast<std::int16_t>(std::max<std::int64_t>(count, 1));
}

/// A MINSERT with the subclass of an INSERT, as other programs write it.
/// GroupsIn looks for the groups in the subclass that describe() gives: here
/// they are in another one, so this reads them all and keeps the fields.
inline void minsertFromInsert(MinsertEntity& insert, GroupsReader& groups) {
    static_cast<void>(groups.first(100, kInsertSubclass));
    insertFromGroups(insert, groups, kInsertSubclass);
    if (const auto* const name = groups.first(2, kInsertSubclass)) {
        const std::uint64_t block = groups.handleOf("BLOCK_RECORD", name->value);
        if (block != insert.block.value) {
            insert.block = {handleCode(2), block};
        }
    }
    groups.keep(insert.block);

    const auto setReal = [&groups](double& value, double wanted) {
        if (wanted != value) {  // a zero keeps its sign
            value = wanted;
        }
        groups.keep(value);
    };
    const Point3 insertion = axesFromGroups(groups, kInsertSubclass, {10, 20, 30}, {0.0, 0.0, 0.0});
    for (std::size_t axis = 0; axis < insertion.size(); ++axis) {
        setReal(insert.insertion.at(axis), insertion.at(axis));
    }
    insert.columns = countFromGroups(groups, 70);
    groups.keep(insert.columns);
    insert.rows = countFromGroups(groups, 71);
    groups.keep(insert.rows);
    const core::RawGroup* const columnSpacing = groups.first(44, kInsertSubclass);
    setReal(insert.columnSpacing, columnSpacing == nullptr ? 0.0 : groups.real(*columnSpacing));
    const core::RawGroup* const rowSpacing = groups.first(45, kInsertSubclass);
    setReal(insert.rowSpacing, rowSpacing == nullptr ? 0.0 : groups.real(*rowSpacing));
}

}  // namespace detail

/// The attributes and the SEQEND are those that the insert already has: a new
/// one with the 66 needs setSequence() before.
inline void fromGroups(InsertEntity& insert, GroupsReader& groups) {
    constexpr std::string_view kSubclass = detail::kInsertSubclass;
    detail::insertFromGroups(insert, groups, kSubclass);
    // Other programs write one column and one row, whose spacings say nothing.
    // More of them are a MINSERT: see its isTypeOf().
    for (const Dxf code : std::to_array<Dxf>({70, 71})) {
        if (const auto* const count = groups.first(code, kSubclass)) {
            static_cast<void>(groups.integer(*count, 0, 1));
        }
    }
    for (const Dxf code : std::to_array<Dxf>({44, 45})) {
        static_cast<void>(groups.first(code, kSubclass));
    }
}

/// The bits do not say which subclass the groups had: describe() always gives
/// AcDbMInsertBlock, as AutoCAD does.
inline void fromGroups(MinsertEntity& insert, GroupsReader& groups) {
    if (groups.first(100, detail::kMinsertSubclass) != nullptr) {
        detail::insertFromGroups(insert, groups, detail::kMinsertSubclass);
    } else {
        detail::minsertFromInsert(insert, groups);
    }
}

/// The DXF calls INSERT the MINSERT too. AutoCAD gives it a subclass of its own;
/// other programs write an INSERT with more than one column or row.
[[nodiscard]] inline bool isTypeOf(const MinsertEntity* /*type*/, const core::RawGroups& groups) {
    const GroupsInContext nothing;
    GroupsReader reader(groups, Version::AC1032, nothing);
    return reader.first(100, detail::kMinsertSubclass) != nullptr ||
           detail::countFromGroups(reader, 70) > 1 || detail::countFromGroups(reader, 71) > 1;
}

inline void fromGroups(SeqendEntity& /*end*/, GroupsReader& /*groups*/) {}

}  // namespace tg::io::dwg
