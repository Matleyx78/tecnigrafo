// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_order.hpp"

#include <vector>

namespace tg::io::dwg {

std::vector<const DrawingObject*> orderObjects(const Drawing& drawing) {
    std::vector<const DrawingObject*> objects;
    for (const DrawingObject& object : drawing.objects) {
        if (!object.raw && object.row->section == DxfSection::Objects) {
            objects.push_back(&object);
        }
    }
    return objects;
}

}  // namespace tg::io::dwg
