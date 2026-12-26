// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// The classes, the handle map and the frame of the objects of a DWG file
// (docs/tappe/0.8.3/PT8-classi-e-handle.md), on sections built by hand with
// the BitWriter.

#include "dwg/dwg_handles.hpp"

#include "dwg/dwg_bits.hpp"
#include "dwg/dwg_classes.hpp"
#include "dwg/dwg_crc.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_io.hpp"
#include "tg/core/raw_group.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {

using tg::core::RawGroups;
using tg::io::dwg::BitReader;
using tg::io::dwg::BitWriter;
using tg::io::dwg::classGroups;
using tg::io::dwg::crc16;
using tg::io::dwg::DwgClass;
using tg::io::dwg::FixedType;
using tg::io::dwg::fixedTypeName;
using tg::io::dwg::HandleMapEntry;
using tg::io::dwg::readClasses;
using tg::io::dwg::readHandleMap;
using tg::io::dwg::readObjects;
using tg::io::dwg::readObjectStreams;
using tg::io::dwg::Sentinel;
using tg::io::dwg::splitStrings;
using tg::io::dwg::StoredObject;

using Bytes = std::vector<std::uint8_t>;

constexpr std::uint16_t kSeed = 0xC0C1;
constexpr const char* kDamagedClasses = "damaged DWG file: the classes section is damaged";
constexpr const char* kDamagedMap = "damaged DWG file: the handle map is damaged";

template <typename T>
void expectDamaged(const tg::io::Result<T>& result, std::string_view message) {
    ASSERT_FALSE(result.ok());
    EXPECT_EQ(result.error().kind, tg::io::Error::Kind::Malformed);
    EXPECT_EQ(result.error().line, 0U);
    EXPECT_EQ(result.error().message, message);
}

void append(Bytes& target, std::span<const std::uint8_t> bytes) {
    target.insert(target.end(), bytes.begin(), bytes.end());
}

void appendBits(BitWriter& target, const BitWriter& source) {
    BitReader reader{source.bytes(), 0, source.position()};
    while (reader.remaining() > 0) {
        target.writeB(reader.readB().value());
    }
}

// The strings with their size and the flag, after the data.
void appendStrings(BitWriter& target, const BitWriter& strings) {
    const auto size = static_cast<std::uint32_t>(strings.position());
    if (size == 0) {
        target.writeB(false);
        return;
    }
    appendBits(target, strings);
    if (size < 0x8000U) {
        target.writeRS(static_cast<std::int16_t>(size));
    } else {
        target.writeRS(static_cast<std::int16_t>(size >> 15U));
        target.writeRS(static_cast<std::int16_t>((size & 0x7FFFU) | 0x8000U));
    }
    target.writeB(true);
}

// AutoCAD pads the objects with bits 1.
void pad(BitWriter& target) {
    while (target.position() % 8 != 0) {
        target.writeB(true);
    }
}

// --- Classes ------------------------------------------------------------------

constexpr Sentinel kStart{0x8D, 0xA1, 0xC4, 0xB8, 0xC4, 0xA9, 0xF8, 0xC5,
                          0xC0, 0xDC, 0xF4, 0x5F, 0xE7, 0xCF, 0xB6, 0x8A};
constexpr Sentinel kEnd{0x72, 0x5E, 0x3B, 0x47, 0x3B, 0x56, 0x07, 0x3A,
                        0x3F, 0x23, 0x0B, 0xA0, 0x18, 0x30, 0x49, 0x75};

struct ClassText {
    std::u16string application;
    std::u16string cppName;
    std::u16string dxfName;
};

void writeClass(BitWriter& data, BitWriter& strings, const DwgClass& dwgClass,
                const ClassText& text) {
    data.writeBS(static_cast<std::int16_t>(dwgClass.number));
    data.writeBS(static_cast<std::int16_t>(dwgClass.proxyFlags));
    strings.writeTV(text.application);
    strings.writeTV(text.cppName);
    strings.writeTV(text.dxfName);
    data.writeB(dwgClass.wasProxy);
    data.writeBS(dwgClass.isEntity ? 0x1F2 : 0x1F3);
    data.writeBL(dwgClass.instanceCount);
    data.writeBL(dwgClass.dwgVersion);
    data.writeBL(dwgClass.maintenanceVersion);
    data.writeBL(0);
    data.writeBL(0);
}

