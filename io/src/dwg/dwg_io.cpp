// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The DXF groups of the colours follow LibreDWG 0.15 (a8f182c): src/out_dxf.c
// (dxf_CMC) and src/common_entity_data.spec (ENC).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).
// The colour methods of CMC also follow ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgStreamReaderAC18.cs (ReadCmColor).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#include "dwg_io.hpp"

#include "tg/core/color.hpp"
#include "tg/core/layer.hpp"
#include "tg/io/dxf_groups.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace tg::io::dwg {
namespace {

constexpr std::size_t kByteBits = 8;
constexpr char32_t kReplacement = 0xfffd;
constexpr char16_t kHighSurrogate = 0xd800;
constexpr char16_t kLowSurrogate = 0xdc00;
constexpr char16_t kSurrogateEnd = 0xe000;
constexpr char32_t kSupplementary = 0x10000;
constexpr unsigned kSurrogateBits = 10;
constexpr char32_t kSurrogatePayload = 0x3ff;
constexpr char32_t kOneByteEnd = 0x80;
constexpr char32_t kTwoBytesEnd = 0x800;
constexpr char32_t kLastCodePoint = 0x10ffff;
constexpr unsigned kContinuationBits = 6;
constexpr unsigned char kContinuationMark = 0x80;
constexpr unsigned char kContinuationMask = 0xc0;
constexpr unsigned char kContinuationPayload = 0x3f;
constexpr unsigned char kTwoBytesLead = 0xc0;
constexpr unsigned char kThreeBytesLead = 0xe0;
constexpr unsigned char kFourBytesLead = 0xf0;
constexpr unsigned char kFiveBytesLead = 0xf8;
constexpr int kHexBase = 16;
// AutoCAD writes binary data in groups of 127 bytes (254 hexadecimal
// digits), as the 310 of the twins.
constexpr std::size_t kBinaryChunk = 127;

// The ENC colour number: the index in the low nine bits (256 is ByLayer),
// the flags in the high byte (LibreDWG, common_entity_data.spec).
constexpr std::uint16_t kEnColorIndexMask = 0x1ff;
constexpr std::uint16_t kByLayerIndex = 256;
// The CMC colour method in the high byte of rgb.
constexpr unsigned kColorMethodShift = 24;
constexpr std::uint32_t kByLayerMethod = 0xc0;
constexpr std::uint32_t kByBlockMethod = 0xc1;
constexpr std::uint32_t kTrueColorMethod = 0xc2;
constexpr std::uint32_t kIndexMethod = 0xc3;  // the index is the low byte of rgb
constexpr std::uint32_t kNoColorMethod = 0xc8;
constexpr std::uint32_t kRgbMask = 0xffffff;
constexpr std::uint32_t kByteMask = 0xff;
constexpr int kByBlockIndex = 0;
constexpr int kNoColorIndex = 257;
constexpr int kLastColorIndex = 255;
// X, Y and Z are 10, 20 and 30 for a 10.
constexpr int kPointAxisStep = 10;
// What BB, 3B, BLL (seven bytes) and MS (two words of 15 bits) can hold.
constexpr std::uint64_t kHighestBb = 0x3;
constexpr std::uint64_t kHighest3b = 0x7;
constexpr std::uint64_t kHighestBll = 0xffffffffffffff;
constexpr std::uint64_t kHighestMs = 0x3fffffff;
// The paper space entity mode (CommonEntity::kPaperSpace).
constexpr std::uint8_t kPaperSpaceMode = 1;
constexpr std::uint8_t kOwnedMode = 0;

bool isHigh(char16_t unit) {
    return unit >= kHighSurrogate && unit < kLowSurrogate;
}

bool isLow(char16_t unit) {
    return unit >= kLowSurrogate && unit < kSurrogateEnd;
}

void appendUtf8(std::string& out, char32_t point) {
    const auto byte = [](char32_t value) {
        return static_cast<char>(static_cast<unsigned char>(value));
    };
    if (point < kOneByteEnd) {
        out.push_back(byte(point));
    } else if (point < kTwoBytesEnd) {
        out.push_back(byte(kTwoBytesLead | (point >> kContinuationBits)));
        out.push_back(byte(kContinuationMark | (point & kContinuationPayload)));
    } else if (point < kSupplementary) {
        out.push_back(byte(kThreeBytesLead | (point >> (2 * kContinuationBits))));
        out.push_back(
            byte(kContinuationMark | ((point >> kContinuationBits) & kContinuationPayload)));
        out.push_back(byte(kContinuationMark | (point & kContinuationPayload)));
    } else {
        out.push_back(byte(kFourBytesLead | (point >> (3 * kContinuationBits))));
        out.push_back(
            byte(kContinuationMark | ((point >> (2 * kContinuationBits)) & kContinuationPayload)));
        out.push_back(
            byte(kContinuationMark | ((point >> kContinuationBits) & kContinuationPayload)));
        out.push_back(byte(kContinuationMark | (point & kContinuationPayload)));
    }
}

/// The end of the part of a long text that starts at `from`: 250 characters
/// of UTF-8, as writeDxf() splits the text of an MTEXT.
std::size_t partEnd(std::string_view text, std::size_t from) {
    constexpr std::size_t kPartCharacters = 250;
    std::size_t characters = 0;
    for (; from < text.size(); ++from) {
        const auto byte = static_cast<unsigned char>(text[from]);
        const bool starts = (byte & kContinuationMask) != kContinuationMark;
        if (starts && ++characters > kPartCharacters) {
            break;
        }
    }
    return from;
}

/// UTF-16 as UTF-8; a lone surrogate is kept (WTF-8) or replaced by U+FFFD.
std::string utf16ToUtf8(std::u16string_view units, bool keepLoneSurrogates) {
    std::string out;
    out.reserve(units.size());
    for (std::size_t index = 0; index < units.size(); ++index) {
        const char16_t unit = units[index];
        if (isHigh(unit) && index + 1 < units.size() && isLow(units[index + 1])) {
            const char32_t point =
                kSupplementary + ((static_cast<char32_t>(unit - kHighSurrogate) << kSurrogateBits) |
                                  static_cast<char32_t>(units[index + 1] - kLowSurrogate));
            appendUtf8(out, point);
            ++index;
        } else if ((isHigh(unit) || isLow(unit)) && !keepLoneSurrogates) {
            appendUtf8(out, kReplacement);
        } else {
            appendUtf8(out, unit);
        }
    }
    return out;
}

std::string hex(std::uint64_t value) {
    std::array<char, 2 * sizeof(value)> digits{};
    const auto [end, error] =
        std::to_chars(digits.data(), digits.data() + digits.size(), value, kHexBase);
    assert(error == std::errc{});
    std::string text(digits.data(), end);
    std::ranges::transform(text, text.begin(), [](char digit) {
        return digit >= 'a' && digit <= 'f' ? static_cast<char>(digit - 'a' + 'A') : digit;
    });
    return text;
}

std::string hexBytes(std::span<const std::uint8_t> bytes) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    constexpr unsigned kNibble = 4;
    constexpr std::uint8_t kNibbleMask = 0x0f;
    std::string text;
    text.reserve(2 * bytes.size());
    for (const auto byte : bytes) {
        text.push_back(kDigits[byte >> kNibble]);
        text.push_back(kDigits[byte & kNibbleMask]);
    }
    return text;
}

