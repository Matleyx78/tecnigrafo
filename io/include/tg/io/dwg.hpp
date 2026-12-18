// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/io/io.hpp"
#include "tg/io/result.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The public interface of the DWG (docs/adr/0062, point 1). Until PT10 of the
// 0.8.3 readDwg() and recodeDwg() answer NotImplemented, so that the
// questions of PT4 and the reference cases can start before.
namespace tg::io {

/// True when `bytes` begin with a DWG version string, "AC10" and two
/// digits; a DXF never does (docs/adr/0062, point 12).
[[nodiscard]] bool looksLikeDwg(std::string_view bytes);

/// A drawing from the bytes of a DWG 2010, 2013 or 2018 (docs/adr/0062).
/// The document has raw().dwg; report.raw counts the objects kept only
/// as bits, by DXF name.
[[nodiscard]] Result<ReadResult> readDwg(std::string_view bytes);

/// One object whose bits, encoded again from what was decoded, differ
/// from the original (docs/adr/0062, point 16).
struct RecodeDifference {
    std::uint64_t handle{0};
    std::string dxfName;
    std::string stream;    ///< "data", "strings" or "handles"
    std::uint64_t bit{0};  ///< the first bit that differs, from the stream start

    friend bool operator==(const RecodeDifference&, const RecodeDifference&) = default;
};

/// Decodes the DWG and encodes again every decoded object whose DXF name is
/// in `types` (every decoded object if `types` is empty); the differences,
/// in handle order. Errors as readDwg().
[[nodiscard]] Result<std::vector<RecodeDifference>> recodeDwg(std::string_view bytes,
                                                              std::span<const std::string> types);

}  // namespace tg::io
