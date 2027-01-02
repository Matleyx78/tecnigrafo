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
#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"
#include "tg/io/dxf_groups.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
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

namespace {

void readDictionary(DictionaryEntries& entries, GroupsReader& groups) {
    constexpr std::string_view kSubclass = "AcDbDictionary";
    const auto names = groups.all(3, kSubclass);
    const auto soft = groups.all(350, kSubclass);
    const auto hard = groups.all(360, kSubclass);
    const auto* const owner = groups.first(280, kSubclass);
    const auto ownership = owner == nullptr
                               ? static_cast<std::uint8_t>(!hard.empty())
                               : static_cast<std::uint8_t>(groups.integer(
                                     *owner, 0, std::numeric_limits<std::uint8_t>::max()));
    if (names.size() != (ownership != 0 ? hard : soft).size() ||
        !(ownership != 0 ? soft : hard).empty()) {
        groups.fail("dictionary names and references do not agree with its ownership flag");
        return;
    }
    entries.count = static_cast<std::int32_t>(names.size());
    entries.names.resize(names.size());
    entries.objects.resize(names.size());
    if ((entries.hardOwner != 0) != (ownership != 0)) {
        const auto code = handleCode(ownership != 0 ? 360 : 350);
        for (auto& reference : entries.objects) {
            reference.code = code;
        }
    }
    entries.hardOwner = ownership;
    groups.filled(entries.hardOwner);
}

void setWide(XrecordItem& item, std::uint64_t value) {
    item.longValue = std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(value));
    item.highValue = std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(value >> kHalfBits));
}

using RawGroupSpan = std::span<const core::RawGroup>;

// One binary item has an RC byte count; DXF splits its data into 127-byte chunks.
constexpr std::size_t kXrecordChunk = 127;
constexpr std::size_t kXrecordMaxBinary = std::numeric_limits<std::uint8_t>::max();
constexpr std::size_t kHexDigitsPerByte = 2;

std::size_t appendXrecordChunk(std::vector<std::uint8_t>& data, const core::RawGroup& group,
                               GroupsReader& groups) {
    const std::string_view hex = trimDxf(group.value);
    const auto size = hex.size() / kHexDigitsPerByte;
    if (hex.size() % kHexDigitsPerByte != 0 || size > kXrecordChunk) {
        groups.fail("invalid XRECORD binary chunk size");
        return 0;
    }
    for (std::size_t offset = 0; offset < hex.size(); offset += kHexDigitsPerByte) {
        std::uint8_t byte{};
        const char* const end = hex.data() + offset + kHexDigitsPerByte;
        const auto result = std::from_chars(hex.data() + offset, end, byte, 16);
        if (result.ec != std::errc{} || result.ptr != end) {
            groups.fail("invalid XRECORD binary chunk");
            return 0;
        }
        data.push_back(byte);
    }
    groups.filled(group);
    return size;
}

void readXrecordBinary(XrecordItem& item, RawGroupSpan& input, const XrecordItem* original,
                       GroupsReader& groups) {
    const auto code = input.front().code;
    // Keep an existing boundary when consecutive items use the same group code.
    const auto oldChunks = original == nullptr || original->code != code
                               ? 0
                               : (original->data.size() + kXrecordChunk - 1) / kXrecordChunk;
    for (std::size_t count = 1; !input.empty() && input.front().code == code; ++count) {
        const auto size = appendXrecordChunk(item.data, input.front(), groups);
        input = input.subspan(1);
        if (input.empty() || size != kXrecordChunk || count == oldChunks ||
            item.data.size() + trimDxf(input.front().value).size() / kHexDigitsPerByte >
                kXrecordMaxBinary) {
            break;
        }
    }
}

void readXrecordPoint(XrecordItem& item, RawGroupSpan& input, GroupsReader& groups) {
    constexpr int kNextAxis = 10;
    for (std::size_t axis = 0; axis < item.point.size(); ++axis) {
        if (input.empty() || input.front().code != item.code + static_cast<int>(axis) * kNextAxis) {
            groups.fail("incomplete XRECORD point");
            return;
        }
        const auto& group = input.front();
        const double value = groups.real(group);
        if (value != item.point.at(axis)) {
            item.point.at(axis) = value;
        }
        groups.filled(group);
        input = input.subspan(1);
    }
}

