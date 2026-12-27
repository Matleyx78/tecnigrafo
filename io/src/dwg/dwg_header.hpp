// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "dwg_container.hpp"
#include "dwg_describe.hpp"
#include "dwg_header_vars.hpp"
#include "dwg_io.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/result.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The header variables of a DWG as the HEADER section of its DXF: the frame
// of the AcDb:Header section, and the order of AutoCAD. The variables are
// described in dwg_header_vars.hpp: PT11 of the 0.8.3 has the first part, PT12
// the second one.
namespace tg::io::dwg {

/// The header of the file.
struct DwgHeader {
    std::string version;                      ///< $ACADVER
    Version format{Version::AC1032};          ///< the same version
    std::uint32_t acadMaintenanceVersion{0};  ///< $ACADMAINTVER
    std::string codePage;                     ///< $DWGCODEPAGE
    std::uint64_t handleSeed{1};              ///< $HANDSEED: the first free handle
    std::optional<HeaderVars> variables;      ///< of AcDb:Header, if it can be read
    std::string unreadable;                   ///< why it cannot, or ""
};

/// The name of $DWGCODEPAGE for the code page number of the file (Container).
/// The texts of these versions are UTF-16, so the name decides nothing in
/// reading: 0, and a number that no code page has, give ANSI_1252.
[[nodiscard]] std::string_view codePageName(std::uint16_t number);

/// Reads the variables of the AcDb:Header section, decompressed.
/// `maintenanceVersion` is the byte of Container. A section without its first
/// sentinel, or whose size or streams do not fit it, is Malformed, with line
/// 0: "damaged DWG file: the header section is damaged"; the other errors are
/// those of BitIn. If the HeaderRootHandles cannot be read they stay null, and
/// it is no error. What follows them, and the CRC, are not looked at: PT12
/// reads them.
[[nodiscard]] Result<HeaderVars> readHeaderVars(std::span<const std::uint8_t> section,
                                                Version version, std::uint8_t maintenanceVersion);

/// The header of the file, of version `format`; highestHandle is the last one
/// of the handle map. If its section cannot be read the header has no
/// variables, as an object that cannot be read has no groups: the drawing
/// opens, and the bytes stay in the document.
/// Precondition: highestHandle < 2^63.
[[nodiscard]] DwgHeader readHeader(const Container& container, Version format,
                                   std::uint64_t highestHandle);

/// A variable without groups, because the name it asks cannot be read.
struct UnreadableVariable {
    std::string name;             ///< in the DXF: "$CLAYER"
    std::string_view recordType;  ///< of what it should name, in the DXF: "LAYER"
    std::uint64_t record{0};      ///< the handle of what it names

    friend bool operator==(const UnreadableVariable&, const UnreadableVariable&) = default;
};

/// What the header gives to the DXF.
struct HeaderGroups {
    /// The groups of the HEADER section, without the 0 SECTION / 2 HEADER /
    /// 0 ENDSEC groups, in the order of AutoCAD.
    core::RawGroups groups;
    std::vector<UnreadableVariable> unreadable;  ///< in the order of the bits
};

/// `context` answers after every object that stays raw is known (PT10, point
/// 1.3).
[[nodiscard]] HeaderGroups headerGroups(const DwgHeader& header, const GroupsContext& context);

/// Puts the variables of HEADER in the order in which AutoCAD writes them,
/// which is the same in the three versions. One that is not in that order goes
/// last. Precondition: the first group, if any, is a 9.
[[nodiscard]] core::RawGroups inHeaderOrder(core::RawGroups groups);

}  // namespace tg::io::dwg
