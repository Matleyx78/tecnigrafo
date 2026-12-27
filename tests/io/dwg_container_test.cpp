// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_container.hpp"

#include "dwg/dwg_checksum.hpp"
#include "dwg/dwg_lz77.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using tg::io::Error;
using tg::io::dwg::applyMagicSequence;
using tg::io::dwg::crc32;
using tg::io::dwg::decompressLz77;
using tg::io::dwg::pageChecksum;
using tg::io::dwg::readContainer;
using Bytes = std::vector<std::uint8_t>;

Bytes bytesOf(std::string_view text) {
    return {text.begin(), text.end()};
}

// --- CRC-32, page checksum and magic sequence ------------------------------

TEST(DwgChecksum, Crc32HasTheKnownValues) {
    // The check value of CRC-32 (the reflected 0x04C11DB7, as zlib).
    EXPECT_EQ(crc32(bytesOf("123456789")), 0xCBF43926U);
    EXPECT_EQ(crc32(Bytes{}), 0U);
    EXPECT_EQ(crc32(bytesOf("1234")), 0x9BE3E0A3U);
    // The seed continues a CRC, as CRC32StreamHandler does.
    EXPECT_EQ(crc32(bytesOf("56789"), crc32(bytesOf("1234"))), 0xCBF43926U);
}

TEST(DwgChecksum, PageChecksumIsAdler32WithTheSeedOne) {
    // With the seed 1 the two sums are those of Adler-32: "Wikipedia" is the
    // example of the Adler-32 article, 10000 bytes 0xFF cross the 0x15B0 run.
    EXPECT_EQ(pageChecksum(1, bytesOf("Wikipedia")), 0x11E60398U);
    EXPECT_EQ(pageChecksum(1, Bytes(10000, 0xFF)), 0xB623EB2BU);
    // No bytes: the seed comes back as it is.
    EXPECT_EQ(pageChecksum(0, Bytes{}), 0U);
    EXPECT_EQ(pageChecksum(0x12345678U, Bytes{}), 0x12345678U);
    // The seed 0 starts both sums at 0: "a" gives 0x61 and 0x61.
    EXPECT_EQ(pageChecksum(0, bytesOf("a")), 0x00610061U);
}

TEST(DwgChecksum, MagicSequenceHasTheBytesOfTheFormat) {
    // The first 16 bytes of the sequence that decrypts the header at 0x80,
    // as listed in DwgReader.cs (readFileHeaderAC18).
    Bytes bytes(16, 0);
    applyMagicSequence(bytes);
    EXPECT_EQ(bytes, (Bytes{0x29, 0x23, 0xBE, 0x84, 0xE1, 0x6C, 0xD6, 0xAE, 0x52, 0x90, 0x49, 0xF1,
                            0xF1, 0xBB, 0xE9, 0xEB}));
    applyMagicSequence(bytes);
    EXPECT_EQ(bytes, Bytes(16, 0));
}

// --- LZ77 ---------------------------------------------------------------------

Bytes decompressed(const Bytes& input, std::size_t maxOutput = 1U << 20U) {
    auto result = decompressLz77(input, maxOutput);
    EXPECT_TRUE(result.ok()) << result.error().message;
    return result.ok() ? result.value() : Bytes{};
}

std::string lz77Error(const Bytes& input, std::size_t maxOutput = 1U << 20U,
                      Error::Kind kind = Error::Kind::Malformed) {
    const auto result = decompressLz77(input, maxOutput);
    if (result.ok()) {
        return "no error";
    }
    EXPECT_EQ(result.error().kind, kind);
    EXPECT_EQ(result.error().line, 0U);
    return result.error().message;
}

TEST(DwgLz77, EmptyStreamAndFirstLiterals) {
    EXPECT_EQ(decompressed({0x11}), Bytes{});
    // An opcode above 0x11 is a first literal run of opcode - 0x11 bytes.
    EXPECT_EQ(decompressed({0x14, 'a', 'b', 'c', 0x11}), bytesOf("abc"));
    // 0x01 to 0x0F: a literal run of opcode + 3 bytes.
    EXPECT_EQ(decompressed({0x01, 'a', 'b', 'c', 'd', 0x11}), bytesOf("abcd"));
    // 0x00: 0x0F + 3, plus 0xFF for each 0x00, plus the first other byte.
    Bytes input{0x00, 0x00, 0x02};
    const Bytes literals(0x0F + 3 + 0xFF + 2, 'x');
    input.insert(input.end(), literals.begin(), literals.end());
    input.push_back(0x11);
    EXPECT_EQ(decompressed(input), literals);
    // Bytes after the end of the stream are ignored.
    EXPECT_EQ(decompressed({0x12, 'z', 0x11, 0xAA, 0xBB}), bytesOf("z"));
}

TEST(DwgLz77, ShortCopies) {
    // 0x40 to 0xFF: length (opcode >> 4) - 1, offset from bits 2-3 and the
    // next byte, plus 1. 0x4C 0x00: 3 bytes from 4 back.
    EXPECT_EQ(decompressed({0x15, 'a', 'b', 'c', 'd', 0x4C, 0x00, 0x11}), bytesOf("abcdabc"));
    // The offset reaches the second byte: 0x40 | (offset - 1) & 3 << 2, and
    // (offset - 1) >> 2 in the second byte. 6 back = 0x44 0x01.
    EXPECT_EQ(decompressed({0x17, 'a', 'b', 'c', 'd', 'e', 'f', 0x44, 0x01, 0x11}),
              bytesOf("abcdefabc"));
    // The two low bits of the opcode are literals that follow the copy.
    EXPECT_EQ(decompressed({0x13, 'a', 'b', 0x46, 0x00, 'x', 'y', 0x11}), bytesOf("ababaxy"));
}

