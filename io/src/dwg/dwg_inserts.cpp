// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_inserts.hpp"

#include <cstdint>
#include <vector>

namespace tg::io::dwg {

std::vector<std::uint64_t> sequenceHandles(const EntitySequence& sequence) {
    std::vector<std::uint64_t> handles;
    handles.reserve(sequence.members.size() + 1);
    for (const auto& member : sequence.members) {
        handles.push_back(member.value);
    }
    handles.push_back(sequence.end.value);
    return handles;
}

std::vector<std::uint64_t> ownedObjects(const InsertEntity& insert) {
    return insert.hasAttributes ? sequenceHandles(insert.attributes) : std::vector<std::uint64_t>{};
}

}  // namespace tg::io::dwg
