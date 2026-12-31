// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_header_in.hpp"

// DWG header reconstruction from DXF groups (PT16).
namespace tg::io::dwg {

std::optional<std::vector<std::string>> rebuildHeader([[maybe_unused]] const DwgHeader& original,
                                                      [[maybe_unused]] const GroupsContext& names) {
    return std::nullopt;
}

}  // namespace tg::io::dwg
