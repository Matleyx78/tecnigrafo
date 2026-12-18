// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Wire examples from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/
// (Copyright (c) 2021 Albert Domenech, MIT; see io/src/dwg/LICENSE.ACadSharp)
// and LibreDWG 0.15 (a8f182c), src/bits.c.

#include "dwg/dwg_bits.hpp"

#include "dwg/dwg_crc.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace {

using tg::io::dwg::BitReader;
using tg::io::dwg::BitWriter;
using tg::io::dwg::CmColor;
using tg::io::dwg::EnColor;
using tg::io::dwg::HandleReference;
using tg::io::dwg::Point2;
using tg::io::dwg::Point3;
using tg::io::dwg::Sentinel;

struct WirePart {
    std::uint8_t value;
    unsigned width{8};
};

struct Wire {
    std::vector<std::uint8_t> bytes;
    std::size_t size{};
};

void appendPart(Wire& wire, WirePart part) {
    for (auto bit = part.width; bit > 0; --bit) {
        if (wire.size % 8 == 0) {
            wire.bytes.push_back(0);
        }
        const auto digit = (static_cast<unsigned>(part.value) >> (bit - 1)) & 1u;
        wire.bytes.back() |= static_cast<std::uint8_t>(digit << (7 - wire.size % 8));
        ++wire.size;
    }
}

template <typename T>
void expectDamaged(const tg::io::Result<T>& result) {
    ASSERT_FALSE(result.ok());
    EXPECT_EQ(result.error().kind, tg::io::Error::Kind::Malformed);
    EXPECT_TRUE(result.error().message.starts_with("damaged DWG file: ")) << result.error().message;
}

template <typename T, typename Write, typename Read>
void expectWire(const T& value, Write write, Read read, std::initializer_list<WirePart> parts) {
    for (const unsigned offset : {0u, 3u}) {
        SCOPED_TRACE(offset);
        Wire wire;
        appendPart(wire, {5, offset});
        for (const auto part : parts) {
            appendPart(wire, part);
        }
        BitWriter writer;
        if (offset != 0) {
            writer.write3B(5);
        }
        std::invoke(write, writer, value);
        EXPECT_EQ(writer.position(), wire.size);
        EXPECT_TRUE(std::ranges::equal(writer.bytes(), wire.bytes));

        BitReader reader(wire.bytes, offset, wire.size);
        const auto result = std::invoke(read, reader);
        ASSERT_TRUE(result.ok()) << result.error().message;
        EXPECT_EQ(result.value(), value);
        EXPECT_EQ(reader.position(), wire.size);

        for (auto limit = static_cast<std::size_t>(offset); limit < wire.size; ++limit) {
            SCOPED_TRACE(limit);
            BitReader truncated(wire.bytes, offset, limit);
            expectDamaged(std::invoke(read, truncated));
            EXPECT_LE(truncated.position(), limit);
        }
    }
}

template <typename T, typename Write, typename Read>
void expectRoundTrips(std::initializer_list<T> values, Write write, Read read) {
    BitWriter writer;
    writer.writeB(true);
    for (const auto& value : values) {
        (writer.*write)(value);
    }
    BitReader reader(writer.bytes(), 1, writer.position());
    for (const auto& value : values) {
        const auto result = (reader.*read)();
        ASSERT_TRUE(result.ok()) << result.error().message;
        EXPECT_EQ(result.value(), value);
    }
    EXPECT_EQ(reader.remaining(), 0u);
}

