// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/dwg_source.hpp"

#include <algorithm>

namespace tg::core {

const DwgObject* DwgSource::find(EntityId handle) const {
    const auto found = std::ranges::lower_bound(
        objects, handle.value, {}, [](const DwgObject& object) { return object.handle.value; });
    if (found == objects.end() || found->handle != handle) {
        return nullptr;
    }
    return &*found;
}

}  // namespace tg::core
