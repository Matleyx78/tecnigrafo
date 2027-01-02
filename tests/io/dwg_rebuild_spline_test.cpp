// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// SPLINE from its DXF groups (docs/tappe/0.8.4/PT15-gruppi-spline.md): the
// inverse of every computed group, and the closed splines that AutoCAD changed.

#include "dwg/dwg_groups_in.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg/dwg_spline.hpp"
#include "dwg/dwg_types.hpp"
#include "tg/core/document.hpp"
#include "tg/core/dwg_source.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/raw_drawing.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using core::RawGroup;
using core::RawGroups;

/// The band of rule N1: the points and the knots that fit points give.
constexpr double kBand = 0x1p-44;
/// How far a coordinate below 1000 may be from the 16 digits of the twin.
constexpr double kTwinDigits = 1e-12;

constexpr std::uint64_t kLayer = 0x10;
constexpr std::uint64_t kModel = 0x70;
constexpr std::uint64_t kData = 0x24B;        // the APPID ACAD_SPLINE_DATA
constexpr std::uint64_t kClosedData = 0x24C;  // the APPID ACAD_SPLINE_DATA2
constexpr std::uint64_t kOtherData = 0x24D;
// The same two in dwg-spline-modificate-2010.
constexpr std::uint64_t kChangedData = 0x331;
constexpr std::uint64_t kChangedClosedData = 0x332;

constexpr std::string_view kDrawing = "dwg-spline";
constexpr std::string_view kChanged = "dwg-spline-modificate";

struct VersionCase {
    Version version;
    std::string_view year;
};

constexpr std::array<VersionCase, 3> kVersions{
    {{Version::AC1024, "2010"}, {Version::AC1027, "2013"}, {Version::AC1032, "2018"}}};

// ---------------------------------------------------------------------------
// The drawings of AutoCAD and their twins
// ---------------------------------------------------------------------------

std::string sourceOf(std::string_view file, const VersionCase& each) {
    return std::string{file} + "-" + std::string{each.year};
}

std::string readSource(const std::string& source) {
    const std::ifstream input{std::filesystem::path{TG_DWG_WRITE_TEST_SOURCES} / source,
                              std::ios::binary};
    EXPECT_TRUE(input.is_open()) << source;
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return std::move(bytes).str();
}

/// The groups after "100 AcDbSpline" of every SPLINE of the twin, by handle.
std::map<std::string, RawGroups> twinOf(std::string_view file, const VersionCase& each) {
    std::map<std::string, RawGroups> splines;
    const auto read = readGroups(readSource(sourceOf(file, each) + "-dxf"));
    if (!read.ok()) {
        ADD_FAILURE() << read.error().message;
        return splines;
    }
    const RawGroups& groups = read.value().groups;
    auto at = groups.begin();
    while (at != groups.end()) {
        const auto next = std::ranges::find(at + 1, groups.end(), 0, &RawGroup::code);
        if (*at == RawGroup{0, "SPLINE"}) {
            const auto handle = std::ranges::find(at, next, 5, &RawGroup::code);
            const auto marker = std::ranges::find(at, next, RawGroup{100, "AcDbSpline"});
            if (handle != next && marker != next) {
                splines[handle->value] = RawGroups(marker + 1, next);
            }
        }
        at = next;
    }
    return splines;
}

CommonEntity commonOf(std::uint64_t handle) {
    CommonEntity common;
    common.object.handle = {0, handle};
    common.layer = {5, kLayer};
    common.mode = CommonEntity::kModelSpace;
    return common;
}

/// The splines of a DWG of AutoCAD, by handle, all of the layer 0 and with the
/// APPID of namesIn().
std::map<std::string, SplineEntity> splinesOf(std::string_view file, const VersionCase& each) {
    std::map<std::string, SplineEntity> splines;
    const auto drawing = readDwgFull(readSource(sourceOf(file, each)));
    if (!drawing.ok()) {
        ADD_FAILURE() << drawing.error().message;
        return splines;
    }
    const auto& dwg = drawing.value().result.document.raw().dwg;
    for (const auto& [handle, twin] : twinOf(file, each)) {
        SCOPED_TRACE(sourceOf(file, each) + " " + handle);
        const std::uint64_t id = std::stoull(handle, nullptr, 16);
        const core::DwgObject* const object = dwg ? dwg->find(core::EntityId{id}) : nullptr;
        if (object == nullptr) {
            ADD_FAILURE() << "no object";
            continue;
        }
        EXPECT_TRUE(object->decoded);
        auto frame = readObjectStreams(object->bytes, id);
        if (!frame.ok()) {
            ADD_FAILURE() << frame.error().message;
            continue;
        }
        ObjectStreams& streams = frame.value();
        auto read = decodeObject<SplineEntity>(each.version, id, streams.data, streams.strings,
                                               streams.handles);
        if (!read.ok()) {
            ADD_FAILURE() << read.error().message;
            continue;
        }
        SplineEntity spline = std::move(read).value();
        CommonEntity common = commonOf(id);
        common.object.xdata = spline.common.object.xdata;
        for (XdataApp& app : common.object.xdata) {
            std::uint64_t& application = app.application.value;
            if (application == kChangedData) {
                application = kData;
            } else if (application == kChangedClosedData) {
                application = kClosedData;
            }
        }
        spline.common = common;
        splines.emplace(handle, std::move(spline));
    }
    return splines;
}

// ---------------------------------------------------------------------------
// Groups
// ---------------------------------------------------------------------------

double number(std::string_view text) {
    text.remove_prefix(std::min(text.find_first_not_of(' '), text.size()));
    const auto value = parseNumber(text);
    EXPECT_TRUE(value.has_value()) << text;
    return value.value_or(0.0);
}

std::vector<double> all(const RawGroups& groups, int code) {
    std::vector<double> values;
    for (const RawGroup& group : groups) {
        if (group.code == code) {
            values.push_back(number(group.value));
        }
    }
    return values;
}

double first(const RawGroups& groups, int code) {
    const std::vector<double> values = all(groups, code);
    EXPECT_FALSE(values.empty()) << code;
    return values.empty() ? 0.0 : values.front();
}

std::uint32_t flagsOf(const RawGroups& groups) {
    return static_cast<std::uint32_t>(first(groups, 70));
}

std::vector<Point3> points(const RawGroups& groups, int code) {
    const std::vector<double> x = all(groups, code);
    const std::vector<double> y = all(groups, code + 10);
    const std::vector<double> z = all(groups, code + 20);
    std::vector<Point3> result;
    for (std::size_t index = 0; index < x.size(); ++index) {
        result.push_back({x[index], y.at(index), z.at(index)});
    }
    return result;
}

std::string textOf(double value) {
    std::ostringstream text;
    text.precision(17);
    text << value;
    return std::move(text).str();
}

std::size_t positionOf(const RawGroups& groups, int code, int nth = 1) {
    for (std::size_t index = 0; index < groups.size(); ++index) {
        if (groups[index].code == code && --nth == 0) {
            return index;
        }
    }
    ADD_FAILURE() << "no group " << code;
    return 0;
}

