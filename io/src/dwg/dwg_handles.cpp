// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgHandleReader.cs,
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs (getEntityType) and
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgStreamReaderBase.cs
// (SetPositionByFlag, applyFlagToPosition).
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).
//
// Unlike ACadSharp, the reader checks the CRC of every block of the map and
// of every object, as ACadSharp's own writers compute them
// (DwgHandleWriter.cs: processPosition; DwgObjectWriter.cs: registerObject).

#include "dwg_handles.hpp"

#include "dwg_crc.hpp"
#include "dwg_fixed_types.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {
namespace {

constexpr std::size_t kByteBits = 8;
constexpr std::size_t kCrcSize = 2;
// The seed of the CRC of the blocks of the map and of the objects.
constexpr std::uint16_t kCrcSeed = 0xC0C1;

// A block of the map begins with its size, which counts itself and not the
// CRC; the block with nothing else is the last one.
constexpr std::size_t kBlockSizeSize = 2;

// The size of the strings, in bits: a word before the flag, and when its high
// bit is set another word before it with the bits from 15 on.
constexpr std::size_t kStringSizeBits = 16;
constexpr std::uint32_t kMoreSize = 0x8000;
constexpr unsigned kLowSizeBits = 15;

// The smallest frame of an object: its size (one word), the size of its
// handles (one byte), the type and the flag of the strings (11 bits) and the
// CRC.
constexpr std::size_t kSmallestFrame = 2 + 1 + 2 + kCrcSize;

Error damagedMap() {
    return {Error::Kind::Malformed, 0, "damaged DWG file: the handle map is damaged"};
}

Error damagedObject(std::uint64_t handle) {
    constexpr std::string_view kHex = "0123456789ABCDEF";
    constexpr unsigned kDigitBits = 4;
    std::string digits;
    for (; handle != 0 || digits.empty(); handle >>= kDigitBits) {
        digits.insert(digits.begin(), kHex[handle & 0xFU]);
    }
    return {Error::Kind::Malformed, 0, "damaged DWG file: object " + digits + " is damaged"};
}

// The sizes and the CRCs of the blocks of the map are big-endian.
std::uint16_t bigEndian16(std::span<const std::uint8_t> bytes, std::size_t at) {
    assert(at + 2 <= bytes.size());
    return static_cast<std::uint16_t>((bytes[at] << kByteBits) | bytes[at + 1]);
}

// Appends the entries of one block, without its size and CRC; false if one
// is damaged. Handles and positions start again from 0 in every block.
bool readMapBlock(std::span<const std::uint8_t> block, std::size_t objectsSize,
                  std::vector<HandleMapEntry>& entries) {
    BitReader reader{block};
    std::uint64_t handle = 0;
    // Unsigned, so that a damaged file cannot overflow it; a position before
    // the section wraps to a value far beyond its end.
    std::uint64_t position = 0;
    while (reader.remaining() > 0) {
        const auto handleOffset = reader.readUMC();
        if (!handleOffset.ok()) {
            return false;
        }
        const auto positionOffset = reader.readMC();
        if (!positionOffset.ok()) {
            return false;
        }
        handle += handleOffset.value();
        position += static_cast<std::uint64_t>(positionOffset.value());
        if (handle == 0 || position >= objectsSize) {
            return false;
        }
        entries.push_back({handle, position});
    }
    return true;
}

std::optional<std::uint32_t> readWordAt(std::span<const std::uint8_t> bytes, std::size_t bit) {
    const auto word = BitReader{bytes, bit}.readRS();
    if (!word.ok()) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(word.value());
}

// The frame of the object at the start of the bytes, which can go on after it.
struct Frame {
    std::size_t length;  // from its size to its CRC
    ObjectStreams streams;
};

std::optional<Frame> readFrame(std::span<const std::uint8_t> bytes) {
    // The size of the object counts neither itself, nor the size of the
    // handles, nor the CRC.
    BitReader sizes{bytes};
    const auto size = sizes.readMS();
    if (!size.ok()) {
        return std::nullopt;
    }
    const auto handleBits = sizes.readUMC();
    if (!handleBits.ok()) {
        return std::nullopt;
    }
    const std::size_t begin = sizes.position() / kByteBits;
    const std::size_t left = bytes.size() - begin;
    if (left < kCrcSize || size.value() > left - kCrcSize) {
        return std::nullopt;
    }
    const std::size_t end = begin + size.value();
    const std::uint64_t bits = std::uint64_t{size.value()} * kByteBits;
    if (handleBits.value() > bits) {
        return std::nullopt;
    }
    const auto crc = readWordAt(bytes, end * kByteBits);
    if (!crc || !checkCrc16(bytes.first(end), kCrcSeed, static_cast<std::uint16_t>(*crc))) {
        return std::nullopt;
    }

    const auto object = bytes.subspan(begin, size.value());
    const auto dataBits = static_cast<std::size_t>(bits - handleBits.value());
    auto split = splitStrings(object, 0, dataBits);
    if (!split) {
        return std::nullopt;
    }
    const auto type = split->data.readOT();
    if (!type.ok()) {
        return std::nullopt;
    }
    // A handle takes whole bytes, so what is left over is padding.
    const std::size_t handlesEnd =
        dataBits + static_cast<std::size_t>(handleBits.value() / kByteBits) * kByteBits;
    const auto bitsOf = [&object](const BitReader& reader) {
        return StreamBits{object, reader.position(), reader.position() + reader.remaining()};
    };
    const BitReader handles{object, dataBits, handlesEnd};
    return Frame{end + kCrcSize,
                 {type.value(),
                  dataBits,
                  split->data,
                  split->strings,
                  handles,
                  {bitsOf(split->data), bitsOf(split->strings), bitsOf(handles)}}};
}

using ClassNames = std::map<std::uint16_t, std::string_view>;

std::string typeName(std::uint16_t type, const ClassNames& classNames) {
    if (const auto fixed = fixedTypeName(type)) {
        return std::string{*fixed};
    }
    if (const auto found = classNames.find(type); found != classNames.end()) {
        return std::string{found->second};
    }
    return "UNKNOWN_" + std::to_string(type);
}

}  // namespace

