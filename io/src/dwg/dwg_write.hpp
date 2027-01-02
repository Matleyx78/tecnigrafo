// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/io/dwg.hpp"

// Internal DWG writer and save-loss interfaces (PT7, PT17, PT19, PT21, PT24).
namespace tg::io::dwg {

[[nodiscard]] Result<std::string> writeDwg(const core::Document& document, DwgVersion version);

[[nodiscard]] SaveLosses saveLosses(const core::Document& document, SaveFormat format);

[[nodiscard]] Result<core::Document> withoutOmitted(const core::Document& document);

}  // namespace tg::io::dwg
