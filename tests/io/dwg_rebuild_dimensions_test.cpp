// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// Rebuilding DWG dimensions and leaders
// (docs/tappe/0.8.4/PT13-gruppi-quote.md). The objects go through the registry,
// as the writer uses it: typeToWrite(), create(), update() and encode(). The
// groups are those read again from the bits.

#include "dwg/dwg_blocks.hpp"
#include "dwg/dwg_common.hpp"
#include "dwg/dwg_describe.hpp"
#include "dwg/dwg_dimensions.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_groups_in.hpp"
#include "dwg/dwg_io.hpp"
#include "dwg/dwg_leaders.hpp"
#include "dwg/dwg_tables.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/file_access.hpp"
#include "tg/io/result.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using core::RawGroup;
using core::RawGroups;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};

struct Record {
    std::string_view table;
    std::string_view name;
    std::uint64_t handle;
};

constexpr std::array kRecords{
    Record{"LAYER", "0", 0x10},
    Record{"APPID", "ACAD", 0x12},
    Record{"BLOCK_RECORD", "*Model_Space", 0x1F},
    Record{"DIMSTYLE", "ISO-25", 0x20},
    Record{"DIMSTYLE", "Standard", 0x21},
    Record{"BLOCK_RECORD", "*D1", 0x30},
    Record{"BLOCK_RECORD", "*D2", 0x31},
    Record{"MLINESTYLE", "STANDARD", 0x60},
    Record{"MLINESTYLE", "Wall", 0x61},
};

/// The objects of the drawing that are not in a table.
const std::map<std::uint64_t, RawGroups>& otherObjects() {
    static const std::map<std::uint64_t, RawGroups> kObjects{
        {0x60, {{0, "MLINESTYLE"}, {5, "60"}, {100, "AcDbMlineStyle"}, {2, "STANDARD"}}},
        {0x61, {{0, "MLINESTYLE"}, {5, "61"}, {100, "AcDbMlineStyle"}, {2, "Wall"}}},
        {0x94, {{0, "MTEXT"}, {5, "94"}}},
        {0x97, {{0, "MTEXT"}, {5, "97"}}},
        {0x98, {{0, "INSERT"}, {5, "98"}}},
        {0x99, {{0, "TOLERANCE"}, {5, "99"}}},
    };
    return kObjects;
}

/// The objects that the drawing has only as bits.
std::optional<std::string_view> rawTypeOf(std::uint64_t handle) {
    switch (handle) {
        case 0x9A:
            return "TOLERANCE";
        case 0x9B:
            return "INSERT";
        case 0x9C:
            return "MTEXT";
        default:
            return std::nullopt;
    }
}

/// The size of the MTEXT 94, as in dwg-non-gestiti; 97 has another one.
std::optional<MTextExtents> extentsOf(std::uint64_t handle) {
    if (handle == 0x94) {
        return MTextExtents{6.5, 46.25};
    }
    if (handle == 0x97) {
        return MTextExtents{2.5, 10.0};
    }
    return std::nullopt;
}

GroupsInContext incoming() {
    GroupsInContext context;
    context.handleOf = [](std::string_view table,
                          std::string_view name) -> std::optional<std::uint64_t> {
        for (const Record& record : kRecords) {
            if (record.table == table && core::sameTableName(record.name, name)) {
                return record.handle;
            }
        }
        return std::nullopt;
    };
    context.groupsOf = [](std::uint64_t handle) -> const RawGroups* {
        const auto found = otherObjects().find(handle);
        return found == otherObjects().end() ? nullptr : &found->second;
    };
    context.mtextExtents = extentsOf;
    context.rawTypeOf = rawTypeOf;
    return context;
}

GroupsContext outgoing() {
    GroupsContext context;
    context.nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        for (const Record& record : kRecords) {
            if (record.handle == handle) {
                return std::string{record.name};
            }
        }
        return std::nullopt;
    };
    context.modelSpace = 0x1F;
    context.mtextExtents = extentsOf;
    return context;
}

/// The value of a group, for the tests that change one.
std::string& valueOf(RawGroups& groups, int code, std::size_t skip = 0) {
    for (RawGroup& group : groups) {
        if (group.code == code && skip-- == 0) {
            return group.value;
        }
    }
    ADD_FAILURE() << "no group " << code;
    static std::string missing;
    return missing;
}

void erase(RawGroups& groups, std::initializer_list<int> codes) {
    std::erase_if(groups, [codes](const RawGroup& group) {
        return std::ranges::find(codes, group.code) != codes.end();
    });
}

RawGroups joined(std::initializer_list<RawGroups> parts) {
    RawGroups groups;
    for (const RawGroups& part : parts) {
        groups.insert(groups.end(), part.begin(), part.end());
    }
    return groups;
}

RawGroups point(int code, double x, double y, double z) {
    return {{static_cast<std::int16_t>(code), formatNumber(x)},
            {static_cast<std::int16_t>(code + 10), formatNumber(y)},
            {static_cast<std::int16_t>(code + 20), formatNumber(z)}};
}

/// The common groups of an entity of the model space.
RawGroups entityGroups(std::string_view handle) {
    return {{5, std::string{handle}}, {330, "1F"}, {100, "AcDbEntity"}, {8, "0"}};
}

/// The groups are the same; a real may lose its last digit between degrees and
/// radians.
void expectGroups(const RawGroups& actual, const RawGroups& expected) {
    for (std::size_t index = 0; index < std::min(actual.size(), expected.size()); ++index) {
        const RawGroup& wanted = expected[index];
        SCOPED_TRACE(::testing::Message{} << "index " << index << ", group " << wanted.code);
        ASSERT_EQ(actual[index].code, wanted.code);
        if (valueKind(wanted.code) == ValueKind::Real) {
            EXPECT_NEAR(parseNumber(actual[index].value).value_or(NAN),
                        parseNumber(wanted.value).value_or(NAN), 1e-9);
        } else {
            EXPECT_TRUE(sameGroupValue(wanted.code, actual[index].value, wanted.value))
                << actual[index].value << " is not " << wanted.value;
        }
    }
    EXPECT_EQ(actual.size(), expected.size());
}

/// An object of a drawing to write.
class Subject {
public:
    Subject(std::string_view name, const RawGroups& groups, Version version)
        : m_version(version), m_row(typeToWrite(objectTypes(), name, groups)) {
        if (m_row == nullptr) {
            ADD_FAILURE() << name << " cannot be written";
            return;
        }
        m_object = m_row->create();
    }

    [[nodiscard]] const ObjectType* row() const { return m_row; }

    [[nodiscard]] std::optional<std::string> update(const RawGroups& groups) {
        if (m_object == nullptr) {
            return "no object";
        }
        const auto error = m_object->update(groups, m_version, incoming());
        return error ? std::optional{error->message} : std::nullopt;
    }

    /// The groups of the object once written and read, which then takes the
    /// place of the first: it has original bits.
    [[nodiscard]] RawGroups written() {
        if (m_object == nullptr) {
            return {};
        }
        constexpr std::uint64_t kHandle = 0x95;
        const EncodedObject encoded = m_object->encode(m_version, kHandle);
        const auto reader = [](const BitWriter& stream) {
            return BitReader(stream.bytes(), 0, stream.position());
        };
        auto read = m_row->decode(
            m_version, kHandle,
            ObjectStreams{
                0, 0, reader(encoded.data), reader(encoded.strings), reader(encoded.handles), {}});
        if (!read.ok()) {
            ADD_FAILURE() << read.error().message;
            return {};
        }
        m_object = std::move(read).value();
        const auto described = m_object->groups(m_version, outgoing());
        EXPECT_FALSE(described.unreadableName.has_value());
        return described.groups;
    }

    /// Fills the object and compares what it gives with `expected`.
    void expect(const RawGroups& groups, const RawGroups& expected) {
        const auto failure = update(groups);
        ASSERT_EQ(failure.value_or("no failure"), "no failure");
        expectGroups(written(), expected);
    }

    void expect(const RawGroups& groups) { expect(groups, groups); }

private:
    Version m_version;
    const ObjectType* m_row;
    std::unique_ptr<DecodedObject> m_object;
};

/// The failure of a new object with these groups.
std::string failureOf(std::string_view name, const RawGroups& groups,
                      Version version = Version::AC1032) {
    return Subject(name, groups, version).update(groups).value_or("no failure");
}

// ---------------------------------------------------------------------------
// The dimensions
// ---------------------------------------------------------------------------