TEST(DwgLz77, OverlappingCopyRepeatsTheLastBytes) {
    // 6 bytes from 2 back, after "ab": the copy reads what it writes.
    EXPECT_EQ(decompressed({0x13, 'a', 'b', 0x74, 0x00, 0x11}), bytesOf("abababab"));
    // A long copy with offset 1 repeats one byte.
    EXPECT_EQ(decompressed({0x12, 'x', 0x3F, 0x00, 0x00, 0x11}), Bytes(34, 'x'));
}

TEST(DwgLz77, LongCopies) {
    // 0x20 to 0x3F: length (opcode & 0x1F) + 2, offset in the next two bytes
    // (first >> 2 | second << 6) + 1. 0x21: 3 bytes, offset 4 = 0x0C 0x00.
    EXPECT_EQ(decompressed({0x15, 'a', 'b', 'c', 'd', 0x21, 0x0C, 0x00, 0x11}), bytesOf("abcdabc"));
    // A length of 0 continues: 0x1F + 0xFF per 0x00 + the last byte, + 2.
    EXPECT_EQ(decompressed({0x12, 'q', 0x20, 0x00, 0x05, 0x00, 0x00, 0x11}),
              Bytes(1 + 0x1F + 0xFF + 5 + 2, 'q'));
    // Literals after the copy, from the two low bits of the offset byte.
    EXPECT_EQ(decompressed({0x13, 'a', 'b', 0x22, 0x06, 0x00, 'k', 'l', 0x11}),
              bytesOf("abababkl"));
    // A run of literals announced after the copy by an opcode 0x00 to 0x0F.
    EXPECT_EQ(decompressed({0x13, 'a', 'b', 0x22, 0x04, 0x00, 0x01, 'm', 'n', 'o', 'p', 0x11}),
              bytesOf("abababmnop"));
}

TEST(DwgLz77, FarCopiesAddTheOffsetBase) {
    // 0x10 to 0x1F: length (opcode & 7) + 2, offset with bit 3 of the opcode
    // as 0x4000, plus 0x4000. 0x12 0x00 0x00: 4 bytes from 0x4000 back.
    Bytes input{0x00};
    const std::size_t literalCount = 0x4000;
    // 0x00, then (0x4000 - 18 - 1) / 0xFF zeros and the rest.
    const std::size_t rest = literalCount - 18;
    for (std::size_t zeros = (rest - 1) / 0xFF; zeros > 0; --zeros) {
        input.push_back(0x00);
    }
    input.push_back(static_cast<std::uint8_t>(rest - ((rest - 1) / 0xFF) * 0xFF));
    Bytes literals(literalCount);
    for (std::size_t index = 0; index < literals.size(); ++index) {
        literals[index] = static_cast<std::uint8_t>(index * 7);
    }
    input.insert(input.end(), literals.begin(), literals.end());
    Bytes expected = literals;
    expected.insert(expected.end(), literals.begin(), literals.begin() + 4);
    Bytes near = input;
    near.insert(near.end(), {0x12, 0x00, 0x00, 0x11});
    EXPECT_EQ(decompressed(near), expected);
    // Bit 3 of the opcode adds 0x4000: 0x8000 back is before the start.
    Bytes far = input;
    far.insert(far.end(), {0x1A, 0x00, 0x00, 0x11});
    EXPECT_EQ(lz77Error(far),
              "damaged DWG file: an LZ77 copy starts before the beginning of the data");
}

TEST(DwgLz77, DamagedStreamsAreErrors) {
    const std::string endsEarly = "damaged DWG file: the LZ77 data ends too early";
    EXPECT_EQ(lz77Error({}), endsEarly);
    EXPECT_EQ(lz77Error({0x15, 'a', 'b'}), endsEarly);
    EXPECT_EQ(lz77Error({0x13, 'a', 'b'}), endsEarly);
    EXPECT_EQ(lz77Error({0x13, 'a', 'b', 0x4C}), endsEarly);
    EXPECT_EQ(lz77Error({0x13, 'a', 'b', 0x20, 0x00, 0x00}), endsEarly);
    // A copy that points before the beginning of the output.
    EXPECT_EQ(lz77Error({0x13, 'a', 'b', 0x4C, 0x00, 0x11}),
              "damaged DWG file: an LZ77 copy starts before the beginning of the data");
    // 0x10 as the first opcode is a copy at once: 10 bytes from 0x4000 back.
    EXPECT_EQ(lz77Error({0x10, 0x01, 0x00, 0x00, 0x11}),
              "damaged DWG file: an LZ77 copy starts before the beginning of the data");
    // After the first literal run, 0x00 to 0x0F cannot start a copy.
    EXPECT_EQ(lz77Error({0x13, 'a', 'b', 0x01, 'c', 'd', 'e', 'f', 0x02, 0x11}),
              "damaged DWG file: the LZ77 data has an invalid opcode 0x02");
    // Output beyond the limit, by literals and by copies: TooLarge, so that
    // the container can tell its own limits from a damaged page.
    const std::string tooLong = "damaged DWG file: the LZ77 data is longer than its page";
    EXPECT_EQ(lz77Error({0x14, 'a', 'b', 'c', 0x11}, 2, Error::Kind::TooLarge), tooLong);
    EXPECT_EQ(lz77Error({0x13, 'a', 'b', 0x74, 0x00, 0x11}, 7, Error::Kind::TooLarge), tooLong);
    EXPECT_EQ(decompressed({0x13, 'a', 'b', 0x74, 0x00, 0x11}, 8).size(), 8U);
}

