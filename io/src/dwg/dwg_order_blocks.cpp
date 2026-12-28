// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_order.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

/// Puts `items` in the order in which `list` names their handles; those it
/// does not name go last, in the order they have.
template <class Item, class HandleOf>
void sortAsListed(std::vector<Item>& items, const std::vector<std::uint64_t>& list,
                  const HandleOf& handleOf) {
    std::unordered_map<std::uint64_t, std::size_t> places;
    places.reserve(list.size());
    for (std::size_t index = 0; index < list.size(); ++index) {
        places.try_emplace(list[index], index);
    }
    std::ranges::stable_sort(items, {}, [&places, &list, &handleOf](const Item& item) {
        const auto found = places.find(handleOf(item));
        return found == places.end() ? list.size() : found->second;
    });
}

/// The block records in the order of their table, if it can be read.
std::vector<std::uint64_t> listedRecords(const Drawing& drawing) {
    const auto control = std::ranges::find_if(drawing.objects, [](const DrawingObject& object) {
        return !object.raw && object.type == static_cast<std::uint16_t>(FixedType::BlockControl);
    });
    return control == drawing.objects.end() ? std::vector<std::uint64_t>{}
                                            : control->decoded->owned();
}

}  // namespace

std::vector<const DrawingObject*> orderContents(const Drawing& drawing,
                                                std::span<const std::size_t> contents) {
    std::vector<std::size_t> ordered(contents.begin(), contents.end());
    if (!ordered.empty()) {
        const std::size_t record = drawing.find(drawing.objects[ordered.front()].blockRecord);
        if (record < drawing.objects.size() && drawing.objects[record].decoded) {
            sortAsListed(ordered, drawing.objects[record].decoded->owned(),
                         [&drawing](std::size_t index) { return drawing.objects[index].handle; });
        }
    }
    std::vector<const DrawingObject*> entities;
    entities.reserve(ordered.size());
    for (const std::size_t index : ordered) {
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
    std::vector<std::pair<std::uint64_t, BlockFrame>> frames(drawing.frames.begin(),
                                                             drawing.frames.end());
    sortAsListed(frames, listedRecords(drawing), [](const auto& frame) { return frame.first; });
    std::vector<BlockOrder> blocks;
    for (const auto& [record, frame] : frames) {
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