RawGroups with(RawGroups groups, int code, const std::string& value, int nth = 1) {
    groups[positionOf(groups, code, nth)].value = value;
    return groups;
}

/// Every group `code` with this value.
RawGroups withEach(RawGroups groups, int code, const std::string& value) {
    for (RawGroup& group : groups) {
        if (group.code == code) {
            group.value = value;
        }
    }
    return groups;
}

RawGroups withFlags(RawGroups groups, std::uint32_t flags) {
    return with(std::move(groups), 70, std::to_string(flags));
}

RawGroups without(RawGroups groups, std::initializer_list<int> codes) {
    std::erase_if(groups, [codes](const RawGroup& group) {
        return std::ranges::find(codes, group.code) != codes.end();
    });
    return groups;
}

void addPoint(RawGroups& groups, int code, const Point3& point) {
    for (const double coordinate : point) {
        groups.push_back({static_cast<Dxf>(code), textOf(coordinate)});
        code += 10;
    }
}

/// The groups of a planar spline, in AutoCAD's order.
RawGroups splineGroupsOf(std::uint32_t flags, int degree, const std::vector<double>& knots,
                         const std::vector<Point3>& control,
                         const std::vector<Point3>& fitPoints = {}) {
    RawGroups groups;
    addPoint(groups, 210, {0.0, 0.0, 1.0});
    groups.push_back({70, std::to_string(flags)});
    groups.push_back({71, std::to_string(degree)});
    groups.push_back({72, std::to_string(knots.size())});
    groups.push_back({73, std::to_string(control.size())});
    groups.push_back({74, std::to_string(fitPoints.size())});
    groups.push_back({42, "0.000000001"});
    groups.push_back({43, "0.0000000001"});
    if (!fitPoints.empty()) {
        groups.push_back({44, "0.0000000001"});
    }
    for (const double knot : knots) {
        groups.push_back({40, textOf(knot)});
    }
    for (const Point3& point : control) {
        addPoint(groups, 10, point);
    }
    for (const Point3& point : fitPoints) {
        addPoint(groups, 11, point);
    }
    return groups;
}

// ---------------------------------------------------------------------------
// The fields from the groups
// ---------------------------------------------------------------------------

GroupsContext namesOut() {
    GroupsContext context;
    context.modelSpace = kModel;
    context.nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        switch (handle) {
            case kLayer:
                return "0";
            case kData:
                return std::string{kSplineData};
            case kClosedData:
                return std::string{kSplineClosedData};
            case kOtherData:
                return "OTHER";
            default:
                return std::nullopt;
        }
    };
    return context;
}

GroupsInContext namesIn(bool withApplications = true) {
    GroupsInContext context;
    context.handleOf = [withApplications](std::string_view table,
                                          std::string_view name) -> std::optional<std::uint64_t> {
        if (table == "LAYER" && name == "0") {
            return kLayer;
        }
        if (table == "APPID" && name == "OTHER") {
            return kOtherData;
        }
        if (table == "APPID" && withApplications && core::sameTableName(name, kSplineData)) {
            return kData;
        }
        if (table == "APPID" && withApplications && core::sameTableName(name, kSplineClosedData)) {
            return kClosedData;
        }
        return std::nullopt;
    };
    return context;
}

/// The groups after "100 AcDbSpline", without the extended data.
RawGroups groupsOf(const SplineEntity& spline, Version version) {
    const DescribedGroups described = objectGroups(spline, version, namesOut());
    EXPECT_EQ(described.unreadableName, std::nullopt);
    const auto marker = std::ranges::find(described.groups, RawGroup{100, "AcDbSpline"});
    if (marker == described.groups.end()) {
        ADD_FAILURE() << "no AcDbSpline";
        return {};
    }
    return {marker + 1, std::ranges::find(marker, described.groups.end(), 1001, &RawGroup::code)};
}

/// Fills `spline` with these groups after "100 AcDbSpline"; the failure.
std::optional<std::string> fill(SplineEntity& spline, const RawGroups& groups, Version version,
                                const GroupsInContext& context = namesIn()) {
    RawGroups whole{{330, "70"}, {100, "AcDbEntity"}, {8, "0"}, {100, "AcDbSpline"}};
    whole.insert(whole.end(), groups.begin(), groups.end());
    return fillFields(detail::describedFields(spline), whole, version, context);
}

/// The spline read from the bits of `spline`, the same one.
SplineEntity readBack(SplineEntity spline, Version version) {
    const std::uint64_t handle = spline.common.object.handle.value;
    EncodedObject bits;
    BitOut out(version, handle, bits.data, bits.strings, bits.handles);
    describe(out, spline);
    const auto reader = [](const BitWriter& stream) {
        return BitReader(stream.bytes(), 0, stream.position());
    };
    BitReader data = reader(bits.data);
    BitReader strings = reader(bits.strings);
    BitReader handles = reader(bits.handles);
    auto read = decodeObject<SplineEntity>(version, handle, data, strings, handles);
    if (!read.ok()) {
        ADD_FAILURE() << read.error().message;
        return {};
    }
    EXPECT_EQ(read.value(), spline);
    return std::move(read).value();
}

/// `spline` with the groups of `wanted`, read back from its bits.
SplineEntity filled(SplineEntity spline, const RawGroups& wanted, Version version) {
    EXPECT_EQ(fill(spline, wanted, version), std::nullopt);
    return readBack(std::move(spline), version);
}

/// The groups of `spline` after it took those of `wanted`.
RawGroups refilled(const SplineEntity& spline, const RawGroups& wanted, Version version) {
    return groupsOf(filled(spline, wanted, version), version);
}

/// A spline that no DWG gave.
SplineEntity newSpline() {
    SplineEntity spline;
    spline.common = commonOf(0x20);
    return spline;
}

/// The groups are `wanted`, the knots and the control points each within its
/// band of rule N1 (the last knot; the largest coordinate of the fit points, or
/// of the control points without them), the fit data within the digits of a
/// twin.
void expectGroups(const RawGroups& actual, const RawGroups& wanted) {
    const double lastKnot = std::abs(all(wanted, 40).back());
    const int first = all(wanted, 11).empty() ? 10 : 11;
    double largest = 0.0;
    for (const int code : {first, first + 10, first + 20}) {
        for (const double value : all(wanted, code)) {
            largest = std::max(largest, std::abs(value));
        }
    }
    ASSERT_EQ(actual.size(), wanted.size());
    for (std::size_t index = 0; index < wanted.size(); ++index) {
        const int code = wanted[index].code;
        ASSERT_EQ(actual[index].code, code) << index;
        double band = 0.0;
        if (code == 40) {
            band = kBand * lastKnot;
        } else if (code == 10 || code == 20 || code == 30) {
            band = kBand * largest;
        } else if (code >= 11 && code <= 33) {
            band = kTwinDigits;
        }
        EXPECT_NEAR(number(actual[index].value), number(wanted[index].value), band)
            << code << " at " << index;
    }
}

