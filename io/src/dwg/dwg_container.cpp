// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/IO/DwgReader.cs (the AC18
// parts: readFileHeaderAC18, readFileMetaData, getPageHeaderData,
// decryptDataSection, getSectionBuffer18) and
// src/ACadSharp/IO/DWG/FileHeaders/DwgFileHeaderAC18.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).
//
// Unlike ACadSharp, the reader checks the CRC-32 of the file header and the
// checksums of every page, as they are written by ACadSharp's own writer
// (DwgFileHeaderWriterAC18.cs: compressChecksum, craeteLocalSection) and by
// AutoCAD in the DWG files of docs/tappe/0.8.3/dxf-di-prova.md.

#include "dwg_container.hpp"

#include "dwg_checksum.hpp"
#include "dwg_lz77.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

// The versions that use the 2004 container and that Tecnigrafo reads
// (docs/adr/0062, point 12).
constexpr std::array<std::string_view, 3> kSupportedVersions{"AC1024", "AC1027", "AC1032"};
constexpr std::size_t kVersionLength = 6;
constexpr std::string_view kVersionPrefix = "AC10";

// The file header: the metadata, the encrypted part at 0x80 and 20 bytes of
// the magic sequence; the first page begins at 0x100 (readFileMetaData,
// readFileHeaderAC18).
constexpr std::size_t kFileHeaderSize = 0x100;
constexpr std::size_t kMaintenanceVersionAt = 0x0B;
constexpr std::size_t kCodePageAt = 0x13;
constexpr std::size_t kEncryptedHeaderAt = 0x80;
constexpr std::size_t kEncryptedHeaderSize = 0x6C;
// Fields of the decrypted header.
constexpr std::size_t kPageMapIdAt = 0x50;
constexpr std::size_t kPageMapAddressAt = 0x54;
constexpr std::size_t kSectionMapIdAt = 0x5C;
constexpr std::size_t kHeaderCrcAt = 0x68;
// Page addresses in the header and in the page map count from the end of
// the file header.
constexpr std::uint64_t kPageBase = 0x100;

// A page of the page map or of the section map (getPageHeaderData): type,
// decompressed size, compressed size, compression type, checksum.
constexpr std::size_t kSystemPageHeaderSize = 0x14;
constexpr std::uint32_t kPageMapType = 0x41630E3B;
constexpr std::uint32_t kSectionMapType = 0x4163003B;
constexpr std::size_t kSystemSizeAt = 0x04;
constexpr std::size_t kSystemCompressedSizeAt = 0x08;
constexpr std::size_t kSystemChecksumAt = 0x10;

// A page of a section (decryptDataSection), whose 32-byte header is masked
// with its own position: type, section number, compressed size, page size,
// start offset (8 bytes), header checksum, data checksum. The two checksums
// are at 0x18 and 0x1C, as ACadSharp writes them (writeDataSection) and as
// AutoCAD does.
constexpr std::size_t kDataPageHeaderSize = 0x20;
constexpr std::uint32_t kDataPageType = 0x4163043B;
constexpr std::uint32_t kDataPageMask = 0x4164536B;
constexpr std::size_t kDataCompressedSizeAt = 0x08;
constexpr std::size_t kDataHeaderChecksumAt = 0x18;
constexpr std::size_t kDataChecksumAt = 0x1C;

// The page map: page number and size, and 16 more bytes for a gap (a
// negative number).
constexpr std::size_t kPageEntrySize = 8;
constexpr std::size_t kGapEntryExtra = 16;

// The section map: a 20-byte header that begins with the number of
// sections, then for each section 96 bytes and 16 for each of its pages.
constexpr std::size_t kSectionMapHeaderSize = 0x14;
constexpr std::size_t kSectionEntrySize = 0x60;
constexpr std::size_t kSectionSizeAt = 0x00;
constexpr std::size_t kSectionPageCountAt = 0x08;
constexpr std::size_t kSectionMaxPageSizeAt = 0x0C;
constexpr std::size_t kSectionCompressionAt = 0x14;
constexpr std::size_t kSectionNameAt = 0x20;
constexpr std::size_t kSectionNameSize = 0x40;
constexpr std::size_t kLocalPageEntrySize = 0x10;
constexpr std::uint32_t kStored = 1;
constexpr std::uint32_t kCompressed = 2;

// Limits (docs/tappe/0.8.3/PT7-contenitore.md, point 4).
constexpr std::uint64_t kMaxSectionSize = std::uint64_t{256} << 20U;
constexpr std::uint64_t kMaxRatio = 64;

