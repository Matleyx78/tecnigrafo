// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a and LibreDWG 0.15 (a8f182c): see dwg_blocks.hpp.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_blocks.hpp"

#include <cstdint>
#include <vector>

namespace tg::io::dwg {

int BlockRecord::blockFlags() const {
    constexpr int kAnonymous = 1;
    constexpr int kHasAttributes = 2;
    constexpr int kXref = 4;
    constexpr int kOverlay = 8;
    constexpr int kResolved = 32;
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

BlockData blockData(const BlockRecord& block) {
    return {block.blockFlags(), block.basePoint, block.path, block.description};
}

bool DimStyleRecord::isByBlock(const CmColor& color) {
    // The method is in the high byte of rgb: ByBlock, or the index 0.
    constexpr std::uint32_t kIndexZero = 0xc3000000;
    return color.rgb == byBlock().rgb || color.rgb == kIndexZero ||
           (color.rgb == 0 && color.index == 0);
}

}  // namespace tg::io::dwg
