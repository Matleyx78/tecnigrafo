// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include <optional>
#include <string>
#include <vector>

// DWG header reconstruction interface (PT16).
namespace tg::io::dwg {

struct DwgHeader;
struct GroupsContext;

/// The variables of original rebuilt from their groups, as rebuildDwg() does.
/// Each difference names a variable, for example "$DIMSCALE".
/// Returns std::nullopt until header reconstruction is available.
[[nodiscard]] std::optional<std::vector<std::string>> rebuildHeader(const DwgHeader& original,
                                                                    const GroupsContext& names);

}  // namespace tg::io::dwg
