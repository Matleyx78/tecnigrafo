// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/document.hpp"
#include "tg/io/dwg.hpp"

#include <gtest/gtest.h>

// Save-loss reporting (PT7).
namespace tg::io::dwg {

namespace {

TEST(DwgLosses, ReportsNoLossesUntilTheyCanBeCalculated) {
    const auto result = io::saveLosses(core::Document{}, SaveFormat::Dxf);
    ASSERT_TRUE(result.ok()) << result.error().message;
    EXPECT_TRUE(result.value().empty());
}

}  // namespace

}  // namespace tg::io::dwg