// The whole section around the data and the strings of the classes. With
// highSize the size has its high 32 bits. bitSizeError changes the size in
// bits, with a CRC that stays right.
Bytes classesSection(const BitWriter& classData, const BitWriter& strings, bool highSize,
                     std::int32_t bitSizeError = 0, std::int32_t high = 0) {
    BitWriter content;
    content.writeBS(501);
    content.writeRC(0);
    content.writeRC(0);
    content.writeB(true);
    appendBits(content, classData);
    appendStrings(content, strings);
    BitWriter body;
    body.writeRL(static_cast<std::int32_t>(content.position()) + 32 + bitSizeError);
    appendBits(body, content);
    pad(body);

    BitWriter sized;
    sized.writeRL(static_cast<std::int32_t>(body.bytes().size()));
    if (highSize) {
        sized.writeRL(high);
    }
    appendBits(sized, body);
    BitWriter section;
    section.writeSN(kStart);
    appendBits(section, sized);
    section.writeRS(static_cast<std::int16_t>(crc16(sized.bytes(), kSeed)));
    section.writeSN(kEnd);
    section.writeRL(0);
    section.writeRL(0);
    return {section.bytes().begin(), section.bytes().end()};
}

const std::vector<DwgClass>& twoClasses() {
    static const std::vector<DwgClass> kClasses{
        {.number = 500,
         .dxfName = "ACDBDICTIONARYWDFLT",
         .cppName = "AcDbDictionaryWithDefault",
         .application = "ObjectDBX Classes",
         .proxyFlags = 0,
         .wasProxy = false,
         .isEntity = false,
         .instanceCount = 1,
         .dwgVersion = 22,
         .maintenanceVersion = 42},
        {.number = 501,
         .dxfName = "PROVA",
         .cppName = "AcDbProva",
         .application = "Prova \xC3\xA8 \xF0\x9F\x98\x80",
         .proxyFlags = 0x8481,
         .wasProxy = true,
         .isEntity = true,
         .instanceCount = 1234567890,
         .dwgVersion = 33,
         .maintenanceVersion = 0},
    };
    return kClasses;
}

Bytes twoClassesSection(bool highSize, std::int32_t bitSizeError = 0, std::int32_t high = 0) {
    BitWriter data;
    BitWriter strings;
    writeClass(data, strings, twoClasses()[0],
               {u"ObjectDBX Classes", u"AcDbDictionaryWithDefault", u"ACDBDICTIONARYWDFLT"});
    writeClass(data, strings, twoClasses()[1],
               {u"Prova \u00E8 \U0001F600", u"AcDbProva", u"PROVA"});
    return classesSection(data, strings, highSize, bitSizeError, high);
}

TEST(DwgClasses, ReadsTheClassesInTheirOrder) {
    // The size has its high half in 2018, and before it only after the
    // maintenance version 3.
    const std::array<std::tuple<std::string_view, std::uint8_t, bool>, 5> cases{{
        {"AC1024", std::uint8_t{3}, false},
        {"AC1024", std::uint8_t{4}, true},
        {"AC1027", std::uint8_t{0}, false},
        {"AC1027", std::uint8_t{125}, true},
        {"AC1032", std::uint8_t{0}, true},
    }};
    for (const auto& [version, maintenance, highSize] : cases) {
        SCOPED_TRACE(std::string{version} + " " + std::to_string(maintenance));
        const auto classes = readClasses(twoClassesSection(highSize), version, maintenance);
        ASSERT_TRUE(classes.ok()) << classes.error().message;
        EXPECT_EQ(classes.value(), twoClasses());
        // The other form of the size does not fit.
        expectDamaged(readClasses(twoClassesSection(!highSize), version, maintenance),
                      kDamagedClasses);
    }
}

TEST(DwgClasses, ReadsASectionWithoutClasses) {
    const auto classes = readClasses(classesSection({}, {}, true), "AC1032", 0);
    ASSERT_TRUE(classes.ok()) << classes.error().message;
    EXPECT_TRUE(classes.value().empty());
    EXPECT_TRUE(classGroups(classes.value()).empty());
}