void expectNear(const std::vector<Point3>& actual, const std::vector<Point3>& wanted, double band) {
    ASSERT_EQ(actual.size(), wanted.size());
    for (std::size_t index = 0; index < wanted.size(); ++index) {
        for (std::size_t axis = 0; axis < wanted[index].size(); ++axis) {
            EXPECT_NEAR(actual[index].at(axis), wanted[index].at(axis), band) << index;
        }
    }
}

/// The same fields; the coordinates and the knots only as many.
void expectSameFields(const SplineEntity& actual, const SplineEntity& wanted) {
    EXPECT_EQ(actual.form, wanted.form);
    EXPECT_EQ(actual.methodFlags, wanted.methodFlags);
    EXPECT_EQ(actual.knotMethod, wanted.knotMethod);
    EXPECT_EQ(actual.degree, wanted.degree);
    EXPECT_EQ(actual.rational, wanted.rational);
    EXPECT_EQ(actual.closed, wanted.closed);
    EXPECT_EQ(actual.periodic, wanted.periodic);
    EXPECT_EQ(actual.weighted, wanted.weighted);
    EXPECT_EQ(actual.knotTolerance, wanted.knotTolerance);
    EXPECT_EQ(actual.controlTolerance, wanted.controlTolerance);
    EXPECT_EQ(actual.fitTolerance, wanted.fitTolerance);
    EXPECT_EQ(actual.knotCount, wanted.knotCount);
    EXPECT_EQ(actual.controlCount, wanted.controlCount);
    EXPECT_EQ(actual.fitCount, wanted.fitCount);
    EXPECT_EQ(actual.common.object.xdata, wanted.common.object.xdata);
    expectNear({actual.startTangent, actual.endTangent}, {wanted.startTangent, wanted.endTangent},
               kTwinDigits);
}

// ---------------------------------------------------------------------------
// The closed splines that AutoCAD changed
// ---------------------------------------------------------------------------

TEST(DwgRebuildSpline, AClosedSplineChangedInAutoCadIsThatOfTheTwin) {
    for (const VersionCase& each : kVersions) {
        const auto splines = splinesOf(kChanged, each);
        for (const auto& [handle, twin] : twinOf(kChanged, each)) {
            SCOPED_TRACE(sourceOf(kChanged, each) + " " + handle);
            ASSERT_TRUE(splines.contains(handle));
            expectGroups(groupsOf(splines.at(handle), each.version), twin);
        }
        // 295 by control vertices, 91 through fit points.
        const bool compact = each.version >= Version::AC1027;
        EXPECT_TRUE(splines.at("295").periodic);
        EXPECT_EQ(splines.at("295").controlPoints.size(), compact ? 5U : 8U);
        EXPECT_EQ(splines.at("91").hasFitForm(each.version), compact);
    }
}

TEST(DwgRebuildSpline, ACompactFormWhoseKnotsDoNotGrowIsRefused) {
    const VersionCase& each = kVersions.back();
    const SplineEntity good = splinesOf(kChanged, each).at("295");
    const auto isCurve = [&each](const SplineEntity& spline) {
        return splineGroups(spline, each.version, splineMethod(spline, each.version)).has_value();
    };
    ASSERT_TRUE(isCurve(good));
    ASSERT_EQ(good.knots.size(), 6U);

    SplineEntity atTheStart = good;
    atTheStart.knots[1] = atTheStart.knots[0];
    EXPECT_FALSE(isCurve(atTheStart));

    SplineEntity atTheEnd = good;
    atTheEnd.knots[4] = atTheEnd.knots[5];
    EXPECT_FALSE(isCurve(atTheEnd));

    SplineEntity decreasing = good;
    std::swap(decreasing.knots[2], decreasing.knots[3]);
    EXPECT_FALSE(isCurve(decreasing));
}

/// Knots of no method, one of them double, with every degree up to one less
/// than the points.
TEST(DwgRebuildSpline, TheCompactFormAndTheClampedOneAreTheSameCurve) {
    const std::vector<double> ring{2.0, 3.5, 4.0, 7.0, 7.0, 9.25, 10.0, 13.0};
    const std::vector<Point3> control{{0.0, 0.0, 1.5},   {40.0, -5.0, 1.5}, {70.0, 20.0, 1.5},
                                      {60.0, 55.0, 1.5}, {25.0, 70.0, 1.5}, {-10.0, 60.0, 1.5},
                                      {-20.0, 25.0, 1.5}};
    for (int degree = 2; degree <= 6; ++degree) {
        SCOPED_TRACE(degree);
        SplineEntity compact = newSpline();
        compact.methodFlags = SplineEntity::kClosed;
        compact.closed = true;
        compact.periodic = true;
        compact.degree = degree;
        compact.knots = ring;
        compact.knotCount = static_cast<std::int32_t>(ring.size());
        for (const Point3& point : control) {
            compact.controlPoints.push_back({point, 1.0});
        }
        compact.controlCount = static_cast<std::int32_t>(control.size());
        const RawGroups groups = groupsOf(compact, Version::AC1032);
        EXPECT_EQ(flagsOf(groups), 2059U);
        ASSERT_EQ(all(groups, 40).size(), ring.size() + 2 * static_cast<std::size_t>(degree));

        // The same seam for the function that looks at a clamped spline.
        std::vector<SplineControlPoint> clamped;
        for (const Point3& point : points(groups, 10)) {
            clamped.push_back({point, 1.0});
        }
        EXPECT_TRUE(seamIsSmooth(degree, all(groups, 40), clamped));

        const SplineEntity again = filled(newSpline(), groups, Version::AC1032);
        EXPECT_TRUE(again.periodic);
        EXPECT_EQ(again.knots, ring);
        std::vector<Point3> controlAgain;
        controlAgain.reserve(again.controlPoints.size());
        for (const SplineControlPoint& point : again.controlPoints) {
            controlAgain.push_back(point.point);
        }
        expectNear(controlAgain, control, 1e-11);
    }
}

// ---------------------------------------------------------------------------
// The groups of the drawings of AutoCAD
// ---------------------------------------------------------------------------

TEST(DwgRebuildSpline, TheDrawingsOfAutoCadAreTheSame) {
    const std::vector<std::string> types{"SPLINE"};
    for (const VersionCase& each : kVersions) {
        for (const std::string_view file : {kDrawing, kChanged}) {
            SCOPED_TRACE(sourceOf(file, each));
            const auto report = io::rebuildDwg(readSource(sourceOf(file, each)), types);
            ASSERT_TRUE(report.ok()) << report.error().message;
            for (const RebuildDifference& difference : report.value().differences) {
                ADD_FAILURE() << std::hex << difference.handle << " " << std::dec
                              << difference.code;
            }
            EXPECT_TRUE(report.value().missing.empty());
            ASSERT_TRUE(report.value().compared.contains("SPLINE"));
            EXPECT_EQ(report.value().compared.at("SPLINE"),
                      static_cast<int>(twinOf(file, each).size()));
        }
    }
}

