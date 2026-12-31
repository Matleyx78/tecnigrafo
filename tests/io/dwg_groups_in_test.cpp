// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/io/dwg.hpp"

#include <gtest/gtest.h>

// Rebuilding DWG objects from DXF groups (PT5).
namespace tg::io::dwg {

namespace {

TEST(DwgGroupsIn, RebuildingIsNotAvailableYet) {
    const auto result = io::rebuildDwg("AC1032", {});
    ASSERT_FALSE(result.ok());
    EXPECT_EQ(result.error(),
              (Error{Error::Kind::Unsupported, 0, "rebuilding DWG objects is not available yet"}));
}

}  // namespace

}  // namespace tg::io::dwg
