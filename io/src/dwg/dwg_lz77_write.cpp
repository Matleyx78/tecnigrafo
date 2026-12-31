// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamWriters/DwgLZ77AC18Compressor.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).
//
// Unlike ACadSharp, an input of 1 to 3 bytes gives a valid stream: ACadSharp
// writes them without the opcode that announces them.

#include "dwg_lz77.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

// Opcodes of the stream: see dwg_lz77.cpp, which reads them.
constexpr std::uint8_t kEndOfStream = 0x11;
constexpr std::uint8_t kFarCopy = 0x10;
constexpr std::uint8_t kLongCopy = 0x20;
// The first literal run can be announced by its length plus this one.
constexpr std::size_t kFirstLiteralBias = 0x11;
// A literal run announced by an opcode 0x01 to 0x0F has 4 to 18 bytes, the
// opcode plus 3; a longer one has the opcode 0 and the rest of its length.
constexpr std::size_t kLiteralLengthMinimum = 3;
constexpr std::size_t kLongestShortLiterals = 0x12;
// Up to 3 literals after a copy stand in the two low bits of its offset.
constexpr std::size_t kMostInlineLiterals = 3;
// A copy in an opcode has its length minus 2 there, up to these lengths; a
// longer one has the bits at 0 and the rest of its length.
constexpr std::size_t kCopyLengthMinimum = 2;
constexpr std::size_t kLongestLongCopy = 0x21;
constexpr std::size_t kLongestFarCopy = 0x09;
constexpr std::size_t kLengthByteMost = 0xFF;

// A copy of at most 14 bytes from at most 0x400 back takes two bytes, one
// from at most 0x4000 back three, and from there to 0xBFFF back a far copy.
constexpr std::size_t kLongestShortCopy = 0x0E;
constexpr std::size_t kShortCopyReach = 0x400;
constexpr std::size_t kLongCopyReach = 0x4000;
constexpr std::size_t kFarCopyReach = 0xBFFF;

// The search begins after the first literals and stops 0x13 bytes before
// the end (Compress).
constexpr std::size_t kFirstLiterals = 4;
constexpr std::size_t kUnsearchedTail = 0x13;
constexpr std::size_t kShortestMatch = 3;

// The table of the last position of each hash of four bytes.
constexpr std::size_t kTableSize = 0x8000;
constexpr std::size_t kNoPosition = ~std::size_t{0};

struct Match {
    std::size_t length{0};  ///< 0 when there is none
    std::size_t offset{0};  ///< how far back it begins
};

// One compression. Each position is searched at most once, with at most two
// candidates, and the bytes that a match compares are skipped after it: the
// steps grow linearly with the input.
class Compressor {
public:
    explicit Compressor(std::span<const std::uint8_t> input) : m_input(input) {}

    [[nodiscard]] std::vector<std::uint8_t> run() {
        Match previous;
        std::size_t position = kFirstLiterals;
        while (position + kUnsearchedTail < m_input.size()) {
            const Match match = find(position);
            if (match.length == 0) {
                ++position;
                continue;
            }
            writeCopyAndLiterals(previous, position - m_written);
            position += match.length;
            m_written = position;
            previous = match;
        }
        writeCopyAndLiterals(previous, m_input.size() - m_written);
        // The end of the stream, and two more bytes as AutoCAD writes them.
        m_output.insert(m_output.end(), {kEndOfStream, 0, 0});
        return std::move(m_output);
    }

private:
    // compressChunk: the earlier bytes equal to those at position, if any.
    [[nodiscard]] Match find(std::size_t position) {
        std::size_t index = hash(position);
        std::size_t candidate = m_table[index];
        if (reaches(candidate, position) && !worthCopying(candidate, position)) {
            // The second place of the table for the same bytes.
            index = (index & 0x7FFU) ^ 0x401FU;
            candidate = m_table[index];
            if (reaches(candidate, position) && !worthCopying(candidate, position)) {
                candidate = kNoPosition;
            }
        }
        m_table[index] = position;
        if (!reaches(candidate, position)) {
            return {};
        }
        std::size_t length = 0;
        while (position + length < m_input.size() &&
               m_input[candidate + length] == m_input[position + length]) {
            ++length;
        }
        return length < kShortestMatch ? Match{} : Match{length, position - candidate};
    }