TEST(DwgClasses, GivesTheGroupsOfTheDxfSection) {
    // The first class is the one of dwg-vuoto-2018.dxf, written by AutoCAD.
    EXPECT_EQ(classGroups(twoClasses()), (RawGroups{
                                             {0, "CLASS"},
                                             {1, "ACDBDICTIONARYWDFLT"},
                                             {2, "AcDbDictionaryWithDefault"},
                                             {3, "ObjectDBX Classes"},
                                             {90, "        0"},
                                             {91, "        1"},
                                             {280, "     0"},
                                             {281, "     0"},
                                             {0, "CLASS"},
                                             {1, "PROVA"},
                                             {2, "AcDbProva"},
                                             {3, "Prova \xC3\xA8 \xF0\x9F\x98\x80"},
                                             {90, "    33921"},
                                             {91, "1234567890"},
                                             {280, "     1"},
                                             {281, "     1"},
                                         }));
}

TEST(DwgClasses, KeepsEveryTextOnOneLineOfTheDxf) {
    BitWriter data;
    BitWriter strings;
    // A lone surrogate, in the C++ name, is not a character.
    writeClass(data, strings, twoClasses()[0], {u"a\r\nb^", std::u16string{0xD800, u'x'}, u"N"});
    const auto classes = readClasses(classesSection(data, strings, true), "AC1032", 0);
    ASSERT_TRUE(classes.ok()) << classes.error().message;
    ASSERT_EQ(classes.value().size(), 1U);
    EXPECT_EQ(classes.value()[0].application, "a\r\nb^");
    const auto groups = classGroups(classes.value());
    EXPECT_EQ(groups[2].value, "\xEF\xBF\xBDx");
    EXPECT_EQ(groups[3].value, "a^M^Jb^ ");
}

TEST(DwgClasses, RefusesADamagedSection) {
    const Bytes good = twoClassesSection(true);
    ASSERT_TRUE(readClasses(good, "AC1032", 0).ok());
    // The 8 bytes after the end sentinel mean nothing; every other byte is
    // under a sentinel or the CRC.
    const std::size_t checked = good.size() - 8;
    for (std::size_t at = 0; at < checked; ++at) {
        SCOPED_TRACE(at);
        Bytes changed = good;
        changed[at] ^= 0x10U;
        expectDamaged(readClasses(changed, "AC1032", 0), kDamagedClasses);
        expectDamaged(readClasses(std::span{good}.first(at), "AC1032", 0), kDamagedClasses);
    }
    // A right CRC over wrong sizes.
    for (const std::int32_t error : {-100000, -1, 1, 8, 100000}) {
        SCOPED_TRACE(error);
        expectDamaged(readClasses(twoClassesSection(true, error), "AC1032", 0), kDamagedClasses);
    }
    expectDamaged(readClasses(twoClassesSection(true, 0, 1), "AC1032", 0), kDamagedClasses);
}

TEST(DwgClasses, RefusesANumberGivenTwiceOrOfAFixedType) {
    for (const std::uint16_t number : {std::uint16_t{500}, std::uint16_t{499}}) {
        SCOPED_TRACE(number);
        BitWriter data;
        BitWriter strings;
        DwgClass second = twoClasses()[1];
        second.number = number;
        writeClass(data, strings, twoClasses()[0], {u"A", u"B", u"C"});
        writeClass(data, strings, second, {u"A", u"B", u"D"});
        expectDamaged(readClasses(classesSection(data, strings, true), "AC1032", 0),
                      kDamagedClasses);
    }
}

// --- Handle map ---------------------------------------------------------------

struct Offsets {
    std::uint64_t handle;
    std::int64_t position;
};

Bytes mapBlock(const std::vector<Offsets>& offsets) {
    BitWriter entries;
    for (const auto& [handle, position] : offsets) {
        entries.writeUMC(handle);
        entries.writeMC(position);
    }
    const std::size_t size = entries.bytes().size() + 2;
    Bytes block{static_cast<std::uint8_t>(size >> 8U), static_cast<std::uint8_t>(size)};
    append(block, entries.bytes());
    const std::uint16_t crc = crc16(block, kSeed);
    block.push_back(static_cast<std::uint8_t>(crc >> 8U));
    block.push_back(static_cast<std::uint8_t>(crc));
    return block;
}