// --- A DWG container built in the test -----------------------------------------

// LZ77 with literals only: a first literal run and the end of the stream.
Bytes literalLz77(std::span<const std::uint8_t> data) {
    Bytes out;
    if (!data.empty()) {
        if (data.size() <= 0xEE) {
            out.push_back(static_cast<std::uint8_t>(data.size() + 0x11));
        } else {
            const std::size_t rest = data.size() - 18;
            const std::size_t zeros = (rest - 1) / 0xFF;
            out.push_back(0x00);
            out.insert(out.end(), zeros, 0x00);
            out.push_back(static_cast<std::uint8_t>(rest - zeros * 0xFF));
        }
        out.insert(out.end(), data.begin(), data.end());
    }
    out.push_back(0x11);
    return out;
}

void put32(Bytes& bytes, std::size_t at, std::uint32_t value) {
    for (std::size_t index = 0; index < 4; ++index) {
        bytes[at + index] = static_cast<std::uint8_t>(value >> (8 * index));
    }
}

void append32(Bytes& bytes, std::uint32_t value) {
    bytes.resize(bytes.size() + 4);
    put32(bytes, bytes.size() - 4, value);
}

void append64(Bytes& bytes, std::uint64_t value) {
    append32(bytes, static_cast<std::uint32_t>(value));
    append32(bytes, static_cast<std::uint32_t>(value >> 32U));
}

struct PageSpec {
    std::uint64_t offset{0};
    Bytes bytes;
};

struct SectionSpec {
    std::string name;
    std::uint64_t size{0};
    std::uint32_t maxPageSize{0x100};
    bool compressed{true};
    std::vector<PageSpec> pages;
};

// A section cut into pages of maxPageSize, each padded with zeros as
// AutoCAD does.
SectionSpec sectionOf(std::string name, const Bytes& bytes, std::uint32_t maxPageSize = 0x100) {
    SectionSpec section{std::move(name), bytes.size(), maxPageSize, true, {}};
    for (std::size_t offset = 0; offset < bytes.size(); offset += maxPageSize) {
        const auto end = bytes.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(
                                             bytes.size(), offset + maxPageSize));
        Bytes page(bytes.begin() + static_cast<std::ptrdiff_t>(offset), end);
        page.resize(maxPageSize, 0);
        section.pages.push_back(PageSpec{offset, std::move(page)});
    }
    return section;
}

Bytes pattern(std::size_t size, std::uint8_t seed) {
    Bytes bytes(size);
    for (std::size_t index = 0; index < size; ++index) {
        bytes[index] = static_cast<std::uint8_t>(seed + index * 13 + index / 7);
    }
    return bytes;
}

// Writes the 2004 container as AutoCAD lays it out: the pages of the
// sections from 0x100, then the section map and the page map.
struct DwgBuilder {
    std::string version{"AC1032"};
    std::uint8_t maintenanceVersion{0};
    std::uint16_t codePage{30};
    std::vector<SectionSpec> sections;
    // Changes to make the file damaged.
    std::optional<std::uint64_t> pageMapAddress;
    std::uint32_t extraFirstPageSize{0};
    std::function<void(Bytes& compressed, std::int32_t page)> tamperPage;  ///< before the checksums
    std::optional<std::int32_t> corruptPage;  ///< a data byte changed after the checksums
    std::optional<std::int32_t> missingPage;  ///< a gap in the page map instead of the page
    /// The page map gives this page one byte less, and a gap of one byte
    /// after it, so that the pages after it stay where they are.
    std::optional<std::int32_t> shortPage;
    /// Room after the page map, beyond the end of the file, as AutoCAD
    /// reserves it in the span of the page map.
    std::uint32_t pageMapReserve{0x200};
    bool listsPageMap{true};  ///< whether the page map has an entry for itself
    /// The page map lists this page after itself, beyond the end of the
    /// file, and a gap where it is.
    std::optional<std::int32_t> movedPage;

