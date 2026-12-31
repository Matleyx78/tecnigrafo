// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_write.hpp"

// Losses when saving across drawing formats (PT7, PT24).
namespace tg::io::dwg {

SaveLosses saveLosses([[maybe_unused]] const core::Document& document,
                      [[maybe_unused]] SaveFormat format) {
    return {};
}

}  // namespace tg::io::dwg
