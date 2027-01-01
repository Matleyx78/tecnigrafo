// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_container_write.hpp"

#include "dwg/dwg_checksum.hpp"
#include "dwg/dwg_container.hpp"
#include "dwg/dwg_lz77.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iostream>
#include <limits>
#include <map>
#include <random>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

// DWG container serialization and LZ77 compression (PT3).
namespace tg::io::dwg {
namespace {

using Bytes = std::vector<std::uint8_t>;

Bytes bytesOf(std::string_view text) {
    return {text.begin(), text.end()};
}

// The same bytes on every platform: std::mt19937 is specified, the standard
// distributions are not.
Bytes randomBytes(std::size_t size, std::uint32_t symbols = 256, std::uint32_t seed = 1) {
    std::mt19937 generator{seed};
    Bytes bytes(size);
    for (std::uint8_t& byte : bytes) {
        byte = static_cast<std::uint8_t>((generator() >> 8U) % symbols);
    }
    return bytes;
}

// --- compressLz77 --------------------------------------------------------------

// Compresses and decompresses; gives the size of the stream.
std::size_t expectLz77RoundTrip(const Bytes& input, const std::string& what) {
    const Bytes stream = compressLz77(input);
    const auto back = decompressLz77(stream, input.size());
    EXPECT_TRUE(back.ok()) << what << ": " << (back.ok() ? "" : back.error().message);
    EXPECT_TRUE(back.ok() && back.value() == input) << what;
    return stream.size();
}

TEST(DwgLz77Write, ShortInputsAreLiterals) {
    EXPECT_EQ(compressLz77(Bytes{}), (Bytes{0x11, 0, 0}));
    // Up to three bytes only the first opcode of the stream can announce.
    EXPECT_EQ(compressLz77(bytesOf("x")), (Bytes{0x12, 'x', 0x11, 0, 0}));
    EXPECT_EQ(compressLz77(bytesOf("abc")), (Bytes{0x14, 'a', 'b', 'c', 0x11, 0, 0}));
    EXPECT_EQ(compressLz77(bytesOf("abcd")), (Bytes{0x01, 'a', 'b', 'c', 'd', 0x11, 0, 0}));
}

TEST(DwgLz77Write, EverySmallSizeComesBack) {
    for (std::size_t size = 0; size <= 600; ++size) {
        const std::string what = std::to_string(size);
        expectLz77RoundTrip(randomBytes(size), "random " + what);
        expectLz77RoundTrip(Bytes(size, 0), "zeros " + what);
        expectLz77RoundTrip(randomBytes(size, 2), "two symbols " + what);
    }
}

TEST(DwgLz77Write, RepeatedBytesAreCompressed) {
    // A page of zeros: the search begins at the fifth byte and finds it at
    // the sixth, so 5 literals and their opcode, one copy of the rest (3
    // bytes and its length) and the end of the stream.
    const std::size_t copy = 0x7400 - 5;
    const std::size_t lengthBytes = (copy - 0x21 + 0xFE) / 0xFF;
    EXPECT_EQ(expectLz77RoundTrip(Bytes(0x7400, 0), "a page of zeros"), 6 + 3 + lengthBytes + 3);
}

TEST(DwgLz77Write, CopiesOfEveryLengthAndReach) {
    // A block, random bytes and the block again: the copy goes back by the
    // reach. The lengths are around each limit of the format (3 to 14 in a
    // short copy, 9 in a far opcode, 0x21 in a long one, then a byte for each
    // 0xFF), and so are the reaches.
    const std::vector<std::size_t> lengths{3,     4,     5,     8,     9,     10,    13,    14,
                                           15,    16,    0x20,  0x21,  0x22,  0x107, 0x108, 0x109,
                                           0x11F, 0x120, 0x121, 0x21F, 0x220, 0x21E, 0x400, 0x2000};
    const std::vector<std::size_t> reaches{0x3FF,  0x400,  0x401,  0x3FFF, 0x4000, 0x4001, 0x4002,
                                           0x7FFF, 0x8000, 0x8001, 0xBFFE, 0xBFFF, 0xC000, 0xC001};
    const Bytes random = randomBytes(0x10000);
    for (const std::size_t reach : reaches) {
        for (const std::size_t length : lengths) {
            if (length > reach) {
                continue;
            }
            // Up to 3 literals after a copy are announced inside it.
            for (const std::size_t literals : {0U, 1U, 3U, 4U}) {
                Bytes input(random.begin(), random.begin() + static_cast<std::ptrdiff_t>(reach));
                // From `random`, which begins as `input`: the source of an
                // insertion cannot be the vector that grows.
                input.insert(input.end(), random.begin(),
                             random.begin() + static_cast<std::ptrdiff_t>(length));
                input.insert(input.end(), random.end() - static_cast<std::ptrdiff_t>(literals),
                             random.end());
                input.insert(input.end(), random.begin() + 0x100, random.begin() + 0x140);
                const std::string what = "length " + std::to_string(length) + ", reach " +
                                         std::to_string(reach) + ", literals " +
                                         std::to_string(literals);
                const std::size_t size = expectLz77RoundTrip(input, what);
                // The first block of 0x20 bytes or more is copied while it is in
                // reach, whatever the hashes of the bytes between: the search
                // tries its later positions too.
                if (length >= 0x400 && reach <= 0xBFFF) {
                    EXPECT_LT(size, input.size() - length / 2) << what;
                }
            }
        }
    }
}

TEST(DwgLz77Write, FewSymbolsGiveCopiesOfThreeBytes) {
    // Short matches at every distance: a far copy of three bytes would have
    // the opcode of the end of the stream.
    for (const std::uint32_t symbols : {2U, 3U, 5U, 16U, 40U, 100U, 256U}) {
        expectLz77RoundTrip(randomBytes(200000, symbols, symbols), std::to_string(symbols));
    }
}

TEST(DwgLz77Write, TheTimeIsLinear) {
    // A megabyte that repeats itself, with periods below, at and beyond the
    // farthest copy. A search without a limit takes 10^11 steps or more;
    // this one takes milliseconds. 5 seconds for all, also in debug with the
    // sanitizers.
    const std::size_t size = std::size_t{1} << 20U;
    const auto start = std::chrono::steady_clock::now();
    for (const std::size_t period : {std::size_t{1}, std::size_t{2}, std::size_t{7},
                                     std::size_t{0xBFFF}, std::size_t{0xC001}}) {
        const Bytes unit = randomBytes(period);
        Bytes input(size);
        for (std::size_t index = 0; index < size; ++index) {
            input[index] = unit[index % period];
        }
        const std::size_t compressed = expectLz77RoundTrip(input, std::to_string(period));
        if (period <= 0xBFFF) {
            EXPECT_LT(compressed, period + period / 0x40 + size / 0xFF + 0x100) << period;
        }
    }
    expectLz77RoundTrip(Bytes(size, 0), "zeros");
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds{5});
}

// --- writeContainer ------------------------------------------------------------

std::uint32_t u32(std::span<const std::uint8_t> bytes, std::size_t at) {
    std::uint32_t value = 0;
    for (std::size_t index = 4; index-- > 0;) {
        value = (value << 8U) | bytes[at + index];
    }
    return value;
}

// What a file says of a section and of its pages, read here without
// readContainer, which drops it.
struct SectionFacts {
    std::uint32_t pageSize{0};
    std::uint32_t unknown{0};
    std::uint32_t compression{0};
    std::uint32_t number{0};
    std::uint32_t encrypted{0};