    [[nodiscard]] Bytes build() const {
        Bytes file(0x100, 0);
        std::copy(version.begin(), version.end(), file.begin());
        file[0x0B] = maintenanceVersion;
        file[0x0C] = 3;
        file[0x13] = static_cast<std::uint8_t>(codePage);
        file[0x14] = static_cast<std::uint8_t>(codePage >> 8U);

        std::vector<std::pair<std::int32_t, std::uint32_t>> pageSizes;
        Bytes sectionMap;
        append32(sectionMap, static_cast<std::uint32_t>(sections.size()));
        append32(sectionMap, 2);
        append32(sectionMap, 0x7400);
        append32(sectionMap, 0);
        append32(sectionMap, static_cast<std::uint32_t>(sections.size()));
        auto sectionId = static_cast<std::int32_t>(sections.size());
        for (const SectionSpec& section : sections) {
            --sectionId;
            append64(sectionMap, section.size);
            append32(sectionMap, static_cast<std::uint32_t>(section.pages.size()));
            append32(sectionMap, section.maxPageSize);
            append32(sectionMap, 1);
            append32(sectionMap, section.compressed ? 2 : 1);
            append32(sectionMap, static_cast<std::uint32_t>(sectionId));
            append32(sectionMap, 0);
            Bytes name(64, 0);
            std::copy(section.name.begin(), section.name.end(), name.begin());
            sectionMap.insert(sectionMap.end(), name.begin(), name.end());
            for (const PageSpec& page : section.pages) {
                const auto number = static_cast<std::int32_t>(pageSizes.size() + 1);
                const std::uint64_t position = file.size();
                Bytes data = section.compressed ? literalLz77(page.bytes) : page.bytes;
                if (tamperPage) {
                    tamperPage(data, number);
                }
                Bytes header;
                append32(header, 0x4163043B);
                append32(header, static_cast<std::uint32_t>(sectionId));
                append32(header, static_cast<std::uint32_t>(data.size()));
                append32(header, static_cast<std::uint32_t>(data.size() + 0x20));
                append64(header, page.offset);
                append32(header, 0);
                const std::uint32_t dataChecksum = pageChecksum(0, data);
                append32(header, dataChecksum);
                put32(header, 0x18, pageChecksum(dataChecksum, header));
                const std::uint32_t mask = 0x4164536BU ^ static_cast<std::uint32_t>(position);
                for (std::size_t at = 0; at < header.size(); at += 4) {
                    std::uint32_t value = 0;
                    for (std::size_t index = 4; index-- > 0;) {
                        value = (value << 8U) | header[at + index];
                    }
                    put32(header, at, value ^ mask);
                }
                if (corruptPage == number) {
                    data.front() ^= 0x40U;
                }
                file.insert(file.end(), header.begin(), header.end());
                file.insert(file.end(), data.begin(), data.end());
                pageSizes.emplace_back(number,
                                       static_cast<std::uint32_t>(header.size() + data.size()));
                append32(sectionMap, static_cast<std::uint32_t>(number));
                append32(sectionMap, static_cast<std::uint32_t>(data.size()));
                append64(sectionMap, page.offset);
            }
        }
        const auto sectionMapId = static_cast<std::int32_t>(pageSizes.size() + 1);
        pageSizes.emplace_back(sectionMapId, appendSystemPage(file, 0x4163003B, sectionMap));
        const auto pageMapId = static_cast<std::int32_t>(pageSizes.size() + 1);
        const std::uint64_t pageMapPosition = file.size();
        pageSizes.emplace_back(pageMapId, 0);
        if (extraFirstPageSize != 0) {
            pageSizes.front().second += extraFirstPageSize;
        }
        // The page map lists itself: its span is known from the number of
        // its entries (8 bytes, 24 for a gap), as literalLz77 depends only on
        // the size of the data.
        if (listsPageMap) {
            const std::size_t entry = 8;
            const std::size_t gap = 24;
            std::size_t pageMapSize = 0;
            for (const auto& page : pageSizes) {
                pageMapSize += missingPage == page.first ? gap : entry;
                pageMapSize += shortPage == page.first ? gap : 0;
                pageMapSize += movedPage == page.first ? gap : 0;
            }
            pageSizes.back().second =
                static_cast<std::uint32_t>(0x14 + literalLz77(Bytes(pageMapSize, 0)).size()) +
                (shortPage == pageMapId ? 0 : pageMapReserve);
        } else {
            pageSizes.pop_back();
        }
        Bytes pageMap;
        for (const auto& [number, size] : pageSizes) {
            if (missingPage == number || movedPage == number) {
                appendGap(pageMap, size);
            } else if (shortPage == number) {
                append32(pageMap, static_cast<std::uint32_t>(number));
                append32(pageMap, size - 1);
                appendGap(pageMap, 1);
            } else {
                append32(pageMap, static_cast<std::uint32_t>(number));
                append32(pageMap, size);
            }
        }
        for (const auto& [number, size] : pageSizes) {
            if (movedPage == number) {
                append32(pageMap, static_cast<std::uint32_t>(number));
                append32(pageMap, size);
            }
        }
        appendSystemPage(file, 0x41630E3B, pageMap);

        Bytes header(0x6C, 0);
        const std::string_view id{"AcFssFcAJMB"};
        std::copy(id.begin(), id.end(), header.begin());
        put32(header, 0x10, 0x6C);
        put32(header, 0x14, 0x04);
        put32(header, 0x50, static_cast<std::uint32_t>(pageMapId));
        const std::uint64_t address = pageMapAddress.value_or(pageMapPosition - 0x100);
        put32(header, 0x54, static_cast<std::uint32_t>(address));
        put32(header, 0x58, static_cast<std::uint32_t>(address >> 32U));
        put32(header, 0x5C, static_cast<std::uint32_t>(sectionMapId));
        put32(header, 0x68, crc32(header));
        applyMagicSequence(header);
        std::copy(header.begin(), header.end(), file.begin() + 0x80);
        return file;
    }

    // A gap in the page map: negative number, size, parent, left, right and
    // 0.
    static void appendGap(Bytes& pageMap, std::uint32_t size) {
        append32(pageMap, ~std::uint32_t{0});
        append32(pageMap, size);
        pageMap.resize(pageMap.size() + 16, 0);
    }

    static std::uint32_t appendSystemPage(Bytes& file, std::uint32_t type, const Bytes& data) {
        const Bytes compressed = literalLz77(data);
        Bytes header;
        append32(header, type);
        append32(header, static_cast<std::uint32_t>(data.size()));
        append32(header, static_cast<std::uint32_t>(compressed.size()));
        append32(header, 2);
        append32(header, 0);
        put32(header, 0x10, pageChecksum(pageChecksum(0, header), compressed));
        file.insert(file.end(), header.begin(), header.end());
        file.insert(file.end(), compressed.begin(), compressed.end());
        return static_cast<std::uint32_t>(header.size() + compressed.size());
    }
};

