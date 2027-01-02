// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/io/io.hpp"
#include "tg/io/result.hpp"

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The public interface of the DWG (docs/adr/0062, point 1).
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

/// The DWG versions that are written (docs/adr/0062, point 12).
enum class DwgVersion : std::uint8_t { R2010, R2013, R2018 };

/// The drawing as a DWG file. The same document gives the same bytes: dates
/// come from the document, identifiers from the bytes written
/// (docs/adr/0062, point 13). Losses are not refused here: ask saveLosses().
[[nodiscard]] Result<std::string> writeDwg(const core::Document& document, DwgVersion version);

/// The formats a drawing is saved in.
enum class SaveFormat : std::uint8_t { Cadx, Dxf, Dwg2010, Dwg2013, Dwg2018 };

/// What saving in a format changes (docs/adr/0062, point 10).
struct SaveLosses {
    std::map<std::string, int> omitted;  ///< objects left out, by DXF name
    /// The table styles written in their basic form, because their cell
    /// styles cannot be read; sorted.
    std::vector<std::string> basicTableStyles;

    [[nodiscard]] bool empty() const { return omitted.empty() && basicTableStyles.empty(); }

    friend bool operator==(const SaveLosses&, const SaveLosses&) = default;
};

/// What saving the document in format changes. On TooLarge the losses are
/// unknown and the caller must not save.
[[nodiscard]] Result<SaveLosses> saveLosses(const core::Document& document, SaveFormat format);

/// The drawing to give to writeDxf() and writeCadx(), with losses or without:
/// its dictionaries and its groups do not name an object of the DWG that the
/// file does not have (docs/adr/0062, point 10), whether the format omits it
/// or the drawing has erased it, as the old content of a redefined block. Such
/// an owner or default object of a dictionary becomes 0. The extension
/// dictionary of the missing object and a group left without entities go with
/// it, and with all that they own, as in a DWG (docs/tappe/0.8.4/PT21, point
/// 3). The drawings not read from a DWG do not change (docs/adr/0018, point
/// 4). writeDxf() alone writes the groups as read, which the question `twin`
/// compares. The errors are those of writeDxf().
[[nodiscard]] Result<core::Document> withoutOmitted(const core::Document& document);

/// One object that its own DXF groups do not give back.
struct RebuildDifference {
    std::uint64_t handle{0};
    std::string dxfName;
    int code{0};  ///< the first group that differs, or 0 if one is missing
};

struct RebuildReport {
    std::vector<RebuildDifference> differences;  ///< in handle order
    /// How many objects were rebuilt and compared, by DXF name.
    std::map<std::string, int> compared;
    /// The decoded types that cannot be filled from groups yet.
    std::map<std::string, int> missing;
};

/// Decodes every object whose DXF name is in types (all if empty), and the
/// header variables as "HEADER", fills a new one from its DXF groups alone
/// and compares the groups (docs/adr/0062, point 16). Errors as readDwg().
[[nodiscard]] Result<RebuildReport> rebuildDwg(std::string_view bytes,
                                               std::span<const std::string> types);

}  // namespace tg::io
