// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/io/dwg.hpp"

// Interface for rebuilding DWG objects from DXF groups (PT5).
namespace tg::io::dwg {

[[nodiscard]] Result<RebuildReport> rebuildDwg(std::string_view bytes,
                                               std::span<const std::string> types);

}  // namespace tg::io::dwg