    friend bool operator==(const SectionFacts&, const SectionFacts&) = default;
};

struct FileFacts {
    std::array<std::uint32_t, 27> header{};  ///< decrypted
    std::map<std::string, SectionFacts, std::less<>> sections;
    /// Of each page of a section, after its data: whether the rest of its
    /// span is the beginning of the magic sequence.
    bool isFilled{true};
    bool isAligned{true};
    /// The entries of the page map with a negative number: number, size,
    /// parent, left, right and 0.
    std::vector<std::array<std::uint32_t, 6>> gaps;
};

// Precondition: readContainer() reads the file.
FileFacts factsOf(const Bytes& file) {
    FileFacts facts;
    Bytes header(file.begin() + 0x80, file.begin() + 0xEC);
    applyMagicSequence(header);
    for (std::size_t index = 0; index < facts.header.size(); ++index) {
        facts.header.at(index) = u32(header, 4 * index);
    }
    const auto systemPage = [&file](std::size_t at) {
        const std::span bytes{file};
        return decompressLz77(bytes.subspan(at + 0x14, u32(file, at + 8)), u32(file, at + 4))
            .value();
    };
    const Bytes pageMap = systemPage(std::size_t{facts.header[21]} + 0x100);
    std::map<std::uint32_t, std::pair<std::size_t, std::size_t>> pages;
    std::size_t position = 0x100;
    for (std::size_t at = 0; at < pageMap.size();) {
        const std::size_t span = u32(pageMap, at + 4);
        facts.isAligned = facts.isAligned && position % 0x20 == 0;
        if (u32(pageMap, at) >= 0x80000000U) {
            for (std::uint32_t& field : facts.gaps.emplace_back()) {
                field = u32(pageMap, at);
                at += 4;
            }
        } else {
            pages.emplace(u32(pageMap, at), std::pair{position, span});
            at += 8;
        }
        position += span;
    }
    Bytes magic(0x20, 0);
    applyMagicSequence(magic);
    const Bytes map = systemPage(pages.at(facts.header[23]).first);
    std::size_t at = 0x14;
    for (std::uint32_t left = u32(map, 0); left > 0; --left) {
        const auto nameBytes = std::span{map}.subspan(at + 0x20, 0x40);
        const std::string name(nameBytes.begin(), nameBytes.end());
        facts.sections.emplace(
            name.substr(0, name.find('\0')),
            SectionFacts{u32(map, at + 0x0C), u32(map, at + 0x10), u32(map, at + 0x14),
                         u32(map, at + 0x18), u32(map, at + 0x1C)});
        const std::uint32_t pageCount = u32(map, at + 0x08);
        at += 0x60;
        for (std::uint32_t page = 0; page < pageCount; ++page, at += 0x10) {
            const auto [start, span] = pages.at(u32(map, at));
            const std::size_t used = 0x20 + std::size_t{u32(map, at + 4)};
            const auto rest = std::span{file}.subspan(start + used, span - used);
            facts.isFilled = facts.isFilled && rest.size() < magic.size() &&
                             std::equal(rest.begin(), rest.end(), magic.begin());
        }
    }
    return facts;
}

Bytes written(const Container& container, const ContainerLimits& limits = {}) {
    const auto file = writeContainer(container, limits);
    EXPECT_TRUE(file.ok()) << (file.ok() ? "" : file.error().message);
    return file.ok() ? bytesOf(file.value()) : Bytes{};
}

void expectSame(const Container& actual, const Container& expected) {
    EXPECT_EQ(actual.version, expected.version);
    EXPECT_EQ(actual.maintenanceVersion, expected.maintenanceVersion);
    EXPECT_EQ(actual.acadMaintenanceVersion, expected.acadMaintenanceVersion);
    EXPECT_EQ(actual.codePage, expected.codePage);
    ASSERT_EQ(actual.sections.size(), expected.sections.size());
    for (std::size_t index = 0; index < expected.sections.size(); ++index) {
        EXPECT_EQ(actual.sections[index].name, expected.sections[index].name);
        EXPECT_TRUE(actual.sections[index].bytes == expected.sections[index].bytes)
            << expected.sections[index].name;
    }
}

void expectRoundTrip(const Container& container) {
    const Bytes file = written(container);
    const auto back = readContainer(file);
    ASSERT_TRUE(back.ok()) << back.error().message;
    expectSame(back.value(), container);
}

// Random bytes in the sections, so that the padding of the pages stays
// within 64 times the file.
Container handMade() {
    Container container{"AC1032", 0, 378, 30, {}};
    container.sections.push_back({"", {}});
    container.sections.push_back({"AcDb:Preview", randomBytes(0x401)});
    container.sections.push_back({"Vendor:Unknown", randomBytes(0x123, 256, 2)});
    container.sections.push_back({"Vendor:Empty", {}});
    container.sections.push_back({"AcDb:AcDbObjects", randomBytes(2 * 0x7400 + 5, 256, 3)});
    container.sections.push_back({"AcDb:AppInfo", randomBytes(0x80, 256, 4)});
    container.sections.push_back({"AcDb:Handles", randomBytes(0x7400, 256, 5)});
    container.sections.push_back({"AcDb:SummaryInfo", randomBytes(1, 256, 6)});
    return container;
}

TEST(DwgContainerWrite, AHandMadeContainerComesBack) {
    const Container container = handMade();
    expectRoundTrip(container);
    const FileFacts facts = factsOf(written(container));
    EXPECT_TRUE(facts.isFilled);
    EXPECT_TRUE(facts.isAligned);
    // Page size, 1, stored (1) or compressed (2), number, not encrypted.
    const std::map<std::string, SectionFacts, std::less<>> expected{
        {"", {0x7400, 1, 2, 0, 0}},
        {"AcDb:Preview", {0x800, 1, 1, 7, 0}},
        {"Vendor:Unknown", {0x7400, 1, 2, 6, 0}},
        {"Vendor:Empty", {0x7400, 1, 2, 5, 0}},
        {"AcDb:AcDbObjects", {0x7400, 1, 2, 4, 0}},
        {"AcDb:AppInfo", {0x80, 1, 1, 3, 0}},
        {"AcDb:Handles", {0x7400, 1, 2, 2, 0}},
        {"AcDb:SummaryInfo", {0x80, 1, 1, 1, 0}},
    };
    EXPECT_EQ(facts.sections, expected);
}

TEST(DwgContainerWrite, TheFourMetadataComeBack) {
    Container container = handMade();
    for (const std::uint32_t acad : {0U, 174U, 378U, 0x12345678U}) {
        for (const std::uint8_t maintenance :
             {std::uint8_t{0}, std::uint8_t{1}, std::uint8_t{0xFF}}) {
            container.maintenanceVersion = maintenance;
            container.acadMaintenanceVersion = acad;
            container.codePage = static_cast<std::uint16_t>(0x100 + maintenance);
            expectRoundTrip(container);
        }
    }
    for (const char* const version : {"AC1024", "AC1027"}) {
        container.version = version;
        container.maintenanceVersion = 0x7D;
        container.acadMaintenanceVersion = 0x7D;
        expectRoundTrip(container);
        // Those bytes have a meaning only since 2018.
        const Bytes file = written(container);
        EXPECT_EQ(u32(file, 0x3C), 0U);
    }
}

TEST(DwgContainerWrite, SectionsWithoutTheEmptyNameOrWithoutBytes) {
    Container container = handMade();
    container.sections.erase(container.sections.begin());
    expectRoundTrip(container);
    EXPECT_EQ(factsOf(written(container)).sections.at("AcDb:Preview").number, 7U);
    // A section with an address in the file header, without bytes: no page
    // and the address 0; one of zeros has its page.
    container.sections.front().bytes.clear();
    container.sections.back().bytes.assign(0x90, 0);
    expectRoundTrip(container);
    const Bytes file = written(container);
    EXPECT_EQ(u32(file, 0x0D), 0U);
    EXPECT_EQ(u32(file, 0x20), 0x120U);
    // Without AcDb:AppInfoHistory its address is 0.
    EXPECT_EQ(u32(file, 0x30), 0U);
}

void put32(Bytes& bytes, std::size_t at, std::uint32_t value) {
    for (std::size_t index = 0; index < 4; ++index) {
        bytes[at + index] = static_cast<std::uint8_t>(value >> (8 * index));
    }
}

// The table of AcDb:Preview: 9 bytes for each image after the sentinel, the
// size and the number of images.
constexpr std::size_t kPreviewTableAt = 0x15;

// The images of AcDb:Preview: the bytes of the file where the section says
// that they are.
std::vector<Bytes> imagesOf(const Bytes& file) {
    std::vector<Bytes> images;
    const std::size_t address = u32(file, 0x0D);
    const std::size_t count = file.at(address + kPreviewTableAt - 1);
    for (std::size_t image = 0; image < count; ++image) {
        const std::size_t entry = address + kPreviewTableAt + 9 * image;
        const std::size_t start = u32(file, entry + 1);
        const std::size_t size = u32(file, entry + 5);
        if (start > file.size() || size > file.size() - start) {
            ADD_FAILURE() << "image " << image << " is outside the file";
            return {};
        }
        const auto bytes = std::span{file}.subspan(start, size);
        images.emplace_back(bytes.begin(), bytes.end());
    }
    return images;
}

const std::vector<Bytes>& previewImages() {
    static const std::vector<Bytes> kImages{randomBytes(0x50, 256, 7), randomBytes(0x456, 256, 8)};
    return kImages;
}

// AcDb:Preview with those two images, for a file where its bytes begin at
// `address`.
Bytes previewAt(std::uint32_t address) {
    Bytes bytes(kPreviewTableAt, 0xA5);
    bytes.back() = static_cast<std::uint8_t>(previewImages().size());
    auto start = static_cast<std::uint32_t>(address + kPreviewTableAt + 9 * previewImages().size());
    for (const Bytes& image : previewImages()) {
        const std::size_t entry = bytes.size();
        bytes.resize(entry + 9, 1);
        put32(bytes, entry + 1, start);
        put32(bytes, entry + 5, static_cast<std::uint32_t>(image.size()));
        start += static_cast<std::uint32_t>(image.size());
    }
    for (const Bytes& image : previewImages()) {
        bytes.insert(bytes.end(), image.begin(), image.end());
    }
    bytes.resize(bytes.size() + 0x10, 0x5A);
    return bytes;
}

TEST(DwgContainerWrite, ThePreviewGoesWhereItsImagesAre) {
    Container container = handMade();
    Bytes& preview = container.sections[1].bytes;
    Bytes& summary = container.sections[7].bytes;
    ASSERT_EQ(container.sections[5].name, "AcDb:AppInfo");
    ASSERT_EQ(container.sections[7].name, "AcDb:SummaryInfo");
    summary = randomBytes(0x72, 256, 9);
    // After pages of AcDb:SummaryInfo of 0x80 (AutoCAD) and of 0x100
    // (ACadSharp), the closest and farther, as with other pages before.
    for (const std::uint32_t address : {0x1C0U, 0x240U, 0x1E0U, 0x1300U, 0x123460U}) {
        SCOPED_TRACE(address);
        preview = previewAt(address);
        expectRoundTrip(container);
        const Bytes file = written(container);
        EXPECT_EQ(u32(file, 0x0D), address);
        EXPECT_EQ(u32(file, 0x20), 0x120U);
        EXPECT_EQ(imagesOf(file), previewImages());
        const FileFacts facts = factsOf(file);
        EXPECT_TRUE(facts.isFilled);
        EXPECT_TRUE(facts.isAligned);
        EXPECT_EQ(facts.sections.at("AcDb:SummaryInfo").pageSize, address - 0x140);
        EXPECT_TRUE(facts.gaps.empty());
    }
    // AcDb:SummaryInfo does not fit before it, AcDb:AppInfo does.
    summary = randomBytes(0x300, 256, 9);
    preview = previewAt(0x240);
    expectRoundTrip(container);
    Bytes file = written(container);
    EXPECT_EQ(u32(file, 0x0D), 0x240U);
    EXPECT_EQ(u32(file, 0x2C), 0x120U);
    EXPECT_EQ(imagesOf(file), previewImages());
    // No page before it.
    preview = previewAt(0x120);
    expectRoundTrip(container);
    file = written(container);
    EXPECT_EQ(u32(file, 0x0D), 0x120U);
    EXPECT_EQ(imagesOf(file), previewImages());
    // Without the bytes of the usual section, another one fills the room.
    summary.clear();
    preview = previewAt(0x240);
    expectRoundTrip(container);
    file = written(container);
    EXPECT_EQ(u32(file, 0x0D), 0x240U);
    EXPECT_EQ(u32(file, 0x20), 0U);
    EXPECT_EQ(u32(file, 0x2C), 0x120U);
    EXPECT_EQ(imagesOf(file), previewImages());
}

// The preview is where its images are, as the first page after a gap from
// 0x100, and the page map and the file header say so.
void expectPreviewAfterAGap(const Container& container, std::uint32_t address) {
    expectRoundTrip(container);
    const Bytes file = written(container);
    EXPECT_EQ(u32(file, 0x0D), address);
    EXPECT_EQ(imagesOf(file), previewImages());
    const FileFacts facts = factsOf(file);
    EXPECT_TRUE(facts.isFilled);
    EXPECT_TRUE(facts.isAligned);
    constexpr std::uint32_t kGap = 0xFFFFFFFF;  // -1
    const std::uint32_t size = address - 0x120;
    const std::vector<std::array<std::uint32_t, 6>> gaps{{kGap, size, 0, 0, 0, 0}};
    EXPECT_EQ(facts.gaps, gaps);
    // The root, the left and the right gap, how many and the largest number.
    EXPECT_EQ(facts.header[6], kGap);
    EXPECT_EQ(facts.header[7], kGap);
    EXPECT_EQ(facts.header[8], kGap);
    EXPECT_EQ(facts.header[15], 1U);
    EXPECT_EQ(facts.header[25], 1U);
    // The magic sequence is in the gap too, not zeros.
    Bytes magic(0x100, 0);
    applyMagicSequence(magic);
    for (std::size_t at = 0; at < size; ++at) {
        ASSERT_EQ(file.at(0x100 + at), magic.at(at % magic.size())) << at;
    }
}

TEST(DwgContainerWrite, AGapIsBeforeThePreviewWhenNoPageFits) {
    Container container = handMade();
    ASSERT_EQ(container.sections[5].name, "AcDb:AppInfo");
    ASSERT_EQ(container.sections[7].name, "AcDb:SummaryInfo");
    Bytes& preview = container.sections[1].bytes;
    Bytes& info = container.sections[5].bytes;
    Bytes& summary = container.sections[7].bytes;
    summary = randomBytes(0x72, 256, 9);
    // The room of the header of a page and nothing else, then less than the
    // sections of 0x72 and 0x80 bytes need.
    for (const std::uint32_t address : {0x140U, 0x160U, 0x1A0U}) {
        SCOPED_TRACE(address);
        preview = previewAt(address);
        expectPreviewAfterAGap(container, address);
        // The other sections follow in the usual order.
        const Bytes file = written(container);
        const auto previewSize = static_cast<std::uint32_t>((preview.size() + 0x3FF) / 0x400);
        EXPECT_EQ(u32(file, 0x20), address + previewSize * 0x400 + 0x20);
        EXPECT_EQ(u32(file, 0x2C), u32(file, 0x20) + 0x80 + 0x20);
    }
    // A gap longer than the magic sequence, before longer sections.
    summary = randomBytes(0x900, 256, 9);
    info = randomBytes(0x900, 256, 4);
    preview = previewAt(0x480);
    expectPreviewAfterAGap(container, 0x480);
    // A section without bytes has no page to put there.
    summary.clear();
    info.clear();
    preview = previewAt(0x1C0);
    expectPreviewAfterAGap(container, 0x1C0);
    EXPECT_EQ(u32(written(container), 0x20), 0U);
    EXPECT_EQ(u32(written(container), 0x2C), 0U);
}

TEST(DwgContainerWrite, APreviewWithoutARightPlaceKeepsTheUsualOne) {
    Container container = handMade();
    ASSERT_EQ(container.sections[7].name, "AcDb:SummaryInfo");
    container.sections[7].bytes = randomBytes(0x72, 256, 9);
    Bytes noImages = previewAt(0x240);
    noImages.at(kPreviewTableAt - 1) = 0;
    Bytes emptyImages = previewAt(0x240);
    put32(emptyImages, kPreviewTableAt + 5, 0);
    put32(emptyImages, kPreviewTableAt + 9 + 5, 0);
    Bytes outside = previewAt(0x240);
    put32(outside, kPreviewTableAt + 9 + 5, 0xFFFFFFFF);
    Bytes shortTable = previewAt(0x240);
    shortTable.resize(kPreviewTableAt + 9);
    const std::vector<std::pair<std::string, Bytes>> previews{
        {"no images", noImages},
        {"images without bytes", emptyImages},
        {"an image beyond the section", outside},
        {"a table that is cut", shortTable},
        {"less than the table", Bytes(kPreviewTableAt - 1, 1)},
        {"addresses from the section", previewAt(0)},
        {"inside the file header", previewAt(0x100)},
        {"not at a multiple of 0x20", previewAt(0x248)},
        {"beyond 256 MiB", previewAt(0x20000000)},
    };
    for (const auto& [what, bytes] : previews) {
        SCOPED_TRACE(what);
        container.sections[1].bytes = bytes;
        expectRoundTrip(container);
        const Bytes file = written(container);
        EXPECT_EQ(u32(file, 0x20), 0x120U);
        EXPECT_EQ(u32(file, 0x0D), 0x1C0U);
        EXPECT_TRUE(factsOf(file).gaps.empty());
    }
}

TEST(DwgContainerWrite, TheHeaderIsRepeatedAtTheEndOfTheFile) {
    const Bytes file = written(handMade());
    const std::array<std::uint32_t, 27> header = factsOf(file).header;
    ASSERT_GT(file.size(), 0x16CU);
    EXPECT_EQ(header[13], file.size() - 0x6C);
    EXPECT_EQ(header[14], 0U);
    // No gaps.
    for (const std::size_t field : {6U, 7U, 8U, 15U, 25U}) {
        EXPECT_EQ(header.at(field), 0U) << field;
    }
    EXPECT_TRUE(std::equal(file.end() - 0x6C, file.end(), file.begin() + 0x80));
    // The rest of the magic sequence, up to the first page.
    Bytes magic(0x100, 0);
    applyMagicSequence(magic);
    EXPECT_TRUE(std::equal(magic.begin() + 0xEC, magic.end(), file.begin() + 0xEC));
    // Preview, Unknown, AcDbObjects (3), AppInfo, Handles, SummaryInfo and
    // the two maps: 10 pages, the last one the page map.
    EXPECT_EQ(header[10], 10U);  // the last page
    EXPECT_EQ(header[16], 10U);  // how many
    EXPECT_EQ(header[20], 10U);  // the page map
    EXPECT_EQ(header[23], 9U);   // the section map
    EXPECT_EQ(header[24], 10U);
}

TEST(DwgContainerWrite, ManyPagesFitThePageMap) {
    // Spans that change from page to page: the page map compresses badly.
    Container container = handMade();
    Bytes& objects = container.sections[4].bytes;
    objects.clear();
    for (std::uint32_t page = 0; page < 300; ++page) {
        const Bytes random = randomBytes(1 + (page * 7919) % 0x7400, 256, page);
        objects.insert(objects.end(), random.begin(), random.end());
        objects.resize((page + std::size_t{1}) * 0x7400, 0);
    }
    expectRoundTrip(container);
}

const Error kTooLargeError{Error::Kind::TooLarge, 0, "the drawing is too large for a DWG file"};

TEST(DwgContainerWrite, ASectionBeyondTheLimitIsTooLarge) {
    EXPECT_EQ(ContainerLimits{}.maxSectionSize, std::uint64_t{256} << 20U);
    EXPECT_EQ(ContainerLimits{}.maxRatio, 64U);
    // The three pages of AcDb:AcDbObjects, padding included.
    ContainerLimits limits;
    limits.maxSectionSize = std::uint64_t{3} * 0x7400;
    EXPECT_FALSE(written(handMade(), limits).empty());
    limits.maxSectionSize = std::uint64_t{3} * 0x7400 - 1;
    const auto beyond = writeContainer(handMade(), limits);
    ASSERT_FALSE(beyond.ok());
    EXPECT_EQ(beyond.error(), kTooLargeError);
    // A stored section counts without its padding, as in readContainer.
    Container container = handMade();
    container.sections[1].bytes = randomBytes(4 * 0x7400 + 1);
    limits.maxSectionSize = std::uint64_t{4} * 0x7400 + 1;
    EXPECT_FALSE(written(container, limits).empty());
    limits.maxSectionSize = std::uint64_t{4} * 0x7400;
    const auto stored = writeContainer(container, limits);
    ASSERT_FALSE(stored.ok());
    EXPECT_EQ(stored.error(), kTooLargeError);
}

TEST(DwgContainerWrite, SectionsBeyond64TimesTheFileAreTooLarge) {
    Container container = handMade();
    container.sections[4].bytes.assign(std::size_t{16} << 20U, 0);
    const auto beyond = writeContainer(container);
    ASSERT_FALSE(beyond.ok());
    EXPECT_EQ(beyond.error(), kTooLargeError);
    // The writer refuses the files that the reader refuses, on both sides of
    // the limit: a small drawing with one page of zeros more at a time,
    // written without the limit for the reader.
    container.sections = {{"AcDb:Preview", randomBytes(0x401)},
                          {"AcDb:AppInfo", randomBytes(0x80)},
                          {"AcDb:SummaryInfo", randomBytes(0x80)},
                          {"AcDb:AcDbObjects", {}}};
    ContainerLimits limits;
    limits.maxRatio = std::numeric_limits<std::uint32_t>::max();
    int read = 0;
    int refused = 0;
    for (std::size_t pages = 1; pages <= 30; ++pages) {
        container.sections.back().bytes.assign(pages * 0x7400 - pages, 0);
        const auto back = readContainer(written(container, limits));
        const auto file = writeContainer(container);
        EXPECT_EQ(file.ok(), back.ok()) << pages;
        if (!back.ok()) {
            EXPECT_EQ(back.error().kind, Error::Kind::TooLarge) << pages;
        }
        ++(back.ok() ? read : refused);
    }
    EXPECT_GT(read, 0);
    EXPECT_GT(refused, 0);
}

TEST(DwgContainerWrite, TheSameContainerGivesTheSameBytes) {
    EXPECT_TRUE(written(handMade()) == written(handMade()));
}

// --- The DWG files of AutoCAD ----------------------------------------------------

// The files of dxf-test-file in the three versions, by name.
std::vector<std::string> autocadFiles() {
    std::vector<std::string> names;
    const std::filesystem::path folder{TG_DWG_WRITE_TEST_SOURCES};
    if (std::filesystem::is_directory(folder)) {
        for (const auto& entry : std::filesystem::directory_iterator{folder}) {
            const std::string name = entry.path().filename().string();
            if (name.starts_with("dwg-") &&
                (name.ends_with("-2010") || name.ends_with("-2013") || name.ends_with("-2018"))) {
                names.push_back(name);
            }
        }
    }
    std::ranges::sort(names);
    return names;
}

Bytes readSource(const std::string& name) {
    const std::ifstream input{std::filesystem::path{TG_DWG_WRITE_TEST_SOURCES} / name,
                              std::ios::binary};
    EXPECT_TRUE(input.is_open()) << name;
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return bytesOf(bytes.str());
}

TEST(DwgContainerWrite, TheFilesOfAutocadComeBack) {
    const std::vector<std::string> names = autocadFiles();
    if (names.empty()) {
        GTEST_SKIP() << "the test drawings are not downloaded";
    }
    std::map<std::string, int> versions;
    std::map<std::uint32_t, int> maintenance2018;
    int withImages = 0;
    for (const std::string& name : names) {
        SCOPED_TRACE(name);
        const Bytes original = readSource(name);
        const auto read = readContainer(original);
        ASSERT_TRUE(read.ok()) << read.error().message;
        const Container& container = read.value();
        ++versions[container.version];
        if (container.version == "AC1032") {
            EXPECT_EQ(container.maintenanceVersion, 0);
            ++maintenance2018[container.acadMaintenanceVersion];
        }
        const Bytes file = written(container);
        const auto back = readContainer(file);
        ASSERT_TRUE(back.ok()) << back.error().message;
        expectSame(back.value(), container);
        EXPECT_TRUE(file == written(container));

        // The attributes and the numbers of the sections are those of
        // AutoCAD.
        const FileFacts facts = factsOf(file);
        EXPECT_EQ(facts.sections, factsOf(original).sections);
        EXPECT_TRUE(facts.isFilled);
        EXPECT_TRUE(facts.isAligned);
        // So are the addresses of the first sections: the images of
        // AcDb:Preview stay where the section says.
        for (const std::size_t at : {0x0DU, 0x20U, 0x2CU, 0x30U, 0x3CU, 0x40U}) {
            EXPECT_EQ(u32(file, at), u32(original, at)) << at;
        }
        const std::vector<Bytes> images = imagesOf(original);
        EXPECT_TRUE(imagesOf(file) == images);

        // The same drawing with 0x80 bytes more before the preview, as after
        // the AcDb:SummaryInfo of ACadSharp: the addresses inside the section
        // follow, and still find the images.
        if (images.empty()) {
            continue;
        }
        ++withImages;
        Container moved = container;
        const auto preview = std::ranges::find(moved.sections, "AcDb:Preview", &Section::name);
        ASSERT_NE(preview, moved.sections.end());
        for (std::size_t image = 0; image < images.size(); ++image) {
            const std::size_t at = kPreviewTableAt + 9 * image + 1;
            put32(preview->bytes, at, u32(preview->bytes, at) + 0x80);
        }
        const Bytes movedFile = written(moved);
        EXPECT_EQ(u32(movedFile, 0x0D), u32(original, 0x0D) + 0x80);
        EXPECT_TRUE(imagesOf(movedFile) == images);
        const auto movedBack = readContainer(movedFile);
        ASSERT_TRUE(movedBack.ok()) << movedBack.error().message;
        expectSame(movedBack.value(), moved);

        // And with the preview as the first page, after a gap of 0x20 bytes.
        const std::uint32_t back20 = u32(movedFile, 0x0D) - 0x140;
        for (std::size_t image = 0; image < images.size(); ++image) {
            const std::size_t at = kPreviewTableAt + 9 * image + 1;
            put32(preview->bytes, at, u32(preview->bytes, at) - back20);
        }
        const Bytes gapFile = written(moved);
        EXPECT_EQ(u32(gapFile, 0x0D), 0x140U);
        EXPECT_TRUE(imagesOf(gapFile) == images);
        const auto gapBack = readContainer(gapFile);
        ASSERT_TRUE(gapBack.ok()) << gapBack.error().message;
        expectSame(gapBack.value(), moved);
    }
    std::cout << withImages << " of " << names.size() << " drawings have a preview\n";
    EXPECT_GT(withImages, 0);
    EXPECT_EQ(versions.size(), 3U);
    // 2018 files with the maintenance versions 0 and another number.
    EXPECT_GE(maintenance2018.size(), 2U);
}

TEST(DwgContainerWrite, TheLargeDrawingIsWrittenInTime) {
    const std::string name = "dwg-grande-2018";
    if (!std::filesystem::exists(std::filesystem::path{TG_DWG_WRITE_TEST_SOURCES} / name)) {
        GTEST_SKIP() << "the test drawings are not downloaded";
    }
    const auto container = readContainer(readSource(name));
    ASSERT_TRUE(container.ok()) << container.error().message;
    const auto start = std::chrono::steady_clock::now();
    const auto file = writeContainer(container.value());
    const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
    ASSERT_TRUE(file.ok()) << file.error().message;
    std::cout << name << ": " << file.value().size() << " bytes written in " << time.count()
              << " ms\n";
    // 100,000 lines: a tenth of a second or less when optimized. The limit
    // is for a debug build with the sanitizers.
    EXPECT_LT(time, std::chrono::seconds{10});
}

}  // namespace
}  // namespace tg::io::dwg
