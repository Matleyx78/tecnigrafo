// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_groups_in.hpp"
#include "dwg_read.hpp"
#include "dwg_types.hpp"
#include "dwg_write.hpp"
#include "tg/io/dwg.hpp"

#include <cstddef>
#include <utility>

namespace tg::io {
namespace {

constexpr std::string_view kVersionPrefix = "AC10";
constexpr std::size_t kVersionLength = 6;  // "AC1032"

bool isDigit(char character) {
    return character >= '0' && character <= '9';
}

}  // namespace

bool looksLikeDwg(std::string_view bytes) {
    return bytes.size() >= kVersionLength && bytes.starts_with(kVersionPrefix) &&
           isDigit(bytes[kVersionPrefix.size()]) && isDigit(bytes[kVersionPrefix.size() + 1]);
}

Result<ReadResult> readDwg(std::string_view bytes) {
    return dwg::withinMemory<ReadResult>([bytes]() -> Result<ReadResult> {
        auto read = dwg::readDwgFull(bytes);
        if (!read.ok()) {
            return read.error();
        }
        return std::move(read).value().result;
    });
}

Result<std::vector<RecodeDifference>> recodeDwg(std::string_view bytes,
                                                std::span<const std::string> types) {
    return dwg::withinMemory<std::vector<RecodeDifference>>(
        [bytes, types] { return dwg::recodeDwg(bytes, types, dwg::objectTypes()); });
}

Result<std::string> writeDwg(const core::Document& document, DwgVersion version) {
    return dwg::withinMemory<std::string>(
        [&document, version] { return dwg::writeDwg(document, version); });
}

Result<SaveLosses> saveLosses(const core::Document& document, SaveFormat format) {
    return dwg::withinMemory<SaveLosses>(
        [&document, format] { return dwg::saveLosses(document, format); });
}

Result<core::Document> withoutOmitted(const core::Document& document) {
    return dwg::withinMemory<core::Document>([&document] { return dwg::withoutOmitted(document); });
}

Result<RebuildReport> rebuildDwg(std::string_view bytes, std::span<const std::string> types) {
    return dwg::withinMemory<RebuildReport>(
        [bytes, types] { return dwg::rebuildDwg(bytes, types); });
}

}  // namespace tg::io