/// A spline that gives the groups keeps every bit, also of what the DXF does
/// not have.
TEST(DwgRebuildSpline, TheGroupsOfASplineDoNotTouchIt) {
    for (const VersionCase& each : kVersions) {
        for (const std::string_view file : {kDrawing, kChanged}) {
            for (const auto& [handle, spline] : splinesOf(file, each)) {
                SCOPED_TRACE(sourceOf(file, each) + " " + handle);
                SplineEntity same = spline;
                ASSERT_EQ(fill(same, groupsOf(spline, each.version), each.version), std::nullopt);
                same.common = spline.common;
                EXPECT_EQ(same, spline);
            }
        }
    }
}

/// The groups of the twins, without an original, give the fields that AutoCAD
/// has in the DWG, those without a group too.
TEST(DwgRebuildSpline, ANewSplineHasTheFieldsOfAutoCad) {
    for (const VersionCase& each : kVersions) {
        for (const std::string_view file : {kDrawing, kChanged}) {
            const auto splines = splinesOf(file, each);
            for (const auto& [handle, twin] : twinOf(file, each)) {
                SCOPED_TRACE(sourceOf(file, each) + " " + handle);
                ASSERT_TRUE(splines.contains(handle));
                const SplineEntity& read = splines.at(handle);
                const SplineEntity made = filled(newSpline(), twin, each.version);
                if (read.fitTolerance == 1e-10) {
                    expectGroups(groupsOf(made, each.version), twin);
                }  // else the curve is of Tecnigrafo (decision D3 of the 0.8.2)
                if (!read.hasFitForm(each.version) || first(twin, 74) != 0.0) {
                    expectSameFields(made, read);
                    expectNear(made.fitPoints, read.fitPoints, kTwinDigits);
                    continue;
                }

                // The DXF has the method and not the fit points: the control
                // form, with the method and without the bit of the fit form.
                EXPECT_FALSE(made.hasFitForm(each.version));
                EXPECT_EQ(splineMethod(made, each.version), splineMethod(read, each.version));
                EXPECT_EQ(made.methodFlags, read.methodFlags & ~SplineEntity::kUseKnotMethod);

                // A document that has them gives them as 74 and 11.
                RawGroups document = without(twin, {74});
                if (read.startTangent != Point3{}) {
                    addPoint(document, 12, read.startTangent);
                    addPoint(document, 13, read.endTangent);
                }
                for (const Point3& point : read.fitPoints) {
                    addPoint(document, 11, point);
                }
                const SplineEntity through = filled(newSpline(), document, each.version);
                expectSameFields(through, read);
                EXPECT_EQ(through.fitPoints, read.fitPoints);
                expectGroups(groupsOf(through, each.version), twin);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// One value changed
// ---------------------------------------------------------------------------

const std::vector<double>& fiveKnots() {
    static const std::vector<double> kKnots{0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 2.0};
    return kKnots;
}

const std::vector<Point3>& fivePoints() {
    static const std::vector<Point3> kPoints{
        {0.0, 0.0, 0.0}, {10.0, 20.0, 0.0}, {30.0, 25.0, 0.0}, {40.0, 5.0, 0.0}, {60.0, 0.0, 0.0}};
    return kPoints;
}

TEST(DwgRebuildSpline, OneValueOfASplineByControlVertices) {
    const RawGroups groups = splineGroupsOf(8, 3, fiveKnots(), fivePoints());
    RawGroups lower = with(with(groups, 71, "2"), 72, "8");
    lower.erase(lower.begin() + static_cast<std::ptrdiff_t>(positionOf(lower, 40)));
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const SplineEntity spline = filled(newSpline(), groups, each.version);
        expectGroups(groupsOf(spline, each.version), groups);
        for (const RawGroups& changed :
             {with(groups, 42, "0.00001"), with(groups, 43, "0.00002"), with(groups, 40, "1.25", 5),
              with(groups, 10, "12.5", 2), with(groups, 20, "-3.75", 3), lower,
              withFlags(groups, 9)}) {
            expectGroups(refilled(spline, changed, each.version), changed);
        }
    }
}

TEST(DwgRebuildSpline, TheZOfTheControlPointsSaysTheNormal) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const SplineEntity spline = splinesOf(kDrawing, each).at("C9");
        const RawGroups groups = groupsOf(spline, each.version);

        const RawGroups higher = withEach(groups, 30, "4.5");
        expectGroups(refilled(spline, higher, each.version), higher);

        // Not planar: neither the bit 8 nor the normal, which the groups may
        // still have.
        const RawGroups onePoint = with(groups, 30, "4.5", 2);
        const RawGroups inSpace =
            withFlags(without(onePoint, {210, 220, 230}), flagsOf(groups) & ~core::kSplinePlanar);
        expectGroups(refilled(spline, inSpace, each.version), inSpace);
        expectGroups(refilled(spline, onePoint, each.version), inSpace);
        expectGroups(refilled(filled(spline, inSpace, each.version), groups, each.version), groups);

        // The DWG has no place for another normal.
        SplineEntity upsideDown = spline;
        EXPECT_NE(fill(upsideDown, with(groups, 230, "-1.0"), each.version), std::nullopt);
    }
}

TEST(DwgRebuildSpline, TheWeights) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const SplineEntity spline = splinesOf(kDrawing, each).at("178");
        const RawGroups groups = groupsOf(spline, each.version);
        ASSERT_TRUE(spline.weighted);

        const RawGroups changed = with(groups, 41, "2.5", 2);
        const SplineEntity heavier = filled(spline, changed, each.version);
        EXPECT_EQ(heavier.controlPoints[1].weight, 2.5);
        expectGroups(groupsOf(heavier, each.version), changed);

        // The bit 4 and the weights are two fields (docs/adr/0059, point 1).
        const RawGroups polynomial = withFlags(groups, flagsOf(groups) & ~core::kSplineRational);
        for (const RawGroups& wanted : {polynomial, withEach(polynomial, 41, "1.0"),
                                        without(groups, {41}), without(polynomial, {41})}) {
            for (const SplineEntity& from : {spline, newSpline()}) {
                const SplineEntity made = filled(from, wanted, each.version);
                EXPECT_EQ(made.rational, (flagsOf(wanted) & core::kSplineRational) != 0);
                EXPECT_EQ(made.weighted, !all(wanted, 41).empty());
                expectGroups(groupsOf(made, each.version), wanted);
                expectGroups(refilled(made, groups, each.version), groups);
            }
        }

        SplineEntity refused = spline;
        EXPECT_EQ(fill(refused, with(groups, 41, "0.0"), each.version), "a weight is not positive");
    }
}

/// `groups` with a weight for each control point.
RawGroups weighted(const RawGroups& groups, const std::vector<double>& weights) {
    RawGroups result;
    auto weight = weights.begin();
    for (const RawGroup& group : groups) {
        result.push_back(group);
        if (group.code == 30) {
            result.push_back({41, textOf(*weight++)});
        }
    }
    EXPECT_EQ(weight, weights.end());
    return result;
}