Result<std::vector<HandleMapEntry>> readHandleMap(std::span<const std::uint8_t> section,
                                                  std::size_t objectsSize) {
    std::vector<HandleMapEntry> entries;
    for (;;) {
        if (section.size() < kBlockSizeSize + kCrcSize) {
            return damagedMap();
        }
        const std::size_t size = bigEndian16(section, 0);
        if (size < kBlockSizeSize || size > section.size() - kCrcSize ||
            !checkCrc16(section.first(size), kCrcSeed, bigEndian16(section, size))) {
            return damagedMap();
        }
        if (size == kBlockSizeSize) {
            break;
        }
        if (!readMapBlock(section.subspan(kBlockSizeSize, size - kBlockSizeSize), objectsSize,
                          entries)) {
            return damagedMap();
        }
        section = section.subspan(size + kCrcSize);
    }
    std::ranges::sort(entries, {}, &HandleMapEntry::handle);
    if (std::ranges::adjacent_find(entries, {}, &HandleMapEntry::handle) != entries.end()) {
        return damagedMap();
    }
    return entries;
}

std::optional<DataAndStrings> splitStrings(std::span<const std::uint8_t> bytes, std::size_t begin,
                                           std::size_t end) {
    assert(begin <= end && end <= bytes.size() * kByteBits);
    if (begin == end) {
        return std::nullopt;
    }
    // What the strings end at: the flag, then their size.
    std::size_t stringsEnd = end - 1;
    const auto hasStrings = BitReader{bytes, stringsEnd}.readB();
    if (!hasStrings.ok()) {
        return std::nullopt;
    }
    std::size_t size = 0;
    if (hasStrings.value()) {
        if (stringsEnd - begin < kStringSizeBits) {
            return std::nullopt;
        }
        stringsEnd -= kStringSizeBits;
        const auto low = readWordAt(bytes, stringsEnd);
        if (!low) {
            return std::nullopt;
        }
        size = *low;
        if ((*low & kMoreSize) != 0) {
            if (stringsEnd - begin < kStringSizeBits) {
                return std::nullopt;
            }
            stringsEnd -= kStringSizeBits;
            const auto high = readWordAt(bytes, stringsEnd);
            if (!high) {
                return std::nullopt;
            }
            size = (*low & ~kMoreSize) | (*high << kLowSizeBits);
        }
        if (size > stringsEnd - begin) {
            return std::nullopt;
        }
    }
    const std::size_t stringsBegin = stringsEnd - size;
    return DataAndStrings{BitReader{bytes, begin, stringsBegin},
                          BitReader{bytes, stringsBegin, stringsEnd}};
}

Result<ObjectStreams> readObjectStreams(std::span<const std::uint8_t> bytes, std::uint64_t handle) {
    const auto frame = readFrame(bytes);
    if (!frame || frame->length != bytes.size()) {
        return damagedObject(handle);
    }
    return frame->streams;
}

Result<StoredObjects> readObjects(std::span<const std::uint8_t> section,
                                  std::span<const HandleMapEntry> map,
                                  std::span<const DwgClass> classes) {
    // Before taking memory for each entry: more entries than the frames that
    // fit in the section cannot all have bytes of their own.
    if (map.size() > section.size() / kSmallestFrame) {
        return damagedMap();
    }
    ClassNames classNames;
    for (const DwgClass& dwgClass : classes) {
        classNames.emplace(dwgClass.number, dwgClass.dxfName);
    }
    // In the order of the section: there an object over another one begins
    // before the end of the one before it.
    std::vector<std::size_t> order(map.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::sort(order, {}, [map](std::size_t index) { return map[index].position; });

    StoredObjects stored;
    stored.objects.resize(map.size());
    std::size_t previousEnd = 0;
    for (const std::size_t index : order) {
        const auto& [handle, position] = map[index];
        if (position < previousEnd || position >= section.size()) {
            return damagedMap();
        }
        const auto begin = static_cast<std::size_t>(position);
        const auto frame = readFrame(section.subspan(begin));
        if (!frame) {
            return damagedObject(handle);
        }
        previousEnd = begin + frame->length;

        const std::uint16_t type = frame->streams.type;
        if (!stored.dxfNames.contains(type)) {
            stored.dxfNames.emplace(type, typeName(type, classNames));
        }
        const auto bytes = section.subspan(begin, frame->length);
        stored.objects[index] = {
            handle, type, {bytes.begin(), bytes.end()}, frame->streams.dataBits};
    }
    return stored;
}

}  // namespace tg::io::dwg
