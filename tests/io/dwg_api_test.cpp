// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_build.hpp"
#include "tg/io/dwg.hpp"

#include <gtest/gtest.h>

#include <array>
#include <map>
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

TEST(DwgApi, ATruncatedFileGivesTheErrorOfTheContainer) {
    const Error expected{Error::Kind::Malformed, 0,
                         "damaged DWG file: the file header is incomplete"};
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

TEST(DwgApi, ABuiltFileGivesItsDocument) {
    dwg::testing::DwgBuild file;
    file.objects.push_back({0x2F, 0x13, {}, {}, {}});  // a LINE without data
    const std::string bytes = file.build();
    const auto read = readDwg(bytes);
    ASSERT_TRUE(read.ok()) << read.error().message;
    const auto& raw = read.value().document.raw();
    EXPECT_EQ(raw.version, "AC1032");
    const core::DwgSource* dwg = raw.dwg ? &*raw.dwg : nullptr;
    ASSERT_NE(dwg, nullptr);
    ASSERT_EQ(dwg->objects.size(), 1U);
    EXPECT_EQ(dwg->objects.front().handle, core::EntityId{0x2F});
    EXPECT_EQ(read.value().report.raw, (std::map<std::string, int>{{"LINE", 1}}));
    const std::array<std::string, 1> types{"LINE"};
    const auto recoded = recodeDwg(bytes, types);
    ASSERT_TRUE(recoded.ok()) << recoded.error().message;
    EXPECT_TRUE(recoded.value().empty());
}

}  // namespace
}  // namespace tg::io
