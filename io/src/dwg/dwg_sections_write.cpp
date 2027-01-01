// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Wire format from ACadSharp 4ef6c6a, src/ACadSharp/IO/DWG/DwgStreamWriters/:
// DwgClassesWriter.cs, DwgHeaderWriter.cs, DwgAuxHeaderWriter.cs,
// DwgAppInfodWriter.cs, DwgPreviewWriter.cs, and src/ACadSharp/IO/DwgWriter.cs.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// ObjFreeSpace uses the observed 2010+ layout in LibreDWG 0.15 (a8f182c),
// src/objfreespace.spec, Copyright (C) 2020-2023 Free Software Foundation, Inc.
// (GPL-3.0-or-later).

#include "dwg_sections_write.hpp"

#include "dwg_crc.hpp"
#include "dwg_io.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace tg::io::dwg {
namespace {

constexpr std::size_t kByteBits = 8;
constexpr std::uint16_t kCrcSeed = 0xC0C1;
constexpr std::uint8_t kLastShortSizeMaintenance = 3;

constexpr Sentinel kClassesStart{0x8D, 0xA1, 0xC4, 0xB8, 0xC4, 0xA9, 0xF8, 0xC5,
                                 0xC0, 0xDC, 0xF4, 0x5F, 0xE7, 0xCF, 0xB6, 0x8A};
constexpr Sentinel kHeaderStart{0xCF, 0x7B, 0x1F, 0x23, 0xFD, 0xDE, 0x38, 0xA9,
                                0x5F, 0x7C, 0x68, 0xB8, 0x4E, 0x6D, 0x33, 0x5F};
constexpr Sentinel kPreviewStart{0x1F, 0x25, 0x6D, 0x07, 0xD4, 0x36, 0x28, 0x28,
                                 0x9D, 0x57, 0xCA, 0x3F, 0x9D, 0x44, 0x10, 0x2B};

std::vector<std::uint8_t> bytesOf(const BitWriter& writer) {
    return {writer.bytes().begin(), writer.bytes().end()};
}

void writeEndSentinel(BitWriter& writer, const Sentinel& start) {
    for (const auto byte : start) {
        writer.writeRC(static_cast<std::uint8_t>(~byte));
    }
}

std::int32_t wireSize(std::size_t size) {
    assert(size <= std::numeric_limits<std::uint32_t>::max());
    return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(size));
}

void writeSentinelSection(BitWriter& section, const Sentinel& sentinel, Version version,
                          std::uint8_t maintenanceVersion, const BitWriter& data,
                          const BitWriter& strings, const BitWriter& handles) {
    BitWriter main;
    section_write::appendDataAndStrings(main, data, strings);
    constexpr auto kBitCountBits = sizeof(std::uint32_t) * kByteBits;
    const auto bitCount = wireSize(kBitCountBits + main.position());
    section_write::appendBits(main, handles);

    section.writeSN(sentinel);
    section.writeRL(wireSize(sizeof(std::uint32_t) + main.bytes().size()));
    if (version == Version::AC1032 || maintenanceVersion > kLastShortSizeMaintenance) {
        section.writeRL(0);  // High word of the byte count.
    }
    section.writeRL(bitCount);
    // Write whole bytes so a partial last byte has padding before the CRC.
    for (const auto byte : main.bytes()) {
        section.writeRC(byte);
    }
    const auto crc = crc16(section.bytes().subspan(sentinel.size()), kCrcSeed);
    section.writeRS(std::bit_cast<std::int16_t>(crc));
    writeEndSentinel(section, sentinel);
}