TEST(DwgBits, BitAndRawFields) {
    // LibreDWG bits.c: bit_read_B, BB, RC, RS, RL, RD. A byte is read MSB first,
    // while multi-byte raw fields store their least significant byte first.
    // ACadSharp DwgStreamReaderBase.read3bits: BLL's three-bit length is binary.
    expectWire(true, &BitWriter::writeB, &BitReader::readB, {{1, 1}});
    expectWire(std::uint8_t{2}, &BitWriter::writeBB, &BitReader::readBB, {{2, 2}});
    expectWire(std::uint8_t{5}, &BitWriter::write3B, &BitReader::read3B, {{5, 3}});
    expectWire(std::uint8_t{0x96}, &BitWriter::writeRC, &BitReader::readRC, {{0x96}});
    expectWire(std::int16_t{0x1234}, &BitWriter::writeRS, &BitReader::readRS, {{0x34}, {0x12}});
    expectWire(std::int32_t{0x12345678}, &BitWriter::writeRL, &BitReader::readRL,
               {{0x78}, {0x56}, {0x34}, {0x12}});
    expectWire(-1.0, &BitWriter::writeRD, &BitReader::readRD,
               {{0}, {0}, {0}, {0}, {0}, {0}, {0xf0}, {0xbf}});

    expectRoundTrips<bool>({false, true}, &BitWriter::writeB, &BitReader::readB);
    expectRoundTrips<std::uint8_t>({0, 3}, &BitWriter::writeBB, &BitReader::readBB);
    expectRoundTrips<std::uint8_t>({0, 7}, &BitWriter::write3B, &BitReader::read3B);
    expectRoundTrips<std::uint8_t>({0, 255}, &BitWriter::writeRC, &BitReader::readRC);
    expectRoundTrips<std::int16_t>({0, -1, INT16_MIN, INT16_MAX}, &BitWriter::writeRS,
                                   &BitReader::readRS);
    expectRoundTrips<std::int32_t>({0, -1, INT32_MIN, INT32_MAX}, &BitWriter::writeRL,
                                   &BitReader::readRL);
    expectRoundTrips<double>({0, -1, std::numeric_limits<double>::max()}, &BitWriter::writeRD,
                             &BitReader::readRD);
}

TEST(DwgBits, CompressedScalars) {
    // ACadSharp DwgStreamReaderBase.ReadBitShort/Long/LongLong/Double.
    expectWire(std::int16_t{256}, &BitWriter::writeBS, &BitReader::readBS, {{3, 2}});
    expectWire(std::int32_t{255}, &BitWriter::writeBL, &BitReader::readBL, {{1, 2}, {0xff}});
    expectWire(std::uint64_t{0x100}, &BitWriter::writeBLL, &BitReader::readBLL, {{2, 3}, {0}, {1}});
    expectWire(1.0, &BitWriter::writeBD, &BitReader::readBD, {{1, 2}});
    expectWire(-1.0, &BitWriter::writeBD, &BitReader::readBD,
               {{0, 2}, {0}, {0}, {0}, {0}, {0}, {0}, {0xf0}, {0xbf}});

    expectRoundTrips<std::int16_t>({0, 1, 255, 256, 257, -1, INT16_MIN, INT16_MAX},
                                   &BitWriter::writeBS, &BitReader::readBS);
    expectRoundTrips<std::int32_t>({0, 1, 255, 256, -1, INT32_MIN, INT32_MAX}, &BitWriter::writeBL,
                                   &BitReader::readBL);
    expectRoundTrips<std::uint64_t>({0, 1, 255, 256, 0x00ffffffffffffffULL}, &BitWriter::writeBLL,
                                    &BitReader::readBLL);
    expectRoundTrips<double>(
        {0, 1, -1, std::numeric_limits<double>::denorm_min(), std::numeric_limits<double>::max()},
        &BitWriter::writeBD, &BitReader::readBD);
    const std::array<std::uint8_t, 1> reserved{0xc0};
    BitReader longReader(reserved);
    expectDamaged(longReader.readBL());
    BitReader doubleReader(reserved);
    expectDamaged(doubleReader.readBD());
}