Bytes mapSection(const std::vector<std::vector<Offsets>>& blocks) {
    Bytes section;
    for (const auto& block : blocks) {
        append(section, mapBlock(block));
    }
    append(section, mapBlock({}));
    return section;
}

TEST(DwgHandleMap, ReadsTheBlocksInHandleOrder) {
    // The second block starts again from 0 and comes before the first one in
    // handle order; positions can go back.
    const Bytes section = mapSection({{{0x20, 500}, {1, -496}, {0x10000, 900}}, {{1, 200}}});
    const auto map = readHandleMap(section, 1000);
    ASSERT_TRUE(map.ok()) << map.error().message;
    EXPECT_EQ(map.value(),
              (std::vector<HandleMapEntry>{{1, 200}, {0x20, 500}, {0x21, 4}, {0x10021, 904}}));

    const auto empty = readHandleMap(mapSection({}), 0);
    ASSERT_TRUE(empty.ok()) << empty.error().message;
    EXPECT_TRUE(empty.value().empty());
}

TEST(DwgHandleMap, HasTheBytesOfTheFormat) {
    // DwgHandleWriter.cs: size and CRC big-endian, the size without the CRC,
    // which begins from the size.
    const Bytes section = mapSection({{{1, 4}}});
    EXPECT_EQ(Bytes(section.begin(), section.begin() + 4), (Bytes{0x00, 0x04, 0x01, 0x04}));
    EXPECT_EQ(Bytes(section.begin() + 6, section.begin() + 8), (Bytes{0x00, 0x02}));
    EXPECT_EQ((section[4] << 8U) | section[5], crc16(Bytes{0x00, 0x04, 0x01, 0x04}, kSeed));
}

TEST(DwgHandleMap, RefusesADamagedMap) {
    const Bytes good = mapSection({{{1, 4}, {1, 10}}, {{9, 40}}});
    ASSERT_TRUE(readHandleMap(good, 100).ok());
    for (std::size_t at = 0; at < good.size(); ++at) {
        SCOPED_TRACE(at);
        Bytes changed = good;
        changed[at] ^= 0x01U;
        expectDamaged(readHandleMap(changed, 100), kDamagedMap);
        expectDamaged(readHandleMap(std::span{good}.first(at), 100), kDamagedMap);
    }
}

TEST(DwgHandleMap, RefusesRepeatedHandlesAndPositionsOutside) {
    // Twice in a block, in two blocks, and the handle 0.
    expectDamaged(readHandleMap(mapSection({{{5, 4}, {0, 10}}}), 100), kDamagedMap);
    expectDamaged(readHandleMap(mapSection({{{5, 4}}, {{5, 14}}}), 100), kDamagedMap);
    expectDamaged(readHandleMap(mapSection({{{0, 4}}}), 100), kDamagedMap);
    // The last byte of the section is a position, the one after is not.
    EXPECT_TRUE(readHandleMap(mapSection({{{1, 99}}}), 100).ok());
    expectDamaged(readHandleMap(mapSection({{{1, 100}}}), 100), kDamagedMap);
    expectDamaged(readHandleMap(mapSection({{{1, 4}, {1, -5}}}), 100), kDamagedMap);
    expectDamaged(readHandleMap(mapSection({{{1, INT64_MIN}}}), 100), kDamagedMap);
}

TEST(DwgHandleMap, RefusesAnEntryCutByTheEndOfItsBlock) {
    Bytes block{0x00, 0x03, 0x01};  // a handle without its position
    const std::uint16_t crc = crc16(block, kSeed);
    block.push_back(static_cast<std::uint8_t>(crc >> 8U));
    block.push_back(static_cast<std::uint8_t>(crc));
    append(block, mapBlock({}));
    expectDamaged(readHandleMap(block, 100), kDamagedMap);
}

// --- Objects ------------------------------------------------------------------

struct ObjectParts {
    BitWriter data;  // the type first
    BitWriter strings;
    BitWriter handles;
};

ObjectParts sampleParts(std::uint16_t type) {
    ObjectParts parts;
    parts.data.writeOT(type);
    parts.data.writeH({0, 0x2F});
    parts.data.writeBD(2.5);
    parts.strings.writeTV(u"prova");
    parts.handles.writeH({5, 0x1234});
    return parts;
}

