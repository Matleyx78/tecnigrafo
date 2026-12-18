// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgLZ77AC18Decompressor.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).

#include "dwg_lz77.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

// Opcodes of the stream (DwgLZ77AC18Decompressor.DecompressToDest).
constexpr std::uint32_t kEndOfStream = 0x11;
// Above it, the first opcode is a literal run of opcode - 0x11 bytes.
constexpr std::uint32_t kFirstLiteralBias = 0x11;
// 0x10 to 0x1F: a copy with a two-byte offset above 0x4000.
constexpr std::uint32_t kFarCopyFirst = 0x10;
// 0x20 to 0x3F: a copy with a two-byte offset.
constexpr std::uint32_t kLongCopyFirst = 0x20;
// 0x40 to 0xFF: a short copy, length in the high nibble.
constexpr std::uint32_t kShortCopyFirst = 0x40;
constexpr std::uint32_t kFarCopyLengthBits = 0x07;
constexpr std::uint32_t kFarCopyOffsetBit = 0x08;
constexpr unsigned kFarCopyOffsetShift = 11;
constexpr std::uint64_t kFarCopyOffsetBase = 0x4000;
constexpr std::uint32_t kLongCopyLengthBits = 0x1F;
// A literal length of 0 in the low nibble continues in the next bytes: each
// 0x00 adds 0xFF, the first other byte adds itself and ends the length.
constexpr std::uint32_t kLiteralLengthBits = 0x0F;
constexpr std::uint64_t kLengthByteStep = 0xFF;
// Literal runs announced by an opcode are at least three bytes long, and
// copies at least two (readCompressedBytes, literalCount + 3).
constexpr std::uint64_t kLiteralLengthMinimum = 3;
constexpr std::uint64_t kCopyLengthMinimum = 2;
constexpr std::uint32_t kNextLiteralsBits = 0x03;

const char* const kEndsEarly = "damaged DWG file: the LZ77 data ends too early";
const char* const kBeforeStart =
    "damaged DWG file: an LZ77 copy starts before the beginning of the data";
const char* const kTooLong = "damaged DWG file: the LZ77 data is longer than its page";

// One decompression: the input cursor, the output and the first error.
class Decompressor {
public:
    Decompressor(std::span<const std::uint8_t> input, std::size_t maxOutput)
        : m_input(input), m_maxOutput(maxOutput) {}

    [[nodiscard]] Result<std::vector<std::uint8_t>> run() {
        if (!decompress()) {
            return Error{m_kind, 0, std::move(m_error)};
        }
        return std::move(m_output);
    }

private:
    // The loop of DecompressToDest; false on the first error.
    [[nodiscard]] bool decompress() {
        std::uint32_t opcode = 0;
        if (!readByte(opcode)) {
            return false;
        }
        if (opcode > kFirstLiteralBias) {
            if (!copyLiterals(opcode - kFirstLiteralBias) || !readByte(opcode)) {
                return false;
            }
        }
        if ((opcode & ~kLiteralLengthBits) == 0) {
            std::uint64_t count = 0;
            if (!literalLength(opcode, count) || !copyLiterals(count) || !readByte(opcode)) {
                return false;
            }
        }
        while (opcode != kEndOfStream) {
            if (opcode < kFarCopyFirst) {
                // ACadSharp would compute a negative length and throw.
                m_error = "damaged DWG file: the LZ77 data has an invalid opcode " + hex(opcode);
                return false;
            }
            std::uint64_t length = 0;
            std::uint64_t offset = 0;
            std::uint32_t next = opcode;
            if (opcode >= kShortCopyFirst) {
                std::uint32_t second = 0;
                if (!readByte(second)) {
                    return false;
                }
                length = (opcode >> 4U) - 1;
                offset = (((opcode >> 2U) & 3U) | (std::uint64_t{second} << 2U)) + 1;
            } else if (opcode < kLongCopyFirst) {
                if (!copyLength(opcode, kFarCopyLengthBits, length) ||
                    !twoByteOffset(next, offset)) {
                    return false;
                }
                offset |= std::uint64_t{opcode & kFarCopyOffsetBit} << kFarCopyOffsetShift;
                offset += kFarCopyOffsetBase;
            } else {
                if (!copyLength(opcode, kLongCopyLengthBits, length) ||
                    !twoByteOffset(next, offset)) {
                    return false;
                }
                offset += 1;
            }
            if (!copyBack(length, offset)) {
                return false;
            }
            std::uint64_t literals = next & kNextLiteralsBits;
            opcode = next;
            if (literals == 0) {
                if (!readByte(opcode)) {
                    return false;
                }
                if ((opcode & ~kLiteralLengthBits) == 0) {
                    if (!literalLength(opcode, literals)) {
                        return false;
                    }
                }
            }
            if (literals > 0) {
                if (!copyLiterals(literals) || !readByte(opcode)) {
                    return false;
                }
            }
        }
        return true;
    }