const char* const kDamaged = "damaged DWG file: ";

Error damaged(const std::string& what) {
    return Error{Error::Kind::Malformed, 0, kDamaged + what};
}

Error damagedPage(std::int64_t number) {
    return damaged("page " + std::to_string(number) + " is damaged");
}

Error damagedLz77(std::int64_t number) {
    return damaged("the LZ77 data of page " + std::to_string(number) + " is damaged");
}

Error tooLarge() {
    return Error{Error::Kind::TooLarge, 0, "the DWG file is too large"};
}

// Little-endian values. Precondition: the bytes are inside the span.
std::uint32_t u32(std::span<const std::uint8_t> bytes, std::size_t at) {
    assert(at + 4 <= bytes.size());
    std::uint32_t value = 0;
    for (std::size_t index = 4; index-- > 0;) {
        value = (value << 8U) | bytes[at + index];
    }
    return value;
}

std::uint64_t u64(std::span<const std::uint8_t> bytes, std::size_t at) {
    return u32(bytes, at) | (std::uint64_t{u32(bytes, at + 4)} << 32U);
}

std::int32_t i32(std::span<const std::uint8_t> bytes, std::size_t at) {
    return static_cast<std::int32_t>(u32(bytes, at));
}

void putU32(std::span<std::uint8_t> bytes, std::size_t at, std::uint32_t value) {
    assert(at + 4 <= bytes.size());
    for (std::size_t index = 0; index < 4; ++index) {
        bytes[at + index] = static_cast<std::uint8_t>(value >> (8 * index));
    }
}

bool isDigit(std::uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

// One reading: the file, the pages of the page map and the decompressed
// bytes spent so far against the limit.
class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> file)
        : m_file(file), m_budget(kMaxRatio * static_cast<std::uint64_t>(file.size())) {}

    [[nodiscard]] Result<Container> read() {
        Container container;
        if (m_file.size() < kVersionLength) {
            return Error{Error::Kind::Malformed, 0, "not a DWG file"};
        }
        container.version.assign(m_file.begin(), m_file.begin() + kVersionLength);
        if (!container.version.starts_with(kVersionPrefix) || !isDigit(m_file[4]) ||
            !isDigit(m_file[5])) {
            return Error{Error::Kind::Malformed, 0, "not a DWG file"};
        }
        if (std::ranges::find(kSupportedVersions, container.version) == kSupportedVersions.end()) {
            return Error{Error::Kind::Unsupported, 0,
                         "DWG version " + container.version +
                             " is not supported: save the drawing as DWG 2010 or later, or as DXF"};
        }
        if (m_file.size() < kFileHeaderSize) {
            return damaged("the file header is incomplete");
        }
        container.maintenanceVersion = m_file[kMaintenanceVersionAt];
        container.codePage =
            static_cast<std::uint16_t>(m_file[kCodePageAt] | (m_file[kCodePageAt + 1] << 8U));

        std::array<std::uint8_t, kEncryptedHeaderSize> header{};
        std::ranges::copy(m_file.subspan(kEncryptedHeaderAt, kEncryptedHeaderSize), header.begin());
        applyMagicSequence(header);
        // The CRC covers the whole encrypted header with its own field at 0.
        const std::uint32_t crc = u32(header, kHeaderCrcAt);
        putU32(header, kHeaderCrcAt, 0);
        if (crc32(header) != crc) {
            return damaged("the file header checksum is wrong");
        }

        const auto pageMap = readPageMap(u32(header, kPageMapIdAt), u64(header, kPageMapAddressAt));
        if (!pageMap.ok()) {
            return pageMap.error();
        }
        auto sections = readSections(u32(header, kSectionMapIdAt));
        if (!sections.ok()) {
            return sections.error();
        }
        container.sections = std::move(sections).value();
        return container;
    }