DwgBuilder threeSections() {
    DwgBuilder builder;
    builder.sections.push_back(sectionOf("AcDb:Header", pattern(0x80, 1)));
    // Three pages, the last one padded.
    builder.sections.push_back(sectionOf("AcDb:AcDbObjects", pattern(0x250, 2)));
    SectionSpec stored{"AcDb:AppInfo", 0x30, 0x40, false, {}};
    stored.pages.push_back(PageSpec{0, pattern(0x40, 3)});
    builder.sections.push_back(std::move(stored));
    return builder;
}

Error containerError(const Bytes& file) {
    const auto result = readContainer(file);
    EXPECT_FALSE(result.ok());
    if (result.ok()) {
        return {};
    }
    EXPECT_EQ(result.error().line, 0U);
    return result.error();
}

Error malformed(std::string message) {
    return Error{Error::Kind::Malformed, 0, std::move(message)};
}

// --- readContainer -------------------------------------------------------------

TEST(DwgContainer, ReadsTheMaintenanceVersionOfTheDxf) {
    DwgBuilder builder = threeSections();
    builder.maintenanceVersion = 0x7D;
    Bytes file = builder.build();
    file[0x3C] = 0x7A;  // 378, as in dwg-polilinee-2018
    file[0x3D] = 0x01;
    const auto long32 = readContainer(file);
    ASSERT_TRUE(long32.ok()) << long32.error().message;
    EXPECT_EQ(long32.value().acadMaintenanceVersion, 378U);
    // Before 2018 those bytes are not of the maintenance version.
    builder.version = "AC1027";
    file = builder.build();
    file[0x3C] = 0x7A;
    const auto byte = readContainer(file);
    ASSERT_TRUE(byte.ok()) << byte.error().message;
    EXPECT_EQ(byte.value().acadMaintenanceVersion, 0x7DU);
}

TEST(DwgContainer, ReadsTheSectionsInTheOrderOfTheFile) {
    DwgBuilder builder = threeSections();
    builder.maintenanceVersion = 0x7D;
    builder.codePage = 0x1E;
    const auto result = readContainer(builder.build());
    ASSERT_TRUE(result.ok()) << result.error().message;
    const auto& container = result.value();
    EXPECT_EQ(container.version, "AC1032");
    EXPECT_EQ(container.maintenanceVersion, 0x7D);
    EXPECT_EQ(container.acadMaintenanceVersion, 0U);
    EXPECT_EQ(container.codePage, 0x1E);
    ASSERT_EQ(container.sections.size(), 3U);
    EXPECT_EQ(container.sections[0].name, "AcDb:Header");
    EXPECT_EQ(container.sections[0].bytes, pattern(0x80, 1));
    EXPECT_EQ(container.sections[1].name, "AcDb:AcDbObjects");
    EXPECT_EQ(container.sections[1].bytes, pattern(0x250, 2));
    // A stored page keeps the size of its section, not of the page.
    const Bytes stored = pattern(0x40, 3);
    EXPECT_EQ(container.sections[2].bytes, Bytes(stored.begin(), stored.begin() + 0x30));
    ASSERT_NE(container.section("AcDb:AppInfo"), nullptr);
    EXPECT_EQ(container.section("AcDb:AppInfo"), &container.sections[2]);
    EXPECT_EQ(container.section("AcDb:Classes"), nullptr);
}

TEST(DwgContainer, ReadsTheThreeVersions) {
    for (const char* version : {"AC1024", "AC1027", "AC1032"}) {
        DwgBuilder builder = threeSections();
        builder.version = version;
        const auto result = readContainer(builder.build());
        ASSERT_TRUE(result.ok()) << version << ": " << result.error().message;
        EXPECT_EQ(result.value().version, version);
    }
}

TEST(DwgContainer, PagesOfZerosAreNotInTheFile) {
    DwgBuilder builder;
    SectionSpec section{"AcDb:Handles", 0x500, 0x100, true, {}};
    // The second page and everything after 0x300 are zeros, not written.
    section.pages.push_back(PageSpec{0, pattern(0x100, 4)});
    section.pages.push_back(PageSpec{0x200, pattern(0x100, 5)});
    builder.sections.push_back(std::move(section));
    builder.sections.push_back(SectionSpec{"", 0, 0x7400, true, {}});
    const auto result = readContainer(builder.build());
    ASSERT_TRUE(result.ok()) << result.error().message;
    Bytes expected = pattern(0x100, 4);
    expected.resize(0x200, 0);
    const Bytes second = pattern(0x100, 5);
    expected.insert(expected.end(), second.begin(), second.end());
    expected.resize(0x500, 0);
    ASSERT_EQ(result.value().sections.size(), 2U);
    EXPECT_EQ(result.value().sections[0].bytes, expected);
    EXPECT_EQ(result.value().sections[1].name, "");
    EXPECT_TRUE(result.value().sections[1].bytes.empty());
}

TEST(DwgContainer, EmptyFileIsNotADwgFile) {
    EXPECT_EQ(containerError({}), malformed("not a DWG file"));
    EXPECT_EQ(containerError(bytesOf("AC103")), malformed("not a DWG file"));
    EXPECT_EQ(containerError(bytesOf("ABCDEF")), malformed("not a DWG file"));
    EXPECT_EQ(containerError(bytesOf("AC10X2")), malformed("not a DWG file"));
    EXPECT_EQ(containerError(bytesOf("0\nSECTION\n")), malformed("not a DWG file"));
}