// The frame around the bits. handleBitsError changes the size of the handles,
// with a CRC that stays right.
Bytes storedObject(const ObjectParts& parts, std::uint64_t handleBitsError = 0) {
    BitWriter object;
    appendBits(object, parts.data);
    appendStrings(object, parts.strings);
    const std::size_t dataBits = object.position();
    appendBits(object, parts.handles);
    pad(object);
    BitWriter frame;
    frame.writeMS(static_cast<std::uint32_t>(object.bytes().size()));
    frame.writeUMC(object.position() - dataBits + handleBitsError);
    appendBits(frame, object);
    const std::uint16_t crc = crc16(frame.bytes(), kSeed);
    frame.writeRS(static_cast<std::int16_t>(crc));
    return {frame.bytes().begin(), frame.bytes().end()};
}

TEST(DwgObjects, ReadsTheThreeStreamsOfAnObject) {
    const ObjectParts parts = sampleParts(0x13);
    const Bytes bytes = storedObject(parts);
    const auto result = readObjectStreams(bytes, 0x2F);
    ASSERT_TRUE(result.ok()) << result.error().message;
    auto streams = result.value();
    EXPECT_EQ(streams.type, 0x13);
    // Data and strings, the size of the strings and the flag.
    EXPECT_EQ(streams.dataBits, parts.data.position() + parts.strings.position() + 17);
    EXPECT_EQ(streams.data.readH().value().value, 0x2FU);
    EXPECT_EQ(streams.data.readBD().value(), 2.5);
    EXPECT_EQ(streams.data.remaining(), 0U);
    EXPECT_EQ(streams.strings.readTV().value(), u"prova");
    EXPECT_EQ(streams.strings.remaining(), 0U);
    EXPECT_EQ(streams.handles.readH().value(), (tg::io::dwg::HandleReference{5, 0x1234}));
    EXPECT_EQ(streams.handles.remaining(), 0U);  // without the padding
}

TEST(DwgObjects, GivesTheBitsThatRecodeObjectCompares) {
    // 1 to 8 more bits of data, so that the padding has every length.
    for (int extra = 1; extra <= 8; ++extra) {
        SCOPED_TRACE(extra);
        ObjectParts parts = sampleParts(0x13);
        for (int index = 0; index < extra; ++index) {
            parts.data.writeB(true);
        }
        const Bytes bytes = storedObject(parts);
        const auto streams = readObjectStreams(bytes, 0x2F);
        ASSERT_TRUE(streams.ok()) << streams.error().message;
        // The data begin after the type, as in the descriptions.
        BitWriter data;
        BitReader reader{parts.data.bytes(), 0, parts.data.position()};
        ASSERT_TRUE(reader.readOT().ok());
        while (reader.remaining() > 0) {
            data.writeB(reader.readB().value());
        }
        EXPECT_EQ(firstDifference(streams.value().bits, data, parts.strings, parts.handles),
                  std::nullopt);
        EXPECT_EQ(firstDifference(streams.value().bits, data, parts.strings, {}),
                  (tg::io::dwg::BitDifference{tg::io::dwg::Stream::Handles, 0}));
    }
}

TEST(DwgObjects, ReadsAnObjectWithoutStringsOrHandles) {
    ObjectParts parts;
    parts.data.writeOT(0x2A);
    parts.data.writeBL(7);
    const Bytes bytes = storedObject(parts);
    const auto result = readObjectStreams(bytes, 1);
    ASSERT_TRUE(result.ok()) << result.error().message;
    auto streams = result.value();
    EXPECT_EQ(streams.strings.remaining(), 0U);
    EXPECT_EQ(streams.data.readBL().value(), 7);
    EXPECT_EQ(streams.data.remaining(), 0U);
}

TEST(DwgObjects, ReadsStringsAndSizesOfTwoWords) {
    // 70000 bits of strings need the second word of their size.
    const std::u16string longText(70000 / 16, u'x');
    ObjectParts parts;
    parts.data.writeOT(0x01);
    parts.strings.writeTV(longText);
    // And more than 32767 bytes the second word of the size of the object.
    for (int index = 0; index < 5000; ++index) {
        parts.handles.writeRD(1.0);
    }
    const Bytes bytes = storedObject(parts);
    const auto result = readObjectStreams(bytes, 1);
    ASSERT_TRUE(result.ok()) << result.error().message;
    auto streams = result.value();
    EXPECT_EQ(streams.data.remaining(), 0U);
    EXPECT_EQ(streams.strings.readTV().value(), longText);
    EXPECT_EQ(streams.strings.remaining(), 0U);
    EXPECT_EQ(streams.handles.remaining(), 5000U * 64U);
}

