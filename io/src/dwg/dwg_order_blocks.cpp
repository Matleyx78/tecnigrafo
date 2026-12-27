// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_order.hpp"

#include <cstddef>
#include <span>
#include <utility>
#include <vector>

namespace tg::io::dwg {

std::vector<const DrawingObject*> orderContents(const Drawing& drawing,
                                                std::span<const std::size_t> contents) {
    std::vector<const DrawingObject*> entities;
    entities.reserve(contents.size());
    for (const std::size_t index : contents) {
        entities.push_back(&drawing.objects[index]);
        if (const auto members = drawing.members.find(index); members != drawing.members.end()) {
            for (const std::size_t member : members->second) {
                entities.push_back(&drawing.objects[member]);
            }
        }
    }
    return entities;
}

std::vector<BlockOrder> orderBlocks(const Drawing& drawing) {
    std::vector<BlockOrder> blocks;
    for (const auto& [record, frame] : drawing.frames) {
        if (frame.begin == nullptr || frame.end == nullptr || frame.begin->raw || frame.end->raw) {
            continue;
        }
        BlockOrder block{frame, {}};
        if (const auto contents = drawing.blockEntities.find(record);
            contents != drawing.blockEntities.end()) {
            block.entities = orderContents(drawing, contents->second);
        }
        blocks.push_back(std::move(block));
    }
    return blocks;
}

std::vector<const DrawingObject*> orderEntities(const Drawing& drawing) {
    auto entities = orderContents(drawing, drawing.modelEntities);
    const auto paper = orderContents(drawing, drawing.paperEntities);
    entities.insert(entities.end(), paper.begin(), paper.end());
    return entities;
}

}  // namespace tg::io::dwg
