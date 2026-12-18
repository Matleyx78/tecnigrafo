// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/io/dwg.hpp"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <string_view>

namespace tg::io {
namespace {

TEST(DwgApi, LooksLikeDwgOnTheVersionString) {
    using namespace std::string_view_literals;
    EXPECT_TRUE(looksLikeDwg("AC1032\0\0\0\0\0\x1f"sv));
    EXPECT_TRUE(looksLikeDwg("AC1015"));
    EXPECT_TRUE(looksLikeDwg("AC1024"));
    EXPECT_FALSE(looksLikeDwg("AC10"));
    EXPECT_FALSE(looksLikeDwg("AC103"));
    EXPECT_FALSE(looksLikeDwg("AC10X2"));
    EXPECT_FALSE(looksLikeDwg("  0\r\nSECTION\r\n  2\r\nHEADER\r\n"));
    EXPECT_FALSE(looksLikeDwg(""));
}

TEST(DwgApi, ReadingAndRecodingAreNotImplementedYet) {
    const Error expected{Error::Kind::NotImplemented, 0,
                         "reading DWG files is not implemented yet"};
    const auto read = readDwg("AC1032");
    ASSERT_FALSE(read.ok());
    EXPECT_EQ(read.error(), expected);
    const std::array<std::string, 1> types{"LINE"};
    const auto recoded = recodeDwg("AC1032", types);
    ASSERT_FALSE(recoded.ok());
    EXPECT_EQ(recoded.error(), expected);
    const auto all = recodeDwg("AC1032", {});
    ASSERT_FALSE(all.ok());
    EXPECT_EQ(all.error(), expected);
}

}  // namespace
}  // namespace tg::io
