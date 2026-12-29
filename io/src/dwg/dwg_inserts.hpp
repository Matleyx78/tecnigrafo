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

#include <cstdint>
#include <vector>

namespace tg::io::dwg {

struct EntitySequence {
    std::int32_t count{};
    std::vector<Handle> members;
    Handle end;
};

[[nodiscard]] std::vector<std::uint64_t> sequenceHandles(const EntitySequence& sequence);

template <class Io>
void describeSequenceHandles(Io& io, EntitySequence& sequence) {
    io.resize(sequence.members, sequence.count, Stream::Handles, kMinHandleBits);
    for (auto& member : sequence.members) {
        io.handle(member, kNoDxf);
    }
    io.handle(sequence.end, kNoDxf);
}

struct InsertEntity {
    CommonEntity common;
    Point3 insertion{};
    std::uint8_t scaleMode{3};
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
    constexpr std::uint8_t kIndependent = 0;
    constexpr std::uint8_t kUnitX = 1;
    constexpr std::uint8_t kUniform = 2;
    if (insert.scaleMode == kIndependent || insert.scaleMode == kUniform) {
        io.rd(insert.scale[0], kNoDxf);
    }
    if (insert.scaleMode == kIndependent || insert.scaleMode == kUnitX) {
        io.dd(insert.scale[1], insert.scale[0], kNoDxf);
        io.dd(insert.scale[2], insert.scale[0], kNoDxf);
    }
    if constexpr (std::same_as<Io, GroupsOut>) {
        const Point3 scale = insert.scaleMode == kUniform
                                 ? Point3{insert.scale[0], insert.scale[0], insert.scale[0]}
                                 : insert.scale;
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
    detail::describeInsert(io, insert, "AcDbBlockReference");
    detail::describeInsertHandles(io, insert);
}

template <class Io>
void describe(Io& io, MinsertEntity& insert) {
    detail::describeInsert(io, insert, "AcDbMInsertBlock");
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

}  // namespace tg::io::dwg