struct DimensionCase {
    std::string_view name;
    std::optional<FixedType> fixed;
    std::string_view flags;
    RawGroups own;  ///< the groups of the last subclasses
    /// The same with a change in every computed group of them.
    RawGroups changed;
};

/// The groups of AcDbDimension: the first ones without all that AutoCAD leaves
/// out at its default, the second with it.
RawGroups plainDimension(std::string_view flags) {
    return joined({entityGroups("95"),
                   {{100, "AcDbDimension"}, {280, "0"}, {2, "*D1"}},
                   point(10, 74.1, 47.9, 0.0),
                   point(11, 72.0, 28.1, 0.0),
                   {{70, std::string{flags}},
                    {71, "5"},
                    {42, "39.6"},
                    {73, "0"},
                    {74, "0"},
                    {75, "0"},
                    {3, "ISO-25"}}});
}

RawGroups fullDimension(std::string_view flags) {
    return joined({entityGroups("95"),
                   {{100, "AcDbDimension"}, {280, "1"}, {2, "*D2"}},
                   point(10, 187.9, -135.4, 7.5),
                   point(11, 168.1, 135.4, 2.5),
                   {{70, std::string{flags}},
                    {1, "<> mm"},
                    {71, "4"},
                    {72, "2"},
                    {41, "1.5"},
                    {42, "12.25"},
                    {73, "1"},
                    {74, "1"},
                    {75, "1"}},
                   point(12, 7.0, 8.0, 2.5),
                   {{43, "4"}, {54, "180"}, {53, "30"}, {51, "-60"}},
                   point(210, 0.0, 0.0, -1.0),
                   {{3, "Standard"}}});
}

std::vector<DimensionCase> dimensionCases() {
    const RawGroups aligned =
        joined({{{100, "AcDbAlignedDimension"}}, point(13, 1, 2, 3), point(14, 4, 5, 6)});
    const RawGroups angular = joined({point(13, 1, 2, 3), point(14, 4, 5, 6), point(15, 7, 8, 9)});
    const RawGroups radial = joined({point(15, 1, 2, 3), {{40, "1.5"}}});
    const RawGroups ordinate =
        joined({{{100, "AcDbOrdinateDimension"}}, point(13, 1, 2, 3), point(14, 4, 5, 6)});
    const RawGroups arc = joined({{{100, "AcDbArcDimension"}},
                                  angular,
                                  {{70, "1"}, {40, "0.5"}, {41, "1.25"}, {71, "1"}},
                                  point(16, 1, 1, 1),
                                  point(17, 2, 2, 2)});
    const RawGroups large = joined({{{100, "AcDbRadialDimensionLarge"}}, angular, {{40, "0.75"}}});
    const RawGroups rotated{{100, "AcDbRotatedDimension"}};
    const auto with = [](std::string_view subclass, const RawGroups& groups) {
        return joined({{{100, std::string{subclass}}}, groups});
    };
    // 16 has the Z of the text point, 0 in plainDimension() and 2.5 in the other.
    const RawGroups lines = with("AcDb2LineAngularDimension", angular);
    return {
        {"DIMENSION", FixedType::DimensionLinear, "32",
         joined({aligned, {{50, "90"}, {52, "45"}}, rotated}), joined({aligned, rotated})},
        {"DIMENSION", FixedType::DimensionAligned, "33", aligned, joined({aligned, {{52, "45"}}})},
        {"DIMENSION", FixedType::DimensionAngular2Line, "34", joined({lines, point(16, 1, 2, 0)}),
         joined({lines, point(16, 3, 4, 2.5)})},
        {"DIMENSION", FixedType::DimensionDiameter, "35", with("AcDbDiametricDimension", radial),
         with("AcDbDiametricDimension", radial)},
        {"DIMENSION", FixedType::DimensionRadius, "36", with("AcDbRadialDimension", radial),
         with("AcDbRadialDimension", radial)},
        {"DIMENSION", FixedType::DimensionAngular3Point, "37",
         with("AcDb3PointAngularDimension", angular), with("AcDb3PointAngularDimension", angular)},
        {"DIMENSION", FixedType::DimensionOrdinate, "102", ordinate, ordinate},
        {"ARC_DIMENSION", std::nullopt, "37", arc, arc},
        {"LARGE_RADIAL_DIMENSION", std::nullopt, "41", large, large},
    };
}

/// 70 with the three flags the other way round: 64 is only of an ordinate one.
std::string otherFlags(std::string_view flags) {
    const int value = static_cast<int>(parseNumber(flags).value_or(0.0));
    return std::to_string(value ^ 32 ^ 128 ^ (flags == "102" ? 64 : 0));
}

TEST(DwgRebuildDimensions, EveryTypeFromItsGroupsAloneAndWithEachComputedGroupChanged) {
    for (const Version version : kVersions) {
        for (const DimensionCase& test : dimensionCases()) {
            SCOPED_TRACE(::testing::Message{} << static_cast<int>(version) << " " << test.name
                                              << " " << test.flags);
            const RawGroups plain = joined({plainDimension(test.flags), test.own});
            const RawGroups full = joined({fullDimension(otherFlags(test.flags)), test.changed});
            Subject subject(test.name, plain, version);
            ASSERT_NE(subject.row(), nullptr);
            EXPECT_EQ(subject.row()->fixed, test.fixed);
            EXPECT_EQ(typeToWrite(objectTypes(), test.name, full), subject.row());
            subject.expect(plain);
            subject.expect(full);
            // Every group that can be missing goes away again.
            subject.expect(plain);
            Subject(test.name, full, version).expect(full);
        }
    }
}

TEST(DwgRebuildDimensions, TheFieldsOnlyOfTheDwgHaveTheValuesOfAutoCad) {
    LinearDimension dimension;
    const RawGroups groups = joined({plainDimension("32"), dimensionCases().front().own});
    ASSERT_EQ(fillFields(detail::describedFields(dimension), groups, Version::AC1032, incoming()),
              std::nullopt);
    // B4 of dwg-quote.
    EXPECT_EQ(dimension.flags, 11);
    EXPECT_EQ(dimension.insertionScale, (Point3{1.0, 1.0, 1.0}));
    EXPECT_EQ(dimension.style, (Handle{5, 0x20}));
    EXPECT_EQ(dimension.block, (Handle{5, 0x30}));

    // An original keeps its own, also beside a flag that changes.
    dimension.flags = 0x40 | DimensionData::kOwnBlock;
    dimension.insertionScale = {2.0, 3.0, 1.0};
    ASSERT_EQ(fillFields(detail::describedFields(dimension), groups, Version::AC1032, incoming()),
              std::nullopt);
    EXPECT_EQ(dimension.flags, 0x40 | DimensionData::kOwnBlock | DimensionData::kDefaultTextPlace);
    EXPECT_EQ(dimension.insertionScale, (Point3{2.0, 3.0, 1.0}));
}

TEST(DwgRebuildDimensions, Group70OrTheLastSubclassTellsTheType) {
    for (const DimensionCase& test : dimensionCases()) {
        if (!test.fixed) {
            continue;
        }
        SCOPED_TRACE(test.flags);
        RawGroups groups = joined({plainDimension(test.flags), test.own});
        erase(groups, {70});
        const ObjectType* const row = typeToWrite(objectTypes(), "DIMENSION", groups);
        ASSERT_NE(row, nullptr);
        EXPECT_EQ(row->fixed, test.fixed);
        EXPECT_EQ(failureOf("DIMENSION", groups), "no failure");
    }
    RawGroups groups = joined({plainDimension("33"), dimensionCases()[1].own});
    valueOf(groups, 70) = "32";
    EXPECT_EQ(typeToWrite(objectTypes(), "DIMENSION", groups)->fixed, FixedType::DimensionLinear);
    valueOf(groups, 70) = "39";  // no dimension has the type 7
    EXPECT_EQ(typeToWrite(objectTypes(), "DIMENSION", groups), nullptr);
    valueOf(groups, 70) = "97";  // 64 is only of an ordinate dimension
    EXPECT_EQ(failureOf("DIMENSION", groups),
              "DIMENSION 95: the value \"97\" of group 70 cannot be kept");

    groups = joined({plainDimension("36"), dimensionCases()[7].own});
    EXPECT_EQ(failureOf("ARC_DIMENSION", groups),
              "ARC_DIMENSION 95: the value \"36\" of group 70 cannot be kept");
}