std::string_view streamName(Stream stream) {
    switch (stream) {
        case Stream::Data:
            return "data";
        case Stream::Strings:
            return "string";
        case Stream::Handles:
            return "handle";
    }
    return "data";
}

bool bitAt(std::span<const std::uint8_t> bytes, std::size_t position) {
    const unsigned byte = bytes[position / kByteBits];
    const auto shift = static_cast<unsigned>(kByteBits - 1 - position % kByteBits);
    return ((byte >> shift) & 1u) != 0;
}

std::optional<std::size_t> differenceIn(const StreamBits& original, const BitWriter& written) {
    assert(original.begin <= original.end && original.end <= original.bytes.size() * kByteBits);
    const std::size_t originalSize = original.end - original.begin;
    const std::size_t writtenSize = written.position();
    const std::size_t common = std::min(originalSize, writtenSize);
    for (std::size_t bit = 0; bit < common; ++bit) {
        if (bitAt(original.bytes, original.begin + bit) != bitAt(written.bytes(), bit)) {
            return bit;
        }
    }
    if (originalSize != writtenSize) {
        return common;
    }
    return std::nullopt;
}

}  // namespace

// As readGroups() gives a DXF value: also a "\U+XXXX" of the bits is its
// character (the MTEXT 2B2 of dwg-quote). It is decoded before dxfText(),
// because it can be a control character too, and the value must stay on one
// line.
std::string dxfValue(std::string_view text) {
    const std::string value = utf16ToUtf8(fromWtf8(text), false);
    // Always there: the text is valid UTF-8.
    return dxfText(tg::io::detail::decodeText(value, TextEncoding::Utf8).value_or(value));
}

// AutoCAD writes the raw index as 0 and says the colour in rgb, as in every
// LAYER of the twins.
int colorIndex(const CmColor& color) {
    switch (color.rgb >> kColorMethodShift) {
        case kByLayerMethod:
            return kByLayerIndex;
        case kByBlockMethod:
            return kByBlockIndex;
        case kIndexMethod:
            return static_cast<int>(color.rgb & kByteMask);
        case kNoColorMethod:
            return kNoColorIndex;
        case kTrueColorMethod: {
            if (color.index >= 1 && color.index <= kLastColorIndex) {
                return color.index;
            }
            // The nearest index goes with a 420 (docs/adr/0024, points 2 and
            // 4). AutoCAD's own choice can be another one: 15 and not 13 for
            // the layer EB-VERO of dwg-entita-base-2018.
            constexpr unsigned kRedShift = 16;
            constexpr unsigned kGreenShift = 8;
            return core::nearestAci({static_cast<std::uint8_t>(color.rgb >> kRedShift),
                                     static_cast<std::uint8_t>(color.rgb >> kGreenShift),
                                     static_cast<std::uint8_t>(color.rgb)});
        }
        default:
            return color.index;
    }
}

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

std::string toWtf8(std::u16string_view units) {
    return utf16ToUtf8(units, true);
}