TEST(DwgContainer, OtherVersionsAreRefused) {
    for (const char* version : {"AC1015", "AC1018", "AC1021", "AC1099"}) {
        Bytes file = threeSections().build();
        std::copy(version, version + 6, file.begin());
        EXPECT_EQ(
            containerError(file),
            (Error{Error::Kind::Unsupported, 0,
                   std::string{"DWG version "} + version +
                       " is not supported: save the drawing as DWG 2010 or later, or as DXF"}));
    }
    // Six bytes are enough to know the version.
    EXPECT_EQ(containerError(bytesOf("AC1015")).kind, Error::Kind::Unsupported);
}

TEST(DwgContainer, ShortFileHasAnIncompleteHeader) {
    const std::string message = "damaged DWG file: the file header is incomplete";
    EXPECT_EQ(containerError(bytesOf("AC1032")), malformed(message));
    const Bytes file = threeSections().build();
    EXPECT_EQ(containerError(Bytes(file.begin(), file.begin() + 0xFF)), malformed(message));
}

TEST(DwgContainer, WrongHeaderCrcIsAnError) {
    const std::string message = "damaged DWG file: the file header checksum is wrong";
    for (const std::size_t at : {0x80U, 0x80U + 0x54U, 0x80U + 0x68U, 0x80U + 0x6BU}) {
        Bytes file = threeSections().build();
        file[at] ^= 0x01U;
        EXPECT_EQ(containerError(file), malformed(message)) << at;
    }
}

TEST(DwgContainer, MapOutsideTheFileIsAnError) {
    // Page 1 is AcDb:Header, 2 to 4 AcDb:AcDbObjects, 5 AcDb:AppInfo, then
    // the section map (6) and the page map (7).
    DwgBuilder builder = threeSections();
    builder.pageMapAddress = 0x100000;
    EXPECT_EQ(containerError(builder.build()), malformed("damaged DWG file: page 7 is damaged"));
    builder.pageMapAddress = ~std::uint64_t{0};
    EXPECT_EQ(containerError(builder.build()), malformed("damaged DWG file: page 7 is damaged"));
    // A page map whose first page is too long sends the pages after it
    // outside the file: the page map itself is first, elsewhere than the
    // file header says.
    builder = threeSections();
    builder.extraFirstPageSize = 0x100000;
    EXPECT_EQ(containerError(builder.build()), malformed("damaged DWG file: page 7 is damaged"));
    // A page map that lists the section map (page 6) or a page of a section
    // after itself, beyond the end of the file.
    for (const std::int32_t page : {6, 1}) {
        builder = threeSections();
        builder.movedPage = page;
        EXPECT_EQ(containerError(builder.build()),
                  malformed("damaged DWG file: page " + std::to_string(page) + " is damaged"))
            << page;
    }
}

TEST(DwgContainer, DamagedPageIsAnError) {
    // A byte of the data changed after the checksums were written.
    for (const std::int32_t page : {1, 3, 5}) {
        DwgBuilder builder = threeSections();
        builder.corruptPage = page;
        EXPECT_EQ(containerError(builder.build()),
                  malformed("damaged DWG file: page " + std::to_string(page) + " is damaged"));
    }
    // A changed header of page 4 (its compressed size).
    Bytes file = threeSections().build();
    const auto result = readContainer(file);
    ASSERT_TRUE(result.ok());
    // Page 4 follows pages 1 to 3, all of 0x100 bytes once padded: each is
    // 0x20 of header, then 0x100 literals between two opcodes and the
    // length byte of the run.
    const std::size_t pageSize = 0x20 + 0x100 + 3;
    file[0x100 + 3 * pageSize + 0x08] ^= 0x01U;
    EXPECT_EQ(containerError(file), malformed("damaged DWG file: page 4 is damaged"));
}

TEST(DwgContainer, DamagedLz77IsAnError) {
    DwgBuilder builder = threeSections();
    builder.tamperPage = [](Bytes& data, std::int32_t page) {
        if (page == 2) {
            data.pop_back();  // no 0x11 at the end
        }
    };
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: the LZ77 data of page 2 is damaged"));
    builder.tamperPage = [](Bytes& data, std::int32_t page) {
        if (page == 1) {
            data = {0x4C, 0x00, 0x11};  // a copy before the beginning
        }
    };
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: the LZ77 data of page 1 is damaged"));
}

TEST(DwgContainer, PageMissingFromThePageMapIsAnError) {
    DwgBuilder builder = threeSections();
    builder.missingPage = 2;
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: section AcDb:AcDbObjects is damaged"));
    builder.missingPage = 6;
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: the section map is missing"));
}

TEST(DwgContainer, DamagedSectionMapIsAnError) {
    DwgBuilder builder = threeSections();
    builder.sections[1].name = "AcDb:Header";
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: the section map is damaged"));
    // Pages out of order.
    builder = threeSections();
    std::swap(builder.sections[1].pages[0], builder.sections[1].pages[1]);
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: section AcDb:AcDbObjects is damaged"));
    // A page after the end of its section.
    builder = threeSections();
    builder.sections[0].size = 0x80;
    builder.sections[0].pages.push_back(PageSpec{0x100, pattern(0x100, 9)});
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: section AcDb:Header is damaged"));
}