void writeClass(BitWriter& data, BitWriter& strings, const DwgClass& dwgClass) {
    constexpr std::int16_t kEntityClassId = 0x1F2;
    constexpr std::int16_t kObjectClassId = 0x1F3;
    data.writeBS(std::bit_cast<std::int16_t>(dwgClass.number));
    data.writeBS(std::bit_cast<std::int16_t>(dwgClass.proxyFlags));
    strings.writeTV(fromWtf8(dwgClass.application));
    strings.writeTV(fromWtf8(dwgClass.cppName));
    strings.writeTV(fromWtf8(dwgClass.dxfName));
    data.writeB(dwgClass.wasProxy);
    data.writeBS(dwgClass.isEntity ? kEntityClassId : kObjectClassId);
    data.writeBL(dwgClass.instanceCount);
    data.writeBL(dwgClass.dwgVersion);
    data.writeBL(dwgClass.maintenanceVersion);
    data.writeBL(0);  // Two reserved class fields.
    data.writeBL(0);
}

void writeZeros(BitWriter& writer, std::size_t bytes) {
    for (std::size_t i = 0; i < bytes; ++i) {
        writer.writeRC(0);
    }
}

void writeTime(BitWriter& writer, const HeaderTime& time) {
    writer.writeRL(time.days);
    writer.writeRL(time.milliseconds);
}

// Raw UTF-16LE text in the metadata sections: a short counts the units
// including the terminator, even for an empty string.
void writeMetadataText(BitWriter& writer, std::u16string_view text) {
    writer.writeRS(static_cast<std::int16_t>(text.size() + 1));
    for (const auto unit : text) {
        writer.writeRS(std::bit_cast<std::int16_t>(unit));
    }
    writer.writeRS(0);
}

Section previewSection() {
    BitWriter writer;
    writer.writeSN(kPreviewStart);
    writer.writeRL(1);  // The image area contains only the image count.
    writer.writeRC(0);
    writeEndSentinel(writer, kPreviewStart);
    return {"AcDb:Preview", bytesOf(writer)};
}

Section summarySection() {
    BitWriter writer;
    constexpr unsigned kSummaryStrings = 8;
    for (unsigned index = 0; index < kSummaryStrings; ++index) {
        writeMetadataText(writer, {});
    }
    writeTime(writer, {});  // Total editing time.
    writeTime(writer, {});  // Created.
    writeTime(writer, {});  // Modified.
    writer.writeRS(0);      // Custom property count.
    writer.writeRL(0);
    writer.writeRL(0);
    return {"AcDb:SummaryInfo", bytesOf(writer)};
}

std::int16_t versionNumber(Version version) {
    constexpr std::array<std::int16_t, 3> kNumbers{29, 31, 33};  // AC1024, AC1027, AC1032
    return kNumbers.at(static_cast<std::size_t>(version));
}

void writeAuxVersion(BitWriter& writer, const FixedSectionData& data) {
    writer.writeRS(versionNumber(data.version));
    if (data.version == Version::AC1032) {
        writer.writeRL(std::bit_cast<std::int32_t>(data.maintenanceVersion));
    } else {
        assert(data.maintenanceVersion <= std::numeric_limits<std::uint16_t>::max());
        writer.writeRS(
            std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(data.maintenanceVersion)));
    }
}

Section auxHeaderSection(const FixedSectionData& data) {
    BitWriter writer;
    constexpr std::array<std::uint8_t, 3> kStart{0xFF, 0x77, 0x01};
    for (const auto byte : kStart) {
        writer.writeRC(byte);
    }
    writeAuxVersion(writer, data);
    writer.writeRL(1);  // Number of saves.
    writer.writeRL(-1);
    writer.writeRS(1);  // Save count split across two shorts.
    writer.writeRS(0);
    writer.writeRL(0);
    writeAuxVersion(writer, data);
    writeAuxVersion(writer, data);
    // Default auxiliary fields, up to the two timestamps.
    constexpr std::array<std::int16_t, 6> kAuxDefaults{5, 0x0893, 5, 0x0893, 0, 1};
    for (const auto value : kAuxDefaults) {
        writer.writeRS(value);
    }
    writeZeros(writer, 5 * sizeof(std::uint32_t));
    writeTime(writer, data.created);
    writeTime(writer, data.updated);
    // This copy of HANDSEED is limited to positive signed 32-bit values.
    writer.writeRL(data.handleSeed <= std::numeric_limits<std::int32_t>::max()
                       ? static_cast<std::int32_t>(data.handleSeed)
                       : -1);
    writer.writeRL(0);  // Plot stamp.
    writer.writeRS(0);
    writer.writeRS(1);  // Difference between the split save counts.
    writeZeros(writer, 3 * sizeof(std::uint32_t));
    writer.writeRL(1);  // Number of saves.
    writeZeros(writer, 4 * sizeof(std::uint32_t));
    if (data.version == Version::AC1032) {
        writeZeros(writer, 3 * sizeof(std::uint16_t));
    }
    return {"AcDb:AuxHeader", bytesOf(writer)};
}

}  // namespace