TEST(DwgRebuildDimensions, TheOverridesOfTheStyleAreExtendedData) {
    const auto with = [](std::string_view color) {
        RawGroups groups = joined({plainDimension("36"), dimensionCases()[4].own});
        for (const RawGroup& group : RawGroups{{1001, "ACAD"},
                                               {1000, "DSTYLE"},
                                               {1002, "{"},
                                               {1070, "178"},
                                               {1070, std::string{color}},
                                               {1070, "342"},
                                               {1005, "30"},
                                               {1002, "}"}}) {
            groups.push_back(group);
        }
        return groups;
    };
    for (const Version version : kVersions) {
        Subject subject("DIMENSION", with("1"), version);
        subject.expect(with("1"));
        subject.expect(with("3"));
        subject.expect(joined({plainDimension("36"), dimensionCases()[4].own}));
    }
}

TEST(DwgRebuildDimensions, TheGroupsOfOtherPrograms) {
    const RawGroups own = dimensionCases().front().own;
    const RawGroups expected = joined({plainDimension("32"), own});
    // dxf_dimension.cpp writes 50 at the end, and no 3 for Standard.
    RawGroups groups = expected;
    erase(groups, {50, 3});
    groups.push_back({50, "90"});
    RawGroups standard = expected;
    valueOf(standard, 3) = "Standard";
    Subject("DIMENSION", groups, Version::AC1032).expect(groups, standard);

    // A 12 at the origin is no point, and its Z says nothing.
    groups = expected;
    valueOf(groups, 31) = "2.5";
    const RawGroups raised = groups;
    const auto style = std::ranges::find(groups, 3, &RawGroup::code);
    const RawGroups origin = point(12, 0.0, 0.0, 0.0);
    groups.insert(style, origin.begin(), origin.end());
    Subject("DIMENSION", groups, Version::AC1032).expect(groups, raised);
    valueOf(groups, 12) = "1";
    EXPECT_EQ(failureOf("DIMENSION", groups),
              "DIMENSION 95: the points 11 and 12 must have the same Z");

    // No block.
    groups = expected;
    erase(groups, {2});
    Subject("DIMENSION", groups, Version::AC1032).expect(groups);

    groups = expected;
    valueOf(groups, 2) = "*D9";
    EXPECT_EQ(failureOf("DIMENSION", groups), "DIMENSION 95: there is no block named \"*D9\"");
    groups = expected;
    valueOf(groups, 3) = "ISO-26";
    EXPECT_EQ(failureOf("DIMENSION", groups),
              "DIMENSION 95: there is no dimension style named \"ISO-26\"");
}

// ---------------------------------------------------------------------------
// LEADER
// ---------------------------------------------------------------------------

struct LeaderParts {
    RawGroups flags{{73, "0"}, {74, "0"}, {40, "6.5"}, {41, "46.25"}};
    std::vector<Point3> vertices{{12.4, 60.3, 0.0}, {25.7, 72.6, 0.0}, {41.2, 72.6, 0.0}};
    RawGroups annotation{{340, "94"}};
};

RawGroups leaderGroups(const LeaderParts& parts) {
    RawGroups groups = joined({entityGroups("95"),
                               {{100, "AcDbLeader"}, {3, "ISO-25"}},
                               parts.flags,
                               {{76, std::to_string(parts.vertices.size())}}});
    for (const Point3& vertex : parts.vertices) {
        groups = joined({groups, point(10, vertex[0], vertex[1], vertex[2])});
    }
    return joined({groups, parts.annotation});
}

TEST(DwgRebuildLeaders, LeaderWithItsAnnotationVerticesAndFlags) {
    const RawGroups twin = leaderGroups({});
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        Subject subject("LEADER", twin, version);
        subject.expect(twin);

        // Another MTEXT, whose size comes with it, and each flag.
        LeaderParts parts;
        parts.flags = {{71, "0"}, {72, "1"}, {73, "0"}, {74, "1"}, {40, "2.5"}, {41, "10"}};
        parts.vertices.push_back({50.0, 80.0, 1.0});
        parts.annotation = joined({{{340, "97"}},
                                   point(210, 0.0, 0.0, -1.0),
                                   point(211, 0.0, 1.0, 0.0),
                                   point(212, 1.0, 2.0, 3.0),
                                   point(213, 4.0, 5.0, 6.0)});
        subject.expect(leaderGroups(parts));
        subject.expect(twin);

        // Two vertices: the landing (75) is computed.
        parts = {};
        parts.flags = {{73, "0"}, {74, "0"}, {75, "1"}, {40, "6.5"}, {41, "46.25"}};
        parts.vertices.resize(2);
        subject.expect(leaderGroups(parts));

        // No annotation, and a block.
        parts = {};
        parts.flags = {{73, "3"}};
        parts.annotation = {};
        subject.expect(leaderGroups(parts));
        parts.flags = {{73, "2"}};
        parts.annotation = {{340, "98"}};
        subject.expect(leaderGroups(parts));
        parts.vertices.clear();
        subject.expect(leaderGroups(parts));
    }
}

TEST(DwgRebuildLeaders, TheOriginOfALeaderFollowsTheFirstVertex) {
    LeaderEntity leader;
    const auto fill = [&leader](const LeaderParts& parts) {
        return fillFields(detail::describedFields(leader), leaderGroups(parts), Version::AC1032,
                          incoming());
    };
    LeaderParts parts;
    ASSERT_EQ(fill(parts), std::nullopt);
    EXPECT_EQ(leader.origin, parts.vertices.front());
    EXPECT_EQ(leader.annotation, (Handle{5, 0x94}));
    EXPECT_EQ(leader.dimstyle, (Handle{5, 0x20}));
    EXPECT_TRUE(leader.arrow);
    parts.vertices.front() = {1.0, 2.0, 3.0};
    ASSERT_EQ(fill(parts), std::nullopt);
    EXPECT_EQ(leader.origin, parts.vertices.front());
    // An original with another origin keeps it.
    leader.origin = {9.0, 9.0, 9.0};
    parts.vertices.front() = {0.0, 0.0, 0.0};
    ASSERT_EQ(fill(parts), std::nullopt);
    EXPECT_EQ(leader.origin, (Point3{9.0, 9.0, 9.0}));
}

TEST(DwgRebuildLeaders, ALeaderThatTheDwgCannotHold) {
    LeaderParts parts;
    parts.annotation = {{340, "98"}};
    EXPECT_EQ(failureOf("LEADER", leaderGroups(parts)),
              "LEADER 95: its annotation 98 is not an MTEXT of the drawing");
    parts.annotation = {};
    EXPECT_EQ(failureOf("LEADER", leaderGroups(parts)),
              "LEADER 95: its annotation 0 is not an MTEXT of the drawing");
    parts.flags = {{73, "1"}};
    EXPECT_EQ(failureOf("LEADER", leaderGroups(parts)), "LEADER 95: it has no annotation");
    parts.flags = {{73, "2"}};
    EXPECT_EQ(failureOf("LEADER", leaderGroups(parts)), "LEADER 95: it has no annotation");

    RawGroups groups = leaderGroups({});
    valueOf(groups, 76) = "2";
    EXPECT_EQ(failureOf("LEADER", groups), "LEADER 95: a list of 3 items has the count 2");
    groups = leaderGroups({});
    groups.erase(std::ranges::find(groups, 20, &RawGroup::code));
    EXPECT_EQ(failureOf("LEADER", groups), "LEADER 95: a point 10 is not whole");

    // 76 and the Z can be missing, and so can the style.
    groups = leaderGroups({});
    erase(groups, {3, 30, 76});
    RawGroups expected = leaderGroups({});
    valueOf(expected, 3) = "Standard";
    Subject("LEADER", groups, Version::AC1032).expect(groups, expected);
}

