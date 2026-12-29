// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_annotations.hpp"

#include <cstddef>
#include <string>

namespace tg::io::dwg {

std::string fieldValueText(const FieldValue& value) {
    std::u16string units;
    constexpr std::size_t kUnitBytes = 2;
    constexpr unsigned kByteBits = 8;
    for (std::size_t i = 0; i + 1 < value.bytes.size(); i += kUnitBytes) {
        const auto unit = static_cast<char16_t>(value.bytes[i] | (value.bytes[i + 1] << kByteBits));
        if (unit == u'\0') {
            break;
        }
        units.push_back(unit);
    }
    return toWtf8(units);
}

}  // namespace tg::io::dwg
