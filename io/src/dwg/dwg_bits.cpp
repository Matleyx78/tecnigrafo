// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/
// and src/ACadSharp/IO/DWG/DwgStreamWriters/ (DwgStreamReader*, DwgStreamWriter*).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#include "dwg_bits.hpp"

#include <bit>
#include <cassert>
#include <limits>
#include <utility>

namespace tg::io::dwg {
namespace {

constexpr unsigned kByteBits = 8;
constexpr std::uint8_t kByteMax = 0xff;
constexpr std::uint8_t kRaw = 0;
constexpr std::uint8_t kByteOrOne = 1;
constexpr std::uint8_t kZero = 2;
constexpr std::uint8_t kShort256 = 3;
constexpr std::uint8_t kMoreBytes = 0x80;
constexpr std::uint8_t kModularPayload = 0x7f;
constexpr std::uint8_t kModularSign = 0x40;
constexpr unsigned kModularByteBits = 7;
constexpr unsigned kModularWordBits = 15;
constexpr std::uint16_t kMoreWords = 0x8000;
constexpr std::uint16_t kModularWordPayload = 0x7fff;
constexpr std::uint16_t kObjectTypeOffset = 0x1f0;
constexpr std::uint8_t kObjectTypeByte = 0;
constexpr std::uint8_t kObjectTypeOffsetByte = 1;
constexpr std::uint8_t kObjectTypeShort = 2;
constexpr unsigned kHandleCodeShift = 4;
constexpr std::uint8_t kHandleSizeMask = 0x0f;
constexpr std::uint8_t kLastAbsolute = 0x5;
constexpr std::uint8_t kNextHandle = 0x6;
constexpr std::uint8_t kPreviousHandle = 0x8;
constexpr std::uint8_t kAddOffset = 0xa;
constexpr std::uint8_t kSubtractOffset = 0xc;
constexpr std::uint8_t kHasColorName = 1;
constexpr std::uint8_t kHasBookName = 2;
constexpr auto kNameFlags = static_cast<std::uint8_t>(kHasColorName | kHasBookName);
constexpr unsigned kMaxBllBytes = 7;
constexpr Point3 kAxisZ{0.0, 0.0, 1.0};
constexpr auto kZeroDoubleBits = std::bit_cast<std::uint64_t>(0.0);
constexpr auto kOneDoubleBits = std::bit_cast<std::uint64_t>(1.0);
constexpr auto kAxisZBits = std::bit_cast<std::array<std::uint64_t, 3>>(kAxisZ);

constexpr unsigned byteWidth(std::uint64_t value) {
    return (static_cast<unsigned>(std::bit_width(value)) + kByteBits - 1) / kByteBits;
}

Error damaged(std::string_view detail, std::size_t position) {
    return {Error::Kind::Malformed, 0,
            "damaged DWG file: " + std::string(detail) + " at bit " + std::to_string(position)};
}

}  // namespace

BitReader::BitReader(std::span<const std::uint8_t> bytes, std::size_t position,
                     std::optional<std::size_t> end)
    : m_bytes(bytes), m_position(position), m_end(end.value_or(bytes.size() * kByteBits)) {
    assert(m_position <= m_end && m_end <= bytes.size() * kByteBits);
}

std::uint8_t BitReader::takeBits(unsigned count) {
    const auto index = m_position / kByteBits;
    const auto offset = static_cast<unsigned>(m_position % kByteBits);
    unsigned window = static_cast<unsigned>(m_bytes[index]) << kByteBits;
    if (offset + count > kByteBits) {
        window |= m_bytes[index + 1];
    }
    m_position += count;
    return static_cast<std::uint8_t>((window >> (2 * kByteBits - offset - count)) &
                                     ((1u << count) - 1));
}

Result<std::uint8_t> BitReader::readBits(unsigned count) {
    if (remaining() < count) {
        return damaged("unexpected end of bit stream", m_position);
    }
    return takeBits(count);
}

Result<std::uint64_t> BitReader::readLittleEndian(unsigned byteCount) {
    if (remaining() / kByteBits < byteCount) {
        return damaged("unexpected end of bit stream", m_position);
    }
    std::uint64_t value = 0;
    for (unsigned index = 0; index < byteCount; ++index) {
        value |= static_cast<std::uint64_t>(takeBits(kByteBits)) << (kByteBits * index);
    }
    return value;
}

Result<bool> BitReader::readB() {
    const auto bits = readBits(1);
    if (!bits.ok()) {
        return bits.error();
    }
    return bits.value() != 0;
}

Result<std::uint8_t> BitReader::readBB() {
    return readBits(2);
}

Result<std::uint8_t> BitReader::read3B() {
    return readBits(3);
}

Result<std::uint8_t> BitReader::readRC() {
    return readBits(kByteBits);
}

Result<std::int16_t> BitReader::readRS() {
    const auto bits = readLittleEndian(sizeof(std::uint16_t));
    if (!bits.ok()) {
        return bits.error();
    }
    return std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(bits.value()));
}

