// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/raw_group.hpp"

#include <cstddef>

namespace tg::io {

/// Adds to the groups of a handled HATCH, from index `from` on, those without
/// which AutoCAD discards the drawing, where they are missing: the normal
/// 210/220/230 = 0,0,1 after 10, 20 and 30, 71 = 0 after the 70 and 97 = 0 at
/// the end of each boundary path. A group that is there stays as it is
/// (docs/tappe/fuori-tappa/F14-dxf-che-autocad-apre.md, point 1).
///
/// Precondition: the HATCH is the last entity of `groups`, and its codec
/// reads it or wrote it.
void addHatchGroups(core::RawGroups& groups, std::size_t from = 0);

}  // namespace tg::io
