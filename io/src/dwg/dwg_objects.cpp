// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The values of the XRECORD follow LibreDWG 0.15 (a8f182c): src/dwg.c
// (dwg_resbuf_value_type, the types of the group codes).
// Copyright (C) 2009-2010, 2018-2025 Free Software Foundation, Inc. (GPL-3.0-or-later).
// And src/decode.c (dwg_decode_xdata, how each type is read).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).
// Checked with ACadSharp 4ef6c6a: src/ACadSharp/GroupCodeValue.cs (TransformValue) and
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs (readXRecord).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#include "dwg_objects.hpp"

#include "../dxf_entities.hpp"
#include "dwg_io.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace tg::io::dwg {
namespace {

struct CodeRange {
    Dxf first;
    Dxf last;
    XrecordValue value;
};

// The type of the group codes in the DXF reference. The codes that no range
// has, such as the Y and the Z of a point, are not in the data of an XRECORD.
//
// The two sources do not agree on these codes, and no twin has them:
//   - 320-329: eight bytes for LibreDWG, as here; the hexadecimal text of the
//     handle, in UTF-16, for ACadSharp. 330-369 are eight bytes for both;
//   - 5 and 105: the same two readings; here a text, as for ACadSharp;
//   - 480 and 481: a text for ACadSharp, no type for LibreDWG; here eight bytes;
//   - 38 and 39: a real for LibreDWG, as here; a point for ACadSharp;
//   - 110-119 and 210-219: a point for LibreDWG, as here; one real for
//     ACadSharp.
// A value of the other kind does not fit the size of the data, unless by
// chance: the object stays raw and keeps its bits.
constexpr std::array kCodes{
    CodeRange{0, 9, XrecordValue::Text},       CodeRange{10, 19, XrecordValue::Point},
    CodeRange{38, 59, XrecordValue::Real},     CodeRange{60, 79, XrecordValue::Short},
    CodeRange{90, 99, XrecordValue::Long},     CodeRange{100, 105, XrecordValue::Text},
    CodeRange{110, 119, XrecordValue::Point},  CodeRange{140, 149, XrecordValue::Real},
    CodeRange{160, 169, XrecordValue::Long64}, CodeRange{170, 179, XrecordValue::Short},
    CodeRange{210, 219, XrecordValue::Point},  CodeRange{270, 279, XrecordValue::Short},
    CodeRange{280, 299, XrecordValue::Byte},   CodeRange{300, 309, XrecordValue::Text},
    CodeRange{310, 319, XrecordValue::Binary}, CodeRange{320, 369, XrecordValue::Reference},
    CodeRange{370, 389, XrecordValue::Short},  CodeRange{390, 399, XrecordValue::Reference},
    CodeRange{400, 409, XrecordValue::Short},  CodeRange{410, 419, XrecordValue::Text},
    CodeRange{420, 429, XrecordValue::Long},   CodeRange{430, 439, XrecordValue::Text},
    CodeRange{440, 459, XrecordValue::Long},   CodeRange{460, 469, XrecordValue::Real},
    CodeRange{470, 479, XrecordValue::Text},   CodeRange{480, 481, XrecordValue::Reference},
};

constexpr unsigned kHalfBits = 32;

}  // namespace

std::vector<std::uint64_t> listedObjects(const DictionaryEntries& entries) {
    std::vector<std::uint64_t> handles;
    handles.reserve(entries.objects.size());
    for (const Handle& object : entries.objects) {
        handles.push_back(object.value);
    }
    return handles;
}

XrecordValue xrecordValue(Dxf code) {
    // Pointers, since the iterator of a std::array is a class with MSVC.
    const CodeRange* const end = kCodes.data() + kCodes.size();
    const CodeRange* const found = std::ranges::find_if(
        kCodes.data(), end,
        [code](const CodeRange& range) { return code >= range.first && code <= range.last; });
    return found == end ? XrecordValue::Unknown : found->value;
}

std::uint64_t XrecordItem::wide() const {
    return (std::uint64_t{std::bit_cast<std::uint32_t>(highValue)} << kHalfBits) |
           std::bit_cast<std::uint32_t>(longValue);
}

std::size_t XrecordItem::fileBytes() const {
    constexpr std::size_t kShortBytes = 2;
    constexpr std::size_t kLongBytes = 4;
    constexpr std::size_t kWideBytes = 8;
    constexpr std::size_t kCodeBytes = kShortBytes;
    switch (xrecordValue(code)) {
        case XrecordValue::Text:
            return kCodeBytes + kShortBytes + kShortBytes * fromWtf8(text).size();
        case XrecordValue::Real:
        case XrecordValue::Long64:
        case XrecordValue::Reference:
            return kCodeBytes + kWideBytes;
        case XrecordValue::Point:
            return kCodeBytes + point.size() * kWideBytes;
        case XrecordValue::Byte:
            return kCodeBytes + 1;
        case XrecordValue::Short:
            return kCodeBytes + kShortBytes;
        case XrecordValue::Long:
            return kCodeBytes + kLongBytes;
        case XrecordValue::Binary:
            return kCodeBytes + 1 + data.size();
        case XrecordValue::Unknown:
            break;
    }
    return kCodeBytes;
}

std::string layoutViewport(const LayoutObject& layout) {
    return handleText(layout.viewports.front().value);
}

std::string xrecordHandle(const XrecordItem& item) {
    return handleText(item.wide());
}

}  // namespace tg::io::dwg