Result<std::int32_t> BitReader::readRL() {
    const auto bits = readLittleEndian(sizeof(std::uint32_t));
    if (!bits.ok()) {
        return bits.error();
    }
    return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(bits.value()));
}

Result<double> BitReader::readRD() {
    const auto bits = readLittleEndian(sizeof(std::uint64_t));
    if (!bits.ok()) {
        return bits.error();
    }
    return std::bit_cast<double>(bits.value());
}

Result<std::int16_t> BitReader::readBS() {
    const auto selector = readBB();
    if (!selector.ok()) {
        return selector.error();
    }
    switch (selector.value()) {
        case kRaw:
            return readRS();
        case kByteOrOne: {
            const auto value = readRC();
            if (!value.ok()) {
                return value.error();
            }
            return static_cast<std::int16_t>(value.value());
        }
        case kZero:
            return std::int16_t{0};
        default:
            return std::int16_t{256};
    }
}

Result<std::int32_t> BitReader::readBL() {
    const auto selector = readBB();
    if (!selector.ok()) {
        return selector.error();
    }
    switch (selector.value()) {
        case kRaw:
            return readRL();
        case kByteOrOne: {
            const auto value = readRC();
            if (!value.ok()) {
                return value.error();
            }
            return static_cast<std::int32_t>(value.value());
        }
        case kZero:
            return std::int32_t{0};
        default:
            return damaged("invalid BL selector", m_position - 2);
    }
}

Result<std::uint64_t> BitReader::readBLL() {
    const auto length = read3B();
    if (!length.ok()) {
        return length.error();
    }
    return readLittleEndian(length.value());
}

Result<double> BitReader::readBD() {
    const auto selector = readBB();
    if (!selector.ok()) {
        return selector.error();
    }
    switch (selector.value()) {
        case kRaw:
            return readRD();
        case kByteOrOne:
            return 1.0;
        case kZero:
            return 0.0;
        default:
            return damaged("invalid BD selector", m_position - 2);
    }
}

template <std::size_t Size>
Result<std::array<double, Size>> BitReader::readPoint(Result<double> (BitReader::*read)()) {
    std::array<double, Size> point{};
    for (auto& coordinate : point) {
        const auto value = (this->*read)();
        if (!value.ok()) {
            return value.error();
        }
        coordinate = value.value();
    }
    return point;
}

Result<Point2> BitReader::read2RD() {
    return readPoint<2>(&BitReader::readRD);
}

Result<Point3> BitReader::read3RD() {
    return readPoint<3>(&BitReader::readRD);
}

Result<Point2> BitReader::read2BD() {
    return readPoint<2>(&BitReader::readBD);
}

Result<Point3> BitReader::read3BD() {
    return readPoint<3>(&BitReader::readBD);
}

Result<std::uint64_t> BitReader::readModular(bool signedValue, bool& negative) {
    std::uint64_t result = 0;
    for (unsigned shift = 0; shift < std::numeric_limits<std::uint64_t>::digits;
         shift += kModularByteBits) {
        const auto byte = readRC();
        if (!byte.ok()) {
            return byte.error();
        }
        const bool last = (byte.value() & kMoreBytes) == 0;
        const bool hasSign = last && signedValue;
        const auto mask = hasSign ? kModularSign - 1u : kModularPayload;
        const std::uint64_t part = byte.value() & mask;
        if (part > (std::numeric_limits<std::uint64_t>::max() >> shift)) {
            break;
        }
        result |= part << shift;
        if (last) {
            negative = hasSign && (byte.value() & kModularSign) != 0;
            return result;
        }
    }
    return damaged("modular character overflow", m_position);
}

