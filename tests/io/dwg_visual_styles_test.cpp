// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_read.hpp"
#include "tg/core/entity_id.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace tg::io::dwg {
namespace {

struct Fixture {
    std::string_view source;
    std::string_view type;
    Version version;
    std::uint64_t handle;
    std::string_view dxfHandle;
};

std::string readSource(std::string_view source) {
    const std::ifstream input{std::filesystem::path{TG_DWG_VISUAL_STYLES_TEST_SOURCES} / source,
                              std::ios::binary};
    EXPECT_TRUE(input.is_open()) << source;
    // Not std::istreambuf_iterator: GCC 13 at -O3 warns of a false null
    // dereference in it (-Wnull-dereference).
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return std::move(bytes).str();
}

/// Compare the subclass and any XDATA. The common wrapper may refer to a
/// round-trip dictionary with a different handle in the 2010 twin.
std::span<const core::RawGroup> payload(std::span<const core::RawGroup> groups) {
    const auto subclass = std::ranges::find(groups, 100, &core::RawGroup::code);
    return {subclass, groups.end()};
}

std::span<const core::RawGroup> findObject(const GroupFile& file, const Fixture& fixture) {
    std::span<const core::RawGroup> groups{file.groups};
    while (!groups.empty()) {
        const auto next = std::ranges::find(groups.subspan(1), 0, &core::RawGroup::code);
        if (groups.size() >= 2 && groups[0].code == 0 && groups[0].value == fixture.type &&
            groups[1].code == 5 && groups[1].value == fixture.dxfHandle) {
            return {groups.begin() + 2, next};
        }
        groups = {next, groups.end()};
    }
    return {};
}

void expectTwinAndRoundTrip(const Fixture& fixture) {
    SCOPED_TRACE(::testing::Message{} << fixture.source << ' ' << fixture.dxfHandle);
    const auto drawing = readDwgFull(readSource(fixture.source));
    ASSERT_TRUE(drawing.ok()) << drawing.error().message;
    const auto& source = drawing.value().result.document.raw().dwg;
    const auto* original = source ? source->find(core::EntityId{fixture.handle}) : nullptr;
    ASSERT_NE(original, nullptr);
    ASSERT_EQ(original->dxfName, fixture.type);
    EXPECT_TRUE(original->decoded);

    const auto frame = readObjectStreams(original->bytes, fixture.handle);
    ASSERT_TRUE(frame.ok()) << frame.error().message;
    const auto* type = findObjectType(objectTypes(), frame.value().type, fixture.type);
    ASSERT_NE(type, nullptr);
    const auto decoded = type->decode(fixture.version, fixture.handle, frame.value());
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    EXPECT_FALSE(decoded.value()->recode(fixture.version, fixture.handle, frame.value().bits));

    const auto twin = readGroups(readSource(std::string{fixture.source} + "-dxf"));
    ASSERT_TRUE(twin.ok()) << twin.error().message;
    const auto expected = payload(findObject(twin.value(), fixture));
    ASSERT_FALSE(expected.empty());
    const auto actual = payload(findObject(drawing.value().groups, fixture));
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const auto& ours = actual[index];
        const auto& ref = expected[index];
        EXPECT_EQ(ours.code, ref.code) << index;
        // DXF integers can be space-padded. Real values in the twin are rounded
        // to the precision of its text representation.
        if (const auto real = parseNumber(ours.value); real.has_value()) {
            std::string_view text{ref.value};
            const auto start = text.find_first_not_of(' ');
            ASSERT_NE(start, std::string_view::npos);
            text.remove_prefix(start);
            if (const auto reference = parseNumber(text)) {
                EXPECT_NEAR(*real, *reference, 1e-12) << index << ' ' << ours.code;
            } else {
                ADD_FAILURE() << "Invalid number in the DXF twin: " << ref.value;
            }
        } else {
            EXPECT_EQ(ours.value, ref.value) << index;
        }
    }
}

TEST(DwgVisualStyles, ThreeVisualStylesMatchTheirTwins) {
    constexpr std::array kStyles{
        Fixture{"dwg-vuoto-2010", "VISUALSTYLE", Version::AC1024, 0x34, "34"},  // Dim
        Fixture{"dwg-vuoto-2013", "VISUALSTYLE", Version::AC1027, 0x2F, "2F"},  // 2dWireframe
        Fixture{"dwg-vuoto-2018", "VISUALSTYLE", Version::AC1032, 0x36, "36"},  // Thicken
    };
    for (const auto& fixture : kStyles) {
        expectTwinAndRoundTrip(fixture);
    }
}

TEST(DwgVisualStyles, MaterialMatchesItsTwin) {
    expectTwinAndRoundTrip({"dwg-vuoto-2018", "MATERIAL", Version::AC1032, 0x19, "19"});  // ByBlock
}

}  // namespace
}  // namespace tg::io::dwg