std::u16string fromWtf8(std::string_view text) {
    std::u16string units;
    units.reserve(text.size());
    std::size_t index = 0;
    while (index < text.size()) {
        const auto lead = static_cast<unsigned char>(text[index]);
        std::size_t length = 0;
        char32_t point = 0;
        if (lead < kOneByteEnd) {
            length = 1;
            point = lead;
        } else if ((lead & kThreeBytesLead) == kTwoBytesLead) {
            length = 2;
            point = lead & static_cast<unsigned char>(~kThreeBytesLead);
        } else if ((lead & kFourBytesLead) == kThreeBytesLead) {
            length = 3;
            point = lead & static_cast<unsigned char>(~kFourBytesLead);
        } else if ((lead & kFiveBytesLead) == kFourBytesLead) {
            length = 4;
            point = lead & static_cast<unsigned char>(~kFiveBytesLead);
        }
        bool valid = length > 0 && index + length <= text.size();
        for (std::size_t next = 1; valid && next < length; ++next) {
            const auto byte = static_cast<unsigned char>(text[index + next]);
            valid = (byte & kContinuationMask) == kContinuationMark;
            point = (point << kContinuationBits) | (byte & kContinuationPayload);
        }
        // The shortest form only, and nothing above U+10FFFF.
        constexpr std::array<char32_t, 5> kSmallest{0, 0, kOneByteEnd, kTwoBytesEnd,
                                                    kSupplementary};
        valid = valid && point >= kSmallest.at(length) && point <= kLastCodePoint;
        if (!valid) {
            units.push_back(static_cast<char16_t>(kReplacement));
            ++index;
            continue;
        }
        if (point >= kSupplementary) {
            const char32_t offset = point - kSupplementary;
            units.push_back(static_cast<char16_t>(kHighSurrogate + (offset >> kSurrogateBits)));
            units.push_back(static_cast<char16_t>(kLowSurrogate + (offset & kSurrogatePayload)));
        } else {
            units.push_back(static_cast<char16_t>(point));
        }
        index += length;
    }
    return units;
}

// ---------------------------------------------------------------------------
// BitIn
// ---------------------------------------------------------------------------

BitIn::BitIn(Version version, std::uint64_t objectHandle, BitReader& data, BitReader& strings,
             BitReader& handles)
    : m_version(version),
      m_objectHandle(objectHandle),
      m_data(&data),
      m_strings(&strings),
      m_handles(&handles) {}

BitReader& BitIn::reader(Stream stream) {
    switch (stream) {
        case Stream::Data:
            return *m_data;
        case Stream::Strings:
            return *m_strings;
        case Stream::Handles:
            return *m_handles;
    }
    return *m_data;
}

void BitIn::fail(Error error) {
    if (!m_error.has_value()) {
        m_error = std::move(error);
    }
}

void BitIn::stop(Error error) {
    fail(std::move(error));
    m_stopped = true;
}

void BitIn::checkFinite(std::span<const double> values) {
    if (!std::ranges::all_of(values, [](double value) { return std::isfinite(value); })) {
        fail({Error::Kind::Malformed, 0,
              "damaged DWG file: number that is not finite before bit " +
                  std::to_string(m_data->position())});
    }
}

bool BitIn::fits(std::int64_t count, Stream stream, std::size_t minBits) {
    assert(minBits > 0);
    if (!reading()) {
        return false;
    }
    const auto& source = reader(stream);
    if (count >= 0 && static_cast<std::uint64_t>(count) <= source.remaining() / minBits) {
        return true;
    }
    stop({Error::Kind::Malformed, 0,
          "damaged DWG file: " + std::to_string(count) + " items cannot fit in the " +
              std::string(streamName(stream)) + " stream at bit " +
              std::to_string(source.position())});
    return false;
}

void BitIn::b(bool& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readB());
    }
}

void BitIn::bb(std::uint8_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readBB());
    }
}

void BitIn::b3(std::uint8_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->read3B());
    }
}

void BitIn::bs(std::int16_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readBS());
    }
}

void BitIn::bl(std::int32_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readBL());
    }
}

void BitIn::bll(std::uint64_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readBLL());
    }
}

void BitIn::bd(double& value, Dxf /*group*/) {
    if (reading()) {
        takeReal(value, m_data->readBD());
    }
}

void BitIn::rc(std::uint8_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readRC());
    }
}

void BitIn::rs(std::int16_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readRS());
    }
}

void BitIn::rl(std::int32_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readRL());
    }
}

void BitIn::rd(double& value, Dxf /*group*/) {
    if (reading()) {
        takeReal(value, m_data->readRD());
    }
}

void BitIn::rd2(Point2& value, Dxf /*group*/) {
    if (reading()) {
        takeReal(value, m_data->read2RD());
    }
}

void BitIn::rd3(Point3& value, Dxf /*group*/) {
    if (reading()) {
        takeReal(value, m_data->read3RD());
    }
}

void BitIn::bd2(Point2& value, Dxf /*group*/) {
    if (reading()) {
        takeReal(value, m_data->read2BD());
    }
}

void BitIn::bd3(Point3& value, Dxf /*group*/) {
    if (reading()) {
        takeReal(value, m_data->read3BD());
    }
}

void BitIn::mc(std::int64_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readMC());
    }
}

void BitIn::ms(std::uint32_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readMS());
    }
}

void BitIn::umc(std::uint64_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readUMC());
    }
}

void BitIn::dd(double& value, double defaultValue, Dxf /*group*/) {
    if (reading()) {
        takeReal(value, m_data->readDD(defaultValue));
    }
}

void BitIn::bt(double& value, Dxf /*group*/) {
    if (reading()) {
        takeReal(value, m_data->readBT());
    }
}

void BitIn::be(Point3& value, Dxf /*group*/) {
    if (reading()) {
        takeReal(value, m_data->readBE());
    }
}

void BitIn::ot(std::uint16_t& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readOT());
    }
}

void BitIn::sn(Sentinel& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readSN());
    }
}

void BitIn::text(std::string& value, Dxf /*group*/) {
    if (!reading()) {
        return;
    }
    auto units = m_strings->readTV();
    if (!units.ok()) {
        stop(units.error());
        return;
    }
    value = toWtf8(units.value());
}

