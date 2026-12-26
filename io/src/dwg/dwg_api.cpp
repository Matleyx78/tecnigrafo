// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/io/dwg.hpp"

#include <cstddef>

namespace tg::io {
namespace {

constexpr std::string_view kVersionPrefix = "AC10";
constexpr std::size_t kVersionLength = 6;  // "AC1032"

/// The answer of readDwg() and recodeDwg() until PT10 of the 0.8.3.
Error notImplemented() {
    return Error{Error::Kind::NotImplemented, 0, "reading DWG files is not implemented yet"};
}

bool isDigit(char character) {
    return character >= '0' && character <= '9';
}

}  // namespace

bool looksLikeDwg(std::string_view bytes) {
    return bytes.size() >= kVersionLength && bytes.starts_with(kVersionPrefix) &&
           isDigit(bytes[kVersionPrefix.size()]) && isDigit(bytes[kVersionPrefix.size() + 1]);
}

Result<ReadResult> readDwg(std::string_view /*bytes*/) {
    return notImplemented();
}

Result<std::vector<RecodeDifference>> recodeDwg(std::string_view /*bytes*/,
                                                std::span<const std::string> /*types*/) {
    return notImplemented();
}

}  // namespace tg::io