TEST(DwgRebuildLeaders, TheAnnotationOfALeaderIsInTheDrawingAndOfItsType) {
    const auto failure = [](std::string_view type, std::string_view annotation) {
        LeaderParts parts;
        parts.flags = {{73, std::string{type}}};
        parts.annotation = {{340, std::string{annotation}}};
        return failureOf("LEADER", leaderGroups(parts));
    };
    EXPECT_EQ(failure("0", "BAD"), "LEADER 95: its annotation BAD is not an MTEXT of the drawing");
    EXPECT_EQ(failure("2", "BAD"), "LEADER 95: its annotation BAD is not an INSERT of the drawing");
    EXPECT_EQ(failure("2", "94"), "LEADER 95: its annotation 94 is not an INSERT of the drawing");
    EXPECT_EQ(failure("2", "98"), "no failure");
    EXPECT_EQ(failure("1", "98"), "LEADER 95: its annotation 98 is not a TOLERANCE of the drawing");
    EXPECT_EQ(failure("1", "99"), "no failure");
    EXPECT_EQ(failure("1", "BAD"),
              "LEADER 95: its annotation BAD is not a TOLERANCE of the drawing");
    EXPECT_EQ(failure("3", "BAD"), "LEADER 95: its annotation BAD is not in the drawing");
    EXPECT_EQ(failure("3", "98"), "no failure");
    EXPECT_EQ(failure("4", "BAD"), "LEADER 95: its annotation BAD is not in the drawing");
    // Those that only the bits have are in the drawing, with their type.
    EXPECT_EQ(failure("1", "9A"), "no failure");
    EXPECT_EQ(failure("1", "9B"), "LEADER 95: its annotation 9B is not a TOLERANCE of the drawing");
    EXPECT_EQ(failure("2", "9B"), "no failure");
    EXPECT_EQ(failure("2", "9A"), "LEADER 95: its annotation 9A is not an INSERT of the drawing");
    EXPECT_EQ(failure("0", "9C"), "no failure");
    EXPECT_EQ(failure("0", "9A"), "LEADER 95: its annotation 9A is not an MTEXT of the drawing");
    EXPECT_EQ(failure("3", "9A"), "no failure");
}

TEST(DwgRebuildLeaders, AnAnnotationThatIsNotInTheDrawingIsNeverWritten) {
    LeaderParts block;
    block.flags = {{73, "2"}};
    block.annotation = {{340, "BAD"}};
    LeaderParts tolerance;
    tolerance.flags = {{73, "1"}};
    tolerance.annotation = {{340, "BAD"}};
    LeaderParts raw = tolerance;
    raw.annotation = {{340, "9A"}};
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        EXPECT_EQ(failureOf("LEADER", leaderGroups(tolerance), version),
                  "LEADER 95: its annotation BAD is not a TOLERANCE of the drawing");
        // The same on an object that has its bits.
        Subject subject("LEADER", leaderGroups({}), version);
        subject.expect(leaderGroups({}));
        EXPECT_EQ(subject.update(leaderGroups(block)),
                  "LEADER 95: its annotation BAD is not an INSERT of the drawing");
        EXPECT_EQ(subject.update(leaderGroups(tolerance)),
                  "LEADER 95: its annotation BAD is not a TOLERANCE of the drawing");
        subject.expect(leaderGroups(raw));
        EXPECT_EQ(subject.update(leaderGroups(tolerance)),
                  "LEADER 95: its annotation BAD is not a TOLERANCE of the drawing");
    }
    // A drawing that does not tell its raw objects has none.
    GroupsInContext context = incoming();
    context.rawTypeOf = nullptr;
    LeaderEntity leader;
    EXPECT_EQ(
        fillFields(detail::describedFields(leader), leaderGroups(raw), Version::AC1032, context),
        "its annotation 9A is not a TOLERANCE of the drawing");
}

TEST(DwgRebuildLeaders, TheComputedGroupsOfALeaderMustSayWhatItGives) {
    const auto failure = [](const RawGroups& flags, std::size_t vertices = 3,
                            std::string_view annotation = "94") {
        LeaderParts parts;
        parts.flags = flags;
        parts.vertices.resize(vertices);
        parts.annotation = {{340, std::string{annotation}}};
        return failureOf("LEADER", leaderGroups(parts));
    };
    EXPECT_EQ(failure({{73, "0"}, {40, "30"}, {41, "46.25"}}),
              "LEADER 95: the value \"30\" of group 40 cannot be kept");
    EXPECT_EQ(failure({{73, "0"}, {40, "6.50"}, {41, "50"}}),
              "LEADER 95: the value \"50\" of group 41 cannot be kept");
    // The sizes are those of the annotation: 97 has others.
    EXPECT_EQ(failure({{73, "0"}, {40, "2.5"}, {41, "10"}}, 3, "97"), "no failure");
    EXPECT_EQ(failure({{73, "0"}, {40, "6.5"}}, 3, "97"),
              "LEADER 95: the value \"6.5\" of group 40 cannot be kept");
    // A landing only with a straight path that does not end with one.
    EXPECT_EQ(failure({{73, "0"}, {75, "1"}}),
              "LEADER 95: the value \"1\" of group 75 cannot be kept");
    EXPECT_EQ(failure({{73, "0"}, {75, "0"}}, 2),
              "LEADER 95: the value \"0\" of group 75 cannot be kept");
    EXPECT_EQ(failure({{72, "1"}, {73, "0"}, {75, "1"}}, 2),
              "LEADER 95: the value \"1\" of group 75 cannot be kept");
    // Without a text there are none of them.
    EXPECT_EQ(failure({{73, "2"}, {40, "1"}}, 3, "98"),
              "LEADER 95: the value \"1\" of group 40 cannot be kept");
    EXPECT_EQ(failure({{73, "2"}, {75, "1"}}, 2, "98"),
              "LEADER 95: the value \"1\" of group 75 cannot be kept");

    LeaderParts parts;
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        const RawGroups twin = leaderGroups({});
        Subject subject("LEADER", twin, version);
        subject.expect(twin);
        // Other programs write the zeros that AutoCAD leaves out.
        parts.flags = {{73, "0"}, {74, "0"}, {75, "0"}, {40, "6.5"}, {41, "46.25"}};
        subject.expect(leaderGroups(parts), twin);
        LeaderParts block;
        block.flags = {{73, "2"}, {75, "0"}, {40, "0"}, {41, "0"}};
        block.annotation = {{340, "98"}};
        LeaderParts plain = block;
        plain.flags = {{73, "2"}};
        subject.expect(leaderGroups(block), leaderGroups(plain));
        subject.expect(twin);
        parts.flags = {{73, "0"}, {74, "0"}, {75, "1"}, {40, "30"}, {41, "50"}};
        EXPECT_EQ(subject.update(leaderGroups(parts)),
                  "LEADER 95: the value \"30\" of group 40 cannot be kept");
    }
}

TEST(DwgRebuildLeaders, TheSizeOfAnAnnotationThatComesFromADxf) {
    // Without bits only an MTEXT with columns has its size, as 42 and 43.
    static const RawGroups kColumns{{0, "MTEXT"}, {5, "94"}, {42, "20"}, {43, "5"}};
    LeaderParts parts;
    parts.flags = {{73, "0"}, {74, "0"}, {40, "5"}, {41, "20"}};
    const auto fill = [&parts](const GroupsInContext& context) {
        LeaderEntity leader;
        return fillFields(detail::describedFields(leader), leaderGroups(parts), Version::AC1032,
                          context);
    };
    GroupsInContext context = incoming();
    EXPECT_EQ(fill(context), "the value \"5\" of group 40 cannot be kept");
    context.mtextExtents = nullptr;
    EXPECT_EQ(fill(context), std::nullopt);
    context.mtextExtents = [](std::uint64_t) -> std::optional<MTextExtents> {
        return std::nullopt;
    };
    EXPECT_EQ(fill(context), std::nullopt);
    context.groupsOf = [](std::uint64_t handle) {
        return handle == 0x94 ? &kColumns : nullptr;
    };
    EXPECT_EQ(fill(context), std::nullopt);
    valueOf(parts.flags, 41) = "21";
    EXPECT_EQ(fill(context), "the value \"21\" of group 41 cannot be kept");
}

// ---------------------------------------------------------------------------
// MLINE
// ---------------------------------------------------------------------------

/// An MLINE with these parameters (41) and fills (42) for each element of each
/// vertex.
struct MlineParts {
    std::string style{"STANDARD"};
    std::string styleHandle{"60"};
    std::size_t elements{2};
    std::vector<std::vector<std::pair<std::vector<double>, std::vector<double>>>> vertices{
        {{{0.0, 0.5}, {}}, {{-1.0, 0.0}, {2.0}}},
        {{{0.25}, {3.0, 4.0}}, {{}, {}}},
    };
};

