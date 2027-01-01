// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// PT4 interfaces for the decompressed sections, inverse to the readers.
// Wire formats: ACadSharp 4ef6c6a (see the source files for provenance).

#include "dwg_bits.hpp"
#include "dwg_classes.hpp"
#include "dwg_container.hpp"
#include "dwg_describe.hpp"
#include "dwg_handles.hpp"
#include "dwg_header_vars.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace tg::io::dwg {

/// The bytes of one object, from its size to its CRC (StoredObject::bytes).
/// Precondition: handles contains whole bytes, and the sizes fit the DWG frame
/// (at most two modular-short words for its size and two words for the string bit count).
[[nodiscard]] std::vector<std::uint8_t> writeObjectFrame(std::uint16_t type, const BitWriter& data,
                                                         const BitWriter& strings,
                                                         const BitWriter& handles);

struct ObjectSections {
    std::vector<std::uint8_t> objects;  ///< AcDb:AcDbObjects
    std::vector<std::uint8_t> handles;  ///< AcDb:Handles
};

/// The frames follow one another in the order given, without gaps. The map,
/// sorted by handle, has their new positions. Precondition: the handles are
/// unique and nonzero, and each object's bytes contain its complete frame.
[[nodiscard]] ObjectSections writeObjects(std::span<const StoredObject> objects);

[[nodiscard]] std::vector<std::uint8_t> writeClasses(std::span<const DwgClass> classes,
                                                     Version version,
                                                     std::uint8_t maintenanceVersion);

/// A partial header writes the first part and the root handles, without the
/// second part. When present, handleTail preserves the opaque trailing bits.
[[nodiscard]] std::vector<std::uint8_t> writeHeaderVars(HeaderVars variables, Version version,
                                                        std::uint8_t maintenanceVersion);

struct FixedSectionData {
    Version version{Version::AC1032};
    std::uint32_t maintenanceVersion{0};  ///< $ACADMAINTVER, including the 2018 extended value
    std::uint16_t codePage{0};            ///< for the caller's container (section text is UTF-16)
    HeaderTime created;
    HeaderTime updated;
    std::uint64_t handleSeed{1};
    std::int16_t measurement{0};  ///< $MEASUREMENT, in AcDb:Template
};

/// The default Preview, SummaryInfo, FileDepList, RevHistory, AuxHeader and
/// Template for a drawing that has none.
[[nodiscard]] std::vector<Section> fixedSections(const FixedSectionData& data);

/// AcDb:AppInfo: the signature of Tecnigrafo.
[[nodiscard]] Section applicationSection(Version version);

/// AcDb:ObjFreeSpace for the packed objects, which begin at section offset 0.
[[nodiscard]] Section freeSpaceSection(Version version, std::size_t objects);

namespace section_write {

/// Copies the significant bits, including a partial final byte if present.
void appendBits(BitWriter& target, const BitWriter& source);

/// Appends data, strings, the string bit count (if any), and the presence bit.
void appendDataAndStrings(BitWriter& target, const BitWriter& data, const BitWriter& strings);

}  // namespace section_write
}  // namespace tg::io::dwg
