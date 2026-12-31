// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 53abe12 (v3.8.67):
// src/ACadSharp/IO/DWG/DwgStreamWriters/DwgFileHeaderWriterAC18.cs and
// src/ACadSharp/IO/DWG/DwgStreamWriters/DwgFileHeaderWriterBase.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).
//
// Where ACadSharp and the DWG files of AutoCAD in the dwg/ folder of
// dxf-test-file differ, this follows AutoCAD
// (docs/tappe/0.8.4/PT3-contenitore-in-scrittura.md):
// - a stored section is a single page, as long as the section rounded up;
// - the number of pages in the file header counts the page map too;
// - the span of the page map holds its own page;
// - the order of the pages in the file (writeContainer);
// - the address of AcDb:AppInfoHistory, and $ACADMAINTVER in 2018.
// Unlike ACadSharp, a page of zeros is always written: the file header needs
// the pages of three sections, and AutoCAD leaves none out in those files.
// ACadSharp writes no gap in the page map, and those files have none: the gap
// before AcDb:Preview (placePreview) has the form that readContainer expects.
// The bytes of the file header that nothing here names are 0, as in
// ACadSharp, whose files AutoCAD opens: AutoCAD has the version of the
// program again at 0x16, and unknown numbers at 0x34 and 0x38.

#include "dwg_container_write.hpp"

#include "dwg_checksum.hpp"
#include "dwg_lz77.hpp"

#include <algorithm>
#include <array>
#include <cassert>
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

using Bytes = std::vector<std::uint8_t>;

// The file header (writeFileMetaData): the metadata, the encrypted header at
// 0x80 and the end of the magic sequence. The first page begins at 0x100.
constexpr std::size_t kFileHeaderSize = 0x100;
constexpr std::size_t kMaintenanceVersionAt = 0x0B;
constexpr std::size_t kByte0CAt = 0x0C;
constexpr std::size_t kPreviewAddressAt = 0x0D;
constexpr std::size_t kWriterVersionAt = 0x11;
constexpr std::size_t kWriterMaintenanceVersionAt = 0x12;
constexpr std::size_t kCodePageAt = 0x13;
constexpr std::size_t kSummaryInfoAddressAt = 0x20;
constexpr std::size_t kEncryptedHeaderAddressAt = 0x28;
constexpr std::size_t kAppInfoAddressAt = 0x2C;
constexpr std::size_t kAppInfoHistoryAddressAt = 0x30;
constexpr std::array<std::size_t, 2> kLongMaintenanceVersionsAt{0x3C, 0x40};  // since 2018
constexpr std::size_t kEncryptedHeaderAt = 0x80;
constexpr std::size_t kEncryptedHeaderSize = 0x6C;
// Byte 0x0C and the version of the program that writes the file: the values
// of ACadSharp and of every test file of AutoCAD.
constexpr std::uint8_t kByte0C = 3;
constexpr std::uint8_t kWriterVersion = 33;
// Page addresses in the encrypted header count from the end of the file
// header.
constexpr std::uint64_t kPageBase = 0x100;

// Pages begin at multiples of 0x20: the magic sequence, from its first byte,
// fills the room between them (CompressionCalculator). AutoCAD does not open
// a file with zeros there.
constexpr std::size_t kPageAlignment = 0x20;
constexpr std::size_t kMagicSize = 0x100;

constexpr std::size_t kDataPageHeaderSize = 0x20;
constexpr std::uint32_t kDataPageType = 0x4163043B;
constexpr std::uint32_t kDataPageMask = 0x4164536B;
constexpr std::size_t kSystemPageHeaderSize = 0x14;
constexpr std::uint32_t kPageMapType = 0x41630E3B;
constexpr std::uint32_t kSectionMapType = 0x4163003B;
constexpr std::size_t kSectionNameSize = 0x40;
constexpr std::uint32_t kStored = 1;
constexpr std::uint32_t kCompressed = 2;

constexpr std::string_view kSummaryInfo = "AcDb:SummaryInfo";
constexpr std::string_view kPreview = "AcDb:Preview";
constexpr std::string_view kAppInfo = "AcDb:AppInfo";
constexpr std::string_view kAppInfoHistory = "AcDb:AppInfoHistory";

// The attributes of a section, by name. No section of these versions is
// encrypted, in AutoCAD and in ACadSharp.
struct SectionKind {
    std::string_view name;
    bool compressed;
    /// The size of a page of a compressed section; a stored section is one
    /// page, rounded up to a multiple of it.
    std::uint32_t pageSize;
};