RawGroups mlineGroups(const MlineParts& parts) {
    RawGroups groups = joined({entityGroups("95"),
                               {{100, "AcDbMline"},
                                {2, parts.style},
                                {340, parts.styleHandle},
                                {40, "1.5"},
                                {70, "1"},
                                {71, "3"},
                                {72, std::to_string(parts.vertices.size())},
                                {73, std::to_string(parts.elements)}},
                               point(10, 1.0, 2.0, 3.0),
                               point(210, 0.0, 0.0, 1.0)});
    double x = 0.0;
    for (const auto& vertex : parts.vertices) {
        groups = joined(
            {groups, point(11, x, 1.0, 2.0), point(12, 1.0, 0.0, 0.0), point(13, 0.0, 1.0, 0.0)});
        x += 1.0;
        for (const auto& [parameters, fills] : vertex) {
            groups.push_back({74, std::to_string(parameters.size())});
            for (const double value : parameters) {
                groups.push_back({41, formatNumber(value)});
            }
            groups.push_back({75, std::to_string(fills.size())});
            for (const double value : fills) {
                groups.push_back({42, formatNumber(value)});
            }
        }
    }
    return groups;
}

TEST(DwgRebuildLeaders, MlineWithItsStyleVerticesAndElements) {
    const RawGroups first = mlineGroups({});
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        Subject subject("MLINE", first, version);
        subject.expect(first);

        MlineParts parts;
        parts.style = "Wall";
        parts.styleHandle = "61";
        parts.elements = 3;
        for (auto& vertex : parts.vertices) {
            vertex.push_back({{7.0}, {8.0, 9.0, 10.0}});
        }
        parts.vertices.push_back(parts.vertices.front());
        subject.expect(mlineGroups(parts));
        subject.expect(first);

        parts = {};
        parts.elements = 1;
        parts.vertices = {{{{0.0}, {}}}};
        subject.expect(mlineGroups(parts));
        parts.vertices.clear();
        subject.expect(mlineGroups(parts));
    }
}

TEST(DwgRebuildLeaders, TheNameOfTheStyleOfAnMlineIsEnough) {
    MlineParts other;
    other.style = "Wall";
    other.styleHandle = "61";
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        RawGroups groups = mlineGroups({});
        erase(groups, {340});
        Subject subject("MLINE", groups, version);
        subject.expect(groups, mlineGroups({}));
        // Another style, whatever the case of its name, and back.
        groups = mlineGroups(other);
        erase(groups, {340});
        valueOf(groups, 2) = "WALL";
        subject.expect(groups, mlineGroups(other));
        subject.expect(mlineGroups({}));
    }
}

TEST(DwgRebuildLeaders, AnMlineThatTheDwgCannotHold) {
    MlineParts parts;
    parts.style = "Wall";
    EXPECT_EQ(failureOf("MLINE", mlineGroups(parts)),
              "MLINE 95: its style 60 is not named \"Wall\"");
    parts.styleHandle = "94";
    EXPECT_EQ(failureOf("MLINE", mlineGroups(parts)),
              "MLINE 95: its style 94 is not an MLINESTYLE of the drawing");
    RawGroups groups = mlineGroups({});
    erase(groups, {340});
    valueOf(groups, 2) = "Fence";
    EXPECT_EQ(failureOf("MLINE", groups), "MLINE 95: there is no MLINESTYLE named \"Fence\"");
    erase(groups, {2});
    EXPECT_EQ(failureOf("MLINE", groups), "MLINE 95: it has no style");

    groups = mlineGroups({});
    valueOf(groups, 73) = "3";
    EXPECT_EQ(failureOf("MLINE", groups), "MLINE 95: a vertex has not the 3 elements of group 73");
    // As many values as the counts say, but one is after the next element.
    groups = mlineGroups({});
    valueOf(groups, 74) = "3";
    valueOf(groups, 74, 1) = "1";
    EXPECT_EQ(failureOf("MLINE", groups), "MLINE 95: group 74 does not count its values");
    groups = mlineGroups({});
    valueOf(groups, 75, 2) = "1";
    EXPECT_EQ(failureOf("MLINE", groups), "MLINE 95: there is no place for group 42 \"4.0\"");

    // The handle is enough, and the count of the vertices is not needed.
    groups = mlineGroups({});
    erase(groups, {2, 72});
    Subject("MLINE", groups, Version::AC1032).expect(groups, mlineGroups({}));
}

// ---------------------------------------------------------------------------
// MULTILEADER
// ---------------------------------------------------------------------------

struct MultiLeaderParts {
    RawGroups content;
    std::vector<RawGroups> branches;
    RawGroups optional;  ///< 342
    RawGroups block;     ///< 344
    RawGroups attributes;
    std::string color{"-1056964608"};
};

/// The text of the MULTILEADER 95 of dwg-non-gestiti.
RawGroups textContent(std::string_view label, std::initializer_list<double> columns = {}) {
    RawGroups sizes;
    for (const double size : columns) {
        sizes.push_back({144, formatNumber(size)});
    }
    return joined({{{290, "1"}, {304, std::string{label}}},
                   point(11, 0.0, 0.0, 1.0),
                   {{340, "55"}},
                   point(12, 78.85, 74.69, 0.0),
                   point(13, 1.0, 0.0, 0.0),
                   {{42, "0"},
                    {43, "0"},
                    {44, "0"},
                    {45, "1"},
                    {170, "1"},
                    {90, "-1073741824"},
                    {171, "1"},
                    {172, "5"},
                    {91, "-1073741824"},
                    {141, "0"},
                    {92, "0"},
                    {291, "0"},
                    {292, "0"},
                    {173, "0"},
                    {293, "0"},
                    {142, "0"},
                    {143, "0"},
                    {294, "0"}},
                   sizes,
                   {{295, "0"}, {296, "0"}}});
}

RawGroups blockContent(std::string_view color) {
    RawGroups groups = joined({{{290, "0"}, {296, "1"}, {341, "61"}},
                               point(14, 0.0, 0.0, 1.0),
                               point(15, 1.0, 2.0, 3.0),
                               point(16, 2.0, 2.0, 2.0),
                               {{46, "0.5"}, {93, std::string{color}}}});
    for (int index = 0; index < 16; ++index) {
        groups.push_back({47, std::to_string(index)});
    }
    return groups;
}

/// A LEADER_LINE{ with these vertices and the groups after them.
RawGroups line(std::initializer_list<Point3> vertices, const RawGroups& breaks,
               std::string_view index, const RawGroups& overrides = {}) {
    RawGroups groups{{304, "LEADER_LINE{"}};
    for (const Point3& vertex : vertices) {
        groups = joined({groups, point(10, vertex[0], vertex[1], vertex[2])});
    }
    return joined({groups, breaks, {{91, std::string{index}}}, overrides, {{305, "}"}}});
}

struct BranchParts {
    RawGroups flags =
        joined({{{290, "1"}, {291, "1"}}, point(10, 78.4, 74.6, 0.0), point(11, 1.0, 0.0, 0.0)});
    RawGroups breaks;
    RawGroups lines = line({{60.3, 60.2, 0.0}}, {}, "0");
    std::string index{"0"};
};

RawGroups branch(const BranchParts& parts) {
    return joined({{{302, "LEADER{"}},
                   parts.flags,
                   parts.breaks,
                   {{90, parts.index}, {40, "0.36"}},
                   parts.lines,
                   {{271, "0"}, {303, "}"}}});
}

RawGroups multiLeaderGroups(const MultiLeaderParts& parts, Version version) {
    RawGroups groups =
        joined({entityGroups("95"),
                {{100, "AcDbMLeader"}, {270, "2"}, {300, "CONTEXT_DATA{"}, {40, "1"}},
                point(10, 78.76, 74.6, 0.0),
                {{41, "0.18"},
                 {140, "0.18"},
                 {145, "0.09"},
                 {174, "1"},
                 {175, "6"},
                 {176, "0"},
                 {177, "0"}},
                parts.content,
                point(110, 60.3, 60.2, 0.0),
                point(111, 1.0, 0.0, 0.0),
                point(112, 0.0, 1.0, 0.0),
                {{297, "0"}}});
    for (const RawGroups& each : parts.branches) {
        groups = joined({groups, each});
    }
    groups = joined(
        {groups,
         {{272, "9"},
          {273, "9"},
          {301, "}"},
          {340, "67"},
          {90, "279552"},
          {170, "1"},
          {91, parts.color},
          {341, "5B"},
          {171, "-2"},
          {290, "1"},
          {291, "1"},
          {41, "0.36"}},
         parts.optional,
         {{42, "0.18"},
          {172, "2"},
          {343, "55"},
          {173, "1"},
          {95, "6"},
          {174, "1"},
          {175, "0"},
          {92, parts.color},
          {292, "0"}},
         parts.block,
         {{93, parts.color}},
         point(10, 1.0, 1.0, 1.0),
         {{43, "0"}, {176, "0"}, {293, "0"}},
         parts.attributes,
         {{294, "0"}, {178, "0"}, {179, "1"}, {45, "1"}, {271, "0"}, {272, "9"}, {273, "9"}}});
    if (version >= Version::AC1027) {
        groups.push_back({295, "1"});
    }
    return groups;
}