template <class Integer>
void readXrecordInteger(Integer& value, const core::RawGroup& group, GroupsReader& groups) {
    value = static_cast<Integer>(groups.integer(group, std::numeric_limits<Integer>::min(),
                                                std::numeric_limits<Integer>::max()));
}

void readXrecordItem(XrecordItem& item, RawGroupSpan& input, const XrecordItem* original,
                     GroupsReader& groups) {
    const auto& group = input.front();
    if (!std::in_range<Dxf>(group.code)) {
        groups.fail("unsupported XRECORD group " + std::to_string(group.code));
        return;
    }
    item.code = static_cast<Dxf>(group.code);
    switch (xrecordValue(item.code)) {
        case XrecordValue::Point:
            readXrecordPoint(item, input, groups);
            return;
        case XrecordValue::Binary:
            readXrecordBinary(item, input, original, groups);
            return;
        case XrecordValue::Text:
            if (dxfValue(item.text) != group.value) {
                item.text = groups.text(group);
            }
            break;
        case XrecordValue::Real:
            if (const double value = groups.real(group); item.real != value) {
                item.real = value;
            }
            break;
        case XrecordValue::Byte:
            readXrecordInteger(item.byte, group, groups);
            break;
        case XrecordValue::Short:
            readXrecordInteger(item.shortValue, group, groups);
            break;
        case XrecordValue::Long:
            readXrecordInteger(item.longValue, group, groups);
            break;
        case XrecordValue::Long64: {
            std::int64_t value{};
            readXrecordInteger(value, group, groups);
            setWide(item, std::bit_cast<std::uint64_t>(value));
            break;
        }
        case XrecordValue::Reference:
            setWide(item, groups.handle(group));
            break;
        case XrecordValue::Unknown:
            groups.fail("unsupported XRECORD group " + std::to_string(group.code));
            break;
    }
    groups.filled(group);
    input = input.subspan(1);
}

void keepXrecordItem(XrecordItem& item, GroupsReader& groups) {
    // The groups are already read in record order, even when codes repeat.
    switch (xrecordValue(item.code)) {
        case XrecordValue::Text:
            groups.filled(item.text);
            break;
        case XrecordValue::Real:
            groups.filled(item.real);
            break;
        case XrecordValue::Point:
            for (const double& component : item.point) {
                groups.filled(component);
            }
            break;
        case XrecordValue::Byte:
            groups.filled(item.byte);
            break;
        case XrecordValue::Short:
            groups.filled(item.shortValue);
            break;
        case XrecordValue::Long:
            groups.filled(item.longValue);
            break;
        case XrecordValue::Binary:
            groups.filled(item.data);
            break;
        default:
            break;  // A wide integer or handle is emitted as a computed group.
    }
}

}  // namespace

void fromGroups(DictionaryObject& dictionary, GroupsReader& groups) {
    readDictionary(dictionary.entries, groups);
}

void fromGroups(DictionaryWithDefaultObject& dictionary, GroupsReader& groups) {
    readDictionary(dictionary.entries, groups);
}

