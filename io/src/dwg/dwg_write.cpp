// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_write.hpp"

// DWG writer entry point (PT17, PT19, PT21, PT24).
namespace tg::io::dwg {

Result<std::string> writeDwg([[maybe_unused]] const core::Document& document,
                             [[maybe_unused]] DwgVersion version) {
    return Error{Error::Kind::Unsupported, 0, "writing DWG files is not available yet"};
}

}  // namespace tg::io::dwg
