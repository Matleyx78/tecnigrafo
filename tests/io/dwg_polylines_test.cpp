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

TEST(DwgPolylines, DescribesLegacyPolylinesAndMeshesLikeTheAutoCadTwins) {
    // The closed 2D polyline and its elevated vertices are in polilinee.
    // Polilinee-reti includes the colored face and smoothed polygon mesh.
    DiskFiles files;
    const std::vector<std::string> types{"POLYLINE", "VERTEX", "SEQEND"};
    const script::Tolerances tolerances;
    for (const char* model : {"dwg-polilinee-", "dwg-polilinee-reti-"}) {
        for (const char* year : {"2010", "2013", "2018"}) {
            const std::string path = std::string{TG_DWG_PT17_TEST_SOURCES "/"} + model + year;
            SCOPED_TRACE(path);
            const auto bytes = files.read(path);
            const auto twinBytes = files.read(path + "-dxf");
            ASSERT_TRUE(bytes.ok()) << bytes.error().message;
            ASSERT_TRUE(twinBytes.ok()) << twinBytes.error().message;
            const auto drawing = readDwgFull(bytes.value());
            const auto twin = readGroups(twinBytes.value());
            ASSERT_TRUE(drawing.ok()) << drawing.error().message;
            ASSERT_TRUE(twin.ok()) << twin.error().message;
            EXPECT_TRUE(script::detail::compareWithTwin({drawing.value().groups, twin.value(),
                                                         drawing.value().result.document, types,
                                                         tolerances})
                            .empty());
            const auto differences = tg::io::recodeDwg(bytes.value(), types);
            ASSERT_TRUE(differences.ok()) << differences.error().message;
            EXPECT_TRUE(differences.value().empty());
        }
    }
}

}  // namespace
}  // namespace tg::io::dwg