void BitIn::dataText(std::string& value, Dxf /*group*/) {
    std::int16_t size = 0;
    rs(size, kNoDxf);
    std::u16string units;
    const auto count = std::bit_cast<std::uint16_t>(size);
    if (!fits(count, Stream::Data, sizeof(char16_t) * kByteBits)) {
        return;
    }
    units.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        std::int16_t unit = 0;
        rs(unit, kNoDxf);
        units.push_back(static_cast<char16_t>(std::bit_cast<std::uint16_t>(unit)));
    }
    value = toWtf8(units);
}

void BitIn::handlesToEnd(std::vector<Handle>& values) {
    while (reading() && m_handles->remaining() > 0) {
        handle(values.emplace_back(), kNoDxf);
    }
}

bool BitIn::require(bool condition, std::string_view failure) {
    if (reading() && !condition) {
        stop({Error::Kind::Malformed, 0,
              "damaged DWG file: " + std::string(failure) + " before bit " +
                  std::to_string(m_data->position())});
    }
    return reading();
}

void BitIn::handle(Handle& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_handles->readH(m_objectHandle));
    }
}

void BitIn::material(Handle& value, Dxf group) {
    handle(value, group);
}

void BitIn::name(Handle& value, Dxf group) {
    handle(value, group);
}

void BitIn::nameUnless(Handle& value, std::string_view /*omitted*/, Dxf group) {
    handle(value, group);
}

void BitIn::longText(std::string& value, Dxf group, Dxf /*part*/) {
    text(value, group);
}

void BitIn::objectHandle(Handle& value, Dxf /*group*/) {
    if (reading()) {
        take(value, m_data->readH());
    }
}

void BitIn::color(CmColor& value, ColorGroups /*groups*/) {
    if (reading()) {
        take(value, m_data->readCMC(m_strings));
    }
}

void BitIn::color(EnColor& value, Handle& book, ColorGroups /*groups*/) {
    if (!reading()) {
        return;
    }
    take(value, m_data->readENC());
    if (reading() && (value.colorNumber & EnColor::kHasBookColor) != 0) {
        take(book, m_handles->readH(m_objectHandle));
    }
}

void BitIn::binary(std::vector<std::uint8_t>& value, Dxf /*group*/) {
    if (!fits(static_cast<std::int64_t>(value.size()), Stream::Data, kByteBits)) {
        return;
    }
    for (auto& byte : value) {
        take(byte, m_data->readRC());
    }
}

void BitIn::xdata(Xdata& value) {
    if (reading()) {
        take(value, readXdata(*m_data, m_objectHandle));
        for (const auto& app : value) {
            for (const auto& item : app.items) {
                checkFinite(item.point);
                checkFinite({&item.real, 1});
            }
        }
    }
}

// ---------------------------------------------------------------------------
// BitOut
// ---------------------------------------------------------------------------

BitOut::BitOut(Version version, std::uint64_t objectHandle, BitWriter& data, BitWriter& strings,
               BitWriter& handles)
    : m_version(version),
      m_objectHandle(objectHandle),
      m_data(&data),
      m_strings(&strings),
      m_handles(&handles) {}

void BitOut::b(bool& value, Dxf /*group*/) {
    m_data->writeB(value);
}

void BitOut::bb(std::uint8_t& value, Dxf /*group*/) {
    m_data->writeBB(value);
}

void BitOut::b3(std::uint8_t& value, Dxf /*group*/) {
    m_data->write3B(value);
}

void BitOut::bs(std::int16_t& value, Dxf /*group*/) {
    m_data->writeBS(value);
}

void BitOut::bl(std::int32_t& value, Dxf /*group*/) {
    m_data->writeBL(value);
}

void BitOut::bll(std::uint64_t& value, Dxf /*group*/) {
    m_data->writeBLL(value);
}

void BitOut::bd(double& value, Dxf /*group*/) {
    m_data->writeBD(value);
}

void BitOut::rc(std::uint8_t& value, Dxf /*group*/) {
    m_data->writeRC(value);
}

void BitOut::rs(std::int16_t& value, Dxf /*group*/) {
    m_data->writeRS(value);
}

void BitOut::rl(std::int32_t& value, Dxf /*group*/) {
    m_data->writeRL(value);
}

void BitOut::rd(double& value, Dxf /*group*/) {
    m_data->writeRD(value);
}

void BitOut::rd2(Point2& value, Dxf /*group*/) {
    m_data->write2RD(value);
}

void BitOut::rd3(Point3& value, Dxf /*group*/) {
    m_data->write3RD(value);
}

void BitOut::bd2(Point2& value, Dxf /*group*/) {
    m_data->write2BD(value);
}

void BitOut::bd3(Point3& value, Dxf /*group*/) {
    m_data->write3BD(value);
}

void BitOut::mc(std::int64_t& value, Dxf /*group*/) {
    m_data->writeMC(value);
}

void BitOut::ms(std::uint32_t& value, Dxf /*group*/) {
    m_data->writeMS(value);
}

void BitOut::umc(std::uint64_t& value, Dxf /*group*/) {
    m_data->writeUMC(value);
}

void BitOut::dd(double& value, double defaultValue, Dxf /*group*/) {
    m_data->writeDD(value, defaultValue);
}

void BitOut::bt(double& value, Dxf /*group*/) {
    m_data->writeBT(value);
}

void BitOut::be(Point3& value, Dxf /*group*/) {
    m_data->writeBE(value);
}

void BitOut::ot(std::uint16_t& value, Dxf /*group*/) {
    m_data->writeOT(value);
}

