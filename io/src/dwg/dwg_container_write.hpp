// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 53abe12 (v3.8.67):
// src/ACadSharp/IO/DWG/DwgStreamWriters/DwgFileHeaderWriterAC18.cs and
// src/ACadSharp/IO/DWG/DwgStreamWriters/DwgFileHeaderWriterBase.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).

#pragma once

#include "dwg_container.hpp"
#include "tg/io/result.hpp"

#include <cstdint>
#include <string>

// The 2004 container of a DWG file, written: the inverse of readContainer
// (docs/adr/0062, point 6). Internal to io.
namespace tg::io::dwg {

/// The limits of writeContainer: those of readContainer, or smaller ones for
/// the tests.
struct ContainerLimits {
    std::uint64_t maxSectionSize{kMaxSectionSize};
    std::uint64_t maxRatio{kMaxRatio};
};

/// The DWG file with the sections of `container`, in their order.
///
/// Precondition: the version is AC1024, AC1027 or AC1032, the names are
/// unique, and AcDb:Preview, AcDb:SummaryInfo and AcDb:AppInfo are present
/// (the file header has their addresses).
///
/// The same container gives the same bytes, and readContainer() gives it
/// back. In 2010 and 2013 the file has one maintenance version, byte 0x0B:
/// acadMaintenanceVersion must be the same number. Section names have at
/// most 64 bytes and no zero byte.
///
/// The section with the empty name, which AutoCAD puts first, has the number
/// 0, and the others count down to 1 in their order. The writer does not add
/// it: a drawing without it is read back without it. In the file the pages of
/// AcDb:SummaryInfo, AcDb:Preview, AcDb:AppInfo and AcDb:AppInfoHistory come
/// first, as in AutoCAD. The address of an empty section is 0.
///
/// The images of AcDb:Preview have their address in the file inside the
/// section, whose bytes are written as they are: the section goes where those
/// addresses are right, also in a drawing of a program that has other pages
/// before it. The padding of the page before it, normally AcDb:SummaryInfo,
/// fills the room; when none of the stored sections fits there, the room is a
/// gap of the page map. A preview keeps the usual place when it has no images,
/// and when no place makes its addresses right: images outside the section,
/// pages not at a multiple of 0x20, or more than 256 MiB before it.
///
/// Errors: TooLarge, "the drawing is too large for a DWG file", for a file
/// that readContainer() would refuse as too large: a section, with the
/// padding of its pages, beyond 256 MiB, or sections, padding and maps
/// beyond 64 times the file.
[[nodiscard]] Result<std::string> writeContainer(const Container& container);

/// The same, with other limits.
[[nodiscard]] Result<std::string> writeContainer(const Container& container,
                                                 const ContainerLimits& limits);

}  // namespace tg::io::dwg