TEST(DwgObjects, SplitStringsStaysInsideItsBits) {
    EXPECT_FALSE(splitStrings(Bytes{0xFF}, 3, 3).has_value());
    // The flag without room for the size, then with a size too large.
    EXPECT_FALSE(splitStrings(Bytes{0xFF, 0xFF}, 0, 16).has_value());
    EXPECT_FALSE(splitStrings(Bytes{0xFF, 0xFF, 0xFF, 0xFF}, 0, 32).has_value());
    BitWriter writer;
    writer.write3B(0);
    writer.writeRS(4);
    writer.writeB(true);
    EXPECT_FALSE(splitStrings(writer.bytes(), 0, writer.position()).has_value());
}

TEST(DwgObjects, RefusesADamagedFrame) {
    const char* const message = "damaged DWG file: object 1A2F is damaged";
    const Bytes good = storedObject(sampleParts(0x13));
    ASSERT_TRUE(readObjectStreams(good, 0x1A2F).ok());
    for (std::size_t at = 0; at < good.size(); ++at) {
        SCOPED_TRACE(at);
        Bytes changed = good;
        changed[at] ^= 0x04U;
        expectDamaged(readObjectStreams(changed, 0x1A2F), message);
        expectDamaged(readObjectStreams(std::span{good}.first(at), 0x1A2F), message);
    }
    // A byte after the CRC is not of the object.
    Bytes longer = good;
    longer.push_back(0);
    expectDamaged(readObjectStreams(longer, 0x1A2F), message);
    // A right CRC over a size of the handles larger than the object.
    expectDamaged(readObjectStreams(storedObject(sampleParts(0x13), 100000), 0x1A2F), message);
    // An object with no bits at all: size and handles 0.
    Bytes empty{0x00, 0x00, 0x00};
    const std::uint16_t crc = crc16(empty, kSeed);
    empty.push_back(static_cast<std::uint8_t>(crc));
    empty.push_back(static_cast<std::uint8_t>(crc >> 8U));
    expectDamaged(readObjectStreams(empty, 0x1A2F), message);
}

TEST(DwgObjects, KeepsEveryObjectOfTheMap) {
    // A fixed type, one of a class, one that has neither, in the file in
    // another order than the handles.
    const Bytes line = storedObject(sampleParts(0x13));
    const Bytes ofClass = storedObject(sampleParts(501));
    const Bytes unknown = storedObject(sampleParts(777));
    Bytes section{0x0D, 0xF0, 0xAD, 0x0B};  // AutoCAD begins the section so
    std::vector<HandleMapEntry> map(3);
    map[2] = {0x30, section.size()};
    append(section, unknown);
    map[0] = {0x10, section.size()};
    append(section, line);
    map[1] = {0x20, section.size()};
    append(section, ofClass);

    const auto objects = readObjects(section, map, twoClasses());
    ASSERT_TRUE(objects.ok()) << objects.error().message;
    const std::uint64_t dataBits = readObjectStreams(line, 0x10).value().dataBits;
    // The type 0x13 has 8 bits; 501 and 777 have 8 and 16.
    EXPECT_EQ(objects.value().objects, (std::vector<StoredObject>{
                                           {0x10, 0x13, line, dataBits},
                                           {0x20, 501, ofClass, dataBits},
                                           {0x30, 777, unknown, dataBits + 8},
                                       }));
    EXPECT_EQ(objects.value().dxfNames, (std::map<std::uint16_t, std::string>{
                                            {0x13, "LINE"},
                                            {501, "PROVA"},
                                            {777, "UNKNOWN_777"},
                                        }));
    // Read again from the bytes kept.
    for (const StoredObject& object : objects.value().objects) {
        SCOPED_TRACE(object.handle);
        const auto streams = readObjectStreams(object.bytes, object.handle);
        ASSERT_TRUE(streams.ok()) << streams.error().message;
        EXPECT_EQ(streams.value().type, object.type);
        EXPECT_EQ(streams.value().dataBits, object.dataBits);
    }
}