MultiLeaderParts textLeader() {
    return {textContent("Multileader text ML1"), {branch({})}, {}, {}, {}};
}

TEST(DwgRebuildLeaders, MultiLeaderWithItsBranchesAndContent) {
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        const RawGroups twin = multiLeaderGroups(textLeader(), version);
        Subject subject("MULTILEADER", twin, version);
        subject.expect(twin);

        // Two branches, the second with two lines, breaks and overrides; the
        // labels look like the beginning of a part.
        MultiLeaderParts parts = textLeader();
        parts.content = textContent("LEADER_LINE{", {1.5, 2.5});
        valueOf(parts.content, 90) = "-1023410175";  // 0xC3000001, the colour 1
        valueOf(parts.content, 91) = "-1040187137";  // 0xC20000FF, a true colour
        parts.color = "-1023410174";
        parts.optional = {{342, "70"}};
        parts.block = {{344, "71"}};
        parts.attributes = {{330, "72"}, {177, "1"}, {44, "2.5"}, {302, "LEADER{"},
                            {330, "73"}, {177, "2"}, {44, "3.5"}, {302, "Label"}};
        const RawGroups breaks = joined({{{90, "0"}},
                                         point(11, 1, 1, 0),
                                         point(12, 2, 2, 0),
                                         point(11, 3, 3, 0),
                                         point(12, 4, 4, 0),
                                         {{90, "1"}},
                                         point(11, 5, 5, 0),
                                         point(12, 6, 6, 0)});
        const RawGroups overrides{{170, "2"},  {92, "-1023410173"}, {340, "63"}, {171, "30"},
                                  {40, "2.5"}, {341, "64"},         {93, "63"}};
        BranchParts second;
        second.flags = {{290, "0"}, {291, "0"}};
        second.breaks = joined(
            {point(12, 1, 0, 0), point(13, 2, 0, 0), point(12, 3, 0, 0), point(13, 4, 0, 0)});
        second.lines = joined(
            {line({{1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}}, breaks, "1", overrides), line({}, {}, "2")});
        second.index = "1";
        parts.branches.push_back(branch(second));
        const RawGroups rich = multiLeaderGroups(parts, version);
        subject.expect(rich);
        Subject("MULTILEADER", rich, version).expect(rich);

        // A break and the overrides less, then a branch less, then none.
        second.breaks = joined({point(12, 1, 0, 0), point(13, 2, 0, 0)});
        second.lines = line({{1.0, 2.0, 3.0}}, {}, "1");
        parts.branches.back() = branch(second);
        subject.expect(multiLeaderGroups(parts, version));
        subject.expect(twin);
        parts = textLeader();
        parts.branches.clear();
        subject.expect(multiLeaderGroups(parts, version));

        // A block in place of the text, then no content.
        parts = textLeader();
        parts.content = blockContent("-1040187392");
        subject.expect(multiLeaderGroups(parts, version));
        parts.content = blockContent("-1023410171");
        subject.expect(multiLeaderGroups(parts, version));
        parts.content = {{290, "0"}, {296, "0"}};
        subject.expect(multiLeaderGroups(parts, version));
        subject.expect(twin);
    }
}

TEST(DwgRebuildLeaders, TheFieldsOnlyOfTheDwgOfAMultiLeader) {
    MultiLeaderEntity leader;
    const auto fill = [&leader](const MultiLeaderParts& parts) {
        return fillFields(detail::describedFields(leader),
                          multiLeaderGroups(parts, Version::AC1032), Version::AC1032, incoming());
    };
    ASSERT_EQ(fill(textLeader()), std::nullopt);
    // Those of 95 in dwg-non-gestiti.
    EXPECT_EQ(leader.arrow, (Handle{5, 0}));
    EXPECT_EQ(leader.block, (Handle{5, 0}));
    EXPECT_EQ(leader.textStyle, (Handle{5, 0x55}));
    ASSERT_EQ(leader.context.branches.size(), 1U);
    ASSERT_EQ(leader.context.branches[0].lines.size(), 1U);
    const auto expectDefaults = [&leader] {
        const MultiLeaderLine& line = leader.context.branches[0].lines[0];
        EXPECT_EQ(line.pathType, 1);
        EXPECT_EQ(line.color.rgb, 0xc1000000U);
        EXPECT_EQ(line.linetype, (Handle{5, 0}));
        EXPECT_EQ(line.weight, -2);
        EXPECT_EQ(line.arrowSize, 0.0);
        EXPECT_EQ(line.arrow, (Handle{5, 0}));
        EXPECT_EQ(line.overrides, 0);
    };
    expectDefaults();

    // The overrides go away with their group 93.
    MultiLeaderParts parts = textLeader();
    BranchParts overridden;
    overridden.lines = line(
        {{60.3, 60.2, 0.0}}, {}, "0",
        {{170, "2"}, {92, "5"}, {340, "63"}, {171, "30"}, {40, "2.5"}, {341, "64"}, {93, "63"}});
    parts.branches = {branch(overridden)};
    ASSERT_EQ(fill(parts), std::nullopt);
    EXPECT_EQ(leader.context.branches[0].lines[0].weight, 30);
    ASSERT_EQ(fill(textLeader()), std::nullopt);
    expectDefaults();
}

/// The object as its bits give it.
MultiLeaderEntity reread(MultiLeaderEntity leader, Version version) {
    constexpr std::uint64_t kHandle = 0x95;
    EncodedObject encoded;
    BitOut out(version, kHandle, encoded.data, encoded.strings, encoded.handles);
    describe(out, leader);
    const auto reader = [](const BitWriter& stream) {
        return BitReader(stream.bytes(), 0, stream.position());
    };
    BitReader data = reader(encoded.data);
    BitReader strings = reader(encoded.strings);
    BitReader handles = reader(encoded.handles);
    auto read = decodeObject<MultiLeaderEntity>(version, kHandle, data, strings, handles);
    if (!read.ok()) {
        ADD_FAILURE() << read.error().message;
        return {};
    }
    return std::move(read).value();
}

TEST(DwgRebuildLeaders, TheReservedBitsOfAColourAreThoseOfTheOriginal) {
    constexpr std::uint8_t kReserved = 0x40;
    const auto text = [](MultiLeaderEntity& leader) {
        return std::vector<CmColor*>{&leader.lineColor, &leader.textColor, &leader.blockColor,
                                     &leader.context.text.color,
                                     &leader.context.text.backgroundColor};
    };
    const RawGroups overrides{{170, "2"},  {92, "-1023410173"}, {340, "63"}, {171, "30"},
                              {40, "2.5"}, {341, "64"},         {93, "63"}};
    const auto partsWith = [&overrides](std::string_view color, bool overridden) {
        MultiLeaderParts parts = textLeader();
        parts.color = color;
        valueOf(parts.content, 90) = color;
        valueOf(parts.content, 91) = color;
        BranchParts branchParts;
        branchParts.lines =
            line({{60.3, 60.2, 0.0}}, {}, "0", overridden ? overrides : RawGroups{});
        parts.branches = {branch(branchParts)};
        return parts;
    };
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        MultiLeaderEntity leader;
        const auto fill = [&leader, version](const MultiLeaderParts& parts) {
            return fillFields(detail::describedFields(leader), multiLeaderGroups(parts, version),
                              version, incoming());
        };
        ASSERT_EQ(fill(partsWith("-1056964608", false)), std::nullopt);
        for (CmColor* const color : text(leader)) {
            color->reservedFlags = kReserved;
        }
        leader.context.branches[0].lines[0].color.reservedFlags = kReserved;
        leader = reread(leader, version);

        // Another colour, and the override of a line that comes and goes.
        for (const bool overridden : {true, false}) {
            const std::uint32_t rgb = overridden ? 0xc3000002 : 0xc3000005;
            ASSERT_EQ(fill(partsWith(overridden ? "-1023410174" : "-1023410171", overridden)),
                      std::nullopt);
            leader = reread(leader, version);
            for (const CmColor* const color : text(leader)) {
                EXPECT_EQ(color->rgb, rgb);
                EXPECT_EQ(color->reservedFlags, kReserved);
            }
            const CmColor& ofLine = leader.context.branches[0].lines[0].color;
            EXPECT_EQ(ofLine.rgb, overridden ? 0xc3000003 : 0xc1000000);
            EXPECT_EQ(ofLine.reservedFlags, kReserved);
        }

        // The colour of a block too.
        MultiLeaderParts parts = textLeader();
        parts.content = blockContent("-1040187392");
        ASSERT_EQ(fill(parts), std::nullopt);
        leader.context.block.color.reservedFlags = kReserved;
        leader = reread(leader, version);
        parts.content = blockContent("-1023410171");
        ASSERT_EQ(fill(parts), std::nullopt);
        leader = reread(leader, version);
        EXPECT_EQ(leader.context.block.color.rgb, 0xc3000005);
        EXPECT_EQ(leader.context.block.color.reservedFlags, kReserved);
    }
}