TEST(DwgBits, RawAndCompressedCoordinates) {
    // ACadSharp DwgStream{Reader,Writer}Base: 2RD and 3RD concatenate raw
    // doubles, 2BD and 3BD concatenate the corresponding bit doubles.
    expectWire(Point2{0, 1}, &BitWriter::write2RD, &BitReader::read2RD,
               {
                   {0},
                   {0},
                   {0},
                   {0},
                   {0},
                   {0},
                   {0},
                   {0},  // 0
                   {0},
                   {0},
                   {0},
                   {0},
                   {0},
                   {0},
                   {0xf0},
                   {0x3f},  // 1
               });
    expectWire(Point3{0, 1, -1}, &BitWriter::write3RD, &BitReader::read3RD,
               {
                   {0}, {0}, {0}, {0}, {0}, {0}, {0},    {0},     // 0
                   {0}, {0}, {0}, {0}, {0}, {0}, {0xf0}, {0x3f},  // 1
                   {0}, {0}, {0}, {0}, {0}, {0}, {0xf0}, {0xbf},  // -1
               });
    expectWire(Point2{0, 1}, &BitWriter::write2BD, &BitReader::read2BD, {{2, 2}, {1, 2}});
    expectWire(Point3{0, 1, 0}, &BitWriter::write3BD, &BitReader::read3BD,
               {{2, 2}, {1, 2}, {2, 2}});
    const auto maximum = std::numeric_limits<double>::max();
    expectRoundTrips<Point2>({{-1, maximum}, {1, 0}}, &BitWriter::write2RD, &BitReader::read2RD);
    expectRoundTrips<Point3>({{-1, maximum, 0}, {1, 1, 0}}, &BitWriter::write3RD,
                             &BitReader::read3RD);
    expectRoundTrips<Point2>({{-1, maximum}, {1, 0}}, &BitWriter::write2BD, &BitReader::read2BD);
    expectRoundTrips<Point3>({{-1, maximum, 0}, {1, 1, 0}}, &BitWriter::write3BD,
                             &BitReader::read3BD);
}

TEST(DwgBits, ModularNumbers) {
    // ACadSharp DwgHandleWriter.signedModularShortToValue, DwgStreamReaderBase
    // ReadModularChar and ReadModularShort. -64 needs a separate sign byte.
    expectWire(std::int64_t{-64}, &BitWriter::writeMC, &BitReader::readMC, {{0xc0}, {0x40}});
    expectWire(std::uint64_t{128}, &BitWriter::writeUMC, &BitReader::readUMC, {{0x80}, {1}});
    expectWire(std::uint32_t{32768}, &BitWriter::writeMS, &BitReader::readMS,
               {{0}, {0x80}, {1}, {0}});
    expectRoundTrips<std::int64_t>(
        {0, -1, 63, 64, -63, -64, 8191, 8192, -8192, INT64_MIN, INT64_MAX}, &BitWriter::writeMC,
        &BitReader::readMC);
    expectRoundTrips<std::uint64_t>({0, 127, 128, 16383, 16384, UINT64_MAX}, &BitWriter::writeUMC,
                                    &BitReader::readUMC);
    expectRoundTrips<std::uint32_t>({0, 32767, 32768, 0x3fffffff}, &BitWriter::writeMS,
                                    &BitReader::readMS);

    std::array<std::uint8_t, 10> overflow{};
    overflow.fill(0x80);
    BitReader tooLong(overflow);
    expectDamaged(tooLong.readUMC());
    overflow.back() = 2;
    BitReader tooLarge(overflow);
    expectDamaged(tooLarge.readUMC());
    overflow.back() = 1;
    BitReader signedOverflow(overflow);
    expectDamaged(signedOverflow.readMC());
    const std::array<std::uint8_t, 4> unterminated{0, 0x80, 0, 0x80};
    BitReader shortReader(unterminated);
    expectDamaged(shortReader.readMS());
}