TEST(DwgObjects, KeepsTheNameOfAClassOnce) {
    // A long name and many small objects must not multiply the memory.
    DwgClass longName = twoClasses()[1];
    longName.dxfName = std::string(100000, 'N');
    const Bytes ofClass = storedObject(sampleParts(longName.number));
    constexpr std::size_t kCount = 1000;
    Bytes section;
    std::vector<HandleMapEntry> map;
    for (std::size_t index = 0; index < kCount; ++index) {
        map.push_back({index + 1, section.size()});
        append(section, ofClass);
    }
    const auto objects = readObjects(section, map, std::span{&longName, 1});
    ASSERT_TRUE(objects.ok()) << objects.error().message;
    EXPECT_EQ(objects.value().objects.size(), kCount);
    EXPECT_EQ(objects.value().dxfNames,
              (std::map<std::uint16_t, std::string>{{longName.number, longName.dxfName}}));
}

TEST(DwgObjects, SaysWhichObjectIsDamaged) {
    const Bytes line = storedObject(sampleParts(0x13));
    Bytes section = line;
    append(section, line);
    section.back() ^= 0x01U;
    const std::vector<HandleMapEntry> map{{0x10, 0}, {0xABC, line.size()}};
    expectDamaged(readObjects(section, map, {}), "damaged DWG file: object ABC is damaged");
}

TEST(DwgObjects, RefusesObjectsOverEachOtherOrOutside) {
    // Many handles on the same bytes must not multiply the memory.
    const Bytes line = storedObject(sampleParts(0x13));
    const std::vector<HandleMapEntry> twice{{0x10, 0}, {0x11, 0}};
    expectDamaged(readObjects(line, twice, {}), kDamagedMap);
    const std::vector<HandleMapEntry> outside{{0x10, line.size()}};
    expectDamaged(readObjects(line, outside, {}), kDamagedMap);

    // Also when the section has room for both.
    Bytes section = line;
    append(section, line);
    expectDamaged(readObjects(section, twice, {}), kDamagedMap);
    const std::vector<HandleMapEntry> each{{0x10, line.size()}, {0x11, 0}};
    EXPECT_TRUE(readObjects(section, each, {}).ok());
}

TEST(DwgObjects, RefusesMoreEntriesThanObjectsThatFit) {
    // The smallest object: only its type.
    ObjectParts parts;
    parts.data.writeOT(0x13);
    const Bytes smallest = storedObject(parts);
    ASSERT_EQ(smallest.size(), 7U);
    Bytes section;
    std::vector<HandleMapEntry> map;
    for (std::uint64_t handle = 1; handle <= 3; ++handle) {
        map.push_back({handle, section.size()});
        append(section, smallest);
    }
    const auto objects = readObjects(section, map, {});
    ASSERT_TRUE(objects.ok()) << objects.error().message;
    EXPECT_EQ(objects.value().objects.size(), 3U);

    // One entry more is refused before reading any object: the map is the
    // damaged one even when the first object is damaged too.
    section.front() ^= 0x01U;
    expectDamaged(readObjects(section, map, {}), "damaged DWG file: object 1 is damaged");
    map.push_back({4, 0});
    expectDamaged(readObjects(section, map, {}), kDamagedMap);

    // A map without entries needs no section.
    EXPECT_TRUE(readObjects({}, {}, {}).ok());
}

TEST(DwgObjects, RefusesAnObjectInsideAnother) {
    // Two whole frames, the second one in the data of the first.
    const Bytes line = storedObject(sampleParts(0x13));
    ObjectParts outer;
    outer.data.writeOT(0x2A);
    pad(outer.data);
    for (const std::uint8_t byte : line) {
        outer.data.writeRC(byte);
    }
    Bytes section = storedObject(outer);
    const auto inside = std::ranges::search(section, line);
    ASSERT_FALSE(inside.empty());
    const auto at = static_cast<std::uint64_t>(inside.begin() - section.begin());
    append(section, line);  // room for both

    // Each one alone is right; together, in both orders of the handles, no.
    const std::vector<HandleMapEntry> outerAlone{{0x10, 0}};
    EXPECT_TRUE(readObjects(section, outerAlone, {}).ok());
    const std::vector<HandleMapEntry> innerAlone{{0x10, at}};
    EXPECT_TRUE(readObjects(section, innerAlone, {}).ok());
    const std::vector<HandleMapEntry> outerFirst{{0x10, 0}, {0x11, at}};
    expectDamaged(readObjects(section, outerFirst, {}), kDamagedMap);
    const std::vector<HandleMapEntry> innerFirst{{0x10, at}, {0x11, 0}};
    expectDamaged(readObjects(section, innerFirst, {}), kDamagedMap);
}

