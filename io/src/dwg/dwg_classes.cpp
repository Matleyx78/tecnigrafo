// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgClassesReader.cs and
// src/ACadSharp/IO/DXF/DxfStreamWriter/DxfClassesSectionWriter.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).
//
// Unlike ACadSharp, the reader checks the CRC, as ACadSharp's own writer
// computes it (DwgClassesWriter.cs: writeSizeAndCrc).

#include "dwg_classes.hpp"

#include "dwg_bits.hpp"
#include "dwg_crc.hpp"
#include "dwg_fixed_types.hpp"
#include "dwg_handles.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

constexpr std::size_t kByteBits = 8;
constexpr std::size_t kCrcSize = 2;
constexpr std::uint16_t kCrcSeed = 0xC0C1;

constexpr Sentinel kStartSentinel{0x8D, 0xA1, 0xC4, 0xB8, 0xC4, 0xA9, 0xF8, 0xC5,
                                  0xC0, 0xDC, 0xF4, 0x5F, 0xE7, 0xCF, 0xB6, 0x8A};
constexpr Sentinel kEndSentinel{0x72, 0x5E, 0x3B, 0x47, 0x3B, 0x56, 0x07, 0x3A,
                                0x3F, 0x23, 0x0B, 0xA0, 0x18, 0x30, 0x49, 0x75};

// In 2010 and 2013 the size has its high 32 bits only after this maintenance
// version; in 2018 always.
constexpr std::uint8_t kLastShortSizeMaintenance = 3;
constexpr std::string_view kAlwaysLongSize = "AC1032";

// The class id of a class of entities; the one of objects is 0x1F3.
constexpr std::int16_t kEntityClassId = 0x1F2;

Error damagedClasses() {
    return {Error::Kind::Malformed, 0, "damaged DWG file: the classes section is damaged"};
}

// UTF-16 as UTF-8; a lone surrogate becomes U+FFFD.
std::string toUtf8(std::u16string_view text) {
    constexpr char32_t kHighSurrogate = 0xD800;
    constexpr char32_t kLowSurrogate = 0xDC00;
    constexpr char32_t kSurrogateEnd = 0xE000;
    constexpr char32_t kReplacement = 0xFFFD;
    constexpr char32_t kSupplementary = 0x10000;
    constexpr unsigned kSurrogateBits = 10;
    constexpr unsigned kSixBits = 6;
    constexpr char32_t kSixMask = 0x3F;
    std::string out;
    for (std::size_t index = 0; index < text.size(); ++index) {
        char32_t code = text[index];
        if (code >= kHighSurrogate && code < kSurrogateEnd) {
            const char32_t next = index + 1 < text.size() ? text[index + 1] : U'\0';
            if (code < kLowSurrogate && next >= kLowSurrogate && next < kSurrogateEnd) {
                code = kSupplementary + ((code - kHighSurrogate) << kSurrogateBits) +
                       (next - kLowSurrogate);
                ++index;
            } else {
                code = kReplacement;
            }
        }
        // How many continuation bytes follow the first one.
        unsigned more = 0;
        if (code >= kSupplementary) {
            more = 3;
        } else if (code >= 0x800) {
            more = 2;
        } else if (code >= 0x80) {
            more = 1;
        }
        constexpr std::array<char32_t, 4> kLead{0x00, 0xC0, 0xE0, 0xF0};
        out += static_cast<char>(kLead.at(more) | (code >> (more * kSixBits)));
        while (more-- > 0) {
            out += static_cast<char>(0x80U | ((code >> (more * kSixBits)) & kSixMask));
        }
    }
    return out;
}

// One class; std::nullopt if it goes beyond the data or the strings.
std::optional<DwgClass> readClass(BitReader& data, BitReader& strings) {
    DwgClass result;
    const auto number = data.readBS();
    const auto proxyFlags = data.readBS();
    const auto application = strings.readTV();
    const auto cppName = strings.readTV();
    const auto dxfName = strings.readTV();
    const auto wasProxy = data.readB();
    const auto classId = data.readBS();
    const auto instanceCount = data.readBL();
    const auto dwgVersion = data.readBL();
    const auto maintenanceVersion = data.readBL();
    // Two more numbers, normally 0, with no meaning known.
    const auto unknown1 = data.readBL();
    const auto unknown2 = data.readBL();
    if (!number.ok() || !proxyFlags.ok() || !application.ok() || !cppName.ok() || !dxfName.ok() ||
        !wasProxy.ok() || !classId.ok() || !instanceCount.ok() || !dwgVersion.ok() ||
        !maintenanceVersion.ok() || !unknown1.ok() || !unknown2.ok()) {
        return std::nullopt;
    }
    result.number = static_cast<std::uint16_t>(number.value());
    result.dxfName = toUtf8(dxfName.value());
    result.cppName = toUtf8(cppName.value());
    result.application = toUtf8(application.value());
    result.proxyFlags = static_cast<std::uint16_t>(proxyFlags.value());
    result.wasProxy = wasProxy.value();
    result.isEntity = classId.value() == kEntityClassId;
    result.instanceCount = instanceCount.value();
    result.dwgVersion = dwgVersion.value();
    result.maintenanceVersion = maintenanceVersion.value();
    return result;
}