// The sections that AutoCAD stores as they are. AcDb:FileDepList is not in
// its test files: the value is the one of ACadSharp (writeFileDepList).
constexpr std::array<SectionKind, 5> kStoredSections{{
    {kSummaryInfo, false, 0x80},
    {kPreview, false, 0x400},
    {kAppInfo, false, 0x80},
    {kAppInfoHistory, false, 0x80},
    {"AcDb:FileDepList", false, 0x80},
}};

// Every other section, known or not: AcDb:Header, AcDb:AuxHeader,
// AcDb:Classes, AcDb:Handles, AcDb:Template, AcDb:ObjFreeSpace,
// AcDb:AcDbObjects, AcDb:RevHistory, AcDb:AcDsPrototype_1b and the section
// with the empty name have these attributes in the files of AutoCAD.
constexpr SectionKind kOtherSection{"", true, 0x7400};

const SectionKind& kindOf(std::string_view name) {
    for (const SectionKind& kind : kStoredSections) {
        if (kind.name == name) {
            return kind;
        }
    }
    return kOtherSection;
}

std::uint64_t roundedUp(std::uint64_t value, std::uint64_t unit) {
    return (value + unit - 1) / unit * unit;
}

void append32(Bytes& bytes, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void append64(Bytes& bytes, std::uint64_t value) {
    append32(bytes, static_cast<std::uint32_t>(value));
    append32(bytes, static_cast<std::uint32_t>(value >> 32U));
}

void put32(std::span<std::uint8_t> bytes, std::size_t at, std::uint32_t value) {
    assert(at + 4 <= bytes.size());
    for (std::size_t index = 0; index < 4; ++index) {
        bytes[at + index] = static_cast<std::uint8_t>(value >> (8 * index));
    }
}

// The fields of a page header, 32 bits each.
template <std::size_t Count>
Bytes bytesOf(const std::array<std::uint32_t, Count>& words) {
    Bytes bytes;
    bytes.reserve(4 * Count);
    for (const std::uint32_t word : words) {
        append32(bytes, word);
    }
    return bytes;
}

std::array<std::uint8_t, kMagicSize> magicSequence() {
    std::array<std::uint8_t, kMagicSize> bytes{};
    applyMagicSequence(bytes);
    return bytes;
}

std::uint32_t u32(std::span<const std::uint8_t> bytes, std::size_t at) {
    assert(at + 4 <= bytes.size());
    std::uint32_t value = 0;
    for (std::size_t index = 4; index-- > 0;) {
        value = (value << 8U) | bytes[at + index];
    }
    return value;
}

// Where AcDb:Preview must begin in the file for the addresses inside it to be
// right: they count from the beginning of the file, and the data of the first
// image follows the table, as AutoCAD and ACadSharp write it
// (DwgPreviewWriter.cs). Nothing without images, or with a table that is wrong
// wherever the section is.
std::optional<std::uint64_t> previewAddress(std::span<const std::uint8_t> bytes) {
    // The sentinel, the size of all the images and their number, then for
    // each its code (a byte), its address and its size.
    constexpr std::size_t kCountAt = 0x14;
    constexpr std::size_t kTableAt = 0x15;
    constexpr std::size_t kImageEntrySize = 9;
    if (bytes.size() < kTableAt) {
        return std::nullopt;
    }
    const std::size_t tableEnd = kTableAt + kImageEntrySize * bytes[kCountAt];
    if (bytes.size() < tableEnd) {
        return std::nullopt;
    }
    std::optional<std::uint64_t> first;
    std::uint64_t end = 0;
    for (std::size_t at = kTableAt; at < tableEnd; at += kImageEntrySize) {
        const std::uint64_t start = u32(bytes, at + 1);
        const std::uint64_t size = u32(bytes, at + 5);
        if (size > 0) {
            first = std::min(first.value_or(start), start);
            end = std::max(end, start + size);
        }
    }
    if (!first || *first < tableEnd || end - *first > bytes.size() - tableEnd) {
        return std::nullopt;
    }
    return *first - tableEnd;
}

// The preconditions of writeContainer, for its assert.
[[maybe_unused]] bool isWritable(const Container& container) {
    std::set<std::string_view> names;
    for (const Section& section : container.sections) {
        if (!names.insert(section.name).second || section.name.size() > kSectionNameSize ||
            section.name.find('\0') != std::string::npos) {
            return false;
        }
    }
    const bool is2018 = container.version == "AC1032";
    return (is2018 || container.version == "AC1024" || container.version == "AC1027") &&
           (is2018 || container.acadMaintenanceVersion == container.maintenanceVersion) &&
           names.contains(kPreview) && names.contains(kSummaryInfo) && names.contains(kAppInfo);
}

// One writing: the file so far and what the maps say of its pages.
class Writer {
public:
    Writer(const Container& container, const ContainerLimits& limits)
        : m_container(container), m_limits(limits), m_pages(container.sections.size()) {
        m_pageSizes.reserve(container.sections.size());
        for (const Section& section : container.sections) {
            m_pageSizes.push_back(pageSize(section));
        }
    }

    [[nodiscard]] Result<std::string> write() {
        for (const Section& section : m_container.sections) {
            const SectionKind& kind = kindOf(section.name);
            // What readContainer counts: the padding of a stored page is not
            // decompressed.
            const std::uint64_t size = kind.compressed
                                           ? roundedUp(section.bytes.size(), kind.pageSize)
                                           : section.bytes.size();
            if (!spend(size)) {
                return tooLarge();
            }
        }
        m_file.assign(kFileHeaderSize, '\0');
        std::vector<std::size_t> order = pageOrder();
        placePreview(order);
        writeGap();
        for (const std::size_t index : order) {
            writeSection(index);
        }
        const Bytes sectionMap = makeSectionMap();
        if (!spend(sectionMap.size())) {
            return tooLarge();
        }
        const std::uint32_t sectionMapId = writeSectionMap(sectionMap);
        if (!spend(pageMapSize())) {
            return tooLarge();
        }
        writePageMap();
        writeHeader(sectionMapId);
        if (m_spent > m_limits.maxRatio * m_file.size()) {
            return tooLarge();
        }
        return std::move(m_file);
    }

private:
    static constexpr std::size_t kPageEntrySize = 8;
    // A gap has four more fields: its parent, left and right gaps, and 0.
    static constexpr std::size_t kGapEntrySize = 24;
    // -1: a gap has a negative number, and there is at most one.
    static constexpr std::uint32_t kGapNumber = 0xFFFFFFFF;

    // A page of a section, as in the section map.
    struct LocalPage {
        std::uint32_t number{0};
        std::uint32_t storedSize{0};
        std::uint64_t offset{0};
    };

    static Error tooLarge() {
        return Error{Error::Kind::TooLarge, 0, "the drawing is too large for a DWG file"};
    }

    // Counts bytes that readContainer will decompress; false when they are
    // too many for one section or map.
    [[nodiscard]] bool spend(std::uint64_t bytes) {
        m_spent += bytes;
        return bytes <= m_limits.maxSectionSize;
    }

    // The sections in the order of their pages in the file (writeContainer).
    [[nodiscard]] std::vector<std::size_t> pageOrder() const {
        const std::vector<Section>& sections = m_container.sections;
        std::vector<std::size_t> order;
        order.reserve(sections.size());
        for (const std::string_view name : {kSummaryInfo, kPreview, kAppInfo, kAppInfoHistory}) {
            const auto found = std::ranges::find(sections, name, &Section::name);
            if (found != sections.end()) {
                order.push_back(static_cast<std::size_t>(found - sections.begin()));
            }
        }
        const std::set<std::size_t> first(order.begin(), order.end());
        for (std::size_t index = 0; index < sections.size(); ++index) {
            if (!first.contains(index)) {
                order.push_back(index);
            }
        }
        return order;
    }

    // Puts AcDb:Preview where the addresses of its images are right. In the
    // files of AutoCAD the order above does it already. Other programs have
    // other pages before it (ACadSharp: AcDb:Header, AcDb:Classes and a longer
    // AcDb:SummaryInfo): there the first stored section that fits, normally
    // AcDb:SummaryInfo, comes before it alone, and the padding of its page
    // fills the room, as a longer page of ACadSharp does. When none fits, the
    // room is a gap of the page map and AcDb:Preview is the first page.
    void placePreview(std::vector<std::size_t>& order) {
        const std::vector<Section>& sections = m_container.sections;
        const auto preview = std::ranges::find_if(
            order, [&sections](std::size_t index) { return sections[index].name == kPreview; });
        if (preview == order.end()) {
            return;
        }
        const auto address = previewAddress(sections[*preview].bytes);
        constexpr std::uint64_t kFirstAddress = kPageBase + kDataPageHeaderSize;
        if (!address || *address < kFirstAddress ||
            (*address - kFirstAddress) % kPageAlignment != 0) {
            return;
        }
        const std::uint64_t room = *address - kFirstAddress;
        if (room == 0) {
            std::rotate(order.begin(), preview, preview + 1);
            return;
        }
        const std::uint64_t size = room - kDataPageHeaderSize;
        if (size > m_limits.maxSectionSize) {
            return;
        }
        const auto before = std::ranges::find_if(order, [&sections, size](std::size_t index) {
            const Section& section = sections[index];
            return section.name != kPreview && !kindOf(section.name).compressed &&
                   !section.bytes.empty() && section.bytes.size() <= size;
        });
        if (before == order.end()) {
            m_gapSize = static_cast<std::uint32_t>(room);
            std::rotate(order.begin(), preview, preview + 1);
            return;
        }
        const std::size_t beforeIndex = *before;
        const std::size_t previewIndex = *preview;
        m_pageSizes[beforeIndex] = static_cast<std::uint32_t>(size);
        std::erase_if(order, [beforeIndex, previewIndex](std::size_t index) {
            return index == beforeIndex || index == previewIndex;
        });
        order.insert(order.begin(), {beforeIndex, previewIndex});
    }

    // The gap before the first page, if any: bytes that belong to no page. The
    // magic sequence fills them, as it fills the room between the pages.
    void writeGap() {
        for (std::size_t left = m_gapSize; left > 0;) {
            const std::size_t size = std::min(left, m_magic.size());
            append(std::span{m_magic}.first(size));
            left -= size;
        }
    }

    // The number of a section: 0 for the empty name, then descending to 1.
    [[nodiscard]] std::uint32_t sectionNumber(std::size_t index) const {
        const auto after = std::span{m_container.sections}.subspan(index);
        if (after.front().name.empty()) {
            return 0;
        }
        return static_cast<std::uint32_t>(std::ranges::count_if(
            after, [](const Section& section) { return !section.name.empty(); }));
    }

    // The size of the pages of a section, before placePreview.
    [[nodiscard]] static std::uint32_t pageSize(const Section& section) {
        const SectionKind& kind = kindOf(section.name);
        if (kind.compressed) {
            return kind.pageSize;
        }
        return static_cast<std::uint32_t>(
            roundedUp(std::max<std::size_t>(section.bytes.size(), 1), kind.pageSize));
    }

    // AddSection: the pages of a section, the last one padded with zeros.
    void writeSection(std::size_t index) {
        const Section& section = m_container.sections[index];
        const std::uint32_t number = sectionNumber(index);
        const std::size_t size = m_pageSizes[index];
        const bool compressed = kindOf(section.name).compressed;
        const std::span<const std::uint8_t> bytes{section.bytes};
        Bytes page;
        for (std::size_t offset = 0; offset < bytes.size(); offset += size) {
            const auto content = bytes.subspan(offset, std::min(size, bytes.size() - offset));
            page.assign(content.begin(), content.end());
            page.resize(size, 0);
            m_pages[index].push_back(
                writeDataPage(number, offset, compressed ? compressLz77(page) : page));
        }
    }

    // craeteLocalSection: a page of a section, with its header masked with
    // its own position.
    [[nodiscard]] LocalPage writeDataPage(std::uint32_t section, std::uint64_t offset,
                                          const Bytes& data) {
        const std::uint64_t position = m_file.size();
        const auto storedSize = static_cast<std::uint32_t>(data.size());
        const auto span = static_cast<std::uint32_t>(
            roundedUp(kDataPageHeaderSize + data.size(), kPageAlignment));
        const std::uint32_t dataChecksum = pageChecksum(0, data);
        std::array<std::uint32_t, kDataPageHeaderSize / 4> header{
            kDataPageType,
            section,
            storedSize,
            span,
            static_cast<std::uint32_t>(offset),
            static_cast<std::uint32_t>(offset >> 32U),
            0,  // the checksum of the header, taken with 0 here
            dataChecksum,
        };
        header[6] = pageChecksum(dataChecksum, bytesOf(header));
        const std::uint32_t mask = kDataPageMask ^ static_cast<std::uint32_t>(position);
        for (std::uint32_t& word : header) {
            word ^= mask;
        }
        append(bytesOf(header));
        append(data);
        fillPage();
        m_spans.push_back(span);
        return LocalPage{static_cast<std::uint32_t>(m_spans.size()), storedSize, offset};
    }

    // writeDescriptors: the sections in their order.
    [[nodiscard]] Bytes makeSectionMap() const {
        const std::vector<Section>& sections = m_container.sections;
        const auto count = static_cast<std::uint32_t>(sections.size());
        Bytes map;
        append32(map, count);
        append32(map, kCompressed);
        append32(map, kOtherSection.pageSize);
        append32(map, 0);
        append32(map, count);
        for (std::size_t index = 0; index < sections.size(); ++index) {
            const Section& section = sections[index];
            append64(map, section.bytes.size());
            append32(map, static_cast<std::uint32_t>(m_pages[index].size()));
            append32(map, m_pageSizes[index]);
            append32(map, 1);  // unknown, always 1
            append32(map, kindOf(section.name).compressed ? kCompressed : kStored);
            append32(map, sectionNumber(index));
            append32(map, 0);  // not encrypted
            map.insert(map.end(), section.name.begin(), section.name.end());
            map.insert(map.end(), kSectionNameSize - section.name.size(), 0);
            for (const LocalPage& page : m_pages[index]) {
                append32(map, page.number);
                append32(map, page.storedSize);
                append64(map, page.offset);
            }
        }
        return map;
    }

    // Writes the section map and gives its page number.
    [[nodiscard]] std::uint32_t writeSectionMap(const Bytes& map) {
        const std::size_t position = m_file.size();
        writeSystemPage(kSectionMapType, map);
        fillPage();
        m_spans.push_back(static_cast<std::uint32_t>(m_file.size() - position));
        return static_cast<std::uint32_t>(m_spans.size());
    }

    // The size of the page map, before its own page is in m_spans: it lists
    // itself too.
    [[nodiscard]] std::size_t pageMapSize() const {
        return kPageEntrySize * (m_spans.size() + 1) + (m_gapSize > 0 ? kGapEntrySize : 0);
    }

    // writeRecords: the number and the span of every page, itself included,
    // after the gap.
    void writePageMap() {
        m_pageMapPosition = m_file.size();
        const std::size_t size = pageMapSize();
        // The span of the page map is inside it, so it is fixed before
        // compressing: twice the size holds any data that compressLz77 gives,
        // whose opcodes are at most one for every three bytes. AutoCAD too
        // reserves more than it writes, and nothing fills the rest.
        const auto span = static_cast<std::uint32_t>(
            roundedUp(kSystemPageHeaderSize + 2 * size + kPageAlignment, kPageAlignment));
        m_spans.push_back(span);
        Bytes map;
        map.reserve(size);
        if (m_gapSize > 0) {
            append32(map, kGapNumber);
            append32(map, m_gapSize);
            map.resize(kGapEntrySize, 0);  // the only gap: no parent, left or right
        }
        std::uint32_t number = 0;
        for (const std::uint32_t pageSpan : m_spans) {
            append32(map, ++number);
            append32(map, pageSpan);
        }
        assert(map.size() == size);
        writeSystemPage(kPageMapType, map);
        assert(m_file.size() - m_pageMapPosition <= span);
    }

    // compressChecksum: the page map or the section map, whose checksum is
    // that of the header, with 0 in its own field, and then of the data.
    void writeSystemPage(std::uint32_t type, const Bytes& map) {
        const Bytes data = compressLz77(map);
        std::array<std::uint32_t, kSystemPageHeaderSize / 4> header{
            type,
            static_cast<std::uint32_t>(map.size()),
            static_cast<std::uint32_t>(data.size()),
            kCompressed,
            0,
        };
        header[4] = pageChecksum(pageChecksum(0, bytesOf(header)), data);
        append(bytesOf(header));
        append(data);
    }

    // writeFileHeader and writeFileMetaData: the encrypted header, at the end
    // of the file and at its beginning.
    void writeHeader(std::uint32_t sectionMapId) {
        const Bytes header = encryptedHeader(sectionMapId);
        append(header);

        Bytes start(kFileHeaderSize, 0);
        std::ranges::copy(m_container.version, start.begin());
        start[kMaintenanceVersionAt] = m_container.maintenanceVersion;
        start[kByte0CAt] = kByte0C;
        put32(start, kPreviewAddressAt, sectionAddress(kPreview));
        start[kWriterVersionAt] = kWriterVersion;
        start[kWriterMaintenanceVersionAt] = m_container.maintenanceVersion;
        start[kCodePageAt] = static_cast<std::uint8_t>(m_container.codePage);
        start[kCodePageAt + 1] = static_cast<std::uint8_t>(m_container.codePage >> 8U);
        put32(start, kSummaryInfoAddressAt, sectionAddress(kSummaryInfo));
        put32(start, kEncryptedHeaderAddressAt, kEncryptedHeaderAt);
        put32(start, kAppInfoAddressAt, sectionAddress(kAppInfo));
        put32(start, kAppInfoHistoryAddressAt, sectionAddress(kAppInfoHistory));
        if (m_container.version == "AC1032") {
            for (const std::size_t at : kLongMaintenanceVersionsAt) {
                put32(start, at, m_container.acadMaintenanceVersion);
            }
        }
        const auto encrypted = std::span{start}.subspan(kEncryptedHeaderAt);
        std::ranges::copy(m_magic.begin() + kEncryptedHeaderAt, m_magic.end(), encrypted.begin());
        std::ranges::copy(header, encrypted.begin());
        std::ranges::copy(start, m_file.begin());
    }

    [[nodiscard]] Bytes encryptedHeader(std::uint32_t sectionMapId) const {
        const auto pageCount = static_cast<std::uint32_t>(m_spans.size());
        const std::uint32_t gapCount = m_gapSize > 0 ? 1 : 0;
        const std::uint32_t gapNumber = m_gapSize > 0 ? kGapNumber : 0;
        constexpr std::string_view kFileId{"AcFssFcAJMB\0", 12};
        Bytes header(kFileId.begin(), kFileId.end());
        append32(header, 0);
        append32(header, kEncryptedHeaderSize);
        append32(header, 4);
        append32(header, gapNumber);  // the tree of the gaps: root, left and right
        append32(header, gapNumber);
        append32(header, gapNumber);
        append32(header, 1);
        append32(header, pageCount);  // the number of the last page
        append64(header, m_pageMapPosition + m_spans.back() - kPageBase);  // and its end
        append64(header, m_file.size());  // the second copy of this header
        append32(header, gapCount);
        append32(header, pageCount);
        append32(header, 0x20);
        append32(header, 0x80);
        append32(header, 0x40);
        append32(header, pageCount);  // the number of the page map
        append64(header, m_pageMapPosition - kPageBase);
        append32(header, sectionMapId);
        append32(header, pageCount);  // the largest page number
        append32(header, gapCount);   // the largest gap number, without its sign
        const std::size_t crcAt = header.size();
        append32(header, 0);  // the CRC covers its own field at 0
        assert(header.size() == kEncryptedHeaderSize);
        put32(header, crcAt, crc32(header));
        applyMagicSequence(header);
        return header;
    }

    // Where the data of the first page of a section begins in the file, or 0.
    [[nodiscard]] std::uint32_t sectionAddress(std::string_view name) const {
        const auto found = std::ranges::find(m_container.sections, name, &Section::name);
        if (found == m_container.sections.end()) {
            return 0;
        }
        const auto& pages = m_pages[static_cast<std::size_t>(found - m_container.sections.begin())];
        if (pages.empty()) {
            return 0;
        }
        std::uint64_t position = kPageBase + m_gapSize;
        for (const std::uint32_t span : std::span{m_spans}.first(pages.front().number - 1)) {
            position += span;
        }
        // Within 32 bits: at most the gap and the stored sections come before,
        // each of about kMaxSectionSize bytes or less.
        return static_cast<std::uint32_t>(position + kDataPageHeaderSize);
    }

    void append(std::span<const std::uint8_t> bytes) { m_file.append(bytes.begin(), bytes.end()); }

    // The magic sequence up to the next multiple of 0x20.
    void fillPage() {
        const std::size_t end = roundedUp(m_file.size(), kPageAlignment);
        append(std::span{m_magic}.first(end - m_file.size()));
    }

    const Container& m_container;
    ContainerLimits m_limits;
    std::array<std::uint8_t, kMagicSize> m_magic = magicSequence();
    std::string m_file;
    std::vector<std::uint32_t> m_pageSizes;       ///< of each section
    std::vector<std::vector<LocalPage>> m_pages;  ///< of each section
    std::vector<std::uint32_t> m_spans;           ///< of each page, from page 1
    std::uint32_t m_gapSize{0};                   ///< before page 1
    std::uint64_t m_pageMapPosition{0};
    std::uint64_t m_spent{0};  ///< bytes that readContainer will decompress
};

}  // namespace

Result<std::string> writeContainer(const Container& container) {
    return writeContainer(container, ContainerLimits{});
}

Result<std::string> writeContainer(const Container& container, const ContainerLimits& limits) {
    assert(isWritable(container));
    return Writer{container, limits}.write();
}

}  // namespace tg::io::dwg
