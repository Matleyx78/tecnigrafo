// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Wire format from ACadSharp 4ef6c6a, src/ACadSharp/IO/DWG/DwgStreamWriters/:
// DwgHandleWriter.cs, DwgObjectWriter.cs (registerObject) and DwgMergedStreamWriter.cs.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#include "dwg_crc.hpp"
#include "dwg_sections_write.hpp"

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace tg::io::dwg {
namespace {

constexpr std::size_t kByteBits = 8;
constexpr std::uint16_t kCrcSeed = 0xC0C1;
constexpr std::size_t kMapSizeBytes = 2;
constexpr std::size_t kMaxMapBlockSize = 2040;  // Includes the size word, excludes the CRC.

void endMapBlock(std::vector<std::uint8_t>& map, std::size_t start) {
    const std::size_t size = map.size() - start;
    assert(size >= kMapSizeBytes && size <= kMaxMapBlockSize);
    map[start] = static_cast<std::uint8_t>(size >> kByteBits);
    map[start + 1] = static_cast<std::uint8_t>(size);
    const auto crc = crc16(std::span{map}.subspan(start), kCrcSeed);
    map.push_back(static_cast<std::uint8_t>(crc >> kByteBits));
    map.push_back(static_cast<std::uint8_t>(crc));
}

BitWriter mapDelta(HandleMapEntry entry, HandleMapEntry previous) {
    BitWriter delta;
    delta.writeUMC(entry.handle - previous.handle);
    delta.writeMC(static_cast<std::int64_t>(entry.position) -
                  static_cast<std::int64_t>(previous.position));
    return delta;
}

// Each block has its own origin, including when the positions run backwards in handle order.
std::vector<std::uint8_t> writeMap(std::span<const HandleMapEntry> entries) {
    std::vector<std::uint8_t> map(kMapSizeBytes, 0);
    std::size_t start = 0;
    HandleMapEntry previous;
    for (const auto& entry : entries) {
        assert(entry.handle > previous.handle);
        BitWriter delta = mapDelta(entry, previous);
        if (map.size() - start + delta.bytes().size() > kMaxMapBlockSize) {
            endMapBlock(map, start);
            start = map.size();
            map.resize(start + kMapSizeBytes);
            delta = mapDelta(entry, {});
        }
        const auto bytes = delta.bytes();
        map.insert(map.end(), bytes.begin(), bytes.end());
        previous = entry;
    }
    if (!entries.empty()) {
        endMapBlock(map, start);
        start = map.size();
        map.resize(start + kMapSizeBytes);
    }
    endMapBlock(map, start);  // Empty block marks the end, even for an empty map.
    return map;
}

}  // namespace

namespace section_write {

void appendBits(BitWriter& target, const BitWriter& source) {
    const auto bytes = source.bytes();
    const std::size_t wholeBytes = source.position() / kByteBits;
    for (const auto byte : bytes.first(wholeBytes)) {
        target.writeRC(byte);
    }
    for (std::size_t bit = 0; bit < source.position() % kByteBits; ++bit) {
        target.writeB((bytes.back() & (0x80U >> bit)) != 0);
    }
}

void appendDataAndStrings(BitWriter& target, const BitWriter& data, const BitWriter& strings) {
    appendBits(target, data);
    const std::size_t stringBits = strings.position();
    if (stringBits != 0) {
        appendBits(target, strings);
        // The size is read backwards from the presence bit: the high word comes first.
        constexpr std::size_t kMoreSize = 0x8000;
        constexpr unsigned kLowSizeBits = 15;
        assert((stringBits >> kLowSizeBits) <= std::numeric_limits<std::uint16_t>::max());
        std::size_t low = stringBits;
        if (stringBits >= kMoreSize) {
            target.writeRS(std::bit_cast<std::int16_t>(
                static_cast<std::uint16_t>(stringBits >> kLowSizeBits)));
            low = (stringBits & (kMoreSize - 1)) | kMoreSize;
        }
        target.writeRS(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(low)));
    }
    target.writeB(stringBits != 0);
}

}  // namespace section_write

std::vector<std::uint8_t> writeObjectFrame(std::uint16_t type, const BitWriter& data,
                                           const BitWriter& strings, const BitWriter& handles) {
    assert(handles.position() % kByteBits == 0);
    BitWriter payload;
    payload.writeOT(type);
    section_write::appendDataAndStrings(payload, data, strings);
    const auto handlesBegin = payload.position();
    section_write::appendBits(payload, handles);
    // AutoCAD includes the one bits that align the CRC in the handle bit count.
    while (payload.position() % kByteBits != 0) {
        payload.writeB(true);
    }

    [[maybe_unused]] constexpr auto kMaxObjectSize = (std::size_t{1} << 30U) - 1;
    const auto bytes = payload.bytes();
    assert(bytes.size() <= kMaxObjectSize);
    BitWriter prefix;
    prefix.writeMS(static_cast<std::uint32_t>(bytes.size()));
    prefix.writeUMC(payload.position() - handlesBegin);
    std::vector<std::uint8_t> frame;
    frame.reserve(prefix.bytes().size() + bytes.size() + sizeof(kCrcSeed));
    frame.insert(frame.end(), prefix.bytes().begin(), prefix.bytes().end());
    frame.insert(frame.end(), bytes.begin(), bytes.end());
    const auto crc = crc16(frame, kCrcSeed);
    frame.push_back(static_cast<std::uint8_t>(crc));
    frame.push_back(static_cast<std::uint8_t>(crc >> kByteBits));
    return frame;
}

ObjectSections writeObjects(std::span<const StoredObject> objects) {
    ObjectSections result;
    std::vector<HandleMapEntry> map;
    map.reserve(objects.size());
    for (const auto& object : objects) {
        assert(!object.bytes.empty());
        map.push_back({object.handle, result.objects.size()});
        result.objects.insert(result.objects.end(), object.bytes.begin(), object.bytes.end());
    }
    std::ranges::sort(map, {}, &HandleMapEntry::handle);
    result.handles = writeMap(map);
    return result;
}

}  // namespace tg::io::dwg
