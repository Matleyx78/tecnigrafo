// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The fixture bytes come from the pinned AutoCAD drawings in sorgenti.json.
// Wire layout checks use the PT4 readers and ACadSharp 4ef6c6a (MIT, see
// io/src/dwg/LICENSE.ACadSharp).

#include "dwg/dwg_sections_write.hpp"

#include "dwg/dwg_header.hpp"
#include "dwg/dwg_io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {
namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr std::array<std::string_view, 3> kVersionNames{"AC1024", "AC1027", "AC1032"};

std::vector<std::filesystem::path> testDrawings() {
    std::vector<std::filesystem::path> files;
    const std::filesystem::path folder{TG_DWG_WRITE_TEST_SOURCES};
    if (std::filesystem::is_directory(folder)) {
        for (const auto& entry : std::filesystem::directory_iterator{folder}) {
            const auto name = entry.path().filename().string();
            if (name.starts_with("dwg-") &&
                (name.ends_with("-2010") || name.ends_with("-2013") || name.ends_with("-2018"))) {
                files.push_back(entry.path());
            }
        }
    }
    std::ranges::sort(files);
    return files;
}

BitWriter copyStream(BitReader reader) {
    constexpr std::size_t kByteBits = 8;
    BitWriter writer;
    while (reader.remaining() >= kByteBits) {
        writer.writeRC(reader.readRC().value());
    }
    while (reader.remaining() != 0) {
        writer.writeB(reader.readB().value());
    }
    return writer;
}

void expectFramesUnchanged(std::span<const StoredObject> objects) {
    for (const auto& object : objects) {
        const auto frame = readObjectStreams(object.bytes, object.handle);
        ASSERT_TRUE(frame.ok()) << frame.error().message;
        const auto& streams = frame.value();
        const auto bytes =
            writeObjectFrame(streams.type, copyStream(streams.data), copyStream(streams.strings),
                             copyStream(streams.handles));
        // A per-frame assertion keeps any failure readable even for the 100,000-line drawing.
        ASSERT_TRUE(bytes == object.bytes) << "handle " << std::hex << object.handle;
    }
}

void expectNewPositions(const ObjectSections& sections, std::span<const StoredObject> objects,
                        std::span<const HandleMapEntry> map) {
    std::map<std::uint64_t, std::uint64_t> positions;
    std::size_t position = 0;
    for (const auto& object : objects) {
        positions.emplace(object.handle, position);
        position += object.bytes.size();
    }
    ASSERT_EQ(sections.objects.size(), position);
    ASSERT_EQ(map.size(), positions.size());
    auto expected = positions.begin();
    for (const auto& entry : map) {
        ASSERT_EQ(entry, (HandleMapEntry{expected->first, expected->second}));
        ++expected;
    }
}

void expectObjectsRoundTrip(const StoredObjects& original, std::span<const DwgClass> classes) {
    auto reversed = original.objects;
    std::ranges::reverse(reversed);  // Force negative position deltas in handle order.
    const auto sections = writeObjects(reversed);
    const auto map = readHandleMap(sections.handles, sections.objects.size());
    ASSERT_TRUE(map.ok()) << map.error().message;
    expectNewPositions(sections, reversed, map.value());
    const auto read = readObjects(sections.objects, map.value(), classes);
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_TRUE(read.value() == original);
}