// --- Fixed types ----------------------------------------------------------------

TEST(DwgFixedTypes, HaveTheirDxfName) {
    // The fixed types of docs/adr/0062, point 11, by their number.
    const std::vector<std::pair<int, std::string_view>> names{
        {1, "TEXT"},
        {2, "ATTRIB"},
        {3, "ATTDEF"},
        {4, "BLOCK"},
        {5, "ENDBLK"},
        {6, "SEQEND"},
        {7, "INSERT"},
        {8, "INSERT"},
        {10, "VERTEX"},
        {11, "VERTEX"},
        {12, "VERTEX"},
        {13, "VERTEX"},
        {14, "VERTEX"},
        {15, "POLYLINE"},
        {16, "POLYLINE"},
        {17, "ARC"},
        {18, "CIRCLE"},
        {19, "LINE"},
        {20, "DIMENSION"},
        {21, "DIMENSION"},
        {22, "DIMENSION"},
        {23, "DIMENSION"},
        {24, "DIMENSION"},
        {25, "DIMENSION"},
        {26, "DIMENSION"},
        {27, "POINT"},
        {28, "3DFACE"},
        {29, "POLYLINE"},
        {30, "POLYLINE"},
        {31, "SOLID"},
        {34, "VIEWPORT"},
        {35, "ELLIPSE"},
        {36, "SPLINE"},
        {40, "RAY"},
        {41, "XLINE"},
        {42, "DICTIONARY"},
        {44, "MTEXT"},
        {45, "LEADER"},
        {47, "MLINE"},
        {48, "TABLE"},
        {49, "BLOCK_RECORD"},
        {50, "TABLE"},
        {51, "LAYER"},
        {52, "TABLE"},
        {53, "STYLE"},
        {56, "TABLE"},
        {57, "LTYPE"},
        {60, "TABLE"},
        {62, "TABLE"},
        {63, "UCS"},
        {64, "TABLE"},
        {65, "VPORT"},
        {66, "TABLE"},
        {67, "APPID"},
        {68, "TABLE"},
        {69, "DIMSTYLE"},
        {72, "GROUP"},
        {73, "MLINESTYLE"},
        {77, "LWPOLYLINE"},
        {78, "HATCH"},
        {79, "XRECORD"},
        {80, "ACDBPLACEHOLDER"},
        {82, "LAYOUT"},
        // Kept only as bits.
        {37, "REGION"},
        {38, "3DSOLID"},
        {61, "VIEW"},
        {498, "ACAD_PROXY_ENTITY"},
        {499, "ACAD_PROXY_OBJECT"},
    };
    for (const auto& [number, name] : names) {
        SCOPED_TRACE(number);
        EXPECT_EQ(fixedTypeName(static_cast<std::uint16_t>(number)), name);
    }
}

TEST(DwgFixedTypes, LeaveTheOtherNumbersOut) {
    int count = 0;
    for (std::uint32_t number = 0; number <= 0xFFFFU; ++number) {
        count += fixedTypeName(static_cast<std::uint16_t>(number)).has_value() ? 1 : 0;
    }
    // 1 to 82 without 9, 54, 55, 58 and 59, and the two proxies.
    EXPECT_EQ(count, 82 - 5 + 2);
    for (const int number : {0, 9, 54, 55, 58, 59, 83, 497, 500}) {
        SCOPED_TRACE(number);
        EXPECT_EQ(fixedTypeName(static_cast<std::uint16_t>(number)), std::nullopt);
    }
    EXPECT_EQ(fixedTypeName(static_cast<std::uint16_t>(FixedType::Layout)), "LAYOUT");
}

}  // namespace
