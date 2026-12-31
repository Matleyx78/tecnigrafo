// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_groups_in.hpp"

// DWG object round-trip comparisons through DXF groups (PT5).
namespace tg::io::dwg {

Result<RebuildReport> rebuildDwg([[maybe_unused]] std::string_view bytes,
                                 [[maybe_unused]] std::span<const std::string> types) {
    return Error{Error::Kind::Unsupported, 0, "rebuilding DWG objects is not available yet"};
}

}  // namespace tg::io::dwg