TEST(DwgSectionsWrite, ObjectFramesAndPositionsFromAutoCAD) {
    const auto files = testDrawings();
    if (files.empty()) {
        GTEST_SKIP() << "the test drawings are not downloaded";
    }
    for (const auto& file : files) {
        SCOPED_TRACE(file.filename().string());
        std::ifstream input(file, std::ios::binary);
        ASSERT_TRUE(input.is_open());
        const Bytes bytes{std::istreambuf_iterator<char>{input}, {}};
        const auto container = readContainer(bytes);
        ASSERT_TRUE(container.ok()) << container.error().message;
        const auto& drawing = container.value();

        const auto* classSection = drawing.section("AcDb:Classes");
        const auto* handleSection = drawing.section("AcDb:Handles");
        const auto* objectSection = drawing.section("AcDb:AcDbObjects");
        ASSERT_NE(classSection, nullptr);
        ASSERT_NE(handleSection, nullptr);
        ASSERT_NE(objectSection, nullptr);
        const auto classes =
            readClasses(classSection->bytes, drawing.version, drawing.maintenanceVersion);
        const auto map = readHandleMap(handleSection->bytes, objectSection->bytes.size());
        ASSERT_TRUE(classes.ok()) << classes.error().message;
        ASSERT_TRUE(map.ok()) << map.error().message;
        const auto objects = readObjects(objectSection->bytes, map.value(), classes.value());
        ASSERT_TRUE(objects.ok()) << objects.error().message;

        expectObjectsRoundTrip(objects.value(), classes.value());
        expectFramesUnchanged(objects.value().objects);
    }
}

void expectHeaderValues(const Container& drawing, Version version) {
    const auto* section = drawing.section("AcDb:Header");
    ASSERT_NE(section, nullptr);
    const auto original = readHeaderVars(section->bytes, version, drawing.maintenanceVersion);
    ASSERT_TRUE(original.ok()) << original.error().message;
    const auto rewritten = writeHeaderVars(original.value(), version, drawing.maintenanceVersion);
    const auto roundTrip = readHeaderVars(rewritten, version, drawing.maintenanceVersion);
    ASSERT_TRUE(roundTrip.ok()) << roundTrip.error().message;
    const auto& before = original.value();
    const auto& after = roundTrip.value();
    EXPECT_EQ(before.second.has_value(), after.second.has_value());
    EXPECT_EQ(before.first.handseed, after.first.handseed);
    EXPECT_EQ(before.root.rootDictionary, after.root.rootDictionary);
    EXPECT_EQ(before.handleTail.position(), after.handleTail.position());
    EXPECT_TRUE(std::ranges::equal(before.handleTail.bytes(), after.handleTail.bytes()));
    EXPECT_EQ(writeHeaderVars(after, version, drawing.maintenanceVersion), rewritten);

    DwgHeader header = readHeader(drawing, version, 0);
    GroupsContext context;
    context.nameOf = [](std::uint64_t handle) {
        return std::to_string(handle);
    };
    const auto beforeGroups = headerGroups(header, context);
    header.variables = after;
    const auto afterGroups = headerGroups(header, context);
    EXPECT_EQ(afterGroups.groups, beforeGroups.groups);
    EXPECT_EQ(afterGroups.unreadable, beforeGroups.unreadable);
}

TEST(DwgSectionsWrite, ClassAndHeaderValuesFromAutoCAD) {
    const auto files = testDrawings();
    if (files.empty()) {
        GTEST_SKIP() << "the test drawings are not downloaded";
    }
    std::array<std::size_t, kVersions.size()> countByVersion{};
    for (const auto& file : files) {
        SCOPED_TRACE(file.filename().string());
        std::ifstream input(file, std::ios::binary);
        ASSERT_TRUE(input.is_open());
        const Bytes bytes{std::istreambuf_iterator<char>{input}, {}};
        const auto container = readContainer(bytes);
        ASSERT_TRUE(container.ok()) << container.error().message;
        const auto& drawing = container.value();
        const auto names = std::span{kVersionNames};
        const auto found = std::ranges::find(names, drawing.version);
        ASSERT_NE(found, names.end());
        const auto index = static_cast<std::size_t>(found - names.begin());
        ++countByVersion.at(index);
        const Version version = kVersions.at(index);

        const auto* section = drawing.section("AcDb:Classes");
        ASSERT_NE(section, nullptr);
        const auto original =
            readClasses(section->bytes, drawing.version, drawing.maintenanceVersion);
        ASSERT_TRUE(original.ok()) << original.error().message;
        const auto rewritten = writeClasses(original.value(), version, drawing.maintenanceVersion);
        const auto roundTrip = readClasses(rewritten, drawing.version, drawing.maintenanceVersion);
        ASSERT_TRUE(roundTrip.ok()) << roundTrip.error().message;
        EXPECT_EQ(roundTrip.value(), original.value());

        expectHeaderValues(drawing, version);
    }
    for (const auto count : countByVersion) {
        EXPECT_GT(count, 0U);
    }
}

