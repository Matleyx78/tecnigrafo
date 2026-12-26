// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgCheckSumCalculator.cs,
// src/ACadSharp/IO/DWG/CRC32StreamHandler.cs and src/ACadSharp/IO/DWG/CRC.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).

#include "dwg_checksum.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace tg::io::dwg {
namespace {

// The reflected form of the CRC-32 polynomial 0x04C11DB7. ACadSharp keeps
// the table written out (CRC.cs); here it is computed once, with the same
// values.
constexpr std::uint32_t kCrc32Polynomial = 0xEDB88320U;

constexpr std::array<std::uint32_t, 256> makeCrc32Table() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t index = 0; index < table.size(); ++index) {
        std::uint32_t value = index;
        for (int bit = 0; bit < 8; ++bit) {
            value = (value & 1U) != 0 ? (value >> 1U) ^ kCrc32Polynomial : value >> 1U;
        }
        table.at(index) = value;
    }
    return table;
}

constexpr std::array<std::uint32_t, 256> kCrc32Table = makeCrc32Table();

// The page checksum works on the sums of Adler-32: the modulus is the
// largest prime below 2^16, and 0x15B0 (5552) is the longest run of bytes
// whose sums cannot overflow 32 bits before the modulus is taken
// (DwgCheckSumCalculator.Calculate).
constexpr std::uint32_t kChecksumModulus = 0xFFF1U;
constexpr std::size_t kChecksumRun = 0x15B0U;

// The linear congruential generator of the magic sequence
// (DwgCheckSumCalculator, static constructor): seed 1, multiplier 0x343FD,
// increment 0x269EC3, and the byte above the low 16 bits of each state.
constexpr std::uint32_t kMagicMultiplier = 0x343FDU;
constexpr std::uint32_t kMagicIncrement = 0x269EC3U;
constexpr unsigned kMagicShift = 16;

}  // namespace

std::uint32_t crc32(std::span<const std::uint8_t> bytes, std::uint32_t seed) {
    // CRC32StreamHandler starts from the inverted seed and inverts the
    // result again (its Seed property).
    std::uint32_t state = ~seed;
    for (const std::uint8_t byte : bytes) {
        state = (state >> 8U) ^ kCrc32Table.at((state ^ byte) & 0xFFU);
    }
    return ~state;
}

std::uint32_t pageChecksum(std::uint32_t seed, std::span<const std::uint8_t> bytes) {
    std::uint32_t sum1 = seed & 0xFFFFU;
    std::uint32_t sum2 = seed >> 16U;
    while (!bytes.empty()) {
        const std::size_t run = std::min(kChecksumRun, bytes.size());
        for (const std::uint8_t byte : bytes.first(run)) {
            sum1 += byte;
            sum2 += sum1;
        }
        bytes = bytes.subspan(run);
        sum1 %= kChecksumModulus;
        sum2 %= kChecksumModulus;
    }
    return (sum2 << 16U) | (sum1 & 0xFFFFU);
}

void applyMagicSequence(std::span<std::uint8_t> bytes) {
    std::uint32_t state = 1;
    for (std::uint8_t& byte : bytes) {
        state = state * kMagicMultiplier + kMagicIncrement;
        byte ^= static_cast<std::uint8_t>(state >> kMagicShift);
    }
}

}  // namespace tg::io::dwg