TEST(DwgContainer, LargeSectionsAreTooLarge) {
    const Error tooLarge{Error::Kind::TooLarge, 0, "the DWG file is too large"};
    DwgBuilder builder = threeSections();
    const std::size_t fileSize = builder.build().size();
    // 64 times the file is the most the sections can decompress to; the
    // file is the same size whatever the declared size.
    builder.sections[0].size = 64 * fileSize;
    EXPECT_EQ(containerError(builder.build()), tooLarge);
    // The two maps count too: 20 bytes, 96 per section and 16 per page for
    // the section map, 8 per page for the page map. So does the padding of
    // the last page of AcDb:AcDbObjects, 0x300 - 0x250 bytes.
    const std::uint64_t maps = 20 + 3 * 96 + 5 * 16 + 7 * 8;
    const std::uint64_t limit = 64 * fileSize - 0x250 - 0xB0 - 0x30 - maps;
    builder.sections[0].size = limit;
    const auto atTheLimit = readContainer(builder.build());
    ASSERT_TRUE(atTheLimit.ok()) << atTheLimit.error().message;
    EXPECT_EQ(atTheLimit.value().sections[0].bytes.size(), limit);
    builder.sections[0].size = limit + 1;
    EXPECT_EQ(containerError(builder.build()), tooLarge);
    // 256 MiB is the most for one section.
    builder.sections[0].size = (std::uint64_t{256} << 20U) + 1;
    EXPECT_EQ(containerError(builder.build()), tooLarge);
}

// An LZ77 stream of one byte 'x' and a copy of it that repeats it: at
// least count bytes in all.
Bytes repeatedLz77(std::size_t count) {
    // 0x20 with a length of 0: 0x1F + 0xFF per 0x00 + the last byte + 2.
    Bytes out{0x12, 'x', 0x20};
    const std::size_t zeros = count / 0xFF + 1;
    out.insert(out.end(), zeros, 0x00);
    out.insert(out.end(), {0x01, 0x00, 0x00, 0x11});
    return out;
}

TEST(DwgContainer, PageOutputBeyondTheLimitsIsTooLarge) {
    const Error tooLarge{Error::Kind::TooLarge, 0, "the DWG file is too large"};
    // A section of 0x80 bytes whose only page decompresses to far more than
    // 64 times the file, within the largest page that the section map gives:
    // the limit stops the output before it grows that much.
    DwgBuilder builder = threeSections();
    builder.sections[0].maxPageSize = 0x1000000;
    const std::size_t fileSize = builder.build().size();
    // The longer page makes the file about half as large again: 128 times
    // the first file is beyond 64 times the new one.
    builder.tamperPage = [fileSize](Bytes& data, std::int32_t page) {
        if (page == 1) {
            data = repeatedLz77(128 * fileSize);
        }
    };
    EXPECT_EQ(containerError(builder.build()), tooLarge);
    // With the largest page of 0x100 bytes the same page is damaged, not too
    // large: the limits are far.
    builder.sections[0].maxPageSize = 0x100;
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: the LZ77 data of page 1 is damaged"));
    // Padding within the largest page is read, and counts: 0x7400 bytes
    // for a section of 0x80, as AutoCAD writes them.
    builder = threeSections();
    builder.sections[0].maxPageSize = 0x7400;
    builder.tamperPage = [](Bytes& data, std::int32_t page) {
        if (page == 1) {
            Bytes padded = pattern(0x80, 1);
            padded.resize(0x7400, 0);
            data = literalLz77(padded);
        }
    };
    const auto padded = readContainer(builder.build());
    ASSERT_TRUE(padded.ok()) << padded.error().message;
    EXPECT_EQ(padded.value().sections[0].bytes, pattern(0x80, 1));
}

TEST(DwgContainer, LimitThatMeetsTheLargestPageIsTooLarge) {
    const Error tooLarge{Error::Kind::TooLarge, 0, "the DWG file is too large"};
    // The only page of AcDb:Header decompresses to far more than 64 times
    // the file, as in PageOutputBeyondTheLimitsIsTooLarge.
    DwgBuilder builder = threeSections();
    const std::size_t firstSize = builder.build().size();
    builder.tamperPage = [firstSize](Bytes& data, std::int32_t page) {
        if (page == 1) {
            data = repeatedLz77(128 * firstSize);
        }
    };
    // The largest page does not change the size of the file.
    const std::uint64_t fileSize = builder.build().size();
    // When page 1 is read, the two maps and the 0x80 bytes of the section
    // are spent: the page can give the rest of 64 times the file.
    const std::uint64_t maps = 20 + 3 * 96 + 5 * 16 + 7 * 8;
    const std::uint64_t limit = 64 * fileSize - maps;
    for (const std::uint64_t maxPageSize : {limit, limit + 1}) {
        builder.sections[0].maxPageSize = static_cast<std::uint32_t>(maxPageSize);
        EXPECT_EQ(containerError(builder.build()), tooLarge) << maxPageSize;
    }
    // A largest page within the limit: the page goes beyond it, damaged.
    builder.sections[0].maxPageSize = static_cast<std::uint32_t>(limit - 1);
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: the LZ77 data of page 1 is damaged"));
}

// A section 0x40 bytes short of 256 MiB.
constexpr std::uint64_t kNearly256MiB = (std::uint64_t{256} << 20U) - 0x40;