TEST(DwgBits, DefaultDoublePatches) {
    // ACadSharp DwgStreamReaderBase.ReadBitDoubleWithDefault: four bytes
    // replace 0–3, or six replace 4,5,0,1,2,3 in that order.
    constexpr auto kDefaultBits = std::uint64_t{0x3ff0000000000000};
    constexpr auto kDefault = std::bit_cast<double>(kDefaultBits);
    constexpr auto kLow = std::bit_cast<double>(kDefaultBits | 0x04030201);
    constexpr auto kMiddle = std::bit_cast<double>(kDefaultBits | 0x060504030201);
    const auto write = [](BitWriter& writer, double value) {
        writer.writeDD(value, kDefault);
    };
    const auto read = [](BitReader& reader) {
        return reader.readDD(kDefault);
    };
    expectWire(kDefault, write, read, {{0, 2}});
    expectWire(kLow, write, read, {{1, 2}, {1}, {2}, {3}, {4}});
    expectWire(kMiddle, write, read, {{2, 2}, {5}, {6}, {1}, {2}, {3}, {4}});
    expectWire(-1.0, write, read, {{3, 2}, {0}, {0}, {0}, {0}, {0}, {0}, {0xf0}, {0xbf}});
}

TEST(DwgBits, ThicknessAndExtrusion) {
    // ACadSharp DwgStreamReaderAC15: one means zero thickness or the +Z axis.
    expectWire(0.0, &BitWriter::writeBT, &BitReader::readBT, {{1, 1}});
    expectWire(1.0, &BitWriter::writeBT, &BitReader::readBT, {{0, 1}, {1, 2}});
    expectWire(Point3{0, 0, 1}, &BitWriter::writeBE, &BitReader::readBE, {{1, 1}});
    expectWire(Point3{0, 1, 0}, &BitWriter::writeBE, &BitReader::readBE,
               {{0, 1}, {2, 2}, {1, 2}, {2, 2}});
    expectRoundTrips<double>({0, -1, std::numeric_limits<double>::max()}, &BitWriter::writeBT,
                             &BitReader::readBT);
    expectRoundTrips<Point3>({{0, 0, 1}, {0, 0, -1}, {0, 0, 0}}, &BitWriter::writeBE,
                             &BitReader::readBE);
}

TEST(DwgBits, ObjectType) {
    // ACadSharp DwgStreamReaderAC24.ReadObjectType: selectors 00/01/10 encode
    // a byte, a byte plus 0x1F0, or a full short respectively.
    expectWire(std::uint16_t{255}, &BitWriter::writeOT, &BitReader::readOT, {{0, 2}, {0xff}});
    expectWire(std::uint16_t{0x1f0}, &BitWriter::writeOT, &BitReader::readOT, {{1, 2}, {0}});
    expectWire(std::uint16_t{0x100}, &BitWriter::writeOT, &BitReader::readOT, {{2, 2}, {0}, {1}});
    expectRoundTrips<std::uint16_t>({0, 255, 256, 0x1ef, 0x1f0, 0x2ef, 0x2f0, UINT16_MAX},
                                    &BitWriter::writeOT, &BitReader::readOT);
}

