// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a and LibreDWG 0.15 (a8f182c): see dwg_blocks.hpp.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_blocks.hpp"

#include "../dxf_entities.hpp"
#include "dwg_inserts.hpp"
#include "tg/core/math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {
namespace {

// The bits of group 70 of a BLOCK. The DXF reference has the 64 too, "the
// definition is referenced", which is ignored on input and AutoCAD does not
// write.
constexpr int kAnonymous = 1;
constexpr int kHasAttributes = 2;
constexpr int kXref = 4;
constexpr int kOverlay = 8;
constexpr int kResolved = 32;  // of every table record
constexpr int kHighestFlags = 127;

constexpr std::string_view kRecordSubclass = "AcDbBlockTableRecord";
constexpr std::string_view kBlockSubclass = "AcDbBlockBegin";
constexpr std::string_view kDimStyleSubclass = "AcDbDimStyleTableRecord";

/// Sets a text from its group, unless it already gives the same value.
void setText(std::string& text, const core::RawGroup* group, GroupsReader& groups) {
    if (group == nullptr) {
        text.clear();
    } else if (dxfValue(text) != group->value) {
        text = groups.text(*group);
    }
}

int flagsOf(const core::RawGroup* group, GroupsReader& groups) {
    return group == nullptr ? 0 : static_cast<int>(groups.integer(*group, 0, kHighestFlags));
}

/// Sets what gives the bits 16 and 32 of a record named `name`: that it depends
/// on an xref, and on which one, the block before the bar of "parte|Muri". The
/// reference keeps its bits if it already is that one, and goes away when the
/// record does not depend on its xref any more.
void setDependence(CommonTableRecord& record, int flags, std::string_view name,
                   const GroupsReader& groups) {
    constexpr int kDependentResolved = CommonTableRecord::kXrefDependentFlag | kResolved;
    // Before the new flags: the old 32 is there only with the old 16.
    const bool named = (recordFlags(record) & kResolved) != 0;
    record.setFlags70(flags);
    if ((flags & kDependentResolved) != kDependentResolved) {
        if (named) {
            record.xref = detail::kNoReference;
        }
        return;
    }
    const std::size_t bar = name.find('|');
    if (bar == std::string_view::npos) {
        return;  // the name does not tell which one
    }
    // The bit is ignored on input (DXF reference): no xref is no failure.
    const auto& handleOf = groups.context().handleOf;
    const std::uint64_t xref =
        handleOf ? handleOf("BLOCK_RECORD", name.substr(0, bar)).value_or(0) : 0;
    if (xref != record.xref.value) {
        record.xref = {detail::kNoReference.code, xref};
    }
}

/// The name that the bits of a record have: without the number for an
/// anonymous block and for a layout (BlockRecord::common).
std::string_view nameInRecord(std::string_view name) {
    return name.starts_with('*') ? name.substr(0, name.find_last_not_of("0123456789") + 1) : name;
}

/// What the DXF has in the BLOCK, whose groups are `groups`.
void fillFromBlock(BlockRecord& record, std::string_view name, GroupsReader& groups) {
    const int flags = flagsOf(groups.first(70, kBlockSubclass), groups);
    const auto isResolved = [&record] {
        return (record.blockFlags() & kResolved) != 0;
    };
    const bool wasResolved = record.isXref() && isResolved();
    record.anonymous = (flags & kAnonymous) != 0;
    record.hasAttributes = (flags & kHasAttributes) != 0;
    record.xref = (flags & kXref) != 0;
    record.overlay = (flags & kOverlay) != 0;
    setDependence(record.common, flags, name, groups);
    if (record.isXref()) {
        // The 32 of an xref also says that it is loaded. The xref that it depends
        // on gives the same bit, and would hide an xref that was not loaded.
        const bool resolved = (flags & kResolved) != 0;
        if (wasResolved != resolved || isResolved() != resolved) {
            record.unloaded = !resolved;
            if (!resolved) {
                record.common.xref = detail::kNoReference;
            }
        }
    }
    const Point3 basePoint =
        detail::axesFromGroups(groups, kBlockSubclass, {10, 20, 30}, {0.0, 0.0, 0.0});
    if (basePoint != record.basePoint) {  // a zero keeps its sign
        record.basePoint = basePoint;
    }
    setText(record.path, groups.first(1, kBlockSubclass), groups);
    setText(record.description, groups.first(4, kBlockSubclass), groups);
}

}  // namespace

int BlockRecord::blockFlags() const {
    const bool resolved = isXref() && !unloaded;
    // recordFlags() has the bit 32 too, for a block that depends on an xref.
    return ((anonymous ? kAnonymous : 0) + (hasAttributes ? kHasAttributes : 0) +
            (xref ? kXref : 0) + (overlay ? kOverlay : 0) + (resolved ? kResolved : 0)) |
           recordFlags(common);
}

std::vector<std::uint64_t> ownedObjects(const BlockRecord& block) {
    std::vector<std::uint64_t> handles;
    handles.reserve(block.entities.size());
    for (const Handle& entity : block.entities) {
        handles.push_back(entity.value);
    }
    return handles;
}