TEST(DwgContainer, SectionWithItsPaddingBeyond256MiBIsTooLarge) {
    const Error tooLarge{Error::Kind::TooLarge, 0, "the DWG file is too large"};
    // A section of kNearly256MiB bytes: a first page, then zeros that the
    // file does not store, then a last page of 0x40 bytes and its padding
    // (lastSize bytes in all).
    const auto build = [](std::uint32_t maxPageSize, std::size_t lastSize) {
        DwgBuilder builder;
        SectionSpec section{"AcDb:AcDbObjects", kNearly256MiB, maxPageSize, true, {}};
        section.pages.push_back(PageSpec{0, pattern(maxPageSize, 6)});
        Bytes last = pattern(0x40, 7);
        last.resize(lastSize, 0);
        section.pages.push_back(PageSpec{kNearly256MiB - 0x40, std::move(last)});
        builder.sections.push_back(std::move(section));
        Bytes file = builder.build();
        // Bytes after the page map, which the reader ignores: 64 times the
        // file is beyond 256 MiB, so that the limit of the section is the
        // nearer one.
        file.resize(file.size() + (std::size_t{5} << 20U), 0);
        return file;
    };
    // 0x40 bytes of padding bring the section to 256 MiB exactly.
    const auto atTheLimit = readContainer(build(0x100, 0x80));
    ASSERT_TRUE(atTheLimit.ok()) << atTheLimit.error().message;
    const Bytes& bytes = atTheLimit.value().sections[0].bytes;
    ASSERT_EQ(bytes.size(), kNearly256MiB);
    EXPECT_TRUE(std::equal(bytes.end() - 0x40, bytes.end(), pattern(0x40, 7).begin()));
    // One byte more of padding, within the largest page: beyond 256 MiB.
    EXPECT_EQ(containerError(build(0x100, 0x81)), tooLarge);
    // The limit of the section and the largest page are the same, 0x80
    // bytes from the start of the last page: still beyond 256 MiB.
    EXPECT_EQ(containerError(build(0x80, 0x81)), tooLarge);
}

TEST(DwgContainer, PageBeyondItsSpanInThePageMapIsAnError) {
    // Page 1 is AcDb:Header, 2 to 4 AcDb:AcDbObjects, 5 AcDb:AppInfo, then
    // the section map (6) and the page map (7). The page map gives each of
    // them one byte less than its header and data take.
    for (const std::int32_t page : {1, 4, 5, 6, 7}) {
        DwgBuilder builder = threeSections();
        builder.shortPage = page;
        EXPECT_EQ(containerError(builder.build()),
                  malformed("damaged DWG file: page " + std::to_string(page) + " is damaged"))
            << page;
    }
    // The span of the page map, the last page, can go beyond the end of the
    // file, as AutoCAD reserves it: only the bytes read count.
    DwgBuilder builder = threeSections();
    builder.pageMapReserve = 0x10000;
    const auto result = readContainer(builder.build());
    ASSERT_TRUE(result.ok()) << result.error().message;
    // A page map that does not list itself has no span to check.
    builder.listsPageMap = false;
    EXPECT_EQ(containerError(builder.build()), malformed("damaged DWG file: page 7 is damaged"));
}

TEST(DwgContainer, PageThatStopsShortIsAnError) {
    // A page that gives fewer bytes than the next page or the end of the
    // section needs: the file does not give the bytes between.
    const auto shorter = [](std::int32_t which, std::size_t size) {
        return [which, size](Bytes& data, std::int32_t page) {
            if (page == which) {
                data = literalLz77(pattern(size, 7));
            }
        };
    };
    DwgBuilder builder = threeSections();
    // The first page of AcDb:AcDbObjects, before the next one at 0x100.
    builder.tamperPage = shorter(2, 0xFF);
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: the LZ77 data of page 2 is damaged"));
    // The only page of AcDb:Header, before the end of the section at 0x80.
    builder.tamperPage = shorter(1, 0x7F);
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: the LZ77 data of page 1 is damaged"));
    // A stored page shorter than its section.
    builder.tamperPage = [](Bytes& data, std::int32_t page) {
        if (page == 5) {
            data.resize(0x2F);
        }
    };
    EXPECT_EQ(containerError(builder.build()), malformed("damaged DWG file: page 5 is damaged"));
    // A last page that ends with the section, without padding, is whole.
    builder.tamperPage = shorter(1, 0x80);
    const auto whole = readContainer(builder.build());
    ASSERT_TRUE(whole.ok()) << whole.error().message;
    EXPECT_EQ(whole.value().sections[0].bytes, pattern(0x80, 7));
    // Before pages of zeros that the file omits, a page still gives its
    // largest size: a gap does not excuse a short page
    // (PagesOfZerosAreNotInTheFile has the same section with a whole page).
    builder = DwgBuilder{};
    SectionSpec section{"AcDb:Handles", 0x500, 0x100, true, {}};
    section.pages.push_back(PageSpec{0, pattern(0xFF, 4)});
    section.pages.push_back(PageSpec{0x200, pattern(0x100, 5)});
    builder.sections.push_back(std::move(section));
    EXPECT_EQ(containerError(builder.build()),
              malformed("damaged DWG file: the LZ77 data of page 1 is damaged"));
}

TEST(DwgContainer, EveryCutOrChangedByteGivesAResult) {
    // Under the sanitizers: no read outside the file, no crash, whatever the
    // byte that is cut or changed.
    const Bytes file = threeSections().build();
    for (std::size_t size = 0; size < file.size(); ++size) {
        const auto result = readContainer(std::span{file}.first(size));
        EXPECT_FALSE(result.ok()) << size;
    }
    for (std::size_t at = 0; at < file.size(); ++at) {
        Bytes changed = file;
        changed[at] ^= 0xFFU;
        const auto result = readContainer(changed);
        if (!result.ok()) {
            EXPECT_FALSE(result.error().message.empty());
        }
    }
}

}  // namespace