void BitOut::sn(Sentinel& value, Dxf /*group*/) {
    m_data->writeSN(value);
}

void BitOut::text(std::string& value, Dxf /*group*/) {
    m_strings->writeTV(fromWtf8(value));
}

void BitOut::dataText(std::string& value, Dxf /*group*/) {
    const auto units = fromWtf8(value);
    assert(units.size() <= std::numeric_limits<std::uint16_t>::max());
    m_data->writeRS(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(units.size())));
    for (const char16_t unit : units) {
        m_data->writeRS(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(unit)));
    }
}

void BitOut::handlesToEnd(std::vector<Handle>& values) {
    for (auto& value : values) {
        handle(value, kNoDxf);
    }
}

void BitOut::handle(Handle& value, Dxf /*group*/) {
    m_handles->writeH(value, m_objectHandle);
}

void BitOut::material(Handle& value, Dxf group) {
    handle(value, group);
}

void BitOut::name(Handle& value, Dxf group) {
    handle(value, group);
}

void BitOut::nameUnless(Handle& value, std::string_view /*omitted*/, Dxf group) {
    handle(value, group);
}

void BitOut::longText(std::string& value, Dxf group, Dxf /*part*/) {
    text(value, group);
}

void BitOut::objectHandle(Handle& value, Dxf /*group*/) {
    m_data->writeH(value);
}

void BitOut::color(CmColor& value, ColorGroups /*groups*/) {
    m_data->writeCMC(value, m_strings);
}

void BitOut::color(EnColor& value, Handle& book, ColorGroups /*groups*/) {
    m_data->writeENC(value);
    if ((value.colorNumber & EnColor::kHasBookColor) != 0) {
        m_handles->writeH(book, m_objectHandle);
    }
}

void BitOut::binary(std::vector<std::uint8_t>& value, Dxf /*group*/) {
    for (const auto byte : value) {
        m_data->writeRC(byte);
    }
}

void BitOut::xdata(Xdata& value) {
    writeXdata(*m_data, value, m_objectHandle);
}

// ---------------------------------------------------------------------------
// GroupsOut
// ---------------------------------------------------------------------------

GroupsOut::GroupsOut(Version version, GroupsContext context)
    : m_version(version), m_context(std::move(context)) {
    assert(m_context.nameOf);
}

GroupsOut::GroupsOut(Version version, GroupsContext context, FieldListener& listener)
    : m_version(version), m_context(std::move(context)), m_listener(&listener) {}

void GroupsOut::traceComputed(Dxf group, bool given, std::optional<std::string> value) {
    TracedField field;
    field.group = group;
    field.given = given;
    field.role = TracedField::Role::Computed;
    field.value = std::move(value);
    m_listener->field(field);
}

template <class Value>
bool GroupsOut::trace(Value& value, Dxf group, std::uint64_t highest, TracedField::Role role) {
    if (m_listener == nullptr) {
        return false;
    }
    TracedField field;
    field.target = &value;
    field.group = group;
    field.given = keepNext();
    field.role = role;
    field.highest = highest;
    if (group != kNoDxf) {
        m_listener->field(field);
    }
    return true;
}

bool GroupsOut::tracePoint(std::span<double> value, Dxf group) {
    if (m_listener == nullptr) {
        return false;
    }
    const bool given = keepNext();
    if (group != kNoDxf) {
        for (std::size_t axis = 0; axis < value.size(); ++axis) {
            TracedField field;
            field.target = &value[axis];
            field.group = static_cast<Dxf>(group + kPointAxisStep * static_cast<int>(axis));
            field.given = given;
            m_listener->field(field);
        }
    }
    return true;
}

void GroupsOut::traceColor(TracedField::Target color, Handle* book, ColorGroups groups) {
    TracedField field;
    field.target = color;
    field.given = keepNext();
    field.colors = groups;
    field.book = book;
    m_listener->field(field);
}

std::string GroupsOut::format(double value) {
    return formatNumber(value);
}

bool GroupsOut::keepNext() {
    const bool keep = m_keepNext;
    m_keepNext = true;
    return keep;
}

bool GroupsOut::stopped() const {
    return m_unreadable.has_value() || (m_inUnit && m_unitDropped);
}

void GroupsOut::add(Dxf group, std::string value, bool computed) {
    if (group == kNoDxf || stopped()) {
        return;
    }
    m_entries.push_back({{group, std::move(value)}, m_rank, computed});
}

void GroupsOut::addPoint(Dxf group, std::span<const double> value) {
    if (group == kNoDxf) {
        return;
    }
    for (std::size_t axis = 0; axis < value.size(); ++axis) {
        add(static_cast<Dxf>(group + kPointAxisStep * static_cast<int>(axis)),
            formatNumber(value[axis]));
    }
}

void GroupsOut::unreadable(std::uint64_t handle) {
    if (stopped()) {
        return;
    }
    if (m_inUnit) {
        m_unitDropped = true;
        m_droppedUnits.push_back(handle);
        m_entries.resize(m_unitStart);
        m_orderStart = std::min(m_orderStart, m_entries.size());
        return;
    }
    m_unreadable = handle;
}

void GroupsOut::b(bool& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, value ? "1" : "0");
    }
}