TEST(DwgRebuildSpline, TheWeightsDoNotSetTheBit4) {
    const RawGroups groups =
        weighted(splineGroupsOf(8, 3, fiveKnots(), fivePoints()), {1.0, 2.0, 1.0, 1.0, 1.0});
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const SplineEntity made = filled(newSpline(), groups, each.version);
        EXPECT_FALSE(made.rational);
        EXPECT_TRUE(made.weighted);
        expectGroups(groupsOf(made, each.version), groups);
        expectGroups(refilled(made, withFlags(groups, 12), each.version), withFlags(groups, 12));
    }
}

// ---------------------------------------------------------------------------
// The fit points
// ---------------------------------------------------------------------------

Point3 moved(const Point3& point) {
    return {point[0] + 100.0, point[1] - 50.0, point[2]};
}

/// A quarter of a turn about the origin, and twice as large.
Point3 turnedAndScaled(const Point3& point) {
    return {-2.0 * point[1], 2.0 * point[0], point[2]};
}

using Map = Point3 (*)(const Point3&);

std::vector<Point3> mapped(std::vector<Point3> of, Map map) {
    std::ranges::transform(of, of.begin(), map);
    return of;
}

/// Moved, or turned and scaled, a fit spline keeps the fit form, with the
/// points of the document or, when the DXF has none, those of the curve.
TEST(DwgRebuildSpline, AFitSplineMovedWholeKeepsItsFitPoints) {
    for (const VersionCase& each : kVersions) {
        const auto splines = splinesOf(kDrawing, each);
        // Chord, Square root, Uniform and the closed one of the new SPLINE.
        for (const char* const handle : {"A5", "8C", "8D", "91"}) {
            const SplineEntity& spline = splines.at(handle);
            const RawGroups groups = groupsOf(spline, each.version);
            for (const Map map : {&moved, &turnedAndScaled}) {
                SCOPED_TRACE(std::string{each.year} + " " + handle +
                             (map == &moved ? " moved" : " turned and scaled"));
                // The chords are lengths; core::transformed() leaves the other
                // knots, which the spline takes from its fit points again.
                std::vector<double> knots = all(groups, 40);
                if (map == &turnedAndScaled && (flagsOf(groups) & core::kSplineKnotsChord) != 0) {
                    std::ranges::transform(knots, knots.begin(),
                                           [](double knot) { return 2.0 * knot; });
                }
                const RawGroups wanted =
                    splineGroupsOf(flagsOf(groups), 3, knots, mapped(points(groups, 10), map),
                                   mapped(points(groups, 11), map));
                const SplineEntity made = filled(spline, wanted, each.version);
                EXPECT_EQ(made.hasFitForm(each.version), spline.hasFitForm(each.version));
                EXPECT_EQ(splineMethod(made, each.version), splineMethod(spline, each.version));
                EXPECT_EQ(made.common.object.xdata, spline.common.object.xdata);
                expectNear(made.fitPoints, mapped(spline.fitPoints, map), 1e-10);
                const RawGroups actual = groupsOf(made, each.version);
                EXPECT_EQ(flagsOf(actual), flagsOf(groups));
                expectNear(points(actual, 10), points(wanted, 10), 1e-10);
            }
        }
    }
}

/// A control point moved: no fit points give the curve any more, and AutoCAD
/// writes 8 for 1064, 1096 and 1160.
TEST(DwgRebuildSpline, AChangedFitSplineIsByControlVertices) {
    for (const VersionCase& each : kVersions) {
        const auto splines = splinesOf(kDrawing, each);
        for (const char* const handle : {"A5", "A6", "8C", "8D"}) {
            SCOPED_TRACE(std::string{each.year} + " " + handle);
            const SplineEntity& spline = splines.at(handle);
            const RawGroups changed = with(groupsOf(spline, each.version), 10, "55.5", 3);
            const RawGroups wanted =
                with(withFlags(without(changed, {44, 12, 22, 32, 13, 23, 33, 11, 21, 31}),
                               core::kSplinePlanar),
                     74, "0");
            // From a document that dropped its fit data, or that did not; and
            // without an original.
            expectSameFields(filled(spline, changed, each.version),
                             filled(newSpline(), wanted, each.version));
            expectGroups(refilled(spline, changed, each.version), wanted);
            expectGroups(refilled(spline, wanted, each.version), wanted);
            expectGroups(refilled(newSpline(), changed, each.version), wanted);
            const SplineEntity made = filled(spline, changed, each.version);
            EXPECT_EQ(made.methodFlags, 0);
            EXPECT_EQ(made.knotMethod, SplineMethod::kCustom);
            EXPECT_TRUE(made.common.object.xdata.empty());
        }
    }
}

TEST(DwgRebuildSpline, TheFitDataOfTheGroups) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const SplineEntity spline = splinesOf(kDrawing, each).at("A6");  // with two tangents
        const RawGroups groups = groupsOf(spline, each.version);
        ASSERT_NE(spline.startTangent, Point3{});
        ASSERT_NE(spline.endTangent, Point3{});

        // With a tolerance the points stay (decision D3), whatever the curve.
        const SplineEntity loose = filled(spline, with(groups, 44, "0.5"), each.version);
        EXPECT_EQ(loose.fitTolerance, 0.5);
        EXPECT_EQ(loose.fitPoints, spline.fitPoints);
        EXPECT_EQ(first(groupsOf(loose, each.version), 44), 0.5);
        // AutoCAD writes 1e-10 for 0.
        EXPECT_EQ(filled(spline, with(groups, 44, "0.0"), each.version).fitTolerance, 1e-10);

        // A fit point or a tangent without its curve.
        for (const RawGroups& changed :
             {with(groups, 11, "1.5", 2), with(groups, 12, "-0.25"), with(groups, 13, "-0.25")}) {
            const SplineEntity made = filled(spline, changed, each.version);
            EXPECT_FALSE(made.hasFitForm(each.version));
            EXPECT_EQ(flagsOf(groupsOf(made, each.version)), core::kSplinePlanar);
            EXPECT_EQ(points(groupsOf(made, each.version), 10), points(groups, 10));
        }

        // A tangent is a direction: twice as long it gives the same curve.
        const RawGroups longer = with(with(groups, 12, textOf(2.0 * spline.startTangent[0])), 22,
                                      textOf(2.0 * spline.startTangent[1]));
        expectGroups(refilled(spline, longer, each.version), groups);
    }
}

std::vector<Point3> lifted(const std::vector<core::Vec2>& of) {
    std::vector<Point3> result;
    result.reserve(of.size());
    for (const core::Vec2& point : of) {
        result.push_back({point.x, point.y, 0.0});
    }
    return result;
}

