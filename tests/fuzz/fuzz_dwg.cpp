// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_container.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    // libFuzzer owns these bytes; the container must accept arbitrary binary
    // data. PT10 (docs/tappe/0.8.3/PT10-read-dwg.md) moves this to readDwg.
    (void)tg::io::dwg::readContainer(std::span<const std::uint8_t>{data, size});
    return 0;
}