TEST(DwgSectionsWrite, EmptyAndLargeHandleMaps) {
    const auto empty = writeObjects({});
    EXPECT_TRUE(empty.objects.empty());
    EXPECT_EQ(empty.handles.size(), 4U);  // Exactly one terminator with CRC.
    const auto emptyMap = readHandleMap(empty.handles, 0);
    ASSERT_TRUE(emptyMap.ok()) << emptyMap.error().message;
    EXPECT_TRUE(emptyMap.value().empty());

    constexpr std::uint64_t kHandleStep = std::uint64_t{1} << 49U;
    constexpr std::uint64_t kCount = 1000;
    constexpr std::uint16_t kType = 0x13;
    const auto frame = writeObjectFrame(kType, {}, {}, {});
    const auto streams = readObjectStreams(frame, 1);
    ASSERT_TRUE(streams.ok()) << streams.error().message;
    std::vector<StoredObject> objects;
    for (std::uint64_t index = kCount; index > 0; --index) {
        objects.push_back({index * kHandleStep, kType, frame, streams.value().dataBits});
    }
    const auto sections = writeObjects(objects);
    const auto map = readHandleMap(sections.handles, sections.objects.size());
    ASSERT_TRUE(map.ok()) << map.error().message;
    expectNewPositions(sections, objects, map.value());

    constexpr std::size_t kMaxBlock = 2040;
    std::size_t blocks = 0;
    for (std::size_t at = 0; at < sections.handles.size();) {
        ASSERT_GE(sections.handles.size() - at, 4U);
        const std::size_t size =
            (std::size_t{sections.handles.at(at)} << 8U) | sections.handles.at(at + 1);
        ASSERT_GE(size, 2U);
        EXPECT_LE(size, kMaxBlock);
        at += size + 2;
        ASSERT_LE(at, sections.handles.size());
        if (at == sections.handles.size()) {
            EXPECT_EQ(size, 2U);
        }
        ++blocks;
    }
    EXPECT_GT(blocks, 3U);
}

TEST(DwgSectionsWrite, ExtendedObjectAndStringSizes) {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
    data.writeB(true);
    strings.writeTV(std::u16string(18000, u'x'));
    handles.writeH({5, 0x1234});
    const auto bytes = writeObjectFrame(500, data, strings, handles);
    BitReader prefix{bytes};
    const auto size = prefix.readMS();
    ASSERT_TRUE(size.ok());
    EXPECT_GT(size.value(), 0x7FFFU);
    const auto original = readObjectStreams(bytes, 1);
    ASSERT_TRUE(original.ok()) << original.error().message;
    EXPECT_EQ(original.value().type, 500U);
    EXPECT_EQ(firstDifference(original.value().bits, data, strings, handles), std::nullopt);
}

TEST(DwgSectionsWrite, ShortAndLongSectionSizes) {
    for (std::size_t index = 0; index < kVersions.size(); ++index) {
        const auto version = kVersions.at(index);
        for (const std::uint8_t maintenance : std::array<std::uint8_t, 2>{0, 4}) {
            const auto classes = readClasses(writeClasses({}, version, maintenance),
                                             kVersionNames.at(index), maintenance);
            ASSERT_TRUE(classes.ok()) << classes.error().message;
            EXPECT_TRUE(classes.value().empty());

            HeaderVars header;
            header.first.menu = "Custom";
            header.first.handseed = {0, 1000};
            header.root.rootDictionary = {5, 12};
            header.second.reset();
            const auto original =
                readHeaderVars(writeHeaderVars(header, version, maintenance), version, maintenance);
            ASSERT_TRUE(original.ok()) << original.error().message;
            EXPECT_EQ(original.value().first.menu, header.first.menu);
            EXPECT_EQ(original.value().first.handseed, header.first.handseed);
            EXPECT_EQ(original.value().root.rootDictionary, header.root.rootDictionary);
            EXPECT_FALSE(original.value().second);
        }
    }
}