private:
    // One local page of a section, as in the section map.
    struct LocalPage {
        std::int32_t number{0};
        std::uint64_t offset{0};
    };

    // The page map or the section map: a single compressed page.
    [[nodiscard]] Result<std::vector<std::uint8_t>> readSystemPage(std::uint64_t position,
                                                                   std::int64_t number,
                                                                   std::uint32_t type,
                                                                   const char* what) {
        if (position > m_file.size() || m_file.size() - position < kSystemPageHeaderSize) {
            return damagedPage(number);
        }
        const auto start = static_cast<std::size_t>(position);
        std::array<std::uint8_t, kSystemPageHeaderSize> header{};
        std::ranges::copy(m_file.subspan(start, kSystemPageHeaderSize), header.begin());
        const std::uint32_t size = u32(header, kSystemSizeAt);
        const std::uint32_t compressedSize = u32(header, kSystemCompressedSizeAt);
        if (u32(header, 0) != type ||
            m_file.size() - start - kSystemPageHeaderSize < compressedSize) {
            return damagedPage(number);
        }
        const auto data = m_file.subspan(start + kSystemPageHeaderSize, compressedSize);
        // The checksum of the header with its own field at 0, then of the
        // data (compressChecksum).
        const std::uint32_t checksum = u32(header, kSystemChecksumAt);
        putU32(header, kSystemChecksumAt, 0);
        if (pageChecksum(pageChecksum(0, header), data) != checksum) {
            return damagedPage(number);
        }
        if (size > kMaxSectionSize || !spend(size)) {
            return tooLarge();
        }
        auto bytes = decompressLz77(data, size);
        if (!bytes.ok()) {
            return damagedLz77(number);
        }
        if (bytes.value().size() != size) {
            return damaged(std::string{"the "} + what + " is damaged");
        }
        return bytes;
    }

    [[nodiscard]] Result<bool> readPageMap(std::uint32_t id, std::uint64_t address) {
        const std::uint64_t position = address + kPageBase;
        if (position < address) {
            return damagedPage(id);
        }
        const auto map = readSystemPage(position, id, kPageMapType, "page map");
        if (!map.ok()) {
            return map.error();
        }
        const std::span<const std::uint8_t> bytes = map.value();
        std::uint64_t total = kPageBase;
        std::size_t at = 0;
        while (at < bytes.size()) {
            if (bytes.size() - at < kPageEntrySize) {
                return damaged("the page map is damaged");
            }
            const std::int32_t number = i32(bytes, at);
            const std::uint32_t size = u32(bytes, at + 4);
            at += kPageEntrySize;
            if (number >= 0) {
                if (!m_pages.emplace(number, total).second) {
                    return damaged("the page map is damaged");
                }
            } else {
                if (bytes.size() - at < kGapEntryExtra) {
                    return damaged("the page map is damaged");
                }
                at += kGapEntryExtra;
            }
            total += size;
        }
        return true;
    }

    [[nodiscard]] Result<std::vector<Section>> readSections(std::uint32_t id) {
        const auto page = m_pages.find(static_cast<std::int32_t>(id));
        if (page == m_pages.end()) {
            return damaged("the section map is missing");
        }
        const auto map = readSystemPage(page->second, id, kSectionMapType, "section map");
        if (!map.ok()) {
            return map.error();
        }
        const std::span<const std::uint8_t> bytes = map.value();
        if (bytes.size() < kSectionMapHeaderSize) {
            return damaged("the section map is damaged");
        }
        const std::uint32_t count = u32(bytes, 0);
        std::size_t at = kSectionMapHeaderSize;
        std::vector<Section> sections;
        std::set<std::string, std::less<>> names;
        for (std::uint32_t index = 0; index < count; ++index) {
            if (bytes.size() - at < kSectionEntrySize) {
                return damaged("the section map is damaged");
            }
            const auto entry = bytes.subspan(at, kSectionEntrySize);
            at += kSectionEntrySize;
            const auto nameBytes = entry.subspan(kSectionNameAt, kSectionNameSize);
            std::string name(nameBytes.begin(), std::ranges::find(nameBytes, std::uint8_t{0}));
            const std::uint64_t size = u64(entry, kSectionSizeAt);
            const std::uint32_t pageCount = u32(entry, kSectionPageCountAt);
            const std::uint32_t maxPageSize = u32(entry, kSectionMaxPageSizeAt);
            const std::uint32_t compression = u32(entry, kSectionCompressionAt);
            if ((compression != kStored && compression != kCompressed) ||
                !names.insert(name).second ||
                (bytes.size() - at) / kLocalPageEntrySize < pageCount) {
                return damaged("the section map is damaged");
            }
            if (size > kMaxSectionSize) {
                return tooLarge();
            }
            std::vector<LocalPage> pages;
            for (std::uint32_t local = 0; local < pageCount; ++local) {
                pages.push_back(LocalPage{i32(bytes, at), u64(bytes, at + 8)});
                at += kLocalPageEntrySize;
            }
            auto data = readSection(name, size, maxPageSize, compression == kCompressed, pages);
            if (!data.ok()) {
                return data.error();
            }
            sections.push_back(Section{std::move(name), std::move(data).value()});
        }
        return sections;
    }

    // The pages of one section, each at its start offset: the gaps between
    // them are pages of zeros that the file does not store, and so is the
    // end of the section after the last page (readFileHeaderAC18). A page
    // decompresses to at most maxPageSize bytes; AutoCAD pads the last one
    // with zeros beyond the size of the section, and the padding is dropped.
    [[nodiscard]] Result<std::vector<std::uint8_t>> readSection(
        const std::string& name, std::uint64_t size, std::uint32_t maxPageSize, bool compressed,
        const std::vector<LocalPage>& pages) {
        if (!spend(size)) {
            return tooLarge();
        }
        std::vector<std::uint8_t> bytes;
        for (const LocalPage& local : pages) {
            const auto page = m_pages.find(local.number);
            if (page == m_pages.end() || local.offset >= size || local.offset < bytes.size()) {
                return damaged("section " + name + " is damaged");
            }
            bytes.resize(static_cast<std::size_t>(local.offset));
            const auto data = readDataPage(page->second, local.number);
            if (!data.ok()) {
                return data.error();
            }
            std::vector<std::uint8_t> decompressed;
            std::span<const std::uint8_t> content = data.value();
            if (compressed) {
                auto result = decompressLz77(content, maxPageSize);
                if (!result.ok()) {
                    return damagedLz77(local.number);
                }
                decompressed = std::move(result).value();
                content = decompressed;
            } else if (content.size() > maxPageSize) {
                return damagedPage(local.number);
            }
            content = content.first(
                std::min(content.size(), static_cast<std::size_t>(size - local.offset)));
            bytes.insert(bytes.end(), content.begin(), content.end());
        }
        bytes.resize(static_cast<std::size_t>(size));
        return bytes;
    }

    // The stored bytes of a page of a section, after the checks of its
    // header.
    [[nodiscard]] Result<std::span<const std::uint8_t>> readDataPage(std::uint64_t position,
                                                                     std::int32_t number) {
        if (position > m_file.size() || m_file.size() - position < kDataPageHeaderSize) {
            return damagedPage(number);
        }
        const auto start = static_cast<std::size_t>(position);
        std::array<std::uint8_t, kDataPageHeaderSize> header{};
        std::ranges::copy(m_file.subspan(start, kDataPageHeaderSize), header.begin());
        // The mask uses the low 32 bits of the position.
        const std::uint32_t mask = kDataPageMask ^ static_cast<std::uint32_t>(position);
        for (std::size_t at = 0; at < header.size(); at += 4) {
            putU32(header, at, u32(header, at) ^ mask);
        }
        const std::uint32_t compressedSize = u32(header, kDataCompressedSizeAt);
        if (u32(header, 0) != kDataPageType ||
            m_file.size() - start - kDataPageHeaderSize < compressedSize) {
            return damagedPage(number);
        }
        const auto data = m_file.subspan(start + kDataPageHeaderSize, compressedSize);
        // The data checksum has the seed 0; the header checksum is taken on
        // the unmasked header, with its own field at 0, from the data
        // checksum (craeteLocalSection).
        const std::uint32_t dataChecksum = pageChecksum(0, data);
        const std::uint32_t headerChecksum = u32(header, kDataHeaderChecksumAt);
        putU32(header, kDataHeaderChecksumAt, 0);
        if (u32(header, kDataChecksumAt) != dataChecksum ||
            pageChecksum(dataChecksum, header) != headerChecksum) {
            return damagedPage(number);
        }
        return data;
    }

    // Counts the bytes of the maps and of the sections against 64 times the
    // file; false beyond it.
    [[nodiscard]] bool spend(std::uint64_t bytes) {
        if (bytes > m_budget - m_spent) {
            return false;
        }
        m_spent += bytes;
        return true;
    }

    std::span<const std::uint8_t> m_file;
    std::uint64_t m_budget;
    std::uint64_t m_spent{0};
    std::map<std::int32_t, std::uint64_t> m_pages;  ///< page number -> position in the file
};

}  // namespace

const Section* Container::section(std::string_view name) const {
    const auto found = std::ranges::find(sections, name, &Section::name);
    return found == sections.end() ? nullptr : &*found;
}

Result<Container> readContainer(std::span<const std::uint8_t> file) {
    try {
        return Reader{file}.read();
    } catch (const std::exception&) {
        // Only std::bad_alloc and std::length_error can arrive here: the
        // reader has no other source of exceptions (readDxf does the same).
        return tooLarge();
    }
}

}  // namespace tg::io::dwg