TEST(DwgBits, HandleCodesAndOffsets) {
    // ACadSharp DwgStreamReaderBase.HandleReference and DwgStreamWriterBase:
    // the code occupies the upper nibble; the payload is big-endian.
    constexpr std::uint64_t kObject = 0x1200;
    constexpr std::array kReferences{
        HandleReference{0, 0},
        HandleReference{0x5, 0x1234},
        HandleReference{0x6, kObject + 1},
        HandleReference{0x8, kObject - 1},
        HandleReference{0xa, kObject + 0x567},
        HandleReference{0xc, kObject - 0x40},
        HandleReference{0x4, UINT64_MAX},
    };
    constexpr std::array<std::uint8_t, 20> kBytes{
        0x00, 0x52, 0x12, 0x34, 0x60, 0x80, 0xa2, 0x05, 0x67, 0xc1,
        0x40, 0x48, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    };
    BitWriter writer;
    for (const auto reference : kReferences) {
        writer.writeH(reference, kObject);
    }
    EXPECT_TRUE(std::ranges::equal(writer.bytes(), kBytes));
    BitReader reader(kBytes);
    for (const auto reference : kReferences) {
        const auto result = reader.readH(kObject);
        ASSERT_TRUE(result.ok()) << result.error().message;
        EXPECT_EQ(result.value(), reference);
    }
    EXPECT_EQ(reader.remaining(), 0u);
    for (std::size_t end = 0; end < 24; ++end) {
        BitReader truncated(kBytes, 8, 8 + end);
        expectDamaged(truncated.readH(kObject));
    }

    constexpr std::array<std::uint8_t, 5> kInvalid{0x49, 0x61, 0x60, 0x80, 0xf0};
    BitReader tooLong(kInvalid, 0);
    expectDamaged(tooLong.readH(kObject));
    BitReader nonemptyImplicit(kInvalid, 8);
    expectDamaged(nonemptyImplicit.readH(kObject));
    BitReader overflow(kInvalid, 16);
    expectDamaged(overflow.readH(UINT64_MAX));
    BitReader underflow(kInvalid, 24);
    expectDamaged(underflow.readH(0));
    BitReader invalidCode(kInvalid, 32);
    expectDamaged(invalidCode.readH(kObject));
}

TEST(DwgBits, UnicodeText) {
    // ACadSharp DwgStreamWriterAC21.WriteVariableText: BS code-unit count
    // followed by UTF-16LE. U+1F600 occupies the two code units D83D and DE00.
    expectWire(std::u16string_view{u"\U0001F600"}, &BitWriter::writeTV, &BitReader::readTV,
               {{1, 2}, {2}, {0x3d}, {0xd8}, {0}, {0xde}});
    expectWire(std::u16string_view{u"A\U0001F600"}, &BitWriter::writeTU, &BitReader::readTU,
               {{1, 2}, {3}, {0x41}, {0}, {0x3d}, {0xd8}, {0}, {0xde}});
    const std::u16string longest(UINT16_MAX, u'X');
    expectRoundTrips<std::u16string_view>({u"", u"\U0001F600", std::u16string_view(u"a\0b", 3)},
                                          &BitWriter::writeTV, &BitReader::readTV);
    expectRoundTrips<std::u16string_view>({u"", u"\U0001F600", longest}, &BitWriter::writeTU,
                                          &BitReader::readTU);
    constexpr std::array<std::uint8_t, 3> kDeclaredMax{0x3f, 0xff, 0xc0};
    BitReader missingText(kDeclaredMax);
    expectDamaged(missingText.readTU());
}

TEST(DwgBits, CmColorWithNames) {
    // ACadSharp DwgStreamReaderAC18.ReadCmColor: zero BS index, BL color
    // 0xC2123456, RC flags 0x03, then color name and book name (TV).
    const CmColor named{0, 0xc2123456, 0, u"A", u"B"};
    const auto write = [](BitWriter& writer, const CmColor& value) {
        writer.writeCMC(value);
    };
    const auto read = [](BitReader& reader) {
        return reader.readCMC();
    };
    expectWire(named, write, read,
               {
                   {2, 2},
                   {0, 2},
                   {0x56},
                   {0x34},
                   {0x12},
                   {0xc2},
                   {3},
                   {1, 2},
                   {1},
                   {0x41},
                   {0},
                   {1, 2},
                   {1},
                   {0x42},
                   {0},
               });

    const CmColor indexed{0, 0xc3000007, 0, {}, {}};
    const CmColor bookOnly{0, 0xc0, 0x10, {}, u"\U0001F600"};
    BitWriter data;
    BitWriter text;
    data.writeCMC(indexed, &text);
    EXPECT_EQ(text.position(), 0u);
    data.writeCMC(bookOnly, &text);
    BitReader dataReader(data.bytes(), 0, data.position());
    BitReader textReader(text.bytes(), 0, text.position());
    for (const auto& expected : {indexed, bookOnly}) {
        const auto result = dataReader.readCMC(&textReader);
        ASSERT_TRUE(result.ok()) << result.error().message;
        EXPECT_EQ(result.value(), expected);
    }
    EXPECT_EQ(dataReader.remaining(), 0u);
    EXPECT_EQ(textReader.remaining(), 0u);
}

