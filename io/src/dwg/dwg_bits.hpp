// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/
// and src/ACadSharp/IO/DWG/DwgStreamWriters/ (DwgStreamReader*, DwgStreamWriter*).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#pragma once

#include "tg/io/result.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {

using Point2 = std::array<double, 2>;
using Point3 = std::array<double, 3>;

// SN: 16-byte sentinel, per ACadSharp IDwgStreamReader.cs and ReadSentinel().
using Sentinel = std::array<std::uint8_t, 16>;

struct HandleReference {
    std::uint8_t code{};
    std::uint64_t value{};  // Absolute, even for an on-wire relative code.

    friend bool operator==(const HandleReference&, const HandleReference&) = default;
};

struct CmColor {
    std::int16_t index{};
    std::uint32_t rgb{};  // Includes the DWG color method in the high byte.
    std::uint8_t reservedFlags{};
    std::optional<std::u16string> name;
    std::optional<std::u16string> bookName;

    friend bool operator==(const CmColor&, const CmColor&) = default;
};

struct EnColor {
    // Includes the ACI and the flags. A book-color handle lives in the handle
    // stream and is read separately as H.
    static constexpr std::uint16_t kHasTransparency = 0x2000;
    static constexpr std::uint16_t kHasBookColor = 0x4000;
    static constexpr std::uint16_t kHasRgb = 0x8000;

    std::uint16_t colorNumber{};
    std::uint32_t rgb{};
    std::uint32_t transparency{};  // Encoded alpha and transparency method.

    friend bool operator==(const EnColor&, const EnColor&) = default;
};

/// An AC1024+ stream over borrowed bytes. Bits within each byte are MSB first.
/// The optional end bit is exclusive. Precondition: position <= end <= bytes.size()*8.
class BitReader {
public:
    explicit BitReader(std::span<const std::uint8_t> bytes, std::size_t position = 0,
                       std::optional<std::size_t> end = std::nullopt);

    [[nodiscard]] std::size_t position() const { return m_position; }

    [[nodiscard]] std::size_t remaining() const { return m_end - m_position; }

    [[nodiscard]] Result<bool> readB();
    [[nodiscard]] Result<std::uint8_t> readBB();
    [[nodiscard]] Result<std::uint8_t> read3B();
    [[nodiscard]] Result<std::int16_t> readBS();
    [[nodiscard]] Result<std::int32_t> readBL();
    [[nodiscard]] Result<std::uint64_t> readBLL();
    [[nodiscard]] Result<double> readBD();
    [[nodiscard]] Result<std::uint8_t> readRC();
    [[nodiscard]] Result<std::int16_t> readRS();
    [[nodiscard]] Result<std::int32_t> readRL();
    [[nodiscard]] Result<double> readRD();
    [[nodiscard]] Result<Point2> read2RD();
    [[nodiscard]] Result<Point3> read3RD();
    [[nodiscard]] Result<Point2> read2BD();
    [[nodiscard]] Result<Point3> read3BD();
    [[nodiscard]] Result<std::int64_t> readMC();
    [[nodiscard]] Result<std::uint32_t> readMS();
    [[nodiscard]] Result<std::uint64_t> readUMC();
    [[nodiscard]] Result<double> readDD(double defaultValue);
    [[nodiscard]] Result<double> readBT();
    [[nodiscard]] Result<Point3> readBE();
    [[nodiscard]] Result<std::uint16_t> readOT();
    [[nodiscard]] Result<HandleReference> readH(std::uint64_t objectHandle = 0);
    // TV uses the TU wire form in AC1024+. Keep the UTF-16 code units intact.
    [[nodiscard]] Result<std::u16string> readTV();
    [[nodiscard]] Result<std::u16string> readTU();
    // With a separate string stream, the flags are in this stream and the
    // names are in strings. The default uses this stream for both.
    [[nodiscard]] Result<CmColor> readCMC(BitReader* strings = nullptr);
    [[nodiscard]] Result<EnColor> readENC();
    [[nodiscard]] Result<Sentinel> readSN();

private:
    // Only call takeBits after checking that the requested bits are available.
    [[nodiscard]] std::uint8_t takeBits(unsigned count);
    [[nodiscard]] Result<std::uint8_t> readBits(unsigned count);
    [[nodiscard]] Result<std::uint64_t> readLittleEndian(unsigned byteCount);
    [[nodiscard]] Result<std::uint64_t> readModular(bool signedValue, bool& negative);

    template <std::size_t Size>
    [[nodiscard]] Result<std::array<double, Size>> readPoint(Result<double> (BitReader::*read)());

    std::span<const std::uint8_t> m_bytes;
    std::size_t m_position;
    std::size_t m_end;
};

/// The AC1024+ encodings with a growing buffer. Unused bits in the last byte
/// are zero; position() is the number of bits written, before padding.
class BitWriter {
public:
    [[nodiscard]] std::size_t position() const { return m_position; }

    [[nodiscard]] std::span<const std::uint8_t> bytes() const { return m_bytes; }

    void writeB(bool value);
    void writeBB(std::uint8_t value);  // Precondition: value fits in two bits.
    void write3B(std::uint8_t value);  // Precondition: value fits in three bits.
    void writeBS(std::int16_t value);
    void writeBL(std::int32_t value);
    void writeBLL(std::uint64_t value);  // Precondition: value fits in seven bytes.
    void writeBD(double value);
    void writeRC(std::uint8_t value);
    void writeRS(std::int16_t value);
    void writeRL(std::int32_t value);
    void writeRD(double value);
    void write2RD(const Point2& value);
    void write3RD(const Point3& value);
    void write2BD(const Point2& value);
    void write3BD(const Point3& value);
    void writeMC(std::int64_t value);
    void writeMS(std::uint32_t value);  // Precondition: value fits in two 15-bit words.
    void writeUMC(std::uint64_t value);
    void writeDD(double value, double defaultValue);
    void writeBT(double value);
    void writeBE(const Point3& value);
    void writeOT(std::uint16_t value);
    // Precondition: the reference's code can encode value from objectHandle.
    void writeH(HandleReference reference, std::uint64_t objectHandle = 0);
    // Precondition for TV, TU and color names: at most 65535 UTF-16 code units.
    void writeTV(std::u16string_view value);
    void writeTU(std::u16string_view value);
    void writeCMC(const CmColor& value, BitWriter* strings = nullptr);
    void writeENC(const EnColor& value);
    void writeSN(const Sentinel& value);

private:
    void writeBits(std::uint8_t value, unsigned count);
    void writeLittleEndian(std::uint64_t value, unsigned byteCount);

    std::vector<std::uint8_t> m_bytes;
    std::size_t m_position{};
};

}  // namespace tg::io::dwg
