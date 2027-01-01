// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include <span>
#include <string_view>

namespace tg::io {

struct GroupFile;

namespace dwg {

class NewHandles;

/// Adds missing header variables, classes, dictionaries and objects for DWG
/// writing. New groups have line 0. Existing dictionaries keep their entries,
/// except for the required material and plot style entries. A new header
/// reference uses the named entry in its dictionary, or the first available
/// entry in file order if that name is absent.
/// Precondition: each object needing a handle has a unique one, and
/// handles.next() is above every used handle, regardless of $HANDSEED.
void completeDrawing(GroupFile& drawing, NewHandles& handles);

/// The reference DXF as successive chunks, split to fit compiler limits.
[[nodiscard]] std::span<const std::string_view> newDrawingDefaults();

}  // namespace dwg
}  // namespace tg::io
