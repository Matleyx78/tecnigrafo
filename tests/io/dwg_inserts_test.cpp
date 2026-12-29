// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_read.hpp"
#include "dxf_compare.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/file_access.hpp"
#include "tg/script/compare.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace tg::io::dwg {
namespace {

TEST(DwgInserts, DescribesTheModelInsertsLikeTheAutoCadTwins) {
    // This includes the array DE. The older twins use different handles for
    // parts of multiline attributes, so compare those separately in RT17.
    DiskFiles files;
    const std::vector<std::string> types{"INSERT"};
    const script::Tolerances tolerances;
    for (const char* year : {"2010", "2013", "2018"}) {
        SCOPED_TRACE(year);
        const std::string path = std::string{TG_DWG_PT17_TEST_SOURCES "/dwg-blocchi-"} + year;
        const auto bytes = files.read(path);
        const auto twinBytes = files.read(path + "-dxf");
        ASSERT_TRUE(bytes.ok()) << bytes.error().message;
        ASSERT_TRUE(twinBytes.ok()) << twinBytes.error().message;
        const auto drawing = readDwgFull(bytes.value());
        const auto twin = readGroups(twinBytes.value());
        ASSERT_TRUE(drawing.ok()) << drawing.error().message;
        ASSERT_TRUE(twin.ok()) << twin.error().message;
        EXPECT_TRUE(
            script::detail::compareWithTwin({drawing.value().groups, twin.value(),
                                             drawing.value().result.document, types, tolerances})
                .empty());
        const auto differences = tg::io::recodeDwg(bytes.value(), types);
        ASSERT_TRUE(differences.ok()) << differences.error().message;
        EXPECT_TRUE(differences.value().empty());
    }
}

}  // namespace
}  // namespace tg::io::dwg
