// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgLZ77AC18Decompressor.cs and
// src/ACadSharp/IO/DWG/DwgStreamWriters/DwgLZ77AC18Compressor.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).

#pragma once

#include "tg/io/result.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// The LZ77 variant of the 2004 container of a DWG file (docs/adr/0062,
// point 6). Internal to io.
namespace tg::io::dwg {

/// Decompresses one LZ77 stream of the 2004 container, which ends with the
/// opcode 0x11; the bytes after it are ignored.
///
/// The output grows only with the data actually decompressed, never with a
/// number read from the input, and never beyond maxOutput bytes. A copy can
/// reach back only into its own output. No recursion, no exception.
///
/// Errors, all with line 0 and a message that begins with "damaged DWG
/// file: ": Error::Kind::Malformed when the input ends before 0x11, an opcode
/// cannot start a copy (0x00 to 0x0F after the first literal run) or a copy
/// starts before the beginning of the output; Error::Kind::TooLarge when the
/// output would be longer than maxOutput, so that the caller can tell a limit
/// of its own from a damaged page.
[[nodiscard]] Result<std::vector<std::uint8_t>> decompressLz77(std::span<const std::uint8_t> input,
                                                               std::size_t maxOutput);

/// The bytes that decompressLz77() turns back into `input`. Deterministic.
///
/// The time grows linearly with the input, also when it is all zeros or
/// repeats itself: each position has at most two candidates for a copy, and
/// the search goes on after the bytes of the copy it finds.
[[nodiscard]] std::vector<std::uint8_t> compressLz77(std::span<const std::uint8_t> input);

}  // namespace tg::io::dwg
