// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a: src/ACadSharp/IO/DwgReader.cs (the AC18
// parts: readFileHeaderAC18, readFileMetaData, getPageHeaderData,
// decryptDataSection, getSectionBuffer18) and
// src/ACadSharp/IO/DWG/FileHeaders/DwgFileHeaderAC18.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).

#pragma once

#include "tg/io/result.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The 2004 container of a DWG file, shared by 2010, 2013 and 2018
// (docs/adr/0062, point 6): the encrypted file header, the page map, the
// section map and the pages of each section. Internal to io: readDwg reads
// the sections (docs/tappe/0.8.3/PT10-read-dwg.md).
namespace tg::io::dwg {

/// The limits of readContainer (docs/tappe/0.8.3/PT7-contenitore.md, point
/// 4), which writeContainer keeps too: the bytes of one section with the
/// padding of its pages, and how many times the file its sections, their
/// padding and the maps may decompress to.
inline constexpr std::uint64_t kMaxSectionSize = std::uint64_t{256} << 20U;
inline constexpr std::uint64_t kMaxRatio = 64;

/// One section of the container, decompressed.
struct Section {
    std::string name;                 ///< as in the section map, e.g. "AcDb:Header"
    std::vector<std::uint8_t> bytes;  ///< exactly the size the section map gives
};

/// What readContainer reads from a DWG file.
struct Container {
    std::string version;                 ///< "AC1024", "AC1027" or "AC1032"
    std::uint8_t maintenanceVersion{0};  ///< byte 0x0B of the file
    /// $ACADMAINTVER of the DXF: in 2018 the 32 bits at 0x3C of the file (174
    /// and 378 in the test files, as in their twins), where byte 0x0B is 0;
    /// in 2010 and 2013 byte 0x0B.
    std::uint32_t acadMaintenanceVersion{0};
    std::uint16_t codePage{0};      ///< the code page number at 0x13
    std::vector<Section> sections;  ///< in the order of the section map

    /// The section with this name, or nullptr.
    [[nodiscard]] const Section* section(std::string_view name) const;
};

/// Reads the container of a DWG 2010, 2013 or 2018 file.
///
/// Errors (docs/adr/0062, points 12 and 15), always with line 0:
/// - fewer than 6 bytes, or bytes that do not begin with "AC10" and two
///   digits: Malformed, "not a DWG file";
/// - any other AC10xx: Unsupported, "DWG version AC1021 is not supported:
///   save the drawing as DWG 2010 or later, or as DXF", with the version read;
/// - Malformed, beginning with "damaged DWG file: ": a file shorter than the
///   header ("the file header is incomplete"), a wrong CRC-32 of the
///   encrypted header ("the file header checksum is wrong"), a page whose
///   header and data go beyond the file or beyond its span in the page map,
///   or with a wrong header or checksum, a page map that does not list
///   itself, or a stored page shorter than the bytes it must give ("page <n>
///   is damaged", n as in the page map),
///   damaged LZ77 data or a compressed page shorter than the bytes it must
///   give ("the LZ77 data of page <n> is damaged"), a damaged page map or
///   section map, or a section whose pages do not fit it ("section <name> is
///   damaged"). A page gives at least the bytes up to the next page or to
///   the end of the section, within the largest page of the section;
/// - TooLarge, "the DWG file is too large": a section, with the padding of
///   its pages, or a page larger than 256 MiB, or sections, the padding of
///   their pages and the maps that together decompress to more than 64 times
///   the file, or no memory left.
///
/// Limits (docs/adr/0017, point 7): no recursion on the data, no memory
/// reserved from a number read from the file, no read outside the file, no
/// exception leaves the function.
[[nodiscard]] Result<Container> readContainer(std::span<const std::uint8_t> file);

}  // namespace tg::io::dwg
