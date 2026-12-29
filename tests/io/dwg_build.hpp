// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// A whole DWG file built in a test, with right checksums
// (docs/tappe/0.8.3/PT10-read-dwg.md, "Test richiesti"). The damaged
// containers, classes and handle maps are in dwg_container_test.cpp and in
// dwg_handles_test.cpp.

#include "dwg/dwg_bits.hpp"
#include "dwg/dwg_checksum.hpp"
#include "dwg/dwg_classes.hpp"
#include "dwg/dwg_crc.hpp"
#include "dwg/dwg_describe.hpp"
#include "dwg/dwg_header_vars.hpp"
#include "dwg/dwg_io.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg::testing {

using Bytes = std::vector<std::uint8_t>;

/// One object to write: its three streams, the data without the type.
struct ObjectBuild {
    std::uint64_t handle{0};
    std::uint16_t type{0};
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
};

/// The object of a described type, written with its description.
template <class T>
ObjectBuild objectOf(std::uint64_t handle, std::uint16_t type, T object,
                     Version version = Version::AC1032) {
    ObjectBuild built{handle, type, {}, {}, {}};
    BitOut out(version, handle, built.data, built.strings, built.handles);
    describe(out, object);
    return built;
}

inline constexpr std::uint16_t kCrcSeed = 0xC0C1;

inline void append(Bytes& target, std::span<const std::uint8_t> bytes) {
    target.insert(target.end(), bytes.begin(), bytes.end());
}