Result<std::int64_t> BitReader::readMC() {
    bool negative = false;
    const auto magnitude = readModular(true, negative);
    if (!magnitude.ok()) {
        return magnitude.error();
    }
    constexpr auto kMaxPositive =
        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    if (magnitude.value() > kMaxPositive + (negative ? 1u : 0u)) {
        return damaged("signed modular character overflow", m_position);
    }
    if (negative && magnitude.value() == kMaxPositive + 1u) {
        return std::numeric_limits<std::int64_t>::min();
    }
    const auto value = static_cast<std::int64_t>(magnitude.value());
    return negative ? -value : value;
}

Result<std::uint64_t> BitReader::readUMC() {
    bool negative = false;
    return readModular(false, negative);
}

Result<std::uint32_t> BitReader::readMS() {
    const auto low = readLittleEndian(sizeof(std::uint16_t));
    if (!low.ok()) {
        return low.error();
    }
    if ((low.value() & kMoreWords) == 0) {
        return static_cast<std::uint32_t>(low.value());
    }
    const auto high = readLittleEndian(sizeof(std::uint16_t));
    if (!high.ok()) {
        return high.error();
    }
    if ((high.value() & kMoreWords) != 0) {
        return damaged("modular short exceeds two words", m_position);
    }
    return static_cast<std::uint32_t>((high.value() << kModularWordBits) |
                                      (low.value() & kModularWordPayload));
}

Result<double> BitReader::readDD(double defaultValue) {
    const auto selector = readBB();
    if (!selector.ok()) {
        return selector.error();
    }
    constexpr unsigned kLowBytes = 4;
    constexpr unsigned kMiddleBytes = 2;
    constexpr unsigned kLowBits = kLowBytes * kByteBits;
    constexpr unsigned kHighBits = (kLowBytes + kMiddleBytes) * kByteBits;
    auto bits = std::bit_cast<std::uint64_t>(defaultValue);
    switch (selector.value()) {
        case 0:
            return defaultValue;
        case 2: {
            // In the six-byte form, bytes 4 and 5 arrive before bytes 0–3.
            const auto middle = readLittleEndian(kMiddleBytes);
            if (!middle.ok()) {
                return middle.error();
            }
            bits = ((bits >> kHighBits) << kHighBits) | (middle.value() << kLowBits);
            [[fallthrough]];
        }
        case 1: {
            const auto low = readLittleEndian(kLowBytes);
            if (!low.ok()) {
                return low.error();
            }
            return std::bit_cast<double>(((bits >> kLowBits) << kLowBits) | low.value());
        }
        default:
            return readRD();
    }
}

Result<double> BitReader::readBT() {
    const auto shortcut = readB();
    if (!shortcut.ok()) {
        return shortcut.error();
    }
    if (shortcut.value()) {
        return 0.0;
    }
    return readBD();
}

Result<Point3> BitReader::readBE() {
    const auto shortcut = readB();
    if (!shortcut.ok()) {
        return shortcut.error();
    }
    if (shortcut.value()) {
        return kAxisZ;
    }
    return read3BD();
}

Result<std::uint16_t> BitReader::readOT() {
    const auto selector = readBB();
    if (!selector.ok()) {
        return selector.error();
    }
    if (selector.value() >= kObjectTypeShort) {
        // ACadSharp accepts the reserved selector 3 with the same width as 2.
        const auto type = readRS();
        if (!type.ok()) {
            return type.error();
        }
        return std::bit_cast<std::uint16_t>(type.value());
    }
    const auto byte = readRC();
    if (!byte.ok()) {
        return byte.error();
    }
    const auto offset = selector.value() == kObjectTypeOffsetByte ? kObjectTypeOffset : 0u;
    return static_cast<std::uint16_t>(offset + byte.value());
}

Result<HandleReference> BitReader::readH(std::uint64_t objectHandle) {
    const auto form = readRC();
    if (!form.ok()) {
        return form.error();
    }
    const auto code = static_cast<std::uint8_t>(form.value() >> kHandleCodeShift);
    const auto length = static_cast<unsigned>(form.value() & kHandleSizeMask);
    const bool implicitOffset = code == kNextHandle || code == kPreviousHandle;
    if (length > sizeof(std::uint64_t) || (implicitOffset && length != 0)) {
        return damaged("invalid handle length", m_position - kByteBits);
    }
    if (remaining() / kByteBits < length) {
        return damaged("unexpected end of handle", m_position);
    }
    std::uint64_t payload = 0;
    for (unsigned index = 0; index < length; ++index) {
        payload = (payload << kByteBits) | takeBits(kByteBits);
    }
    if (code <= kLastAbsolute) {
        return HandleReference{code, payload};
    }
    const auto offset = implicitOffset ? 1u : payload;
    if ((code == kNextHandle || code == kAddOffset) &&
        offset <= std::numeric_limits<std::uint64_t>::max() - objectHandle) {
        return HandleReference{code, objectHandle + offset};
    }
    if ((code == kPreviousHandle || code == kSubtractOffset) && offset <= objectHandle) {
        return HandleReference{code, objectHandle - offset};
    }
    return damaged("invalid relative handle", m_position);
}

