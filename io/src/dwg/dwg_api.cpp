// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_read.hpp"
#include "dwg_types.hpp"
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

}  // namespace tg::io