// Inspect both alignments of UTF-16 as well as a raw ASCII occurrence.
bool containsText(std::span<const std::uint8_t> bytes, std::string_view text) {
    Bytes utf16le;
    Bytes utf16be;
    for (const auto byte : text) {
        utf16le.insert(utf16le.end(), {static_cast<std::uint8_t>(byte), 0});
        utf16be.insert(utf16be.end(), {0, static_cast<std::uint8_t>(byte)});
    }
    return !std::ranges::search(bytes, text).empty() ||
           !std::ranges::search(bytes, utf16le).empty() ||
           !std::ranges::search(bytes, utf16be).empty();
}

TEST(DwgSectionsWrite, FixedSectionsAndSignature) {
    for (const auto version : kVersions) {
        const FixedSectionData data{version, 378, 30, {2460001, 200}, {2460002, 400}, 763, 1};
        Container drawing;
        drawing.sections = fixedSections(data);
        ASSERT_EQ(drawing.sections.size(), 6U);
        for (const auto& section : drawing.sections) {
            EXPECT_FALSE(containsText(section.bytes, "Autodesk")) << section.name;
            EXPECT_FALSE(containsText(section.bytes, "TrustedDWG")) << section.name;
        }
        const auto* preview = drawing.section("AcDb:Preview");
        ASSERT_NE(preview, nullptr);
        constexpr std::size_t kSentinelBits = std::size_t{16} * 8;
        BitReader imageArea{preview->bytes, kSentinelBits};
        EXPECT_EQ(imageArea.readRL().value(), 1);
        EXPECT_EQ(imageArea.readRC().value(), 0U);
        EXPECT_EQ(imageArea.remaining(), kSentinelBits);

        const auto* summary = drawing.section("AcDb:SummaryInfo");
        ASSERT_NE(summary, nullptr);
        BitReader metadata{summary->bytes};
        for (int string = 0; string < 8; ++string) {
            EXPECT_EQ(metadata.readRS().value(), 1);
            EXPECT_EQ(metadata.readRS().value(), 0);
        }
        constexpr std::size_t kPropertyCountOffset = 56;
        EXPECT_EQ(BitReader(summary->bytes, kPropertyCountOffset * 8).readRS().value(), 0);
        EXPECT_EQ(readHeader(drawing, version, 0).measurement, data.measurement);

        const auto* aux = drawing.section("AcDb:AuxHeader");
        ASSERT_NE(aux, nullptr);
        const std::size_t dateOffset = version == Version::AC1032 ? 69 : 63;
        BitReader dates{aux->bytes, dateOffset * 8};
        EXPECT_EQ(dates.readRL().value(), data.created.days);
        EXPECT_EQ(dates.readRL().value(), data.created.milliseconds);
        EXPECT_EQ(dates.readRL().value(), data.updated.days);
        EXPECT_EQ(dates.readRL().value(), data.updated.milliseconds);
        EXPECT_EQ(dates.readRL().value(), static_cast<std::int32_t>(data.handleSeed));

        const auto signature = applicationSection(version);
        EXPECT_EQ(signature.name, "AcDb:AppInfo");
        EXPECT_TRUE(containsText(signature.bytes, "Tecnigrafo"));
        EXPECT_FALSE(containsText(signature.bytes, "Autodesk"));
        EXPECT_FALSE(containsText(signature.bytes, "TrustedDWG"));
        EXPECT_EQ(signature.bytes, applicationSection(kVersions.front()).bytes);

        const auto freeSpace = freeSpaceSection(version, 100250);
        EXPECT_EQ(freeSpace.name, "AcDb:ObjFreeSpace");
        ASSERT_EQ(freeSpace.bytes.size(), 89U);
        BitReader counters{freeSpace.bytes};
        EXPECT_EQ(counters.readRL().value(), 0);
        EXPECT_EQ(counters.readRL().value(), 0);
        EXPECT_EQ(counters.readRL().value(), 100250);
        EXPECT_EQ(counters.readRL().value(), 0);
    }
}

}  // namespace
}  // namespace tg::io::dwg