TEST(DwgRebuildLeaders, TheFieldsOfAMultiLeaderThatChangeWithTheVersion) {
    const RawGroups old = multiLeaderGroups(textLeader(), Version::AC1024);
    const RawGroups recent = multiLeaderGroups(textLeader(), Version::AC1032);
    // Since 2013 the last 295 has a field, which AutoCAD sets; before, it has
    // none. That of the context is another field, always there.
    Subject("MULTILEADER", old, Version::AC1032).expect(old, recent);
    Subject("MULTILEADER", recent, Version::AC1024).expect(recent, old);
    MultiLeaderParts parts = textLeader();
    valueOf(parts.content, 295) = "1";
    Subject("MULTILEADER", recent, Version::AC1024)
        .expect(multiLeaderGroups(parts, Version::AC1032),
                multiLeaderGroups(parts, Version::AC1024));
    RawGroups off = multiLeaderGroups(parts, Version::AC1027);
    off.back().value = "0";
    Subject("MULTILEADER", off, Version::AC1027).expect(off);

    // A DXF of AutoCAD 2007 has none of these groups.
    RawGroups older = old;
    erase(older, {270, 271, 272, 273});
    Subject("MULTILEADER", older, Version::AC1032).expect(older, recent);
}

TEST(DwgRebuildLeaders, TheTwo295OfAMultiLeaderDoNotSwap) {
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        const RawGroups twin = multiLeaderGroups(textLeader(), version);
        Subject subject("MULTILEADER", twin, version);
        subject.expect(twin);
        // The one outside, 1, before that of the context, 0.
        RawGroups groups = multiLeaderGroups(textLeader(), Version::AC1032);
        groups.pop_back();
        groups.insert(std::ranges::find(groups, 300, &RawGroup::code), RawGroup{295, "1"});
        EXPECT_EQ(subject.update(groups),
                  "MULTILEADER 95: group 295 is not where AutoCAD writes it");
        // One more at the end.
        groups = multiLeaderGroups(textLeader(), Version::AC1032);
        groups.push_back({295, "0"});
        EXPECT_EQ(failureOf("MULTILEADER", groups, version),
                  "MULTILEADER 95: group 295 is not where AutoCAD writes it");
    }
}

TEST(DwgRebuildLeaders, TheBreaksOfALineStayInTheirSegment) {
    const auto groupsWith = [](const RawGroups& breaks, Version version) {
        MultiLeaderParts parts = textLeader();
        BranchParts broken;
        broken.lines = line({{1.0, 2.0, 0.0}, {4.0, 5.0, 0.0}}, breaks, "0");
        parts.branches = {branch(broken)};
        return multiLeaderGroups(parts, version);
    };
    const RawGroups start = point(11, 1, 1, 0);
    const RawGroups end = point(12, 2, 2, 0);
    const RawGroups first{{90, "0"}};
    const RawGroups second{{90, "1"}};
    const std::string failure =
        "MULTILEADER 95: a break of a line has not its two points, 11 and 12, after the same "
        "group 90";
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        const RawGroups whole =
            groupsWith(joined({first, start, end, second, start, end}), version);
        Subject("MULTILEADER", whole, version).expect(whole);
        const RawGroups empty = groupsWith(joined({first, second, start, end}), version);
        Subject("MULTILEADER", empty, version).expect(empty);
        // No group has a Z: it is 0 everywhere.
        RawGroups flat = whole;
        erase(flat, {31, 32});
        Subject("MULTILEADER", flat, version).expect(flat, whole);

        const std::array wrong{
            joined({first, start, second, end, end}),         // one start and two ends
            joined({first, start, second, end}),              // a pair in two segments
            joined({first, start, start, end, second, end}),  // as many as they should be
            joined({first, end, start}),                      // the end before the start
            joined({first, start, start, end, end}),
            joined({start, end, first}),  // before every segment
            joined({first, {{11, "1"}}, second, {{21, "1"}, {31, "0"}}, end}),
        };
        for (std::size_t index = 0; index < wrong.size(); ++index) {
            SCOPED_TRACE(index);
            EXPECT_EQ(failureOf("MULTILEADER", groupsWith(wrong.at(index), version), version),
                      failure);
        }
        // A Z only in the end: the other parts have a 31, and the line has none.
        const RawGroups halfFlat = joined({first, {{11, "1"}, {21, "1"}}, end});
        EXPECT_EQ(failureOf("MULTILEADER", groupsWith(halfFlat, version), version),
                  "MULTILEADER 95: group 31 is not where AutoCAD writes it");
    }
}

TEST(DwgRebuildLeaders, AMultiLeaderThatTheDwgCannotHold) {
    const RawGroups twin = multiLeaderGroups(textLeader(), Version::AC1032);
    // The code comes back in other parts: the next one would take its place.
    RawGroups groups = twin;
    groups.erase(std::ranges::find(groups, 40, &RawGroup::code));
    EXPECT_EQ(failureOf("MULTILEADER", groups),
              "MULTILEADER 95: group 40 is not where AutoCAD writes it");
    groups = twin;
    groups.push_back({99, "1"});
    EXPECT_EQ(failureOf("MULTILEADER", groups),
              "MULTILEADER 95: group 99 is not where AutoCAD writes it");
    groups = twin;
    erase(groups, {303});
    EXPECT_EQ(failureOf("MULTILEADER", groups),
              "MULTILEADER 95: it must have one whole CONTEXT_DATA{");
    groups = twin;
    groups.insert(std::ranges::find(groups, 100, &RawGroup::code) + 1, RawGroup{99, "1"});
    EXPECT_EQ(failureOf("MULTILEADER", groups),
              "MULTILEADER 95: there is no place for group 99 \"1\"");

    MultiLeaderParts parts = textLeader();
    parts.content = blockContent("1");
    erase(parts.content, {47});
    EXPECT_EQ(failureOf("MULTILEADER", multiLeaderGroups(parts, Version::AC1032)),
              "MULTILEADER 95: its block has no transformation (group 47)");
    parts.content = blockContent("1");
    parts.content.pop_back();
    EXPECT_EQ(failureOf("MULTILEADER", multiLeaderGroups(parts, Version::AC1032)),
              "MULTILEADER 95: group 47 is not where AutoCAD writes it");
}

// ---------------------------------------------------------------------------
// The drawings of AutoCAD
// ---------------------------------------------------------------------------

TEST(DwgRebuildDimensions, EveryDrawingThatHasTheseTypes) {
    // The cases dwg/rebuild-quote-* do not have dwg-vincoli.
    struct Drawing {
        std::string_view name;
        std::map<std::string, int> objects;
    };

    const std::array drawings{
        Drawing{"dwg-quote",
                {{"DIMENSION", 25}, {"ARC_DIMENSION", 1}, {"LARGE_RADIAL_DIMENSION", 1}}},
        Drawing{"dwg-non-gestiti", {{"LEADER", 1}, {"MULTILEADER", 1}, {"MLINE", 1}}},
        Drawing{"dwg-vincoli", {{"DIMENSION", 1}}},
    };
    const std::vector<std::string> types{"DIMENSION", "ARC_DIMENSION", "LARGE_RADIAL_DIMENSION",
                                         "LEADER",    "MULTILEADER",   "MLINE"};
    DiskFiles files;
    for (const Drawing& drawing : drawings) {
        for (const std::string_view year : {"2010", "2013", "2018"}) {
            const std::string name = std::string{drawing.name} + "-" + std::string{year};
            SCOPED_TRACE(name);
            const auto bytes = files.read(TG_DWG_WRITE_TEST_SOURCES "/" + name);
            ASSERT_TRUE(bytes.ok()) << bytes.error().message;
            const auto report = tg::io::rebuildDwg(bytes.value(), types);
            ASSERT_TRUE(report.ok()) << report.error().message;
            EXPECT_EQ(report.value().compared, drawing.objects);
            EXPECT_TRUE(report.value().missing.empty());
            for (const auto& difference : report.value().differences) {
                ADD_FAILURE() << difference.dxfName << " " << handleText(difference.handle) << " "
                              << difference.code;
            }
        }
    }
}