void GroupsOut::bb(std::uint8_t& value, Dxf group) {
    if (!trace(value, group, kHighestBb) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::b3(std::uint8_t& value, Dxf group) {
    if (!trace(value, group, kHighest3b) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::bs(std::int16_t& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::bl(std::int32_t& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::bll(std::uint64_t& value, Dxf group) {
    if (!trace(value, group, kHighestBll) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::bd(double& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::rc(std::uint8_t& value, Dxf group) {
    if (!trace(value, group, kByteMask) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::rs(std::int16_t& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::rl(std::int32_t& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::rd(double& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::rd2(Point2& value, Dxf group) {
    if (!tracePoint(value, group) && keepNext()) {
        addPoint(group, value);
    }
}

void GroupsOut::rd3(Point3& value, Dxf group) {
    if (!tracePoint(value, group) && keepNext()) {
        addPoint(group, value);
    }
}

void GroupsOut::bd2(Point2& value, Dxf group) {
    if (!tracePoint(value, group) && keepNext()) {
        addPoint(group, value);
    }
}

void GroupsOut::bd3(Point3& value, Dxf group) {
    if (!tracePoint(value, group) && keepNext()) {
        addPoint(group, value);
    }
}

void GroupsOut::mc(std::int64_t& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::ms(std::uint32_t& value, Dxf group) {
    if (!trace(value, group, kHighestMs) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::umc(std::uint64_t& value, Dxf group) {
    if (!trace(value, group, std::numeric_limits<std::uint64_t>::max()) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::dd(double& value, double /*defaultValue*/, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::bt(double& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::be(Point3& value, Dxf group) {
    if (!tracePoint(value, group) && keepNext()) {
        addPoint(group, value);
    }
}

void GroupsOut::ot(std::uint16_t& value, Dxf group) {
    if (!trace(value, group, std::numeric_limits<std::uint16_t>::max()) && keepNext()) {
        add(group, format(value));
    }
}

void GroupsOut::sn(Sentinel& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, hexBytes(value));
    }
}

void GroupsOut::text(std::string& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, dxfValue(value));
    }
}

void GroupsOut::longText(std::string& value, Dxf group, Dxf part) {
    if (m_listener != nullptr) {
        TracedField field;
        field.target = &value;
        field.group = group;
        field.given = keepNext();
        field.part = part;
        m_listener->field(field);
        return;
    }
    if (!keepNext()) {
        return;
    }
    const std::string text = dxfValue(value);
    std::size_t from = 0;
    for (std::size_t end = partEnd(text, from); end < text.size(); end = partEnd(text, from)) {
        add(part, text.substr(from, end - from));
        from = end;
    }
    add(group, text.substr(from));
}

void GroupsOut::dataText(std::string& value, Dxf group) {
    text(value, group);
}

void GroupsOut::handle(Handle& value, Dxf group) {
    if (!trace(value, group) && keepNext()) {
        add(group, hex(value.value));
    }
}

void GroupsOut::material(Handle& value, Dxf group) {
    onlyIf(!m_context.isByLayerMaterial || !m_context.isByLayerMaterial(value.value));
    handle(value, group);
}

std::optional<std::string> GroupsOut::dxfName(std::uint64_t handle) const {
    auto resolved = m_context.nameOf(handle);
    return resolved.has_value() ? std::optional{dxfValue(*resolved)} : std::nullopt;
}

void GroupsOut::name(Handle& value, Dxf group) {
    nameUnless(value, {}, group);
}

void GroupsOut::nameUnless(Handle& value, std::string_view omitted, Dxf group) {
    const bool keep = keepNext();
    if (m_listener != nullptr && group != kNoDxf) {
        TracedField field;
        field.target = &value;
        field.group = group;
        field.given = keep;
        field.role = TracedField::Role::Name;
        field.omitted = omitted;
        m_listener->field(field);
        return;
    }
    if (!keep || group == kNoDxf || stopped()) {
        return;
    }
    auto resolved = dxfName(value.value);
    if (!resolved.has_value()) {
        unreadable(value.value);
        return;
    }
    if (omitted.empty() || !core::sameTableName(*resolved, omitted)) {
        add(group, *std::move(resolved));
    }
}

void GroupsOut::linetypeName(const Handle& handle, std::optional<std::int16_t> index, Dxf group) {
    if (m_listener != nullptr) {
        traceComputed(group, true, std::nullopt);
        return;
    }
    if (stopped()) {
        return;
    }
    std::uint64_t record = handle.value;
    if (index.has_value()) {
        constexpr std::int16_t kByLayer = 32767;
        constexpr std::int16_t kByBlock = 32766;
        if (*index == kByLayer || *index == kByBlock) {
            add(group, *index == kByLayer ? "BYLAYER" : "BYBLOCK");
            return;
        }
        if (*index < 0 || static_cast<std::size_t>(*index) >= m_context.linetypeIndices.size()) {
            unreadable(0);
            return;
        }
        record = m_context.linetypeIndices[static_cast<std::size_t>(*index)].value;
    }

    auto resolved = dxfName(record);
    if (!resolved.has_value()) {
        unreadable(record);
        return;
    }
    // AutoCAD uses these spellings in MLINESTYLE, regardless of the record name.
    if (core::sameTableName(*resolved, "BYLAYER")) {
        *resolved = "BYLAYER";
    } else if (core::sameTableName(*resolved, "BYBLOCK")) {
        *resolved = "BYBLOCK";
    }
    add(group, *std::move(resolved));
}

void GroupsOut::objectHandle(Handle& value, Dxf group) {
    if (!trace(value, group, 0, TracedField::Role::ObjectHandle) && keepNext()) {
        add(group, hex(value.value));
    }
}

void GroupsOut::color(CmColor& value, ColorGroups groups) {
    if (m_listener != nullptr) {
        traceColor(&value, nullptr, groups);
        return;
    }
    if (!keepNext()) {
        return;
    }
    add(groups.index, format(colorIndex(value)));
    if ((value.rgb >> kColorMethodShift) == kTrueColorMethod) {
        add(groups.rgb, format(value.rgb & kRgbMask));
    }
    if (value.name.has_value()) {
        // A book colour is "BOOK$COLOR" (LibreDWG, dxf_CMC).
        std::u16string name = value.bookName.has_value() ? *value.bookName + u"$" : u"";
        name += *value.name;
        add(groups.name, dxfValue(toWtf8(name)));
    }
}

void GroupsOut::color(EnColor& value, Handle& book, ColorGroups groups) {
    if (m_listener != nullptr) {
        traceColor(&value, &book, groups);
        return;
    }
    if (!keepNext() || stopped()) {
        return;
    }
    const std::uint16_t index = value.colorNumber & kEnColorIndexMask;
    const bool hasRgb = (value.colorNumber & EnColor::kHasRgb) != 0;
    const bool hasBook = (value.colorNumber & EnColor::kHasBookColor) != 0;
    if (index != kByLayerIndex || hasRgb || hasBook) {
        add(groups.index, format(index));
    }
    if (hasRgb && !hasBook) {
        add(groups.rgb, format(value.rgb & kRgbMask));
    }
    if (hasBook && groups.name != kNoDxf) {
        // The name, and the true colour, of a book colour are in its DBCOLOR
        // object. That object stays raw in 0.8.3 (docs/adr/0062, point 11):
        // the resolver gives no name, and the entity stays raw (decision A
        // of #1211). When DBCOLOR is decoded the 420 must come from it too.
        auto resolved = dxfName(book.value);
        if (!resolved.has_value()) {
            unreadable(book.value);
            return;
        }
        add(groups.name, *std::move(resolved));
    }
    if ((value.colorNumber & EnColor::kHasTransparency) != 0) {
        add(groups.transparency, format(std::bit_cast<std::int32_t>(value.transparency)));
    }
}

void GroupsOut::binary(std::vector<std::uint8_t>& value, Dxf group) {
    if (trace(value, group) || !keepNext()) {
        return;
    }
    const std::span<const std::uint8_t> bytes = value;
    for (std::size_t start = 0; start < bytes.size(); start += kBinaryChunk) {
        add(group, hexBytes(bytes.subspan(start, std::min(kBinaryChunk, bytes.size() - start))));
    }
}

void GroupsOut::xdata(Xdata& value) {
    if (m_listener != nullptr) {
        TracedField field;
        field.target = &value;
        field.given = keepNext();
        m_listener->field(field);
        return;
    }
    if (!keepNext()) {
        return;
    }
    // The point codes 10-13 give 1010/1020/1030 to 1013/1023/1033.
    constexpr Dxf kXdataBase = 1000;
    constexpr int kAxisStep = 10;
    for (auto& app : value) {
        if (stopped()) {
            return;
        }
        if (std::ranges::find(m_takenXdata, app.application.value) != m_takenXdata.end()) {
            continue;
        }
        auto application = dxfName(app.application.value);
        if (!application.has_value()) {
            unreadable(app.application.value);
            return;
        }
        m_trailing.push_back({1001, *std::move(application)});
        for (const auto& item : app.items) {
            const auto code = static_cast<Dxf>(kXdataBase + item.code);
            switch (item.code) {
                case XdataItem::kString:
                    m_trailing.push_back({code, dxfValue(item.text)});
                    continue;
                case XdataItem::kBrace:
                    m_trailing.push_back({code, item.closing ? "}" : "{"});
                    continue;
                case XdataItem::kLayer: {
                    auto layer = dxfName(item.handle);
                    if (!layer.has_value()) {
                        unreadable(item.handle);
                        return;
                    }
                    m_trailing.push_back({code, *std::move(layer)});
                    continue;
                }
                case XdataItem::kBinary:
                    m_trailing.push_back({code, hexBytes(item.bytes)});
                    continue;
                case XdataItem::kHandle:
                    m_trailing.push_back({code, hex(item.handle)});
                    continue;
                case XdataItem::kShort:
                    m_trailing.push_back({code, format(item.shortValue)});
                    continue;
                case XdataItem::kLong:
                    m_trailing.push_back({code, format(item.longValue)});
                    continue;
                default:
                    break;
            }
            if (item.code >= XdataItem::kPoint && item.code <= XdataItem::kDirection) {
                for (std::size_t axis = 0; axis < item.point.size(); ++axis) {
                    m_trailing.push_back(
                        {static_cast<Dxf>(code + kAxisStep * static_cast<int>(axis)),
                         formatNumber(item.point.at(axis))});
                }
                continue;
            }
            m_trailing.push_back({code, formatNumber(item.real)});
        }
    }
}

const XdataApp* GroupsOut::takeXdata(const Xdata& value, std::string_view application) {
    for (const auto& app : value) {
        if (m_listener != nullptr) {
            if (m_listener->isApplication(app.application.value, application)) {
                m_listener->taken(app.application.value);
                return &app;
            }
            continue;
        }
        // A name that cannot be read is for xdata(), which gives no groups.
        if (m_context.nameOf(app.application.value) == application) {
            m_takenXdata.push_back(app.application.value);
            return &app;
        }
    }
    return nullptr;
}

void GroupsOut::subclass(std::string_view marker) {
    const bool keep = keepNext();
    if (m_listener != nullptr) {
        traceComputed(100, keep, std::string(marker));
    } else if (keep) {
        add(100, std::string(marker));
    }
}

void GroupsOut::beginOrder() {
    assert(!m_inOrder);
    m_inOrder = true;
    m_orderStart = m_entries.size();
    m_rank = 0;
    if (m_listener != nullptr) {
        m_listener->beginOrder();
    }
}

void GroupsOut::rank(int rank) {
    assert(m_inOrder);
    m_rank = rank;
    if (m_listener != nullptr) {
        m_listener->rank(rank);
    }
}

void GroupsOut::endOrder() {
    assert(m_inOrder);
    const auto start = m_entries.begin() + static_cast<std::ptrdiff_t>(m_orderStart);
    std::stable_sort(start, m_entries.end(),
                     [](const Entry& left, const Entry& right) { return left.rank < right.rank; });
    m_inOrder = false;
    m_rank = 0;
    if (m_listener != nullptr) {
        m_listener->endOrder();
    }
}

void GroupsOut::beginUnit() {
    assert(!m_inUnit);
    m_inUnit = true;
    m_unitDropped = false;
    m_unitStart = m_entries.size();
}

void GroupsOut::endUnit() {
    assert(m_inUnit);
    m_inUnit = false;
    m_unitDropped = false;
}

std::optional<PolylineWidths> GroupsOut::polylineWidths(std::uint64_t parent) const {
    return m_context.polylineWidths ? m_context.polylineWidths(parent) : std::nullopt;
}

void GroupsOut::leaderTextExtents(std::uint64_t annotation) {
    if (m_listener != nullptr) {
        traceComputed(40, true, std::nullopt);
        traceComputed(41, true, std::nullopt);
        return;
    }
    if (stopped()) {
        return;
    }
    const auto extents = m_context.mtextExtents ? m_context.mtextExtents(annotation) : std::nullopt;
    if (!extents) {
        unreadable(annotation);
        return;
    }
    dxfOnly(40, extents->height);
    dxfOnly(41, extents->width);
}

void GroupsOut::spaceOwner(std::uint8_t entityMode, Dxf group) {
    // Mode 3 is not used by AutoCAD (ACadSharp, readEntityMode): like the
    // model space, it has no owner handle.
    const bool keep = keepNext();
    if (m_listener != nullptr) {
        traceComputed(group, keep, std::nullopt);
    } else if (keep) {
        add(group,
            hex(entityMode == kPaperSpaceMode ? m_context.paperSpace : m_context.modelSpace));
    }
}

void GroupsOut::paperSpaceFlag(std::uint8_t entityMode, const Handle& owner, Dxf group) {
    const bool keep = keepNext();
    if (m_listener != nullptr) {
        traceComputed(group, false, std::nullopt);
        return;
    }
    if (!keep) {
        return;
    }
    const bool paper =
        entityMode == kPaperSpaceMode ||
        (entityMode == kOwnedMode && m_context.inPaperSpace && m_context.inPaperSpace(owner.value));
    if (paper) {
        add(group, "1");
    }
}

void GroupsOut::blockData(std::uint8_t entityMode, const Handle& owner, BlockData& data) {
    if (m_listener != nullptr || stopped()) {
        return;
    }
    std::uint64_t record = owner.value;
    if (entityMode != kOwnedMode) {
        record = entityMode == kPaperSpaceMode ? m_context.paperSpace : m_context.modelSpace;
    }
    // Its name is asked too: a record that stays raw keeps raw its BLOCK.
    std::optional<std::string> name = dxfName(record);
    std::optional<BlockData> found;
    if (name.has_value() && m_context.blockData) {
        found = m_context.blockData(record);
        if (found.has_value()) {
            found->name = *std::move(name);
            found->path = dxfValue(found->path);
            found->description = dxfValue(found->description);
        }
    }
    if (!found.has_value()) {
        unreadable(record);
        return;
    }
    data = *std::move(found);
}

void GroupsOut::blockName(const Handle& record, const std::string& stored, Dxf group) {
    if (m_listener != nullptr) {
        traceComputed(group, keepNext(), std::nullopt);
        return;
    }
    std::string name = m_context.nameOf(record.value).value_or(stored);
    text(name, group);
}

DescribedGroups GroupsOut::finish() && {
    assert(!m_inOrder && !m_inUnit);
    DescribedGroups result;
    result.droppedUnits = std::move(m_droppedUnits);
    if (m_unreadable.has_value()) {
        result.unreadableName = m_unreadable;
        return result;
    }
    result.groups.reserve(m_entries.size() + m_trailing.size());
    if (m_context.markComputed) {
        for (const auto& entry : m_entries) {
            result.computed.push_back(entry.computed);
        }
        result.computed.resize(m_entries.size() + m_trailing.size());
    }
    for (auto& entry : m_entries) {
        result.groups.push_back(std::move(entry.group));
    }
    for (auto& group : m_trailing) {
        result.groups.push_back(std::move(group));
    }
    result.spline = std::move(m_spline);
    return result;
}

// ---------------------------------------------------------------------------
// recodeObject
// ---------------------------------------------------------------------------

std::optional<BitDifference> firstDifference(const ObjectBits& original, const BitWriter& data,
                                             const BitWriter& strings, const BitWriter& handles) {
    if (auto bit = differenceIn(original.data, data)) {
        return BitDifference{Stream::Data, *bit};
    }
    if (auto bit = differenceIn(original.strings, strings)) {
        return BitDifference{Stream::Strings, *bit};
    }
    if (auto bit = differenceIn(original.handles, handles)) {
        return BitDifference{Stream::Handles, *bit};
    }
    return std::nullopt;
}

}  // namespace tg::io::dwg
