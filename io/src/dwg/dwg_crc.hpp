// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/CRC8StreamHandler.cs.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#pragma once

#include <cstdint>
#include <span>

namespace tg::io::dwg {

[[nodiscard]] std::uint16_t crc16(std::span<const std::uint8_t> bytes, std::uint16_t seed);
[[nodiscard]] bool checkCrc16(std::span<const std::uint8_t> bytes, std::uint16_t seed,
                              std::uint16_t expected);

}  // namespace tg::io::dwg
