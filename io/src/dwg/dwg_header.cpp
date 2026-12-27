// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The numbers of the code pages follow LibreDWG 0.15 (a8f182c): src/codepages.h.
// Copyright (C) 2023 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_header.hpp"

#include "../dxf_entities.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace tg::io::dwg {
namespace {

constexpr std::string_view kWesternCodePage = "ANSI_1252";

constexpr std::array<std::pair<std::uint16_t, std::string_view>, 14> kWindowsCodePages{{
    {std::uint16_t{28}, "ANSI_1250"},
    {std::uint16_t{29}, "ANSI_1251"},
    {std::uint16_t{30}, kWesternCodePage},
    {std::uint16_t{32}, "ANSI_1253"},
    {std::uint16_t{33}, "ANSI_1254"},
    {std::uint16_t{34}, "ANSI_1255"},
    {std::uint16_t{35}, "ANSI_1256"},
    {std::uint16_t{36}, "ANSI_1257"},
    {std::uint16_t{37}, "ANSI_874"},
    {std::uint16_t{38}, "ANSI_932"},
    {std::uint16_t{39}, "ANSI_936"},
    {std::uint16_t{40}, "ANSI_949"},
    {std::uint16_t{41}, "ANSI_950"},
    {std::uint16_t{44}, "ANSI_1258"},
}};

}  // namespace

std::string_view codePageName(std::uint16_t number) {
    for (const auto& [windows, name] : kWindowsCodePages) {
        if (windows == number) {
            return name;
        }
    }
    return kWesternCodePage;
}

DwgHeader readHeader(const Container& container, std::uint64_t highestHandle) {
    assert(highestHandle < std::numeric_limits<std::uint64_t>::max());
    return {container.version, std::string{codePageName(container.codePage)}, highestHandle + 1};
}

core::RawGroups headerGroups(const DwgHeader& header, const GroupsContext& /*context*/) {
    return {
        {9, "$ACADVER"},      {1, header.version}, {9, "$DWGCODEPAGE"},
        {3, header.codePage}, {9, "$HANDSEED"},    {5, handleText(header.handleSeed)},
    };
}

}  // namespace tg::io::dwg