/// The groups of the spline with the chord knots and without tangents through
/// four points, all moved by `x`.
RawGroups throughFourPoints(double x = 0.0) {
    core::FitInput input;
    input.points = {{x, 0.0}, {x + 20.0, 10.0}, {x + 45.0, -5.0}, {x + 60.0, 15.0}};
    const auto curve = core::fittedSpline(input);
    if (!curve) {
        ADD_FAILURE() << "no curve";
        return {};
    }
    return splineGroupsOf(1064, 3, curve->knots, lifted(curve->controlPoints),
                          lifted(input.points));
}

/// The same curve by control vertices, without the fit data.
RawGroups byControlVertices(const RawGroups& groups) {
    return splineGroupsOf(8, 3, all(groups, 40), points(groups, 10));
}

TEST(DwgRebuildSpline, NewFitPoints) {
    const RawGroups wanted = throughFourPoints();
    const std::vector<Point3> through = points(wanted, 11);
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        for (const SplineEntity& from : {newSpline(), splinesOf(kDrawing, each).at("A5")}) {
            expectGroups(refilled(from, wanted, each.version), wanted);
            // Without 40 and 10 the curve is that of the fit points; without
            // the bits of the method it is of the old SPLINE.
            expectGroups(refilled(from, splineGroupsOf(1064, 3, {}, {}, through), each.version),
                         wanted);
            expectGroups(refilled(from, withFlags(wanted, 8), each.version), wanted);
        }
    }
}

/// Far from the origin the band of the knots is not that of the coordinates: a
/// knot changed by less than the second one stays changed.
TEST(DwgRebuildSpline, AKnotChangedFarFromTheOriginIsKept) {
    const RawGroups groups = throughFourPoints(1e6);
    const double knot = all(groups, 40).at(4);
    ASSERT_LT(2e-8, kBand * 1e6);
    const RawGroups changed = with(groups, 40, textOf(knot + 2e-8), 5);
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const SplineEntity spline = filled(newSpline(), groups, each.version);
        EXPECT_TRUE(spline.hasFitForm(each.version));
        for (const SplineEntity& from : {spline, newSpline()}) {
            const SplineEntity made = filled(from, changed, each.version);
            EXPECT_FALSE(made.hasFitForm(each.version));
            EXPECT_EQ(made.knots, all(changed, 40));
            expectGroups(groupsOf(made, each.version), byControlVertices(changed));
        }
    }
}

/// A spline moved far from the origin has the same knots, and chords rounded as
/// its points are there: it keeps its fit points, unless a knot changes too.
TEST(DwgRebuildSpline, AFitSplineMovedFarFromTheOriginKeepsItsFitPoints) {
    const Map far = [](const Point3& point) {
        return Point3{point[0] + 1234567.1, point[1] + 4567890.3, point[2]};
    };
    for (const VersionCase& each : kVersions) {
        const auto splines = splinesOf(kDrawing, each);
        for (const char* const handle : {"A5", "8C", "91"}) {
            SCOPED_TRACE(std::string{each.year} + " " + handle);
            const SplineEntity& spline = splines.at(handle);
            const RawGroups groups = groupsOf(spline, each.version);
            const RawGroups wanted =
                splineGroupsOf(flagsOf(groups), 3, all(groups, 40), mapped(points(groups, 10), far),
                               mapped(points(groups, 11), far));
            const SplineEntity made = filled(spline, wanted, each.version);
            EXPECT_EQ(made.hasFitForm(each.version), spline.hasFitForm(each.version));
            EXPECT_EQ(splineMethod(made, each.version), splineMethod(spline, each.version));
            EXPECT_EQ(made.common.object.xdata, spline.common.object.xdata);
            EXPECT_EQ(flagsOf(groupsOf(made, each.version)), flagsOf(groups));
            expectNear(made.fitPoints, mapped(spline.fitPoints, far), 1e-8);

            const RawGroups changed = with(wanted, 40, textOf(all(groups, 40).at(4) + 2e-8), 5);
            const SplineEntity other = filled(spline, changed, each.version);
            EXPECT_FALSE(other.hasFitForm(each.version));
            EXPECT_EQ(all(groupsOf(other, each.version), 40), all(changed, 40));
        }
    }
}

/// The curve of a natural end goes in one direction: the tangent of the
/// document that has another one is not that of its fit points.
TEST(DwgRebuildSpline, ATangentWithAnotherDirectionThanTheCurve) {
    const RawGroups groups = throughFourPoints();
    const std::vector<Point3> control = points(groups, 10);
    const Point3 start{control[1][0] - control[0][0], control[1][1] - control[0][1], 0.0};
    const std::size_t last = control.size() - 1;
    const Point3 end{control[last][0] - control[last - 1][0],
                     control[last][1] - control[last - 1][1], 0.0};
    const auto withTangent = [&groups](int code, const Point3& tangent) {
        RawGroups result = groups;
        addPoint(result, code, tangent);
        return result;
    };
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        for (const SplineEntity& from : {filled(newSpline(), groups, each.version), newSpline()}) {
            for (const RawGroups& wanted :
                 {withTangent(12, {0.0, 1.0, 0.0}), withTangent(13, {0.0, 1.0, 0.0}),
                  withTangent(12, {-start[0], -start[1], 0.0}),
                  withTangent(13, {-end[0], -end[1], 0.0})}) {
                expectGroups(refilled(from, wanted, each.version), byControlVertices(groups));
            }

            // With its direction, whatever the length, it is the derivative
            // that AutoCAD writes.
            const SplineEntity atStart = filled(from, withTangent(12, start), each.version);
            EXPECT_TRUE(atStart.hasFitForm(each.version));
            EXPECT_EQ(atStart.endTangent, Point3{});
            const SplineEntity atEnd = filled(from, withTangent(13, end), each.version);
            EXPECT_TRUE(atEnd.hasFitForm(each.version));
            EXPECT_EQ(atEnd.startTangent, Point3{});
            const double first = all(groups, 40).at(4) / 3.0;
            expectNear({atStart.startTangent}, {{start[0] / first, start[1] / first, 0.0}}, 1e-12);
        }
    }
}

/// The fit form has no place for the tolerances 42 and 43, for the weights nor
/// for the bit 4.
TEST(DwgRebuildSpline, WhatTheFitFormCannotHold) {
    const RawGroups groups = throughFourPoints();
    const std::string refused = "the values of groups 42 and 43 cannot be kept through fit points";
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const SplineEntity through = filled(newSpline(), groups, each.version);
        for (const SplineEntity& from : {through, newSpline()}) {
            for (const RawGroups& wanted : {with(groups, 42, "0.001"), with(groups, 43, "0.002")}) {
                SplineEntity spline = from;
                EXPECT_EQ(fill(spline, wanted, each.version), refused);
            }
            // By control vertices they have their fields.
            const RawGroups vertices =
                with(with(byControlVertices(groups), 42, "0.001"), 43, "0.002");
            expectGroups(refilled(from, vertices, each.version), vertices);

            const std::vector<double> weights{1.0, 2.0, 1.0, 1.0, 1.0, 1.0};
            for (const char* const tolerance : {"0.0000000001", "0.5"}) {
                const RawGroups document = with(groups, 44, tolerance);
                expectGroups(refilled(from, weighted(document, weights), each.version),
                             weighted(byControlVertices(groups), weights));
                expectGroups(refilled(from, withFlags(document, 1068), each.version),
                             withFlags(byControlVertices(groups), 12));
            }
        }
    }
    // The same for fit points that the DXF does not have.
    for (const VersionCase& each : {kVersions[1], kVersions[2]}) {
        SplineEntity hidden = splinesOf(kDrawing, each).at("8C");
        const RawGroups changed = with(groupsOf(hidden, each.version), 42, "0.001");
        EXPECT_EQ(fill(hidden, changed, each.version), refused);
    }
}