void setOwnedObjects(BlockRecord& block, std::uint64_t begin,
                     std::span<const std::uint64_t> entities, std::uint64_t end) {
    detail::setOwned(block.begin, begin);
    block.entities = detail::ownedHandles(block.entities, entities);
    block.entityCount = static_cast<std::int32_t>(entities.size());
    detail::setOwned(block.end, end);
}

void fromGroups(BlockRecord& block, GroupsReader& groups) {
    const core::RawGroup* const name = groups.first(2, kRecordSubclass);
    if (name == nullptr) {
        groups.fail("it has no name");
        return;
    }
    const core::RawGroup stored{2, std::string(nameInRecord(name->value))};
    setText(block.common.name, &stored, groups);

    std::size_t previewBytes = 0;
    for (const auto* const chunk : groups.all(310, kRecordSubclass)) {
        previewBytes += trimDxf(chunk->value).size() / 2;
    }
    block.previewSize = static_cast<std::int32_t>(previewBytes);

    const std::size_t inserts = groups.all(331, "{BLKREFS").size();
    block.inserts.resize(inserts);
    // A new mark is 1, as in the BLOCK_RECORD 91 of dwg-xref-parte-2010; the 0
    // at the end goes after it.
    block.insertMarks.pop_back();
    block.insertMarks.resize(inserts, 1);
    block.insertMarks.push_back(0);

    if (block.begin.value == 0) {
        groups.fail("its BLOCK is not known");
        return;
    }
    if (block.end.value == 0) {
        groups.fail("its ENDBLK is not known");
        return;
    }
    // The BLOCK of a space can be raw: then the record keeps what it has.
    const auto& groupsOf = groups.context().groupsOf;
    if (const auto* const own = groupsOf ? groupsOf(block.begin.value) : nullptr) {
        GroupsReader begin(*own, groups.version(), groups.context());
        fillFromBlock(block, name->value, begin);
        if (const auto& failure = begin.failure()) {
            groups.fail("its BLOCK: " + *failure);
        }
    }
    if (block.isXref()) {  // the list is not in its bits
        block.entities.clear();
        block.entityCount = 0;
    }
}

BlockData blockData(const BlockRecord& block) {
    return {block.blockFlags(), block.basePoint, block.path, block.description};
}

void fromGroups(BlockBegin& block, GroupsReader& groups) {
    // Those of the record, and the 3, which says the name again.
    for (const Dxf code : std::to_array<Dxf>({70, 10, 20, 30, 3, 1, 4})) {
        static_cast<void>(groups.all(code, kBlockSubclass));
    }
    const core::RawGroup* const name = groups.first(2, kBlockSubclass);
    if (name == nullptr) {
        groups.fail("it has no name");
        return;
    }
    // A BLOCK read without a name has that of its record, if that one is whole.
    const bool inRecord = block.name.empty() && block.common.object.handle.value != 0 &&
                          nameInRecord(name->value) == name->value;
    if (!inRecord) {
        setText(block.name, name, groups);
    }
}

bool DimStyleRecord::isByBlock(const CmColor& color) {
    // The method is in the high byte of rgb: ByBlock, or the index 0.
    constexpr std::uint32_t kIndexZero = 0xc3000000;
    return color.rgb == byBlock().rgb || color.rgb == kIndexZero ||
           (color.rgb == 0 && color.index == 0);
}

void fromGroups(DimStyleRecord& style, GroupsReader& groups) {
    constexpr int kFlag = 1;
    constexpr Dxf kTextStyle = 340;
    // The first 70: a second one is DIMTFILLCLR.
    const int flags = flagsOf(groups.first(70, kDimStyleSubclass), groups);
    const core::RawGroup* const name = groups.first(2, kDimStyleSubclass);
    setDependence(style.common, flags, name == nullptr ? std::string_view{} : name->value, groups);
    style.flag = (flags & kFlag) != 0;

    if (const auto* const jog = groups.first(50, kDimStyleSubclass); jog == nullptr) {
        style.dimjogang = DimStyleRecord{}.dimjogang;
    } else if (const double degrees = groups.real(*jog); toDegrees(style.dimjogang) != degrees) {
        style.dimjogang = core::degreesToRadians(degrees);
    }

    if (groups.first(kTextStyle, kDimStyleSubclass) == nullptr) {
        // A style read without a text style stays so.
        if (style.common.object.handle.value == 0 || style.dimtxsty.value != 0) {
            style.dimtxsty = {detail::kNoReference.code, groups.handleOf("STYLE", "Standard")};
        }
        groups.keep(style.dimtxsty);
    }

    struct Arrow {
        Dxf name;
        Dxf handle;
        Handle* block;
    };

    for (const Arrow& arrow : {Arrow{5, 342, &style.dimblk}, Arrow{6, 343, &style.dimblk1},
                               Arrow{7, 344, &style.dimblk2}}) {
        const core::RawGroup* const block = groups.first(arrow.name, kDimStyleSubclass);
        // An empty name is the closed filled arrow, which has no block.
        if (block != nullptr && !trimDxf(block->value).empty() &&
            groups.first(arrow.handle, kDimStyleSubclass) == nullptr) {
            *arrow.block = {detail::kNoReference.code,
                            groups.handleOf("BLOCK_RECORD", block->value)};
            groups.keep(*arrow.block);
        }
    }
}

}  // namespace tg::io::dwg