// A text as a DXF value, which is one line: AutoCAD writes a control character
// as a caret and the character 64 places after it, and a caret as "^ ".
std::string dxfText(std::string_view text) {
    constexpr unsigned char kFirstPrintable = 0x20;
    constexpr char kCaretOffset = 0x40;
    std::string out;
    for (const char c : text) {
        const bool control = static_cast<unsigned char>(c) < kFirstPrintable;
        if (control || c == '^') {
            out += '^';
        }
        if (control) {
            out += static_cast<char>(c + kCaretOffset);
        } else {
            out += c == '^' ? ' ' : c;
        }
    }
    return out;
}

// An integer right-aligned on this many characters.
std::string padded(std::int64_t value, std::size_t width) {
    std::string text = std::to_string(value);
    text.insert(0, width - std::min(width, text.size()), ' ');
    return text;
}

// AutoCAD aligns 16-bit integers on 6 characters and 32-bit ones on 9.
std::string shortInteger(std::int64_t value) {
    constexpr std::size_t kWidth = 6;
    return padded(value, kWidth);
}

std::string longInteger(std::int64_t value) {
    constexpr std::size_t kWidth = 9;
    return padded(value, kWidth);
}

}  // namespace

Result<std::vector<DwgClass>> readClasses(std::span<const std::uint8_t> section,
                                          std::string_view version,
                                          std::uint8_t maintenanceVersion) {
    BitReader reader{section};
    const auto start = reader.readSN();
    if (!start.ok() || start.value() != kStartSentinel) {
        return damagedClasses();
    }
    const std::size_t crcBegin = reader.position() / kByteBits;
    const auto size = reader.readRL();
    if (!size.ok()) {
        return damagedClasses();
    }
    if (version == kAlwaysLongSize || maintenanceVersion > kLastShortSizeMaintenance) {
        const auto highSize = reader.readRL();
        if (!highSize.ok() || highSize.value() != 0) {
            return damagedClasses();
        }
    }
    const std::size_t begin = reader.position() / kByteBits;
    const std::size_t dataSize = static_cast<std::uint32_t>(size.value());
    const std::size_t left = section.size() - begin;
    if (left < kCrcSize + kEndSentinel.size() || dataSize > left - kCrcSize - kEndSentinel.size()) {
        return damagedClasses();
    }
    const std::size_t end = begin + dataSize;
    BitReader tail{section, end * kByteBits};
    const auto crc = tail.readRS();
    const auto endSentinel = tail.readSN();
    if (!crc.ok() || !endSentinel.ok() || endSentinel.value() != kEndSentinel ||
        !checkCrc16(section.subspan(crcBegin, end - crcBegin), kCrcSeed,
                    static_cast<std::uint16_t>(crc.value()))) {
        return damagedClasses();
    }

    // The size in bits of data and strings counts its own 32 bits.
    const auto bits = reader.readRL();
    if (!bits.ok()) {
        return damagedClasses();
    }
    const std::uint64_t bitSize = static_cast<std::uint32_t>(bits.value());
    const std::size_t dataBegin = reader.position();
    if (bitSize > std::uint64_t{dataSize} * kByteBits || begin * kByteBits + bitSize < dataBegin) {
        return damagedClasses();
    }
    auto streams =
        splitStrings(section, dataBegin, begin * kByteBits + static_cast<std::size_t>(bitSize));
    if (!streams) {
        return damagedClasses();
    }
    // The highest class number, two bytes 0 and a bit 1: the classes say the
    // same, one by one, up to the end of the data.
    if (!streams->data.readBS().ok() || !streams->data.readRS().ok() ||
        !streams->data.readB().ok()) {
        return damagedClasses();
    }
    std::vector<DwgClass> classes;
    std::set<std::uint16_t> numbers;
    while (streams->data.remaining() > 0) {
        auto next = readClass(streams->data, streams->strings);
        if (!next || next->number < kFirstClassType || !numbers.insert(next->number).second) {
            return damagedClasses();
        }
        classes.push_back(*std::move(next));
    }
    return classes;
}

core::RawGroups classGroups(std::span<const DwgClass> classes) {
    core::RawGroups groups;
    for (const DwgClass& dwgClass : classes) {
        groups.push_back({0, "CLASS"});
        groups.push_back({1, dxfText(dwgClass.dxfName)});
        groups.push_back({2, dxfText(dwgClass.cppName)});
        groups.push_back({3, dxfText(dwgClass.application)});
        groups.push_back({90, longInteger(dwgClass.proxyFlags)});
        groups.push_back({91, longInteger(dwgClass.instanceCount)});
        groups.push_back({280, shortInteger(dwgClass.wasProxy ? 1 : 0)});
        groups.push_back({281, shortInteger(dwgClass.isEntity ? 1 : 0)});
    }
    return groups;
}

}  // namespace tg::io::dwg