Result<std::u16string> BitReader::readTV() {
    return readTU();
}

Result<std::u16string> BitReader::readTU() {
    const auto length = readBS();
    if (!length.ok()) {
        return length.error();
    }
    const auto units = std::bit_cast<std::uint16_t>(length.value());
    constexpr unsigned kUnitBits = 2 * kByteBits;
    if (remaining() / kUnitBits < units) {
        return damaged("unexpected end of UTF-16 text", m_position);
    }
    std::u16string value;
    for (unsigned index = 0; index < units; ++index) {
        const auto low = static_cast<unsigned>(takeBits(kByteBits));
        const auto high = static_cast<unsigned>(takeBits(kByteBits));
        value += static_cast<char16_t>(low | (high << kByteBits));
    }
    return value;
}

Result<CmColor> BitReader::readCMC(BitReader* strings) {
    const auto index = readBS();
    if (!index.ok()) {
        return index.error();
    }
    const auto rgb = readBL();
    if (!rgb.ok()) {
        return rgb.error();
    }
    const auto flags = readRC();
    if (!flags.ok()) {
        return flags.error();
    }
    CmColor value{};
    value.index = index.value();
    value.rgb = std::bit_cast<std::uint32_t>(rgb.value());
    value.reservedFlags = static_cast<std::uint8_t>(flags.value() & (kByteMax ^ kNameFlags));
    BitReader& text = strings == nullptr ? *this : *strings;
    if ((flags.value() & kHasColorName) != 0) {
        auto name = text.readTV();
        if (!name.ok()) {
            return name.error();
        }
        value.name = std::move(name).value();
    }
    if ((flags.value() & kHasBookName) != 0) {
        auto name = text.readTV();
        if (!name.ok()) {
            return name.error();
        }
        value.bookName = std::move(name).value();
    }
    return value;
}

Result<EnColor> BitReader::readENC() {
    const auto colorNumber = readBS();
    if (!colorNumber.ok()) {
        return colorNumber.error();
    }
    EnColor value{};
    value.colorNumber = std::bit_cast<std::uint16_t>(colorNumber.value());
    if ((value.colorNumber & (EnColor::kHasRgb | EnColor::kHasBookColor)) == EnColor::kHasRgb) {
        const auto rgb = readBL();
        if (!rgb.ok()) {
            return rgb.error();
        }
        value.rgb = std::bit_cast<std::uint32_t>(rgb.value());
    }
    if ((value.colorNumber & EnColor::kHasTransparency) != 0) {
        const auto alpha = readBL();
        if (!alpha.ok()) {
            return alpha.error();
        }
        value.transparency = std::bit_cast<std::uint32_t>(alpha.value());
    }
    return value;
}

Result<Sentinel> BitReader::readSN() {
    Sentinel value{};
    if (remaining() / kByteBits < value.size()) {
        return damaged("incomplete 16-byte sentinel", m_position);
    }
    for (auto& byte : value) {
        byte = takeBits(kByteBits);
    }
    return value;
}

void BitWriter::writeBits(std::uint8_t value, unsigned count) {
    assert(value < (1u << count));
    const auto offset = static_cast<unsigned>(m_position % kByteBits);
    if (offset == 0) {
        m_bytes.push_back(0);
    }
    const auto window = static_cast<unsigned>(value) << (2 * kByteBits - offset - count);
    m_bytes.back() |= static_cast<std::uint8_t>(window >> kByteBits);
    if (offset + count > kByteBits) {
        m_bytes.push_back(static_cast<std::uint8_t>(window));
    }
    m_position += count;
}

void BitWriter::writeLittleEndian(std::uint64_t value, unsigned byteCount) {
    for (unsigned index = 0; index < byteCount; ++index) {
        writeRC(static_cast<std::uint8_t>(value >> (kByteBits * index)));
    }
}

