// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/document.hpp"
#include "tg/io/result.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io {

/// The DXF versions Tecnigrafo writes (docs/adr/0017, point 2).
enum class DxfVersion : std::uint8_t { R2000, R2004, R2007, R2010, R2013, R2018 };

/// What reading did not handle or had to guess (docs/adr/0017, point 1).
struct ReadReport {
    std::map<std::string, int> unhandled;  ///< entity type -> count
    std::vector<std::string> warnings;
    std::map<std::string, int> raw;  ///< DWG objects kept only as bits, by DXF name
                                     ///< (docs/adr/0062, point 10); empty for a DXF
};

struct ReadResult {
    core::Document document;
    ReadReport report;
};

/// A drawing from the bytes of an ASCII DXF file.
[[nodiscard]] Result<ReadResult> readDxf(std::string_view bytes);

/// Why the text of `document` cannot go to another file: it comes from a DXF
/// before AutoCAD 2007 in a code page without a table, read as ANSI_1252
/// (docs/adr/0017, points 2 and 3). std::nullopt for every other drawing.
[[nodiscard]] std::optional<Error> unsupportedCodePage(const core::Document& document);

/// The bytes of an ASCII DXF file in `version`. In the version read it also
/// writes a drawing unsupportedCodePage() refuses: only to save it on its file.
[[nodiscard]] Result<std::string> writeDxf(const core::Document& document, DxfVersion version);

/// A drawing from the bytes of a .cadx file (docs/adr/0006).
[[nodiscard]] Result<ReadResult> readCadx(std::string_view bytes);

/// The bytes of a .cadx file, or the error of unsupportedCodePage().
[[nodiscard]] Result<std::string> writeCadx(const core::Document& document);

/// The `format` of manifest.json in the .cadx files written.
inline constexpr int kCadxFormat = 1;

}  // namespace tg::io