// ---------------------------------------------------------------------------
// The closed splines and the method
// ---------------------------------------------------------------------------

/// 3115 becomes 2059 when a vertex moves with the one that repeats it, as 295
/// of dwg-spline-modificate.
TEST(DwgRebuildSpline, AChangedClosedSplineIsByControlVertices) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const bool since2013 = each.version >= Version::AC1027;
        const auto splines = splinesOf(kDrawing, each);
        const RawGroups changed = twinOf(kChanged, each).at("295");
        ASSERT_EQ(flagsOf(changed), 2059U);
        for (const SplineEntity& from : {splines.at("91"), splines.at("90"), newSpline()}) {
            // The document dropped the fit method, or it did not.
            for (const std::uint32_t flags : {2059U, 3115U}) {
                const SplineEntity made = filled(from, withFlags(changed, flags), each.version);
                expectGroups(groupsOf(made, each.version), changed);
                EXPECT_TRUE(made.periodic);
                EXPECT_EQ(made.controlPoints.size(), since2013 ? 5U : 8U);
                EXPECT_EQ(made.methodFlags, since2013 ? SplineEntity::kClosed : 0);
                EXPECT_EQ(made.common.object.xdata.size(), since2013 ? 0U : 2U);
            }
        }
    }
}

/// A vertex next to the seam moves without the one that repeats it: 9.
TEST(DwgRebuildSpline, AVertexNextToTheSeamMakesACorner) {
    for (const VersionCase& each : kVersions) {
        const SplineEntity closed = splinesOf(kDrawing, each).at("90");
        const RawGroups groups = groupsOf(closed, each.version);
        ASSERT_EQ(flagsOf(groups), 2059U);
        ASSERT_EQ(points(groups, 10).size(), 8U);
        for (const int vertex : {2, 7}) {
            SCOPED_TRACE(std::string{each.year} + " vertex " + std::to_string(vertex));
            const RawGroups corner = with(groups, 10, "33.5", vertex);
            const SplineEntity made = filled(closed, corner, each.version);
            expectGroups(groupsOf(made, each.version), withFlags(corner, 9));
            EXPECT_TRUE(made.closed);
            EXPECT_FALSE(made.periodic);
            EXPECT_EQ(made.methodFlags, 0);
            EXPECT_TRUE(made.common.object.xdata.empty());
            // Smooth again, and not of the new SPLINE: 11, as 15F.
            expectGroups(refilled(made, withFlags(groups, 9), each.version), withFlags(groups, 11));
            expectGroups(refilled(made, groups, each.version), groups);
        }
    }
}

TEST(DwgRebuildSpline, TheMethodIn2010NeedsItsApplications) {
    const VersionCase& each = kVersions.front();
    const auto twin = twinOf(kDrawing, each);
    for (const char* const handle : {"8C", "90", "91"}) {
        SplineEntity spline = newSpline();
        EXPECT_NE(fill(spline, twin.at(handle), each.version, namesIn(false)), std::nullopt)
            << handle;
    }
    // The fit points of the old SPLINE and the control vertices need none.
    for (const char* const handle : {"A5", "C9"}) {
        SplineEntity spline = newSpline();
        EXPECT_EQ(fill(spline, twin.at(handle), each.version, namesIn(false)), std::nullopt)
            << handle;
    }
}

TEST(DwgRebuildSpline, TheExtendedDataOfOthersStay) {
    const VersionCase& each = kVersions.front();
    SplineEntity spline = splinesOf(kDrawing, each).at("90");
    ASSERT_EQ(spline.common.object.xdata.size(), 2U);
    RawGroups corner = with(groupsOf(spline, each.version), 10, "33.5", 2);
    XdataApp other = spline.common.object.xdata.front();
    other.application.value = kOtherData;
    other.items.resize(1);
    spline.common.object.xdata.push_back(other);
    corner.push_back({1001, "OTHER"});
    corner.push_back({1070, std::to_string(other.items.front().shortValue)});
    EXPECT_EQ(filled(spline, corner, each.version).common.object.xdata, Xdata{other});
}

/// An application with these 1070.
XdataApp shorts(std::uint64_t application, std::initializer_list<int> values) {
    XdataApp app{{5, application}, {}};
    for (const int value : values) {
        XdataItem item;
        item.code = XdataItem::kShort;
        item.shortValue = static_cast<std::int16_t>(value);
        app.items.push_back(item);
    }
    return app;
}

/// What the codec does not know in the XDATA of the method is only in the DWG:
/// it stays, in its order, when the method changes.
TEST(DwgRebuildSpline, TheUnknownDataOfTheMethodStay) {
    const Version version = Version::AC1024;
    const RawGroups vertices = splineGroupsOf(8, 3, fiveKnots(), fivePoints());
    const RawGroups method = withFlags(vertices, 1288);
    const auto xdataAfter = [version](const Xdata& xdata, const RawGroups& from,
                                      const RawGroups& wanted) {
        SplineEntity spline = filled(newSpline(), from, version);
        spline.common.object.xdata = xdata;
        EXPECT_EQ(flagsOf(groupsOf(spline, version)), flagsOf(from));
        const SplineEntity made = filled(spline, wanted, version);
        expectGroups(groupsOf(made, version), wanted);
        return made.common.object.xdata;
    };

    const Xdata after{shorts(kData, {100, 0, 101, 0, 102, 15, 105, 42})};
    const Xdata unknown{shorts(kData, {105, 42})};
    EXPECT_EQ(xdataAfter(after, method, vertices), unknown);
    EXPECT_EQ(xdataAfter(unknown, vertices, method), after);
    EXPECT_EQ(xdataAfter({shorts(kData, {106, 1, 100, 0, 101, 0, 105, 42, 102, 15, 107, 2})},
                         method, vertices),
              Xdata{shorts(kData, {106, 1, 105, 42, 107, 2})});

    // Items that are not pairs, and the order of the applications.
    XdataItem text;
    text.text = "unknown";
    XdataApp mixed = shorts(kData, {100, 0, 101, 0, 102, 15});
    mixed.items.push_back(text);
    const XdataApp onlyText{{5, kData}, {text}};
    EXPECT_EQ(xdataAfter({mixed}, method, vertices), Xdata{onlyText});
    EXPECT_EQ(xdataAfter({onlyText}, vertices, method), Xdata{mixed});

    // The frame of the control vertices, which no group says.
    EXPECT_EQ(xdataAfter({shorts(kData, {100, 0, 101, 1, 102, 15})}, method, vertices),
              Xdata{shorts(kData, {100, 1, 101, 1, 102, 15})});

    // To the fit form and back.
    const RawGroups through = throughFourPoints();
    EXPECT_EQ(xdataAfter(after, method, through), unknown);
    EXPECT_EQ(xdataAfter(unknown, through, vertices), unknown);
    EXPECT_EQ(xdataAfter(unknown, through, method), after);
}