std::vector<std::uint8_t> writeClasses(std::span<const DwgClass> classes, Version version,
                                       std::uint8_t maintenanceVersion) {
    BitWriter data;
    BitWriter strings;
    const auto highest = std::ranges::max_element(classes, {}, &DwgClass::number);
    const auto maximum = highest == classes.end() ? std::uint16_t{0} : highest->number;
    data.writeBS(std::bit_cast<std::int16_t>(maximum));
    data.writeRS(0);
    data.writeB(true);
    for (const auto& dwgClass : classes) {
        writeClass(data, strings, dwgClass);
    }
    BitWriter section;
    writeSentinelSection(section, kClassesStart, version, maintenanceVersion, data, strings, {});
    writeZeros(section, 8);  // Reserved bytes after the Classes end sentinel.
    return bytesOf(section);
}

std::vector<std::uint8_t> writeHeaderVars(HeaderVars variables, Version version,
                                          std::uint8_t maintenanceVersion) {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
    BitOut out(version, 0, data, strings, handles);
    describe(out, variables.first);
    describe(out, variables.root);
    if (variables.second) {
        describe(out, *variables.second);
        section_write::appendBits(handles, variables.handleTail);
    }
    BitWriter section;
    writeSentinelSection(section, kHeaderStart, version, maintenanceVersion, data, strings,
                         handles);
    return bytesOf(section);
}

std::vector<Section> fixedSections(const FixedSectionData& data) {
    BitWriter templateData;
    templateData.writeRS(0);  // No description.
    templateData.writeRS(data.measurement);
    return {previewSection(),
            summarySection(),
            {"AcDb:FileDepList", std::vector<std::uint8_t>(8, 0)},  // No features or files.
            {"AcDb:RevHistory", {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0}},
            auxHeaderSection(data),
            {"AcDb:Template", bytesOf(templateData)}};
}

Section applicationSection(Version /*version*/) {
    BitWriter writer;
    writer.writeRL(3);  // Class version of the AppInfo record.
    writeMetadataText(writer, u"AppInfoDataList");
    writer.writeRL(3);  // Version, comment, product, each preceded by a 16-byte checksum field.
    constexpr std::array<std::u16string_view, 3> kFields{
        {{}, {}, u"<ProductInformation name=\"Tecnigrafo\"/>"}};
    for (const auto field : kFields) {
        writeZeros(writer, 16);
        writeMetadataText(writer, field);
    }
    return {"AcDb:AppInfo", bytesOf(writer)};
}

Section freeSpaceSection(Version /*version*/, std::size_t objects) {
    BitWriter writer;
    // The first object begins at offset zero in AcDb:AcDbObjects. This
    // layout uses 64-bit words and 128-bit limits in all three versions.
    writeZeros(writer, sizeof(std::uint64_t));
    const auto count = static_cast<std::uint64_t>(objects);
    writer.writeRL(std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(count)));
    writer.writeRL(std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(count >> 32U)));
    writeTime(writer, {});  // No timestamp is supplied for this section.
    constexpr std::array<std::uint32_t, 4> kLimits{0x32, 0x64, 0x200, 0xFFFFFFFF};
    writer.writeRC(static_cast<std::uint8_t>(kLimits.size()));
    for (const auto limit : kLimits) {
        writer.writeRL(std::bit_cast<std::int32_t>(limit));
        writeZeros(writer, 3 * sizeof(std::uint32_t));
    }
    return {"AcDb:ObjFreeSpace", bytesOf(writer)};
}

}  // namespace tg::io::dwg