inline void append32(Bytes& target, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) {
        target.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

inline void append64(Bytes& target, std::uint64_t value) {
    append32(target, static_cast<std::uint32_t>(value));
    append32(target, static_cast<std::uint32_t>(value >> 32U));
}

inline void put32(Bytes& target, std::size_t at, std::uint32_t value) {
    for (std::size_t index = 0; index < 4; ++index) {
        target[at + index] = static_cast<std::uint8_t>(value >> (8 * index));
    }
}

inline std::uint32_t get32(const Bytes& bytes, std::size_t at) {
    std::uint32_t value = 0;
    for (std::size_t index = 4; index-- > 0;) {
        value = (value << 8U) | bytes[at + index];
    }
    return value;
}

inline void appendBits(BitWriter& target, const BitWriter& source) {
    BitReader reader{source.bytes(), 0, source.position()};
    while (reader.remaining() > 0) {
        target.writeB(reader.readB().value());
    }
}

/// The strings, shorter than 0x8000 bits, with their size and the flag.
inline void appendStrings(BitWriter& target, const BitWriter& strings) {
    if (strings.position() != 0) {
        appendBits(target, strings);
        target.writeRS(static_cast<std::int16_t>(strings.position()));
    }
    target.writeB(strings.position() != 0);
}

/// AutoCAD pads with bits 1.
inline void pad(BitWriter& target) {
    while (target.position() % 8 != 0) {
        target.writeB(true);
    }
}

/// The bytes of an object, from its size to its CRC.
inline Bytes storedBytes(const ObjectBuild& built) {
    BitWriter object;
    object.writeOT(built.type);
    appendBits(object, built.data);
    appendStrings(object, built.strings);
    const std::size_t dataBits = object.position();
    appendBits(object, built.handles);
    pad(object);
    BitWriter frame;
    frame.writeMS(static_cast<std::uint32_t>(object.bytes().size()));
    frame.writeUMC(object.position() - dataBits);
    appendBits(frame, object);
    frame.writeRS(static_cast<std::int16_t>(crc16(frame.bytes(), kCrcSeed)));
    return {frame.bytes().begin(), frame.bytes().end()};
}

/// The AcDb:Header section with these variables.
inline Bytes headerSection(HeaderVars vars, Version version, std::uint8_t maintenanceVersion = 4) {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
    BitOut out(version, 0, data, strings, handles);
    describe(out, vars);
    appendStrings(data, strings);
    BitWriter body;
    body.writeRL(static_cast<std::int32_t>(data.position()) + 32);
    appendBits(body, data);
    appendBits(body, handles);
    appendBits(body, vars.handleTail);
    pad(body);
    BitWriter section;
    section.writeSN({0xCF, 0x7B, 0x1F, 0x23, 0xFD, 0xDE, 0x38, 0xA9, 0x5F, 0x7C, 0x68, 0xB8, 0x4E,
                     0x6D, 0x33, 0x5F});
    section.writeRL(static_cast<std::int32_t>(body.bytes().size()));
    if (version == Version::AC1032 || maintenanceVersion > 3) {
        section.writeRL(0);
    }
    appendBits(section, body);
    constexpr std::size_t kSentinelSize = 16;
    section.writeRS(
        static_cast<std::int16_t>(crc16(section.bytes().subspan(kSentinelSize), kCrcSeed)));
    section.writeSN({0x30, 0x84, 0xE0, 0xDC, 0x02, 0x21, 0xC7, 0x56, 0xA0, 0x83, 0x97, 0x47, 0xB1,
                     0x92, 0xCC, 0xA0});
    return {section.bytes().begin(), section.bytes().end()};
}

/// Takes the last `count` bytes of the handles out of the size of an
/// AcDb:Header section, so that the last handles cannot be read.
inline void cutHeaderHandles(Bytes& section, std::uint32_t count) {
    constexpr std::size_t kSizeAt = 16;
    constexpr std::size_t kTrailerSize = 2 + 16;
    const auto tail = section.end() - static_cast<std::ptrdiff_t>(kTrailerSize);
    section.erase(tail - static_cast<std::ptrdiff_t>(count), tail);
    put32(section, kSizeAt, get32(section, kSizeAt) - count);
    const std::size_t crcAt = section.size() - kTrailerSize;
    const auto crc = crc16(std::span{section}.subspan(kSizeAt, crcAt - kSizeAt), kCrcSeed);
    section.at(crcAt) = static_cast<std::uint8_t>(crc);
    section.at(crcAt + 1) = static_cast<std::uint8_t>(crc >> 8);
}

/// The AcDb:Classes section; the names of the classes are ASCII.
inline Bytes classesSection(std::span<const DwgClass> classes, bool highSize) {
    const auto wide = [](std::string_view text) {
        return std::u16string{text.begin(), text.end()};
    };
    BitWriter content;
    BitWriter strings;
    content.writeBS(501);
    content.writeRC(0);
    content.writeRC(0);
    content.writeB(true);
    for (const DwgClass& dwgClass : classes) {
        content.writeBS(static_cast<std::int16_t>(dwgClass.number));
        content.writeBS(static_cast<std::int16_t>(dwgClass.proxyFlags));
        strings.writeTV(wide(dwgClass.application));
        strings.writeTV(wide(dwgClass.cppName));
        strings.writeTV(wide(dwgClass.dxfName));
        content.writeB(dwgClass.wasProxy);
        content.writeBS(dwgClass.isEntity ? 0x1F2 : 0x1F3);
        for (const std::int32_t value :
             {dwgClass.instanceCount, dwgClass.dwgVersion, dwgClass.maintenanceVersion, 0, 0}) {
            content.writeBL(value);
        }
    }
    appendStrings(content, strings);
    BitWriter body;
    body.writeRL(static_cast<std::int32_t>(content.position()) + 32);
    appendBits(body, content);
    pad(body);
    BitWriter sized;
    sized.writeRL(static_cast<std::int32_t>(body.bytes().size()));
    if (highSize) {
        sized.writeRL(0);
    }
    appendBits(sized, body);
    BitWriter section;
    section.writeSN({0x8D, 0xA1, 0xC4, 0xB8, 0xC4, 0xA9, 0xF8, 0xC5, 0xC0, 0xDC, 0xF4, 0x5F, 0xE7,
                     0xCF, 0xB6, 0x8A});
    appendBits(section, sized);
    section.writeRS(static_cast<std::int16_t>(crc16(sized.bytes(), kCrcSeed)));
    section.writeSN({0x72, 0x5E, 0x3B, 0x47, 0x3B, 0x56, 0x07, 0x3A, 0x3F, 0x23, 0x0B, 0xA0, 0x18,
                     0x30, 0x49, 0x75});
    section.writeRL(0);
    section.writeRL(0);
    return {section.bytes().begin(), section.bytes().end()};
}

/// One block of the handle map.
inline Bytes mapBlock(const BitWriter& entries) {
    const std::size_t size = entries.bytes().size() + 2;
    Bytes block{static_cast<std::uint8_t>(size >> 8U), static_cast<std::uint8_t>(size)};
    append(block, entries.bytes());
    const std::uint16_t crc = crc16(block, kCrcSeed);
    block.push_back(static_cast<std::uint8_t>(crc >> 8U));
    block.push_back(static_cast<std::uint8_t>(crc));
    return block;
}

/// The file to build: its objects stand in the file in the order given.
struct DwgBuild {
    std::string version{"AC1032"};
    std::uint8_t maintenanceVersion{0};
    std::uint16_t codePage{30};
    std::vector<DwgClass> classes;
    std::vector<ObjectBuild> objects;
    Bytes header{0x11, 0x22, 0x33};
    std::vector<std::pair<std::string, Bytes>> otherSections;

    /// The AcDb:AcDbObjects and the AcDb:Handles sections.
    [[nodiscard]] std::pair<Bytes, Bytes> objectSections() const {
        Bytes section{0x0D, 0xF0, 0xAD, 0x0B};
        std::vector<std::pair<std::uint64_t, std::size_t>> places;
        for (const ObjectBuild& object : objects) {
            places.emplace_back(object.handle, section.size());
            append(section, storedBytes(object));
        }
        std::ranges::sort(places);
        BitWriter entries;
        std::uint64_t handle = 0;
        std::size_t position = 0;
        for (const auto& [nextHandle, nextPosition] : places) {
            entries.writeUMC(nextHandle - handle);
            entries.writeMC(static_cast<std::int64_t>(nextPosition) -
                            static_cast<std::int64_t>(position));
            handle = nextHandle;
            position = nextPosition;
        }
        Bytes map = mapBlock(entries);
        append(map, mapBlock({}));
        return {std::move(section), std::move(map)};
    }

    /// The bytes of the file.
    [[nodiscard]] std::string build() const {
        const bool highSize = version == "AC1032" || maintenanceVersion > 3;
        auto [objectBytes, map] = objectSections();
        std::vector<std::pair<std::string, Bytes>> sections{
            {"AcDb:Header", header},
            {"AcDb:Classes", classesSection(classes, highSize)},
            {"AcDb:Handles", std::move(map)},
            {"AcDb:AcDbObjects", std::move(objectBytes)},
        };
        sections.insert(sections.end(), otherSections.begin(), otherSections.end());
        return container(sections);
    }

    /// The 2004 container with one stored page for each section.
    [[nodiscard]] std::string container(
        const std::vector<std::pair<std::string, Bytes>>& sections) const {
        Bytes file(0x100, 0);
        std::ranges::copy(version, file.begin());
        file[0x0B] = maintenanceVersion;
        file[0x0C] = 3;
        file[0x13] = static_cast<std::uint8_t>(codePage);
        file[0x14] = static_cast<std::uint8_t>(codePage >> 8U);

        const auto count = static_cast<std::uint32_t>(sections.size());
        Bytes pageMap;
        Bytes sectionMap;
        for (const std::uint32_t value : {count, 2U, 0x7400U, 0U, count}) {
            append32(sectionMap, value);
        }
        std::uint32_t page = 0;
        for (const auto& [name, content] : sections) {
            const std::uint32_t id = count - ++page;
            const auto size = static_cast<std::uint32_t>(content.size());
            append64(sectionMap, size);
            for (const std::uint32_t value : {1U, size, 1U, 1U, id, 0U}) {
                append32(sectionMap, value);
            }
            Bytes field(64, 0);
            std::ranges::copy(name, field.begin());
            append(sectionMap, field);
            append32(sectionMap, page);
            append32(sectionMap, size);
            append64(sectionMap, 0);

            Bytes head;
            for (const std::uint32_t value : {0x4163043BU, id, size, size + 0x20, 0U, 0U, 0U}) {
                append32(head, value);
            }
            const std::uint32_t checksum = pageChecksum(0, content);
            append32(head, checksum);
            put32(head, 0x18, pageChecksum(checksum, head));
            const std::uint32_t mask = 0x4164536BU ^ static_cast<std::uint32_t>(file.size());
            for (std::size_t at = 0; at < head.size(); at += 4) {
                put32(head, at, get32(head, at) ^ mask);
            }
            append(file, head);
            append(file, content);
            append32(pageMap, page);
            append32(pageMap, size + 0x20);
        }
        append32(pageMap, count + 1);
        append32(pageMap, appendSystemPage(file, 0x4163003B, sectionMap));
        const std::size_t pageMapPosition = file.size();
        // The page map lists itself; the size of its page depends only on
        // the size of its data.
        append32(pageMap, count + 2);
        append32(pageMap, 0x14 + static_cast<std::uint32_t>(
                                     literalLz77(Bytes(pageMap.size() + 4, 0)).size()));
        appendSystemPage(file, 0x41630E3B, pageMap);

        Bytes encrypted(0x6C, 0);
        std::ranges::copy(std::string_view{"AcFssFcAJMB"}, encrypted.begin());
        put32(encrypted, 0x10, 0x6C);
        put32(encrypted, 0x14, 0x04);
        put32(encrypted, 0x50, count + 2);
        put32(encrypted, 0x54, static_cast<std::uint32_t>(pageMapPosition - 0x100));
        put32(encrypted, 0x5C, count + 1);
        put32(encrypted, 0x68, crc32(encrypted));
        applyMagicSequence(encrypted);
        std::ranges::copy(encrypted, file.begin() + 0x80);
        return {file.begin(), file.end()};
    }

    /// LZ77 with literals only: a first literal run and the end.
    static Bytes literalLz77(const Bytes& data) {
        Bytes out;
        if (data.size() <= 0xEE) {
            out.push_back(static_cast<std::uint8_t>(data.size() + 0x11));
        } else {
            const std::size_t rest = data.size() - 18;
            const std::size_t zeros = (rest - 1) / 0xFF;
            out.resize(1 + zeros, 0);
            out.push_back(static_cast<std::uint8_t>(rest - zeros * 0xFF));
        }
        append(out, data);
        out.push_back(0x11);
        return out;
    }

    /// Appends the page of a map and gives its size.
    static std::uint32_t appendSystemPage(Bytes& file, std::uint32_t type, const Bytes& data) {
        const Bytes compressed = literalLz77(data);
        Bytes head;
        for (const std::uint32_t value : {type, static_cast<std::uint32_t>(data.size()),
                                          static_cast<std::uint32_t>(compressed.size()), 2U, 0U}) {
            append32(head, value);
        }
        put32(head, 0x10, pageChecksum(pageChecksum(0, head), compressed));
        append(file, head);
        append(file, compressed);
        return static_cast<std::uint32_t>(head.size() + compressed.size());
    }
};

}  // namespace tg::io::dwg::testing