void BitWriter::writeB(bool value) {
    writeBits(static_cast<std::uint8_t>(value), 1);
}

void BitWriter::writeBB(std::uint8_t value) {
    writeBits(value, 2);
}

void BitWriter::write3B(std::uint8_t value) {
    writeBits(value, 3);
}

void BitWriter::writeRC(std::uint8_t value) {
    writeBits(value, kByteBits);
}

void BitWriter::writeRS(std::int16_t value) {
    writeLittleEndian(std::bit_cast<std::uint16_t>(value), sizeof(value));
}

void BitWriter::writeRL(std::int32_t value) {
    writeLittleEndian(std::bit_cast<std::uint32_t>(value), sizeof(value));
}

void BitWriter::writeRD(double value) {
    writeLittleEndian(std::bit_cast<std::uint64_t>(value), sizeof(value));
}

void BitWriter::writeBS(std::int16_t value) {
    if (value == 0) {
        writeBB(kZero);
    } else if (value > 0 && value <= kByteMax) {
        writeBB(kByteOrOne);
        writeRC(static_cast<std::uint8_t>(value));
    } else if (value == 256) {
        writeBB(kShort256);
    } else {
        writeBB(kRaw);
        writeRS(value);
    }
}

void BitWriter::writeBL(std::int32_t value) {
    if (value == 0) {
        writeBB(kZero);
    } else if (value > 0 && value <= kByteMax) {
        writeBB(kByteOrOne);
        writeRC(static_cast<std::uint8_t>(value));
    } else {
        writeBB(kRaw);
        writeRL(value);
    }
}

void BitWriter::writeBLL(std::uint64_t value) {
    const auto length = byteWidth(value);
    assert(length <= kMaxBllBytes);
    write3B(static_cast<std::uint8_t>(length));
    writeLittleEndian(value, length);
}

void BitWriter::writeBD(double value) {
    const auto bits = std::bit_cast<std::uint64_t>(value);
    if (bits == kZeroDoubleBits) {
        writeBB(kZero);
    } else if (bits == kOneDoubleBits) {
        writeBB(kByteOrOne);
    } else {
        writeBB(kRaw);
        writeRD(value);
    }
}

void BitWriter::write2RD(const Point2& value) {
    for (const auto coordinate : value) {
        writeRD(coordinate);
    }
}

void BitWriter::write3RD(const Point3& value) {
    for (const auto coordinate : value) {
        writeRD(coordinate);
    }
}

void BitWriter::write2BD(const Point2& value) {
    for (const auto coordinate : value) {
        writeBD(coordinate);
    }
}

void BitWriter::write3BD(const Point3& value) {
    for (const auto coordinate : value) {
        writeBD(coordinate);
    }
}

void BitWriter::writeMC(std::int64_t value) {
    const bool negative = value < 0;
    const auto unsignedValue = static_cast<std::uint64_t>(value);
    auto magnitude = negative ? std::uint64_t{0} - unsignedValue : unsignedValue;
    // The final byte has one fewer magnitude bit because it carries the sign.
    while (magnitude >= kModularSign) {
        writeRC(static_cast<std::uint8_t>((magnitude & kModularPayload) | kMoreBytes));
        magnitude >>= kModularByteBits;
    }
    writeRC(static_cast<std::uint8_t>(magnitude | (negative ? kModularSign : 0u)));
}

void BitWriter::writeUMC(std::uint64_t value) {
    while (value > kModularPayload) {
        writeRC(static_cast<std::uint8_t>((value & kModularPayload) | kMoreBytes));
        value >>= kModularByteBits;
    }
    writeRC(static_cast<std::uint8_t>(value));
}

void BitWriter::writeMS(std::uint32_t value) {
    assert((value >> (2 * kModularWordBits)) == 0);
    if (value > kModularWordPayload) {
        writeLittleEndian((value & kModularWordPayload) | kMoreWords, sizeof(std::uint16_t));
        value >>= kModularWordBits;
    }
    writeLittleEndian(value, sizeof(std::uint16_t));
}