    [[nodiscard]] static bool reaches(std::size_t candidate, std::size_t position) {
        return candidate != kNoPosition && position - candidate <= kFarCopyReach;
    }

    // Beyond the reach of a short copy the fourth byte must be equal too: a
    // copy of three bytes would take three. It also keeps the opcode of a
    // far copy of three bytes, 0x11, for the end of the stream.
    [[nodiscard]] bool worthCopying(std::size_t candidate, std::size_t position) const {
        return position - candidate <= kShortCopyReach ||
               m_input[position + kShortestMatch] == m_input[candidate + kShortestMatch];
    }

    [[nodiscard]] std::size_t hash(std::size_t position) const {
        std::size_t value = std::size_t{m_input[position + 3]} << 6U;
        value ^= m_input[position + 2];
        value = (value << 5U) ^ m_input[position + 1];
        value = (value << 5U) ^ m_input[position];
        return (value + (value >> 5U)) % kTableSize;
    }

    // The copy found before, whose last bytes say how many literals follow
    // it, and those literals: they are known only at the next copy.
    void writeCopyAndLiterals(const Match& copy, std::size_t literals) {
        const bool isInline = copy.length != 0 && literals <= kMostInlineLiterals;
        if (copy.length != 0) {
            writeCopy(copy, isInline ? literals : 0);
        }
        if (literals != 0 && !isInline) {
            writeLiteralLength(literals);
        }
        const auto bytes = m_input.subspan(m_written, literals);
        m_output.insert(m_output.end(), bytes.begin(), bytes.end());
    }

    void writeLiteralLength(std::size_t length) {
        if (length <= kMostInlineLiterals) {
            // Only the first run of the stream can be so short here.
            put(kFirstLiteralBias + length);
        } else if (length <= kLongestShortLiterals) {
            put(length - kLiteralLengthMinimum);
        } else {
            put(0);
            writeLength(length - kLongestShortLiterals);
        }
    }

    // applyMask: a copy and the number of literals in its low bits.
    void writeCopy(const Match& copy, std::size_t literals) {
        std::size_t offset = copy.offset;
        if (copy.length <= kLongestShortCopy && offset <= kShortCopyReach) {
            --offset;
            put(((copy.length + 1) << 4U) | ((offset & 3U) << 2U) | literals);
            put(offset >> 2U);
            return;
        }
        if (offset <= kLongCopyReach) {
            --offset;
            writeCopyLength(kLongCopy, copy.length, kLongestLongCopy);
        } else {
            offset -= kLongCopyReach;
            assert(copy.length > kShortestMatch);
            writeCopyLength(kFarCopy | ((offset >> 11U) & 8U), copy.length, kLongestFarCopy);
        }
        put(((offset & 0x3FU) << 2U) | literals);
        put((offset >> 6U) & 0xFFU);
    }

    void writeCopyLength(std::size_t opcode, std::size_t length, std::size_t longest) {
        if (length <= longest) {
            put(opcode | (length - kCopyLengthMinimum));
        } else {
            put(opcode);
            writeLength(length - longest);
        }
    }

    // writeLen: a 0 for each 0xFF, then the rest, which is never 0.
    void writeLength(std::size_t length) {
        while (length > kLengthByteMost) {
            put(0);
            length -= kLengthByteMost;
        }
        put(length);
    }

    void put(std::size_t byte) {
        assert(byte <= 0xFF);
        m_output.push_back(static_cast<std::uint8_t>(byte));
    }

    std::span<const std::uint8_t> m_input;
    std::size_t m_written{0};  ///< the input bytes already in the output
    std::vector<std::size_t> m_table = std::vector<std::size_t>(kTableSize, kNoPosition);
    std::vector<std::uint8_t> m_output;
};

}  // namespace

std::vector<std::uint8_t> compressLz77(std::span<const std::uint8_t> input) {
    return Compressor{input}.run();
}

}  // namespace tg::io::dwg
