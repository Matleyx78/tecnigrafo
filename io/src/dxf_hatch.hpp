// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/raw_group.hpp"

namespace tg::io {

/// Adds to the groups of a handled HATCH those without which AutoCAD discards
/// the drawing, where they are missing: the normal 210/220/230 = 0,0,1 after
/// 10, 20 and 30, 71 = 0 after the 70, 97 = 0 at the end of each boundary path
/// and, when a path is derived from an internal point (bit 4 of its 92), the
/// pixel size 47 = 1.0 right before the 98. A group that is there stays as it
/// is; those of the 102 {…} blocks and of the XDATA belong to applications and
/// do not count (docs/tappe/fuori-tappa/F14-dxf-che-autocad-apre.md, point 1).
///
/// Precondition: `groups` are those of one HATCH, with or without its group 0,
/// and its codec reads it or wrote it.
void addHatchGroups(core::RawGroups& groups);

}  // namespace tg::io
