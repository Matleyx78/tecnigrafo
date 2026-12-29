// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_polylines.hpp"

#include <cstdint>
#include <vector>

namespace tg::io::dwg {

std::vector<std::uint64_t> ownedObjects(const PolylineEntity& polyline) {
    return sequenceHandles(polyline.vertices);
}

PolylineWidths polylineWidths(const Polyline2dEntity& polyline) {
    return {polyline.startWidth, polyline.endWidth};
}

}  // namespace tg::io::dwg