    [[nodiscard]] bool readByte(std::uint32_t& value) {
        if (m_position >= m_input.size()) {
            m_error = kEndsEarly;
            return false;
        }
        value = m_input[m_position];
        ++m_position;
        return true;
    }

    // The bytes that continue a length (literalCount, readCompressedBytes):
    // their sum, without the final byte's own bias.
    [[nodiscard]] bool lengthBytes(std::uint64_t& sum) {
        std::uint32_t byte = 0;
        if (!readByte(byte)) {
            return false;
        }
        while (byte == 0) {
            sum += kLengthByteStep;
            if (!readByte(byte)) {
                return false;
            }
        }
        sum += byte;
        return true;
    }

    // literalCount + 3: a literal run announced by an opcode 0x00 to 0x0F.
    [[nodiscard]] bool literalLength(std::uint32_t opcode, std::uint64_t& count) {
        count = opcode & kLiteralLengthBits;
        if (count == 0) {
            count = kLiteralLengthBits;
            if (!lengthBytes(count)) {
                return false;
            }
        }
        count += kLiteralLengthMinimum;
        return true;
    }

    // readCompressedBytes: the length of a far or long copy.
    [[nodiscard]] bool copyLength(std::uint32_t opcode, std::uint32_t validBits,
                                  std::uint64_t& length) {
        length = opcode & validBits;
        if (length == 0) {
            length = validBits;
            if (!lengthBytes(length)) {
                return false;
            }
        }
        length += kCopyLengthMinimum;
        return true;
    }

    // twoByteOffset: the offset in the next two bytes, and the first of them,
    // whose low bits count the literals that follow the copy.
    [[nodiscard]] bool twoByteOffset(std::uint32_t& first, std::uint64_t& offset) {
        std::uint32_t second = 0;
        if (!readByte(first) || !readByte(second)) {
            return false;
        }
        offset = (std::uint64_t{first} >> 2U) | (std::uint64_t{second} << 6U);
        return true;
    }

    [[nodiscard]] bool fits(std::uint64_t count) {
        if (count > m_maxOutput - m_output.size()) {
            m_error = kTooLong;
            m_kind = Error::Kind::TooLarge;
            return false;
        }
        return true;
    }

    [[nodiscard]] bool copyLiterals(std::uint64_t count) {
        if (count > m_input.size() - m_position) {
            m_error = kEndsEarly;
            return false;
        }
        if (!fits(count)) {
            return false;
        }
        const auto literals = m_input.subspan(m_position, static_cast<std::size_t>(count));
        m_output.insert(m_output.end(), literals.begin(), literals.end());
        m_position += literals.size();
        return true;
    }

    // A copy from offset bytes back; it may overlap the bytes it writes, so
    // a short offset repeats the last bytes.
    [[nodiscard]] bool copyBack(std::uint64_t length, std::uint64_t offset) {
        if (offset > m_output.size()) {
            m_error = kBeforeStart;
            return false;
        }
        if (!fits(length)) {
            return false;
        }
        const auto back = static_cast<std::size_t>(offset);
        for (std::uint64_t index = 0; index < length; ++index) {
            const std::uint8_t byte = m_output[m_output.size() - back];
            m_output.push_back(byte);
        }
        return true;
    }

    static std::string hex(std::uint32_t byte) {
        const char* const digits = "0123456789ABCDEF";
        std::string text = "0x";
        text += digits[(byte >> 4U) & 0xFU];
        text += digits[byte & 0xFU];
        return text;
    }

    std::span<const std::uint8_t> m_input;
    std::size_t m_position{0};
    std::size_t m_maxOutput;
    std::vector<std::uint8_t> m_output;
    std::string m_error;
    Error::Kind m_kind{Error::Kind::Malformed};
};

}  // namespace

Result<std::vector<std::uint8_t>> decompressLz77(std::span<const std::uint8_t> input,
                                                 std::size_t maxOutput) {
    return Decompressor{input, maxOutput}.run();
}

}  // namespace tg::io::dwg