TEST(DwgBits, EntityColorAndTransparency) {
    // ACadSharp DwgStreamReaderAC18.ReadEnColor: 0x8000 selects a BL RGB
    // before the BL transparency selected by 0x2000. 0x4000 defers to H.
    const EnColor rgb{0xa000, 0xc2123456, 0x020000ff};
    expectWire(rgb, &BitWriter::writeENC, &BitReader::readENC,
               {{0, 2},
                {0},
                {0xa0},
                {0, 2},
                {0x56},
                {0x34},
                {0x12},
                {0xc2},
                {0, 2},
                {0xff},
                {0},
                {0},
                {0x02}});
    const EnColor book{0xe000, 0, 0x01000000};
    expectWire(book, &BitWriter::writeENC, &BitReader::readENC,
               {{0, 2}, {0}, {0xe0}, {0, 2}, {0}, {0}, {0}, {0x01}});
    expectRoundTrips<EnColor>({{}, {7, 0, 0}, rgb, book}, &BitWriter::writeENC,
                              &BitReader::readENC);
}

// ACadSharp DwgClassesReader.cs reads SN followed by RL. The opening
// AcDb:Classes sentinel below is from DwgSectionDefinition.cs.
constexpr Sentinel kClassesStart{0x8d, 0xa1, 0xc4, 0xb8, 0xc4, 0xa9, 0xf8, 0xc5,
                                 0xc0, 0xdc, 0xf4, 0x5f, 0xe7, 0xcf, 0xb6, 0x8a};

TEST(DwgBits, ClassesSentinel) {
    expectWire(kClassesStart, &BitWriter::writeSN, &BitReader::readSN,
               {{0x8d},
                {0xa1},
                {0xc4},
                {0xb8},
                {0xc4},
                {0xa9},
                {0xf8},
                {0xc5},
                {0xc0},
                {0xdc},
                {0xf4},
                {0x5f},
                {0xe7},
                {0xcf},
                {0xb6},
                {0x8a}});
    const auto shortBytes = std::span(kClassesStart).first<15>();
    BitReader truncated(shortBytes);
    expectDamaged(truncated.readSN());

    BitWriter writer;
    writer.writeSN(kClassesStart);
    writer.writeRL(0x1234);
    BitReader reader(writer.bytes());
    const auto sentinel = reader.readSN();
    ASSERT_TRUE(sentinel.ok()) << sentinel.error().message;
    EXPECT_EQ(sentinel.value(), kClassesStart);
    EXPECT_EQ(reader.position(), 128u);
    const auto size = reader.readRL();
    ASSERT_TRUE(size.ok()) << size.error().message;
    EXPECT_EQ(size.value(), 0x1234);
}

TEST(DwgBits, Crc16KnownValuesAndEmptyInput) {
    // LibreDWG 0.15 bit_calc_CRC table and the 0xC0C1 section seed used in
    // ACadSharp DwgHandleWriter.processPosition.
    constexpr std::array<std::uint8_t, 9> kDigits{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    constexpr std::uint16_t kDwgSeed = 0xc0c1;
    EXPECT_EQ(tg::io::dwg::crc16(kDigits, 0), 0xbb3d);
    EXPECT_EQ(tg::io::dwg::crc16(kDigits, kDwgSeed), 0x7e6c);
    EXPECT_EQ(tg::io::dwg::crc16({}, kDwgSeed), kDwgSeed);
    EXPECT_TRUE(tg::io::dwg::checkCrc16(kClassesStart, kDwgSeed, 0x64a5));
    auto damaged = kClassesStart;
    damaged.front() ^= 1;
    EXPECT_FALSE(tg::io::dwg::checkCrc16(damaged, kDwgSeed, 0x64a5));
}

}  // namespace