void fromGroups(XrecordObject& record, GroupsReader& groups) {
    const auto& all = groups.groups();
    const auto marker = std::ranges::find(all, core::RawGroup{100, "AcDbXrecord"});
    if (marker == all.end()) {
        groups.fail("missing AcDbXrecord subclass");
        return;
    }
    // groups() claims the entire input because the payload can use ordinary
    // structural codes as data. Check the prefix with the common adapter so
    // that an unsupported common group is still reported.
    CommonObject prefix = record.common;
    static const CommonObject kCommonDefaults;
    const DescribedFields common{[&](GroupsOut& out) { describe(out, prefix); },
                                 [&](GroupsReader& reader) { fromGroups(prefix, reader); },
                                 std::as_bytes(std::span(&prefix, 1)),
                                 std::as_bytes(std::span(&kCommonDefaults, 1))};
    if (const auto failure =
            fillFields(common, {all.begin(), marker}, groups.version(), groups.context())) {
        groups.fail(*failure);
        return;
    }
    const auto end = std::find_if(marker + 1, all.end(), [](const core::RawGroup& group) {
        return group.code == 1001;  // Extended data follows the XRECORD payload.
    });
    RawGroupSpan input(marker + 1, end);
    record.cloning = XrecordObject{}.cloning;
    if (!input.empty() && input.front().code == 280) {
        readXrecordInteger(record.cloning, input.front(), groups);
        groups.filled(input.front());
        input = input.subspan(1);
    }
    groups.filled(record.cloning);
    const auto old = std::move(record.items);
    record.items.clear();
    std::size_t size = 0;
    while (!input.empty() && !groups.failure()) {
        const auto index = record.items.size();
        const auto* original = index < old.size() ? &old[index] : nullptr;
        auto& item = record.items.emplace_back();
        if (original != nullptr && original->code == input.front().code &&
            xrecordValue(original->code) != XrecordValue::Binary) {
            item = *original;
        }
        const bool sharedBinaryCode =
            index + 1 < old.size() && old[index + 1].code == input.front().code;
        readXrecordItem(item, input, sharedBinaryCode ? original : nullptr, groups);
        size += item.fileBytes();
    }
    if (size > std::numeric_limits<std::int32_t>::max()) {
        groups.fail("XRECORD data is too large");
        return;
    }
    record.size = static_cast<std::int32_t>(size);
    for (auto& item : record.items) {
        keepXrecordItem(item, groups);
    }
}

void setLayoutViewports(LayoutObject& layout, std::span<const std::uint64_t> viewports) {
    std::unordered_map<std::uint64_t, Handle> original;
    original.reserve(layout.viewports.size());
    for (const Handle& reference : layout.viewports) {
        original.try_emplace(reference.value, reference);
    }
    layout.viewports.clear();
    layout.viewports.reserve(viewports.size());
    for (const auto handle : viewports) {
        const auto found = original.find(handle);
        // The layout references its viewports with soft pointers (dwg-layout-2018).
        layout.viewports.push_back(found == original.end() ? Handle{handleCode(331), handle}
                                                           : found->second);
    }
    layout.viewportCount = static_cast<std::int32_t>(viewports.size());
}

void fromGroups(LayoutObject& layout, GroupsReader& groups) {
    const auto* const plot = groups.first(6, "AcDbPlotSettings");
    const auto name = plot == nullptr ? std::string{} : groups.text(*plot);
    const auto view = name.empty() ? 0 : groups.handleOf("VIEW", name);
    if (layout.plot.plotView.value != view) {
        layout.plot.plotView = {handleCode(6), view};
    }
    if (plot != nullptr) {
        groups.filled(*plot);
    }
    groups.filled(layout.plot.plotView);

    const auto* const active = groups.first(331, "AcDbLayout");
    const auto viewport = active == nullptr ? 0 : groups.handle(*active);
    const auto emitted = layout.activeViewport.value == 0 && !layout.viewports.empty()
                             ? layout.viewports.front().value
                             : layout.activeViewport.value;
    if (emitted != viewport) {
        layout.activeViewport = {handleCode(331), viewport};
    }
    if (active != nullptr) {
        groups.filled(*active);
    }
    groups.filled(layout.activeViewport);
}

void fromGroups(GroupObject& group, GroupsReader& groups) {
    const auto size = groups.all(340, "AcDbGroup").size();
    group.count = static_cast<std::int32_t>(size);
    group.entities.resize(size);
}

void fromGroups(SortentsTableObject& table, GroupsReader& groups) {
    constexpr std::string_view kSubclass = "AcDbSortentsTable";
    const auto size = groups.all(331, kSubclass).size();
    const auto places = groups.all(5, kSubclass);
    if (size != places.size()) {
        groups.fail("draw order entries need both an entity and a place");
        return;
    }
    table.count = static_cast<std::int32_t>(size);
    table.places.resize(size);
    table.entities.resize(size);
    // Code 5 in this subclass is an editable sort position, not the table's
    // own handle. It is an absolute handle in the data stream.
    for (std::size_t index = 0; index < size; ++index) {
        auto& place = table.places[index];
        const auto value = groups.handle(*places[index]);
        if (place.value != value) {
            place = {0, value};
        }
        groups.filled(place);
    }
}

}  // namespace tg::io::dwg
