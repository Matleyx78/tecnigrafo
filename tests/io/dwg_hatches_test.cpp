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
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>

namespace tg::io::dwg {
namespace {

struct Fixture {
    std::string_view type;
    std::uint64_t handle;
    std::string_view dxfHandle;
};

std::string readSource(const std::string& name) {
    const std::ifstream input{std::filesystem::path{TG_DWG_HATCH_TEST_SOURCES} / name,
                              std::ios::binary};
    EXPECT_TRUE(input.is_open()) << name;
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return bytes.str();
}

std::span<const core::RawGroup> findGroups(const GroupFile& file, const Fixture& fixture) {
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

std::optional<double> numericValue(std::string_view text) {
    const auto first = text.find_first_not_of(' ');
    return first == std::string_view::npos ? std::nullopt : parseNumber(text.substr(first));
}

void expectTwinAndRoundTrip(const DwgRead& drawing, const GroupFile& twin, Version version,
                            const Fixture& fixture) {
    SCOPED_TRACE(fixture.dxfHandle);
    const auto& source = drawing.result.document.raw().dwg;
    const auto* original = source ? source->find(core::EntityId{fixture.handle}) : nullptr;
    ASSERT_NE(original, nullptr);
    EXPECT_TRUE(original->decoded);
    EXPECT_EQ(original->dxfName, fixture.type);

    const auto frame = readObjectStreams(original->bytes, fixture.handle);
    ASSERT_TRUE(frame.ok()) << frame.error().message;
    const auto* type = findObjectType(objectTypes(), frame.value().type, fixture.type);
    ASSERT_NE(type, nullptr);
    const auto decoded = type->decode(version, fixture.handle, frame.value());
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    const auto difference = decoded.value()->recode(version, fixture.handle, frame.value().bits);
    if (difference.has_value()) {
        ADD_FAILURE() << "Recode differs in stream " << static_cast<int>(difference->stream)
                      << " at bit " << difference->bit;
    }

    const auto expected = findGroups(twin, fixture);
    const auto actual = findGroups(drawing.groups, fixture);
    ASSERT_FALSE(expected.empty());
    ASSERT_EQ(actual.size(), expected.size());
    auto gradientColors = 0;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const auto& ours = actual[index];
        const auto& ref = expected[index];
        SCOPED_TRACE(::testing::Message{} << index << ' ' << ref.code);
        ASSERT_EQ(ours.code, ref.code);
        if (fixture.handle == 0xBB && ref.code == 63 && gradientColors++ == 0) {
            // The DWG stores RGB without an index. ADR 0024 gives 93 for
            // this stop, where AutoCAD itself writes 95 (RT19).
            EXPECT_EQ(numericValue(ref.value), 95);
            EXPECT_EQ(numericValue(ours.value), 93);
        } else if (const auto number = numericValue(ours.value); number.has_value()) {
            if (const auto reference = numericValue(ref.value); reference.has_value()) {
                EXPECT_NEAR(*number, *reference, 1e-9);
            } else {
                ADD_FAILURE() << "Expected a number in the DXF twin: " << ref.value;
            }
        } else {
            EXPECT_EQ(ours.value, ref.value);
        }
    }
}

struct VersionFixture {
    std::string_view suffix;
    Version version;
};

constexpr std::array kVersions{VersionFixture{"2010", Version::AC1024},
                               VersionFixture{"2013", Version::AC1027},
                               VersionFixture{"2018", Version::AC1032}};

template <std::size_t N>
void checkFixtures(std::string_view name, const std::array<Fixture, N>& fixtures) {
    for (const auto& version : kVersions) {
        SCOPED_TRACE(version.suffix);
        const auto source = std::string{name} + std::string{version.suffix};
        const auto drawing = readDwgFull(readSource(source));
        ASSERT_TRUE(drawing.ok()) << drawing.error().message;
        const auto twin = readGroups(readSource(source + "-dxf"));
        ASSERT_TRUE(twin.ok()) << twin.error().message;
        for (const auto& fixture : fixtures) {
            expectTwinAndRoundTrip(drawing.value(), twin.value(), version.version, fixture);
        }
    }
}

TEST(DwgHatches, PatternsSolidsAndGradientsMatchTheirTwins) {
    constexpr std::array kHatches{
        Fixture{"HATCH", 0xA8, "A8"},  // Associative pattern, polyline loops and an island.
        Fixture{"HATCH", 0xB3, "B3"},  // Bulged loop with straight segments and two islands.
        Fixture{"HATCH", 0xB6, "B6"},  // Solid fill with a circular edge and true colour.
        Fixture{"HATCH", 0xBB, "BB"},  // Two-colour gradient.
        Fixture{"HATCH", 0xBD, "BD"},  // Non-associative pattern with line edges.
        Fixture{"HATCH", 0xC4, "C4"},  // Pattern origin and background colour in XDATA.
        Fixture{"HATCH", 0xDE, "DE"},  // Double pattern.
    };
    checkFixtures("dwg-retini-", kHatches);
}

TEST(DwgHatches, WipeoutAndItsVariablesMatchTheirTwins) {
    constexpr std::array kWipeout{Fixture{"WIPEOUT", 0x99, "99"},
                                  Fixture{"WIPEOUTVARIABLES", 0x9A, "9A"}};
    checkFixtures("dwg-non-gestiti-", kWipeout);
}

}  // namespace
}  // namespace tg::io::dwg
