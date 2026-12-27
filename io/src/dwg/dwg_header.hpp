// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "dwg_container.hpp"
#include "dwg_io.hpp"
#include "tg/core/raw_group.hpp"

#include <cstdint>
#include <string>
#include <string_view>

// The header variables of a DWG as the HEADER section of its DXF. PT10 of the
// 0.8.3 gives only what every DXF needs; PT11 and PT12 read the variables of
// the AcDb:Header section.
namespace tg::io::dwg {

/// The header variables read.
struct DwgHeader {
    std::string version;          ///< $ACADVER
    std::string codePage;         ///< $DWGCODEPAGE
    std::uint64_t handleSeed{1};  ///< $HANDSEED: the first free handle
};

/// The name of $DWGCODEPAGE for the code page number of the file (Container).
/// The texts of these versions are UTF-16, so the name decides nothing in
/// reading: a number that is no Windows code page gives ANSI_1252.
[[nodiscard]] std::string_view codePageName(std::uint16_t number);

/// The header of the file; highestHandle is the last one of the handle map.
/// Precondition: highestHandle + 1 is a handle.
[[nodiscard]] DwgHeader readHeader(const Container& container, std::uint64_t highestHandle);

/// The groups of the HEADER section, without the 0 SECTION / 2 HEADER /
/// 0 ENDSEC groups, in the order of AutoCAD. `context` answers after every
/// object that stays raw is known (PT10, point 1.3); no variable of PT10
/// asks a name.
[[nodiscard]] core::RawGroups headerGroups(const DwgHeader& header, const GroupsContext& context);

}  // namespace tg::io::dwg