TEST(DwgRebuildSpline, TheUnknownDataOfAClosedSplineStay) {
    const VersionCase& each = kVersions.front();
    SplineEntity closed = splinesOf(kDrawing, each).at("90");
    const RawGroups groups = groupsOf(closed, each.version);
    Xdata& xdata = closed.common.object.xdata;
    const auto second = std::ranges::find(
        xdata, kClosedData, [](const XdataApp& app) { return app.application.value; });
    ASSERT_NE(second, xdata.end());
    const XdataApp unknown = shorts(kClosedData, {105, 42});
    second->items.insert(second->items.end(), unknown.items.begin(), unknown.items.end());

    const SplineEntity corner = filled(closed, with(groups, 10, "33.5", 2), each.version);
    EXPECT_EQ(corner.common.object.xdata, Xdata{unknown});
    const SplineEntity again = filled(corner, groups, each.version);
    expectGroups(groupsOf(again, each.version), groups);
    for (const XdataApp& app : xdata) {
        EXPECT_NE(std::ranges::find(again.common.object.xdata, app),
                  again.common.object.xdata.end());
    }
}

/// 1288: the fit method after a change that keeps it (docs/adr/0059, point 4).
TEST(DwgRebuildSpline, TheFitMethodWithCustomKnots) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const RawGroups groups = splineGroupsOf(1288, 3, fiveKnots(), fivePoints());
        expectGroups(refilled(newSpline(), groups, each.version), groups);
        // Without the bit 256 nothing says which knots: no such method.
        expectGroups(refilled(newSpline(), withFlags(groups, 1032), each.version),
                     withFlags(groups, 8));
    }
}

// ---------------------------------------------------------------------------
// The lists
// ---------------------------------------------------------------------------

TEST(DwgRebuildSpline, TheListsWithOneMoreOneLessAndNone) {
    const std::vector<Point3>& five = fivePoints();
    std::vector<Point3> six = five;
    six.push_back({70.0, 5.0, 0.0});
    const std::vector<Point3> four(five.begin(), five.end() - 1);
    for (const VersionCase& each : kVersions) {
        const auto splines = splinesOf(kDrawing, each);
        for (const char* const handle : {"C9", "A5", "8C", "90", "91", "178"}) {
            SCOPED_TRACE(std::string{each.year} + " " + handle);
            const SplineEntity& spline = splines.at(handle);
            for (const RawGroups& wanted :
                 {splineGroupsOf(8, 3, fiveKnots(), five),
                  splineGroupsOf(8, 3, {0.0, 0.0, 0.0, 0.0, 1.0, 1.5, 2.0, 2.0, 2.0, 2.0}, six),
                  splineGroupsOf(8, 3, {0.0, 0.0, 0.0, 0.0, 2.0, 2.0, 2.0, 2.0}, four)}) {
                expectGroups(refilled(spline, wanted, each.version), wanted);
            }
            SplineEntity empty = spline;
            EXPECT_EQ(fill(empty, splineGroupsOf(8, 3, {}, {}), each.version),
                      "it has neither control points nor fit points");
        }

        // The fit points, one more, one less or none, with the same curve.
        SCOPED_TRACE(each.year);
        const SplineEntity& through = splines.at("A5");
        const RawGroups groups = groupsOf(through, each.version);
        std::vector<Point3> more = points(groups, 11);
        more.push_back({200.0, 10.0, 0.0});
        const std::vector<Point3> less(more.begin(), more.end() - 2);
        const RawGroups wanted = splineGroupsOf(8, 3, all(groups, 40), points(groups, 10));
        for (const std::vector<Point3>& list : {more, less, std::vector<Point3>{}}) {
            expectGroups(refilled(through,
                                  splineGroupsOf(flagsOf(groups), 3, all(groups, 40),
                                                 points(groups, 10), list),
                                  each.version),
                         wanted);
        }
    }
}

TEST(DwgRebuildSpline, GroupsThatNoSplineHasAreFailures) {
    const std::vector<Point3>& five = fivePoints();
    const RawGroups good = splineGroupsOf(8, 3, fiveKnots(), five);
    const auto failure = [](const RawGroups& groups) {
        SplineEntity spline = newSpline();
        return fill(spline, groups, Version::AC1032);
    };
    ASSERT_EQ(failure(good), std::nullopt);

    EXPECT_EQ(failure(with(good, 72, "7")), "a list of 9 items has the count 7");
    EXPECT_EQ(failure(with(good, 73, "6")), "a list of 5 items has the count 6");
    EXPECT_EQ(failure(with(good, 74, "-1")), "a list of 0 items has the count -1");
    EXPECT_EQ(failure(with(good, 71, "0")), "its degree is not positive");
    EXPECT_EQ(failure(with(good, 71, "5")), "it has too few control points for its degree");
    EXPECT_EQ(failure(with(good, 71, "2")),
              "its knots are not as many as its control points, plus its degree, plus 1");
    EXPECT_EQ(failure(with(good, 40, "3.0", 2)), "its knots do not grow");
    EXPECT_NE(failure(with(good, 40, "x")), std::nullopt);

    RawGroups half = good;
    half.push_back({10, "1.0"});
    EXPECT_EQ(failure(half), "a point of group 10 is not whole");
    RawGroups oneWeight = good;
    oneWeight.push_back({41, "2.0"});
    EXPECT_EQ(failure(oneWeight), "it has 5 control points and 1 weights");

    // Two equal fit points in a row give no curve.
    EXPECT_EQ(failure(splineGroupsOf(1064, 3, {}, {}, {five[0], five[0], five[1]})),
              "its fit points give no curve");
}

/// The groups that a DXF may leave out.
TEST(DwgRebuildSpline, TheDefaultsOfAutoCad) {
    const RawGroups groups = splineGroupsOf(8, 3, fiveKnots(), fivePoints());
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.year);
        const SplineEntity spline =
            filled(newSpline(), without(groups, {30, 42, 43, 70, 71, 72, 73, 74, 210, 220, 230}),
                   each.version);
        EXPECT_EQ(spline.form, SplineEntity::kControlForm);
        EXPECT_EQ(spline.methodFlags, 0);
        EXPECT_EQ(spline.knotMethod, SplineMethod::kCustom);
        expectGroups(groupsOf(spline, each.version), groups);
    }
}

}  // namespace
}  // namespace tg::io::dwg
