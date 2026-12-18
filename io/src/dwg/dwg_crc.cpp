// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/CRC8StreamHandler.cs.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#include "dwg_crc.hpp"

#include <array>
#include <cstddef>

namespace tg::io::dwg {
namespace {

// Reflected CRC-16 polynomial used for the table in ACadSharp.
constexpr std::uint16_t kPolynomial = 0xA001;

constexpr std::array<std::uint16_t, 256> makeCrcTable() {
    std::array<std::uint16_t, 256> table{};
    for (std::size_t index = 0; index < table.size(); ++index) {
        auto value = static_cast<std::uint16_t>(index);
        for (int bit = 0; bit < 8; ++bit) {
            const auto polynomial = (value & 1u) != 0 ? kPolynomial : 0u;
            value = static_cast<std::uint16_t>((value >> 1u) ^ polynomial);
        }
        table.at(index) = value;
    }
    return table;
}

constexpr auto kCrcTable = makeCrcTable();

}  // namespace

std::uint16_t crc16(std::span<const std::uint8_t> bytes, std::uint16_t seed) {
    for (const auto byte : bytes) {
        const auto index = static_cast<std::uint8_t>(seed ^ byte);
        seed = static_cast<std::uint16_t>((seed >> 8u) ^ kCrcTable.at(index));
    }
    return seed;
}

bool checkCrc16(std::span<const std::uint8_t> bytes, std::uint16_t seed, std::uint16_t expected) {
    return crc16(bytes, seed) == expected;
}

}  // namespace tg::io::dwg
