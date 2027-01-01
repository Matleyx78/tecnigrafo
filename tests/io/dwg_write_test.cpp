// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/document.hpp"
#include "tg/io/dwg.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

// Writing a DWG in its original version (PT17).
namespace tg::io::dwg {

namespace {

TEST(DwgWrite, WritingIsNotAvailableYet) {
    const auto result = io::writeDwg(core::Document{}, DwgVersion::R2018);
    ASSERT_FALSE(result.ok());
    EXPECT_EQ(result.error(),
              (Error{Error::Kind::Unsupported, 0, "writing DWG files is not available yet"}));
}

TEST(DwgWrite, ReadsTheEmptyDrawingFromTheWriteTestSources) {
    const std::filesystem::path sources{TG_DWG_WRITE_TEST_SOURCES};
    if (!std::filesystem::exists(sources)) {
        GTEST_SKIP() << "DWG test sources are missing: " << sources;
    }
    const auto path = sources / "dwg-vuoto-2018";
    const std::ifstream input{path, std::ios::binary};
    ASSERT_TRUE(input.is_open()) << path;
    std::ostringstream bytes;
    bytes << input.rdbuf();
    const auto read = readDwg(bytes.str());
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_EQ(read.value().document.raw().version, "AC1032");
}

}  // namespace

}  // namespace tg::io::dwg
