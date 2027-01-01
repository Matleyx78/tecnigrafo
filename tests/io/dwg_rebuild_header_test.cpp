// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_header.hpp"
#include "dwg/dwg_header_in.hpp"
#include "dwg/dwg_io.hpp"

#include <gtest/gtest.h>

// Rebuilding DWG headers and table styles (PT16).
namespace tg::io::dwg {

namespace {

TEST(DwgRebuildHeader, RebuildingIsNotAvailableYet) {
    EXPECT_FALSE(rebuildHeader(DwgHeader{}, GroupsContext{}).has_value());
}

}  // namespace

}  // namespace tg::io::dwg
