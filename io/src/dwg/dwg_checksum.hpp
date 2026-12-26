// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgCheckSumCalculator.cs,
// src/ACadSharp/IO/DWG/CRC32StreamHandler.cs and src/ACadSharp/IO/DWG/CRC.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).

#pragma once

#include <cstdint>
#include <span>

// The checksums of the 2004 container of a DWG file, shared by 2010, 2013
// and 2018 (docs/adr/0062, point 6). Internal to io.
namespace tg::io::dwg {

/// The 32-bit CRC of the encrypted file header (the reflected polynomial
/// 0xEDB88320, as zlib). The seed is the CRC of the bytes before, so that
/// crc32(b, crc32(a)) is the CRC of a followed by b; crc32(bytes) with the
/// seed 0 is the usual CRC-32 ("123456789" gives 0xCBF43926).
[[nodiscard]] std::uint32_t crc32(std::span<const std::uint8_t> bytes, std::uint32_t seed = 0);

/// The checksum of a page of the container: the two sums of Adler-32, modulo
/// 0xFFF1, started from the low and the high half of the seed. With the seed
/// 1 it is Adler-32 ("Wikipedia" gives 0x11E60398).
[[nodiscard]] std::uint32_t pageChecksum(std::uint32_t seed, std::span<const std::uint8_t> bytes);

/// Exclusive or of the bytes with the "magic sequence" of the container
/// (the high bytes of the linear congruential generator seeded with 1), from
/// its first byte: it encrypts and decrypts the file header at 0x80.
void applyMagicSequence(std::span<std::uint8_t> bytes);

}  // namespace tg::io::dwg