/// A drawing with the LEADER 95, which annotates a tolerance with the handle
/// `annotation`. 9A is a raw TOLERANCE, 9B one that cannot be read, and 9C a raw
/// 3DSOLID. No drawing of AutoCAD among the tests has a TOLERANCE.
std::string leaderOfATolerance(Version version, std::uint64_t annotation) {
    constexpr std::uint8_t kHardPointer = 5;
    constexpr std::uint64_t kLayer = 0x10;
    constexpr std::uint64_t kDimStyle = 0x20;
    constexpr std::uint64_t kLinetype = 0x22;
    testing::DwgBuild build;
    if (version == Version::AC1024) {
        build.version = "AC1024";
    } else if (version == Version::AC1027) {
        build.version = "AC1027";
    }
    const auto add = [&build, version](FixedType type, std::uint64_t handle, auto object) {
        build.objects.push_back(testing::objectOf(handle, static_cast<std::uint16_t>(type),
                                                  std::move(object), version));
    };
    const auto named = [](std::uint64_t handle, std::string name) {
        CommonTableRecord common;
        common.object.handle = {0, handle};
        common.name = std::move(name);
        common.xref = {kHardPointer, 0};
        return common;
    };
    const auto entity = [](std::uint64_t handle) {
        CommonEntity common;
        common.object.handle = {0, handle};
        common.layer = {kHardPointer, kLayer};
        return common;
    };
    LayerRecord layer;
    layer.common = named(kLayer, "0");
    layer.linetype = {kHardPointer, kLinetype};
    add(FixedType::Layer, kLayer, layer);
    DimStyleRecord style;
    style.common = named(kDimStyle, "ISO-25");
    add(FixedType::Dimstyle, kDimStyle, style);
    LtypeRecord linetype;
    linetype.common = named(kLinetype, "Continuous");
    add(FixedType::Ltype, kLinetype, linetype);
    LeaderEntity leader;
    leader.common = entity(0x95);
    leader.annotationType = 1;
    leader.annotation.value = annotation;
    leader.dimstyle.value = kDimStyle;
    leader.vertexCount = 2;
    leader.vertices = {{0.0, 0.0, 0.0}, {10.0, 5.0, 0.0}};
    add(FixedType::Leader, 0x95, leader);
    add(FixedType::Tolerance, 0x9A, entity(0x9A));
    build.objects.push_back({0x9B, static_cast<std::uint16_t>(FixedType::Tolerance), {}, {}, {}});
    add(FixedType::Solid3d, 0x9C, entity(0x9C));
    return build.build();
}

TEST(DwgRebuildLeaders, ADrawingTellsARawToleranceFromAMissingOne) {
    using Differences = std::vector<std::pair<std::uint64_t, int>>;
    const Differences refused{{0x95, 0}};
    const std::vector<std::string> only{"LEADER"};
    for (const Version version : kVersions) {
        for (const std::uint64_t annotation : {0x9AU, 0x9BU, 0x9CU, 0xBADU}) {
            SCOPED_TRACE(::testing::Message{} << "version " << static_cast<int>(version)
                                              << ", annotation " << handleText(annotation));
            const auto report =
                rebuildDwg(leaderOfATolerance(version, annotation), only, objectTypes());
            ASSERT_TRUE(report.ok()) << report.error().message;
            EXPECT_EQ(report.value().compared, (std::map<std::string, int>{{"LEADER", 1}}));
            Differences differences;
            for (const auto& difference : report.value().differences) {
                differences.emplace_back(difference.handle, difference.code);
            }
            EXPECT_EQ(differences, annotation <= 0x9B ? Differences{} : refused);
        }
    }
}

/// An MLINE whose DXF has only the name of its style, 2, without the 340.
class MlineByName final : public DecodedObject {
public:
    explicit MlineByName(std::unique_ptr<DecodedObject> mline) : m_mline(std::move(mline)) {}

    [[nodiscard]] const CommonObject& common() const override { return m_mline->common(); }

    [[nodiscard]] const CommonEntity* entity() const override { return m_mline->entity(); }

    [[nodiscard]] const std::string* recordName() const override { return m_mline->recordName(); }

    [[nodiscard]] std::vector<std::uint64_t> owned() const override { return m_mline->owned(); }

    [[nodiscard]] std::span<const Handle> linetypeIndices() const override {
        return m_mline->linetypeIndices();
    }

    [[nodiscard]] std::optional<PolylineWidths> defaultPolylineWidths() const override {
        return m_mline->defaultPolylineWidths();
    }

    [[nodiscard]] std::optional<MTextExtents> annotationExtents() const override {
        return m_mline->annotationExtents();
    }

    [[nodiscard]] std::optional<std::vector<std::uint64_t>> listed() const override {
        return m_mline->listed();
    }

    [[nodiscard]] DescribedGroups groups(Version version,
                                         const GroupsContext& context) const override {
        DescribedGroups described = m_mline->groups(version, context);
        const auto reference = std::ranges::find(described.groups, 340, &RawGroup::code);
        if (reference == described.groups.end()) {
            ADD_FAILURE() << "an MLINE without its style";
            return described;
        }
        if (!described.computed.empty()) {
            described.computed.erase(described.computed.begin() +
                                     (reference - described.groups.begin()));
        }
        described.groups.erase(reference);
        return described;
    }

    [[nodiscard]] std::vector<DxfOnlyObject> dxfOnly(Version version, const GroupsContext& context,
                                                     NewHandles& handles) const override {
        return m_mline->dxfOnly(version, context, handles);
    }

    [[nodiscard]] std::optional<BitDifference> recode(Version version, std::uint64_t handle,
                                                      const ObjectBits& bits) const override {
        return m_mline->recode(version, handle, bits);
    }

    [[nodiscard]] std::optional<Error> update(const RawGroups& groups, Version target,
                                              const GroupsInContext& context) override {
        return m_mline->update(groups, target, context);
    }

    [[nodiscard]] EncodedObject encode(Version target, std::uint64_t handle) const override {
        return m_mline->encode(target, handle);
    }

    [[nodiscard]] std::unique_ptr<DecodedObject> blank(
        Version version, const GroupsInContext& context) const override {
        return std::make_unique<MlineByName>(m_mline->blank(version, context));
    }

private:
    std::unique_ptr<DecodedObject> m_mline;
};

TEST(DwgRebuildLeaders, ADrawingFindsTheStyleOfAnMlineByItsName) {
    std::vector<ObjectType> types(objectTypes().begin(), objectTypes().end());
    const auto mline = std::ranges::find(types, "MLINE", &ObjectType::dxfName);
    ASSERT_NE(mline, types.end());
    mline->decode = [decode = mline->decode](
                        Version version, std::uint64_t handle,
                        ObjectStreams streams) -> Result<std::unique_ptr<DecodedObject>> {
        auto object = decode(version, handle, streams);
        if (!object.ok()) {
            return object.error();
        }
        return std::unique_ptr<DecodedObject>{
            std::make_unique<MlineByName>(std::move(object).value())};
    };
    const std::vector<std::string> only{"MLINE"};
    DiskFiles files;
    for (const std::string_view year : {"2010", "2013", "2018"}) {
        SCOPED_TRACE(year);
        const auto bytes =
            files.read(TG_DWG_WRITE_TEST_SOURCES "/dwg-non-gestiti-" + std::string{year});
        ASSERT_TRUE(bytes.ok()) << bytes.error().message;
        const auto report = rebuildDwg(bytes.value(), only, types);
        ASSERT_TRUE(report.ok()) << report.error().message;
        EXPECT_EQ(report.value().compared, (std::map<std::string, int>{{"MLINE", 1}}));
        EXPECT_TRUE(report.value().differences.empty());
    }
}

}  // namespace
}  // namespace tg::io::dwg