void BitWriter::writeDD(double value, double defaultValue) {
    constexpr unsigned kLowBytes = 4;
    constexpr unsigned kMiddleBytes = 2;
    constexpr unsigned kLowBits = kLowBytes * kByteBits;
    constexpr unsigned kHighBits = (kLowBytes + kMiddleBytes) * kByteBits;
    const auto bits = std::bit_cast<std::uint64_t>(value);
    const auto changed = bits ^ std::bit_cast<std::uint64_t>(defaultValue);
    if (changed == 0) {
        writeBB(0);
    } else if ((changed >> kLowBits) == 0) {
        writeBB(1);
        writeLittleEndian(bits, kLowBytes);
    } else if ((changed >> kHighBits) == 0) {
        writeBB(2);
        writeLittleEndian(bits >> kLowBits, kMiddleBytes);
        writeLittleEndian(bits, kLowBytes);
    } else {
        writeBB(3);
        writeRD(value);
    }
}

void BitWriter::writeBT(double value) {
    const bool shortcut = std::bit_cast<std::uint64_t>(value) == kZeroDoubleBits;
    writeB(shortcut);
    if (!shortcut) {
        writeBD(value);
    }
}

void BitWriter::writeBE(const Point3& value) {
    const bool shortcut = std::bit_cast<std::array<std::uint64_t, 3>>(value) == kAxisZBits;
    writeB(shortcut);
    if (!shortcut) {
        write3BD(value);
    }
}

void BitWriter::writeOT(std::uint16_t value) {
    if (value <= kByteMax) {
        writeBB(kObjectTypeByte);
        writeRC(static_cast<std::uint8_t>(value));
    } else if (value >= kObjectTypeOffset && value <= kObjectTypeOffset + kByteMax) {
        writeBB(kObjectTypeOffsetByte);
        writeRC(static_cast<std::uint8_t>(value - kObjectTypeOffset));
    } else {
        writeBB(kObjectTypeShort);
        writeRS(std::bit_cast<std::int16_t>(value));
    }
}

void BitWriter::writeH(HandleReference reference, std::uint64_t objectHandle) {
    std::uint64_t payload = reference.value;
    switch (reference.code) {
        case kNextHandle:
            assert(reference.value > objectHandle && reference.value - objectHandle == 1);
            payload = 0;
            break;
        case kPreviousHandle:
            assert(reference.value < objectHandle && objectHandle - reference.value == 1);
            payload = 0;
            break;
        case kAddOffset:
            assert(reference.value >= objectHandle);
            payload = reference.value - objectHandle;
            break;
        case kSubtractOffset:
            assert(reference.value <= objectHandle);
            payload = objectHandle - reference.value;
            break;
        default:
            assert(reference.code <= kLastAbsolute);
            break;
    }
    const auto length = byteWidth(payload);
    writeRC(static_cast<std::uint8_t>((static_cast<unsigned>(reference.code) << kHandleCodeShift) |
                                      length));
    for (auto index = length; index > 0; --index) {
        writeRC(static_cast<std::uint8_t>(payload >> (kByteBits * (index - 1))));
    }
}

void BitWriter::writeTV(std::u16string_view value) {
    writeTU(value);
}

void BitWriter::writeTU(std::u16string_view value) {
    assert(value.size() <= std::numeric_limits<std::uint16_t>::max());
    writeBS(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(value.size())));
    for (const auto unit : value) {
        writeLittleEndian(unit, sizeof(std::uint16_t));
    }
}

void BitWriter::writeCMC(const CmColor& value, BitWriter* strings) {
    assert((value.reservedFlags & kNameFlags) == 0);
    writeBS(value.index);
    writeBL(std::bit_cast<std::int32_t>(value.rgb));
    auto flags = value.reservedFlags;
    if (value.name.has_value()) {
        flags |= kHasColorName;
    }
    if (value.bookName.has_value()) {
        flags |= kHasBookName;
    }
    writeRC(flags);
    BitWriter& text = strings == nullptr ? *this : *strings;
    if (value.name.has_value()) {
        text.writeTV(*value.name);
    }
    if (value.bookName.has_value()) {
        text.writeTV(*value.bookName);
    }
}

void BitWriter::writeENC(const EnColor& value) {
    writeBS(std::bit_cast<std::int16_t>(value.colorNumber));
    if ((value.colorNumber & (EnColor::kHasRgb | EnColor::kHasBookColor)) == EnColor::kHasRgb) {
        writeBL(std::bit_cast<std::int32_t>(value.rgb));
    }
    if ((value.colorNumber & EnColor::kHasTransparency) != 0) {
        writeBL(std::bit_cast<std::int32_t>(value.transparency));
    }
}

void BitWriter::writeSN(const Sentinel& value) {
    for (const auto byte : value) {
        writeRC(byte);
    }
}

}  // namespace tg::io::dwg
