// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// SPLINE of the DWG, with the groups that AutoCAD computes for the DXF
// (docs/tappe/0.8.3/PT24-spline.md, "Test richiesti"). The values are those of
// the AutoCAD twins of Matleyx78/dxf-test-file at 7cd064d.

#include "dwg/dwg_spline.hpp"

#include "dwg/dwg_blocks.hpp"
#include "dwg/dwg_common.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_io.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg/dwg_tables.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "dxf_entities.hpp"
#include "solid_space/geom2d/spline_fit.hpp"
#include "tg/core/document.hpp"
#include "tg/core/dwg_source.hpp"
#include "tg/core/entity_id.hpp"
#include "tg/core/grips.hpp"
#include "tg/core/raw_drawing.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/core/vec2.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io::dwg {
namespace {

using testing::DwgBuild;
using testing::objectOf;
using Groups = core::RawGroups;

// Rule N1; dwg_spline.cpp cannot include solid-space and has the same value.
constexpr double kBand = 0x1p-44;
static_assert(kBand == solid_space::geom2d::kRelativeFitError);

struct VersionCase {
    std::string_view name;
    Version version;
    DxfVersion dxf;
    std::string_view source;
};

constexpr std::array<VersionCase, 3> kVersions{
    {{"AC1024", Version::AC1024, DxfVersion::R2010, "dwg-spline-2010"},
     {"AC1027", Version::AC1027, DxfVersion::R2013, "dwg-spline-2013"},
     {"AC1032", Version::AC1032, DxfVersion::R2018, "dwg-spline-2018"}}};

constexpr std::uint8_t kSoftOwner = 2;
constexpr std::uint8_t kHardOwner = 3;
constexpr std::uint8_t kSoftPointer = 4;
constexpr std::uint8_t kHardPointer = 5;

constexpr std::uint64_t kLayer = 0x10;
constexpr std::uint64_t kModel = 0x70;
constexpr std::uint64_t kPaper = 0x6C;
constexpr std::uint64_t kPin = 0x40;
constexpr std::uint64_t kData = 0x24B;        // the APPID ACAD_SPLINE_DATA
constexpr std::uint64_t kClosedData = 0x24C;  // the APPID ACAD_SPLINE_DATA2
constexpr std::uint64_t kOtherData = 0x24D;

constexpr std::uint32_t kKnotsCustom = 256;
constexpr std::uint32_t kClosedPeriodic = 2048;
/// How far a coordinate below 1000 may be from the 16 digits of the twin.
constexpr double kTwinDigits = 1e-12;
constexpr std::string_view kNoCurve = "SPLINE data that give no curve of the DXF";

// ---------------------------------------------------------------------------
// The twins
// ---------------------------------------------------------------------------

std::string readSource(std::string_view source) {
    const std::ifstream input{std::filesystem::path{TG_DWG_SPLINE_TEST_SOURCES} / source,
                              std::ios::binary};
    EXPECT_TRUE(input.is_open()) << source;
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return std::move(bytes).str();
}

/// The groups after "100 AcDbSpline" of every SPLINE, by handle.
using Splines = std::map<std::string, Groups>;

Splines splinesOf(const Groups& groups) {
    Splines splines;
    auto at = groups.begin();
    while (at != groups.end()) {
        const auto next = std::ranges::find(at + 1, groups.end(), 0, &core::RawGroup::code);
        if (*at == core::RawGroup{0, "SPLINE"}) {
            const auto handle = std::ranges::find(at, next, 5, &core::RawGroup::code);
            const auto marker = std::ranges::find(at, next, core::RawGroup{100, "AcDbSpline"});
            if (handle != next && marker != next) {
                splines[handle->value] = Groups(marker + 1, next);
            }
        }
        at = next;
    }
    return splines;
}

Splines splinesOf(std::string_view dxf) {
    const auto file = readGroups(dxf);
    if (!file.ok()) {
        ADD_FAILURE() << file.error().message;
        return {};
    }
    return splinesOf(file.value().groups);
}

/// The 17 splines of the twin of a version.
Splines twinOf(const VersionCase& each) {
    Splines twin = splinesOf(std::string_view{readSource(std::string{each.source} + "-dxf")});
    EXPECT_EQ(twin.size(), 17U);
    return twin;
}

double number(std::string_view text) {
    text.remove_prefix(std::min(text.find_first_not_of(' '), text.size()));
    const auto value = parseNumber(text);
    EXPECT_TRUE(value.has_value()) << text;
    return value.value_or(0.0);
}

std::vector<double> all(const Groups& groups, int code) {
    std::vector<double> values;
    for (const core::RawGroup& group : groups) {
        if (group.code == code) {
            values.push_back(number(group.value));
        }
    }
    return values;
}

double first(const Groups& groups, int code) {
    const std::vector<double> values = all(groups, code);
    EXPECT_FALSE(values.empty()) << code;
    return values.empty() ? 0.0 : values.front();
}

std::vector<Point3> points(const Groups& groups, int code) {
    const std::vector<double> x = all(groups, code);
    const std::vector<double> y = all(groups, code + 10);
    const std::vector<double> z = all(groups, code + 20);
    std::vector<Point3> result;
    for (std::size_t index = 0; index < x.size(); ++index) {
        result.push_back({x[index], y.at(index), z.at(index)});
    }
    return result;
}

// ---------------------------------------------------------------------------
// The data of the DWG from the pairs of the twin
// ---------------------------------------------------------------------------

/// The fit points that the DWG 2013 and 2018 have and no DXF does.
std::vector<Point3> hiddenFitPoints(std::string_view handle) {
    if (handle == "8C") {
        return {{12.7, 172.4, 0},
                {27.3, 191.8, 0},
                {43.6, 176.9, 0},
                {59.2, 195.3, 0},
                {76.8, 174.1, 0}};
    }
    if (handle == "8D") {
        return {{101.6, 173.2, 0},
                {116.4, 192.7, 0},
                {132.9, 177.5, 0},
                {148.3, 196.4, 0},
                {165.7, 175.6, 0}};
    }
    if (handle == "91") {
        return {{103.4, 212.8, 0}, {126.7, 209.9, 0}, {133.8, 231.6, 0},
                {112.2, 238.7, 0}, {98.1, 227.3, 0},  {103.4, 212.8, 0}};
    }
    return {};
}

/// The control points of the compact form of the spline 90.
std::vector<SplineControlPoint> compactPoints() {
    return {{{14.2, 211.6, 0}, 1.0},
            {{38.9, 208.3, 0}, 1.0},
            {{46.1, 229.7, 0}, 1.0},
            {{27.4, 238.2, 0}, 1.0},
            {{9.6, 226.9, 0}, 1.0}};
}

CommonEntity commonOf(std::uint64_t handle, std::uint64_t owner = kModel) {
    CommonEntity common;
    common.object.handle = {0, handle};
    common.layer = {kHardPointer, kLayer};
    common.mode = CommonEntity::kModelSpace;
    if (owner == kPaper) {
        common.mode = CommonEntity::kPaperSpace;
    } else if (owner != kModel) {
        common.object.owner = {kSoftPointer, owner};
        common.mode = CommonEntity::kOwned;
    }
    return common;
}

XdataApp shorts(std::uint64_t application, const std::vector<std::int16_t>& values) {
    XdataApp app;
    app.application = {kHardPointer, application};
    for (const std::int16_t value : values) {
        XdataItem item;
        item.code = XdataItem::kShort;
        item.shortValue = value;
        app.items.push_back(item);
    }
    return app;
}

void setControls(SplineEntity& spline, std::vector<double> knots,
                 std::vector<SplineControlPoint> controls) {
    spline.knotCount = static_cast<std::int32_t>(knots.size());
    spline.controlCount = static_cast<std::int32_t>(controls.size());
    spline.knots = std::move(knots);
    spline.controlPoints = std::move(controls);
}

void setFitPoints(SplineEntity& spline, std::vector<Point3> fitPoints) {
    spline.fitCount = static_cast<std::int32_t>(fitPoints.size());
    spline.fitPoints = std::move(fitPoints);
}

/// The derivatives at the two ends of the cubic with these knots and points.
std::pair<Point3, Point3> endDerivatives(const std::vector<double>& knots,
                                         const std::vector<Point3>& control) {
    const auto derivative = [](const Point3& from, const Point3& to, double span) {
        return Point3{3.0 * (to[0] - from[0]) / span, 3.0 * (to[1] - from[1]) / span, 0.0};
    };
    const std::size_t last = control.size() - 1;
    return {derivative(control[0], control[1], knots[4] - knots[1]),
            derivative(control[last - 1], control[last], knots[last + 3] - knots[last])};
}

std::int32_t knotMethodOf(std::uint32_t flags) {
    if ((flags & core::kSplineKnotsChord) != 0) {
        return SplineMethod::kChord;
    }
    if ((flags & core::kSplineKnotsSquareRoot) != 0) {
        return SplineMethod::kSquareRoot;
    }
    return (flags & core::kSplineKnotsUniform) != 0 ? SplineMethod::kUniform
                                                    : SplineMethod::kCustom;
}

/// Says in `spline` how it was made: in the fields since 2013, in the XDATA
/// of 2010 unless the form says it.
void setMethod(SplineEntity& spline, std::uint32_t flags, bool withFitData, Version version) {
    const bool fitMethod = (flags & core::kSplineFitMethod) != 0;
    const bool newClosed = (flags & kClosedPeriodic) != 0;
    const std::int32_t knots = knotMethodOf(flags);
    if (version >= Version::AC1027) {
        spline.methodFlags =
            (fitMethod ? SplineEntity::kFitMethod | SplineEntity::kUseKnotMethod : 0) |
            (newClosed ? SplineEntity::kClosed : 0);
        spline.knotMethod = knots;
    } else if (withFitData) {
        spline.form = SplineEntity::kFitForm;
    } else if (fitMethod || newClosed) {
        const auto method = static_cast<std::int16_t>(knots);
        const std::int16_t byVertices = fitMethod ? 0 : 1;
        Xdata& xdata = spline.common.object.xdata;
        xdata.push_back(shorts(kData, {100, byVertices, 101, 0, 102, method}));
        if (newClosed) {
            xdata.push_back(shorts(kClosedData, {103, 1, 104, method}));
        }
    }
}

void setControlsFromTwin(SplineEntity& spline, const Groups& twin) {
    std::vector<SplineControlPoint> controls;
    for (const Point3& point : points(twin, 10)) {
        controls.push_back({point, 1.0});
    }
    const std::vector<double> weights = all(twin, 41);
    spline.weighted = !weights.empty();
    for (std::size_t index = 0; index < weights.size(); ++index) {
        controls.at(index).weight = weights[index];
    }
    setControls(spline, all(twin, 40), std::move(controls));
}

/// The spline `handle` as AutoCAD keeps it in the DWG of `version`.
SplineEntity splineFromTwin(const std::string& handle, const Groups& twin, Version version) {
    const auto flags = static_cast<std::uint32_t>(first(twin, 70));
    const bool newClosed = (flags & kClosedPeriodic) != 0;
    const bool withFitData = first(twin, 74) != 0.0;
    SplineEntity spline;
    spline.common = commonOf(std::stoull(handle, nullptr, 16));
    spline.degree = static_cast<std::int32_t>(first(twin, 71));
    setMethod(spline, flags, withFitData, version);
    if (withFitData) {
        setFitPoints(spline, points(twin, 11));
        spline.fitTolerance = first(twin, 44);
        const std::vector<Point3> start = points(twin, 12);
        const std::vector<Point3> end = points(twin, 13);
        spline.startTangent = start.empty() ? Point3{} : start.front();
        spline.endTangent = end.empty() ? Point3{} : end.front();
    } else if (version >= Version::AC1027 && (flags & core::kSplineFitMethod) != 0) {
        setFitPoints(spline, hiddenFitPoints(handle));
        if (!newClosed) {
            std::tie(spline.startTangent, spline.endTangent) =
                endDerivatives(all(twin, 40), points(twin, 10));
        }
    } else {
        spline.rational = (flags & core::kSplineRational) != 0;
        spline.closed = (flags & core::kSplineClosed) != 0;
        if (version < Version::AC1027) {
            spline.periodic = (flags & core::kSplinePeriodic) != 0;
        }
        setControlsFromTwin(spline, twin);
        if (newClosed && version >= Version::AC1027) {
            spline.periodic = true;
            setControls(spline, {0.0, 1.0, 2.0, 3.0, 4.0, 5.0}, compactPoints());
        }
    }
    return spline;
}

SplineEntity splineOf(const std::string& handle, const VersionCase& each) {
    return splineFromTwin(handle, twinOf(each).at(handle), each.version);
}

GroupsContext context() {
    GroupsContext result;
    result.modelSpace = kModel;
    result.nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        switch (handle) {
            case kLayer:
                return "0";
            case kData:
                return "ACAD_SPLINE_DATA";
            case kClosedData:
                return "ACAD_SPLINE_DATA2";
            case kOtherData:
                return "OTHER";
            default:
                return std::nullopt;
        }
    };
    return result;
}

/// The groups after "100 AcDbSpline".
Groups groupsOf(const SplineEntity& spline, Version version) {
    const DescribedGroups described = objectGroups(spline, version, context());
    EXPECT_EQ(described.unreadableName, std::nullopt);
    const auto marker = std::ranges::find(described.groups, core::RawGroup{100, "AcDbSpline"});
    if (marker == described.groups.end()) {
        ADD_FAILURE() << "no AcDbSpline";
        return {};
    }
    return {marker + 1, described.groups.end()};
}

/// The spline read from the bits of `spline`, which come out the same again.
Result<SplineEntity> readBack(const SplineEntity& spline, Version version) {
    const std::uint64_t handle = spline.common.object.handle.value;
    const auto built = objectOf(handle, 0, spline, version);
    const ObjectBits bits{{built.data.bytes(), 0, built.data.position()},
                          {built.strings.bytes(), 0, built.strings.position()},
                          {built.handles.bytes(), 0, built.handles.position()}};
    BitReader data{built.data.bytes(), 0, built.data.position()};
    BitReader strings{built.strings.bytes(), 0, built.strings.position()};
    BitReader handles{built.handles.bytes(), 0, built.handles.position()};
    auto read = decodeObject<SplineEntity>(version, handle, data, strings, handles);
    if (read.ok()) {
        EXPECT_EQ(data.remaining() + strings.remaining() + handles.remaining(), 0U);
        EXPECT_EQ(recodeObject(read.value(), version, handle, bits), std::nullopt);
    }
    return read;
}

void expectRoundTrip(const SplineEntity& spline, Version version) {
    const auto read = readBack(spline, version);
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_EQ(read.value(), spline);
}

double largest(const std::vector<Point3>& of) {
    double magnitude = 0.0;
    for (const Point3& point : of) {
        for (const double coordinate : point) {
            magnitude = std::max(magnitude, std::abs(coordinate));
        }
    }
    return magnitude;
}

/// The groups are those of the twin, the control points and the knots within
/// the band of rule N1. A7, whose curve is of Tecnigrafo (decision D3 of the
/// 0.8.2), has other values there, the first at its first interior knot.
void expectTwin(const Groups& actual, const Groups& twin, const std::vector<Point3>& fitPoints,
                bool declaredDifference) {
    const double magnitude = largest(fitPoints.empty() ? points(twin, 10) : fitPoints);
    const double lastKnot = std::abs(all(twin, 40).back());
    ASSERT_EQ(actual.size(), twin.size());
    std::vector<int> different;
    for (std::size_t index = 0; index < twin.size(); ++index) {
        const int code = twin[index].code;
        ASSERT_EQ(actual[index].code, code) << index;
        double band = 0.0;
        if (code == 40) {
            band = kBand * lastKnot;
        } else if (code == 10 || code == 20 || code == 30) {
            band = kBand * magnitude;
        } else if (code >= 11 && code <= 33) {
            band = kTwinDigits;
        }
        if (!(std::abs(number(actual[index].value) - number(twin[index].value)) <= band)) {
            different.push_back(code);
        }
    }
    if (declaredDifference) {
        ASSERT_FALSE(different.empty());
        EXPECT_EQ(different.front(), 40);
        EXPECT_TRUE(std::ranges::all_of(
            different, [](int code) { return code == 40 || code == 10 || code == 20; }));
        EXPECT_NEAR(all(actual, 40).at(4), 22.75477971767689, kBand * lastKnot);
    } else {
        EXPECT_EQ(different, std::vector<int>{});
    }
}

TEST(DwgSpline, TheSplinesOfTheTwinsFromTheDataOfTheDwg) {
    for (const VersionCase& each : kVersions) {
        for (const auto& [handle, twin] : twinOf(each)) {
            SCOPED_TRACE(std::string{each.source} + " " + handle);
            const SplineEntity spline = splineFromTwin(handle, twin, each.version);
            expectRoundTrip(spline, each.version);
            expectTwin(groupsOf(spline, each.version), twin, spline.fitPoints, handle == "A7");
        }
    }
}

void expectNear(const Point3& actual, const Point3& expected) {
    for (std::size_t axis = 0; axis < expected.size(); ++axis) {
        EXPECT_NEAR(actual.at(axis), expected.at(axis), kTwinDigits);
    }
}

/// The data built from the pairs of the twin are those of AutoCAD.
void expectBuiltAsRead(const SplineEntity& built, const SplineEntity& read, Version version) {
    EXPECT_EQ(built.form, read.form);
    EXPECT_EQ(splineMethod(built, version), splineMethod(read, version));
    EXPECT_EQ(built.hasFitForm(version), read.hasFitForm(version));
    EXPECT_EQ(built.degree, read.degree);
    EXPECT_EQ(built.closed, read.closed);
    EXPECT_EQ(built.periodic, read.periodic);
    EXPECT_EQ(built.rational, read.rational);
    EXPECT_EQ(built.weighted, read.weighted);
    EXPECT_EQ(built.knotCount, read.knotCount);
    EXPECT_EQ(built.controlCount, read.controlCount);
    ASSERT_EQ(built.fitPoints.size(), read.fitPoints.size());
    for (std::size_t index = 0; index < built.fitPoints.size(); ++index) {
        expectNear(built.fitPoints[index], read.fitPoints[index]);
    }
    EXPECT_EQ(built.fitTolerance, read.fitTolerance);
    expectNear(built.startTangent, read.startTangent);
    expectNear(built.endTangent, read.endTangent);
}

TEST(DwgSpline, TheDrawingsOfAutoCad) {
    for (const VersionCase& each : kVersions) {
        const auto drawing = readDwgFull(readSource(each.source));
        ASSERT_TRUE(drawing.ok()) << drawing.error().message;
        const Splines groups = splinesOf(drawing.value().groups.groups);
        const auto& dwg = drawing.value().result.document.raw().dwg;
        for (const auto& [handle, twin] : twinOf(each)) {
            SCOPED_TRACE(std::string{each.source} + " " + handle);
            const std::uint64_t id = std::stoull(handle, nullptr, 16);
            const core::DwgObject* object = dwg ? dwg->find(core::EntityId{id}) : nullptr;
            ASSERT_NE(object, nullptr);
            EXPECT_TRUE(object->decoded);
            auto frame = readObjectStreams(object->bytes, id);
            ASSERT_TRUE(frame.ok()) << frame.error().message;
            ObjectStreams& streams = frame.value();
            const auto read = decodeObject<SplineEntity>(each.version, id, streams.data,
                                                         streams.strings, streams.handles);
            ASSERT_TRUE(read.ok()) << read.error().message;
            expectBuiltAsRead(splineFromTwin(handle, twin, each.version), read.value(),
                              each.version);
            ASSERT_TRUE(groups.contains(handle));
            expectTwin(groups.at(handle), twin, read.value().fitPoints, handle == "A7");
        }
    }
}

// ---------------------------------------------------------------------------
// The document
// ---------------------------------------------------------------------------

CommonTableRecord record(std::uint64_t handle, std::uint64_t owner, std::string name) {
    CommonTableRecord common;
    common.object.handle = {0, handle};
    common.object.owner = {kSoftPointer, owner};
    common.name = std::move(name);
    common.xref = {kHardPointer, 0};
    return common;
}

/// A drawing with `splines` in the model space and, with handles 0x100
/// higher, in the block PIN.
class SplineFile {
public:
    SplineFile(const VersionCase& each, const std::vector<SplineEntity>& splines)
        : m_version(each.version) {
        m_file.version = each.name;
        TableControl<FixedType::BlockControl> table;
        table.common.handle = {0, 0x1};
        table.common.owner = {kSoftPointer, 0};
        table.recordCount = 1;
        table.records = {{kSoftOwner, kPin}};
        table.fixedRecords = {Handle{kHardOwner, kModel}, Handle{kHardOwner, kPaper}};
        add(0x1, FixedType::BlockControl, table);
        LtypeRecord linetype;
        linetype.common = record(0x5D, 0x5, "Continuous");
        add(0x5D, FixedType::Ltype, linetype);
        LayerRecord layer;
        layer.common = record(kLayer, 0x2, "0");
        layer.linetype = {kHardPointer, 0x5D};
        add(kLayer, FixedType::Layer, layer);
        for (const std::uint64_t handle : {kData, kClosedData}) {
            AppidRecord application;
            application.common = record(handle, 0x9, context().nameOf(handle).value_or(""));
            add(handle, FixedType::Appid, application);
        }
        addBlock(kModel, "*Model_Space", splines, 0);
        addBlock(kPaper, "*Paper_Space", {}, 0);
        addBlock(kPin, "PIN", splines, 0x100);
    }

    [[nodiscard]] std::string bytes() const { return m_file.build(); }

private:
    template <class T>
    void add(std::uint64_t handle, FixedType type, T object) {
        m_file.objects.push_back(
            objectOf(handle, static_cast<std::uint16_t>(type), std::move(object), m_version));
    }

    void addBlock(std::uint64_t owner, const std::string& name,
                  const std::vector<SplineEntity>& splines, std::uint64_t shift) {
        BlockRecord block;
        block.common = record(owner, 0x1, name);
        block.entityCount = static_cast<std::int32_t>(splines.size());
        for (const SplineEntity& each : splines) {
            const std::uint64_t handle = each.common.object.handle.value + shift;
            SplineEntity spline = each;
            spline.common = commonOf(handle, owner);
            spline.common.object.xdata = each.common.object.xdata;
            block.entities.push_back({kHardOwner, handle});
            add(handle, FixedType::Spline, std::move(spline));
        }
        add(owner, FixedType::BlockHeader, block);
        add(owner + 1, FixedType::Block, BlockBegin{commonOf(owner + 1, owner), name});
        add(owner + 2, FixedType::Endblk, BlockEnd{commonOf(owner + 2, owner)});
    }

    Version m_version;
    DwgBuild m_file;
};

/// The splines of the model space and of the block PIN, by handle.
std::map<std::string, core::Spline> documentSplines(const core::Document& document) {
    std::map<std::string, core::Spline> splines;
    const auto take = [&splines](const auto& records) {
        for (const core::EntityRecord& each : records) {
            if (const auto* spline = std::get_if<core::Spline>(&each.entity)) {
                splines[handleText(each.id.value)] = *spline;
            }
        }
    };
    take(document.entities());
    if (const core::BlockDefinition* pin = document.blocks().find("PIN")) {
        take(pin->entities);
    }
    return splines;
}

std::vector<core::Vec2> flat(const std::vector<Point3>& of) {
    std::vector<core::Vec2> result;
    result.reserve(of.size());
    for (const Point3& point : of) {
        result.emplace_back(point[0], point[1]);
    }
    return result;
}

/// A7: the fit data are in the document and in the DXF, and the curve is not
/// said to be of Tecnigrafo.
void expectWithTolerance(const core::Spline& spline, const Groups& groups) {
    EXPECT_EQ(spline.fitPoints.size(), 5U);
    EXPECT_EQ(spline.fitTolerance, 0.65);
    EXPECT_FALSE(spline.fitByTecnigrafo);
    EXPECT_EQ(first(groups, 74), 5.0);
    EXPECT_EQ(first(groups, 44), 0.65);
    EXPECT_EQ(flat(points(groups, 11)), spline.fitPoints);
}

/// 8C, 8D and 91: the fit points are only in the document, and only where the
/// DWG has them.
void expectHiddenFit(const std::string& name, const core::Spline& spline, const Groups& groups,
                     Version version) {
    EXPECT_EQ(first(groups, 74), 0.0);
    for (const int code : {11, 12, 13, 44}) {
        EXPECT_TRUE(all(groups, code).empty()) << code;
    }
    // The ends of 8C and 8D are natural, whatever the DWG has there.
    EXPECT_EQ(spline.startTangent, std::nullopt);
    EXPECT_EQ(spline.endTangent, std::nullopt);
    EXPECT_FALSE(spline.fitByTecnigrafo);
    std::vector<core::Vec2> expected;
    if (version >= Version::AC1027) {
        expected = flat(hiddenFitPoints(name));
        if (name == "91") {
            expected.pop_back();  // a closed spline does not repeat the first
        }
    }
    EXPECT_EQ(spline.fitPoints, expected);
}

TEST(DwgSpline, TheDocumentKeepsTheFitDataThatTheDxfDoesNotHave) {
    // Each one in the model space and in the block PIN.
    const std::vector<std::pair<std::string, std::string>> names{
        {"8C", "18C"}, {"8D", "18D"}, {"91", "191"}, {"A7", "1A7"}};
    for (const VersionCase& each : kVersions) {
        std::vector<SplineEntity> entities;
        entities.reserve(names.size());
        for (const auto& [name, inBlock] : names) {
            entities.push_back(splineOf(name, each));
        }
        const std::string bytes = SplineFile{each, entities}.bytes();
        const auto read = readDwgFull(bytes);
        ASSERT_TRUE(read.ok()) << read.error().message;
        EXPECT_TRUE(read.value().result.report.raw.empty());
        const auto written = writeDxf(read.value().result.document, each.dxf);
        ASSERT_TRUE(written.ok()) << written.error().message;
        const auto splines = documentSplines(read.value().result.document);
        const Splines groups = splinesOf(read.value().groups.groups);
        const Splines dxf = splinesOf(std::string_view{written.value()});
        for (const auto& [name, inBlock] : names) {
            for (const std::string& handle : {name, inBlock}) {
                SCOPED_TRACE(std::string{each.name} + " " + handle);
                ASSERT_TRUE(splines.contains(handle));
                ASSERT_TRUE(groups.contains(handle));
                ASSERT_TRUE(dxf.contains(handle));
                for (const Groups& output : {groups.at(handle), dxf.at(handle)}) {
                    if (name == "A7") {
                        expectWithTolerance(splines.at(handle), output);
                    } else {
                        expectHiddenFit(name, splines.at(handle), output, each.version);
                    }
                }
            }
            EXPECT_EQ(splines.at(name), splines.at(inBlock));
        }
        const std::vector<std::string> types{"SPLINE"};
        const auto differences = recodeDwg(bytes, types, objectTypes());
        ASSERT_TRUE(differences.ok()) << differences.error().message;
        EXPECT_TRUE(differences.value().empty());
    }
}

/// A8, closed by the old SPLINE: the document leaves out the closing point,
/// as core::FitInput does, and the DXF has it.
TEST(DwgSpline, AClosedSplineHasOneGripForItsJunction) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        const auto read = readDwgFull(readSource(each.source));
        ASSERT_TRUE(read.ok()) << read.error().message;
        core::Document document = read.value().result.document;
        const auto splines = documentSplines(document);
        ASSERT_TRUE(splines.contains("A8"));
        const core::Spline& spline = splines.at("A8");

        const Groups twin = twinOf(each).at("A8");
        const std::vector<Point3> twinPoints = points(twin, 11);
        ASSERT_EQ(first(twin, 74), 5.0);
        ASSERT_EQ(twinPoints.size(), 5U);
        ASSERT_EQ(twinPoints.front(), twinPoints.back());
        ASSERT_EQ(spline.fitPoints.size(), 4U);
        for (std::size_t index = 0; index < spline.fitPoints.size(); ++index) {
            EXPECT_NEAR(spline.fitPoints[index].x, twinPoints[index][0], kTwinDigits);
            EXPECT_NEAR(spline.fitPoints[index].y, twinPoints[index][1], kTwinDigits);
        }
        expectTwin(splinesOf(read.value().groups.groups).at("A8"), twin, twinPoints, false);
        const auto written = writeDxf(document, each.dxf);
        ASSERT_TRUE(written.ok()) << written.error().message;
        expectTwin(splinesOf(std::string_view{written.value()}).at("A8"), twin, twinPoints, false);

        // The junction moves, and nothing stays where it was.
        EXPECT_EQ(core::gripPointsOf(spline), spline.fitPoints);
        const core::Vec2 junction = spline.fitPoints.front();
        const core::Vec2 target{13.4, 51.3};
        const core::GripResult result = core::moveGripOf(document, spline, 0, target);
        ASSERT_EQ(result.outcome, core::GripOutcome::Moved);
        const auto* moved = std::get_if<core::Spline>(&result.entity);
        ASSERT_NE(moved, nullptr);
        std::vector<core::Vec2> expected = spline.fitPoints;
        expected.front() = target;
        EXPECT_EQ(moved->fitPoints, expected);
        EXPECT_EQ(core::gripPointsOf(*moved), expected);
        EXPECT_EQ(moved->controlPoints.front(), target);
        EXPECT_EQ(moved->controlPoints.back(), target);
        EXPECT_GT(core::distance(*moved, junction), 0.1);

        document.replaceEntity(core::EntityId{0xA8}, *moved);
        const auto again = writeDxf(document, each.dxf);
        ASSERT_TRUE(again.ok()) << again.error().message;
        const Groups groups = splinesOf(std::string_view{again.value()}).at("A8");
        expected.push_back(target);
        EXPECT_EQ(first(groups, 74), 5.0);
        EXPECT_EQ(flat(points(groups, 11)), expected);
    }
}

/// A8 saved and read again: the file has the closing point, as the twin, and
/// the junction still has one grip that moves whole.
TEST(DwgSpline, TheJunctionHasOneGripAlsoAfterSaving) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        const auto read = readDwgFull(readSource(each.source));
        ASSERT_TRUE(read.ok()) << read.error().message;
        const core::Document& document = read.value().result.document;
        const auto splines = documentSplines(document);
        ASSERT_TRUE(splines.contains("A8"));
        const std::vector<core::Vec2> grips = core::gripPointsOf(splines.at("A8"));
        ASSERT_EQ(grips.size(), 4U);

        const auto dxf = writeDxf(document, each.dxf);
        ASSERT_TRUE(dxf.ok()) << dxf.error().message;
        const auto fromDxf = readDxf(dxf.value());
        ASSERT_TRUE(fromDxf.ok()) << fromDxf.error().message;
        const auto cadx = writeCadx(document);
        ASSERT_TRUE(cadx.ok()) << cadx.error().message;
        const auto fromCadx = readCadx(cadx.value());
        ASSERT_TRUE(fromCadx.ok()) << fromCadx.error().message;

        const Groups twin = twinOf(each).at("A8");
        for (const auto* reopened : {&fromDxf.value().document, &fromCadx.value().document}) {
            // R2018, the version of a .cadx: an older one cannot be written.
            const auto again = writeDxf(*reopened, DxfVersion::R2018);
            ASSERT_TRUE(again.ok()) << again.error().message;
            expectTwin(splinesOf(std::string_view{again.value()}).at("A8"), twin, points(twin, 11),
                       false);

            const auto copies = documentSplines(*reopened);
            ASSERT_TRUE(copies.contains("A8"));
            const core::Spline& spline = copies.at("A8");
            EXPECT_EQ(core::gripPointsOf(spline), grips);
            const core::Vec2 target{13.4, 51.3};
            const core::GripResult result = core::moveGripOf(*reopened, spline, 0, target);
            ASSERT_EQ(result.outcome, core::GripOutcome::Moved);
            const auto* moved = std::get_if<core::Spline>(&result.entity);
            ASSERT_NE(moved, nullptr);
            std::vector<core::Vec2> expected = grips;
            expected.front() = target;
            EXPECT_EQ(moved->fitPoints, expected);
            EXPECT_GT(core::distance(*moved, grips.front()), 0.1);
        }
    }
}

/// A closed spline of `degree` whose control points are all the same, so that
/// its seam is smooth whatever the degree is.
SplineEntity stillSpline(std::uint64_t handle, std::int32_t degree) {
    SplineEntity spline;
    spline.common = commonOf(handle);
    spline.degree = degree;
    spline.closed = true;
    const auto order = static_cast<std::size_t>(degree) + 1;
    std::vector<double> knots(order, 0.0);
    knots.insert(knots.end(), order, 1.0);
    setControls(spline, std::move(knots),
                std::vector<SplineControlPoint>(order, {{4.0, 4.0, 0.0}, 1.0}));
    return spline;
}

/// The degree goes from 1 to 10 (docs/adr/0059, point 1): a higher one is not
/// handled, keeps its data, and its seam is not computed.
TEST(DwgSpline, ADegreeBeyondTheLimitStaysNotHandled) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        const std::vector<SplineEntity> entities{stillSpline(0x20, 10), stillSpline(0x21, 11),
                                                 stillSpline(0x22, 400)};
        for (const SplineEntity& spline : entities) {
            expectRoundTrip(spline, each.version);
            EXPECT_EQ(seamIsSmooth(spline.degree, spline.knots, spline.controlPoints),
                      spline.degree == 10);
        }
        const std::string bytes = SplineFile{each, entities}.bytes();
        const auto read = readDwgFull(bytes);
        ASSERT_TRUE(read.ok()) << read.error().message;
        const core::Document& document = read.value().result.document;
        EXPECT_TRUE(read.value().result.report.raw.empty());
        const auto splines = documentSplines(document);
        EXPECT_TRUE(splines.contains("20"));
        const Splines groups = splinesOf(read.value().groups.groups);
        const auto written = writeDxf(document, each.dxf);
        ASSERT_TRUE(written.ok()) << written.error().message;
        const Splines dxf = splinesOf(std::string_view{written.value()});
        for (const auto& [name, id, degree] :
             {std::tuple{"21", 0x21U, 11U}, std::tuple{"22", 0x22U, 400U}}) {
            SCOPED_TRACE(name);
            EXPECT_FALSE(splines.contains(name));
            EXPECT_EQ(std::ranges::count(document.rawEntities(), core::EntityId{id},
                                         &core::RawEntity::id),
                      1);
            const Groups& kept = groups.at(name);
            EXPECT_EQ(first(kept, 70), core::kSplinePlanar | core::kSplineClosed);
            EXPECT_EQ(first(kept, 71), degree);
            EXPECT_EQ(all(kept, 40).size(), 2U * (degree + 1U));
            EXPECT_EQ(points(kept, 10).size(), degree + 1U);
            EXPECT_EQ(dxf.at(name), kept);
        }
        const std::vector<std::string> types{"SPLINE"};
        const auto differences = recodeDwg(bytes, types, objectTypes());
        ASSERT_TRUE(differences.ok()) << differences.error().message;
        EXPECT_TRUE(differences.value().empty());
    }
}

TEST(DwgSpline, ASplineThatTheDxfCannotHaveStaysRaw) {
    const VersionCase& each = kVersions.back();
    SplineEntity spline = splineOf("90", each);
    spline.knots[2] = 0.5;  // below the one before it
    const auto read = readDwgFull(SplineFile{each, {spline, splineOf("8C", each)}}.bytes());
    ASSERT_TRUE(read.ok()) << read.error().message;
    const ReadResult& result = read.value().result;
    EXPECT_EQ(result.report.raw, (std::map<std::string, int>{{"SPLINE", 2}}));
    EXPECT_EQ(documentSplines(result.document).size(), 2U);
    EXPECT_TRUE(std::ranges::any_of(result.report.warnings, [](const std::string& warning) {
        return warning.starts_with("object 90 (SPLINE) kept as DWG data: ") &&
               warning.find(kNoCurve) != std::string::npos;
    }));
}

// ---------------------------------------------------------------------------
// The rules
// ---------------------------------------------------------------------------

void expectRefused(const SplineEntity& spline, Version version, std::string_view why) {
    const auto read = readBack(spline, version);
    ASSERT_FALSE(read.ok());
    EXPECT_NE(read.error().message.find(why), std::string::npos) << read.error().message;
}

TEST(DwgSpline, FitDataWithoutACurveAreRefused) {
    const VersionCase& each = kVersions.back();
    const SplineEntity good = splineOf("8C", each);
    ASSERT_TRUE(readBack(good, each.version).ok());

    SplineEntity inSpace = good;
    inSpace.fitPoints[1][2] = 1.0;
    expectRefused(inSpace, each.version, kNoCurve);

    SplineEntity upwards = good;
    upwards.startTangent[2] = 1.0;
    expectRefused(upwards, each.version, kNoCurve);

    // Neither a natural end nor one with that tangent: a piece of a curve.
    SplineEntity piece = good;
    piece.startTangent[0] *= 1.5;
    piece.startTangent[1] *= 1.5;
    expectRefused(piece, each.version, kNoCurve);

    SplineEntity quadratic = good;
    quadratic.degree = 2;
    expectRefused(quadratic, each.version, kNoCurve);

    SplineEntity otherKnots = good;
    otherKnots.knotMethod = 7;
    expectRefused(otherKnots, each.version, kNoCurve);

    SplineEntity repeated = good;
    repeated.fitPoints[1] = repeated.fitPoints[0];
    expectRefused(repeated, each.version, kNoCurve);

    SplineEntity empty = good;
    setFitPoints(empty, {});
    expectRefused(empty, each.version, kNoCurve);
}

TEST(DwgSpline, ACompactFormThatNoTwinHasIsRefused) {
    const VersionCase& each = kVersions.back();
    const SplineEntity good = splineOf("90", each);
    ASSERT_TRUE(readBack(good, each.version).ok());

    SplineEntity weighted = good;
    weighted.weighted = true;
    expectRefused(weighted, each.version, kNoCurve);

    SplineEntity inSpace = good;
    inSpace.controlPoints[1].point[2] = 1.0;
    expectRefused(inSpace, each.version, kNoCurve);

    SplineEntity tooHigh = good;
    tooHigh.degree = 11;
    expectRefused(tooHigh, each.version, kNoCurve);

    SplineEntity tooFew = good;
    tooFew.degree = 5;
    expectRefused(tooFew, each.version, kNoCurve);
}

TEST(DwgSpline, AnUnknownFormIsRefused) {
    for (const VersionCase& each : kVersions) {
        SplineEntity spline = splineOf("C9", each);
        spline.form = 3;
        expectRefused(spline, each.version, "unknown SPLINE form");
    }
}

/// The knots of the fit method are custom after a change that drops the fit
/// data (docs/adr/0059, point 4: 1288).
TEST(DwgSpline, TheFitMethodWithoutItsFitPoints) {
    const VersionCase& each = kVersions.back();
    SplineEntity spline = splineOf("E2", each);
    spline.methodFlags = SplineEntity::kFitMethod | SplineEntity::kUseKnotMethod;
    ASSERT_EQ(spline.knotMethod, SplineMethod::kCustom);
    expectRoundTrip(spline, each.version);
    EXPECT_EQ(first(groupsOf(spline, each.version), 70),
              core::kSplinePlanar | core::kSplineFitMethod | kKnotsCustom);
}

TEST(DwgSpline, ControlPointsWithDifferentZHaveNoNormal) {
    for (const VersionCase& each : kVersions) {
        SplineEntity spline = splineOf("C9", each);
        spline.controlPoints[1].point[2] = 4.5;
        expectRoundTrip(spline, each.version);
        const Groups groups = groupsOf(spline, each.version);
        EXPECT_EQ(first(groups, 70), 0.0);
        EXPECT_TRUE(all(groups, 210).empty());
        EXPECT_EQ(points(groups, 10).at(1)[2], 4.5);

        // With every point at the same Z it is planar.
        for (SplineControlPoint& control : spline.controlPoints) {
            control.point[2] = 4.5;
        }
        EXPECT_EQ(first(groupsOf(spline, each.version), 70), core::kSplinePlanar);
    }
}

/// The fit data of `fit`, and the derivatives of its curve at the ends, as
/// the DWG has them.
SplineEntity fitEntity(const core::FitInput& fit, std::int32_t knots) {
    SplineEntity spline;
    spline.common = commonOf(0x20);
    spline.methodFlags = SplineEntity::kFitMethod | SplineEntity::kUseKnotMethod;
    spline.knotMethod = knots;
    const auto lifted = [](const std::vector<core::Vec2>& of) {
        std::vector<Point3> result;
        result.reserve(of.size());
        for (const core::Vec2& point : of) {
            result.push_back({point.x, point.y, 0.0});
        }
        return result;
    };
    setFitPoints(spline, lifted(fit.points));
    if (const auto curve = core::fittedSpline(fit)) {
        std::tie(spline.startTangent, spline.endTangent) =
            endDerivatives(curve->knots, lifted(curve->controlPoints));
    } else {
        ADD_FAILURE() << "no curve";
    }
    return spline;
}

void expectTangents(const core::FitInput& fit, std::int32_t method) {
    const SplineEntity spline = fitEntity(fit, method);
    expectRoundTrip(spline, Version::AC1032);
    const auto groups =
        splineGroups(spline, Version::AC1032, splineMethod(spline, Version::AC1032));
    const auto curve = core::fittedSpline(fit);
    if (!groups || !groups->fitted || !curve) {
        FAIL() << "no curve";
    }
    EXPECT_EQ(groups->fitted->startTangent.has_value(), fit.startTangent.has_value());
    EXPECT_EQ(groups->fitted->endTangent.has_value(), fit.endTangent.has_value());
    ASSERT_EQ(groups->controlPoints.size(), curve->controlPoints.size());
    for (std::size_t index = 0; index < curve->controlPoints.size(); ++index) {
        EXPECT_NEAR(groups->controlPoints[index].point[0], curve->controlPoints[index].x, 1e-11);
        EXPECT_NEAR(groups->controlPoints[index].point[1], curve->controlPoints[index].y, 1e-11);
    }
    // The DXF has the vectors of the DWG, when it has the fit data.
    const std::vector<Point3> expected = method == SplineMethod::kChord
                                             ? std::vector<Point3>{spline.startTangent}
                                             : std::vector<Point3>{};
    EXPECT_EQ(points(groupsOf(spline, Version::AC1032), 12), expected);
}

TEST(DwgSpline, ATangentIsGivenOnlyWhereTheEndIsNotNatural) {
    core::FitInput fit;
    fit.points = flat(hiddenFitPoints("8C"));
    const std::array methods{std::pair{core::KnotMethod::Chord, SplineMethod::kChord},
                             std::pair{core::KnotMethod::SquareRoot, SplineMethod::kSquareRoot},
                             std::pair{core::KnotMethod::Uniform, SplineMethod::kUniform}};
    for (const auto& [knots, method] : methods) {
        fit.knots = knots;
        for (const bool atStart : {false, true}) {
            for (const bool atEnd : {false, true}) {
                SCOPED_TRACE(::testing::Message{} << method << ' ' << atStart << atEnd);
                fit.startTangent = atStart ? std::optional{core::Vec2{0.6, -0.8}} : std::nullopt;
                fit.endTangent = atEnd ? std::optional{core::Vec2{-0.8, 0.6}} : std::nullopt;
                expectTangents(fit, method);
            }
        }
    }
}

/// With a tolerance the curve is not that of AutoCAD: a vector that is not
/// the derivative for its tangent is taken for that of a natural end.
TEST(DwgSpline, TheTangentsWithATolerance) {
    const VersionCase& each = kVersions.back();
    SplineEntity spline = splineOf("A7", each);
    const auto startTangent = [&spline, &each](const Point3& vector) -> std::optional<core::Vec2> {
        spline.startTangent = vector;
        const auto groups = splineGroups(spline, each.version, splineMethod(spline, each.version));
        if (!groups || !groups->fitted) {
            ADD_FAILURE() << "no curve";
            return std::nullopt;
        }
        return groups->fitted->startTangent;
    };
    EXPECT_EQ(startTangent({0.0, 1.0, 0.0}), (core::Vec2{0.0, 1.0}));
    EXPECT_EQ(startTangent({0.0, 1.25, 0.0}), std::nullopt);
}

TEST(DwgSpline, TheMethodFromTheXdata) {
    EXPECT_EQ(splineMethod(nullptr, nullptr), SplineMethod{});
    const XdataApp data = shorts(kData, {100, 0, 101, 1, 102, 1});
    const XdataApp closed = shorts(kClosedData, {103, 1, 104, 1});
    EXPECT_EQ(splineMethod(&data, nullptr), (SplineMethod{true, false, SplineMethod::kSquareRoot}));
    EXPECT_EQ(splineMethod(&data, &closed), (SplineMethod{true, true, SplineMethod::kSquareRoot}));
    // A name without its value, or with one of another code, says nothing.
    const XdataApp cut = shorts(kData, {102, 2, 100});
    EXPECT_EQ(splineMethod(&cut, nullptr), (SplineMethod{false, false, SplineMethod::kUniform}));
    XdataApp other = data;
    other.items[1].code = XdataItem::kLong;
    EXPECT_EQ(splineMethod(&other, nullptr),
              (SplineMethod{false, false, SplineMethod::kSquareRoot}));
}

TEST(DwgSpline, OnlyTheXdataOfTheMethodStayOutOfTheDxf) {
    SplineEntity spline = splineOf("91", kVersions.front());
    Xdata& xdata = spline.common.object.xdata;
    ASSERT_EQ(xdata.size(), 2U);
    xdata.insert(xdata.begin() + 1, shorts(kOtherData, {7}));
    expectRoundTrip(spline, Version::AC1024);
    const DescribedGroups described = objectGroups(spline, Version::AC1024, context());
    ASSERT_GE(described.groups.size(), 2U);
    EXPECT_EQ(Groups(described.groups.end() - 2, described.groups.end()),
              (Groups{{1001, "OTHER"}, {1070, "7"}}));
    EXPECT_EQ(std::ranges::count(described.groups, 1001, &core::RawGroup::code), 1);
    // Since 2013 the fields say the method, and any XDATA stay.
    spline = splineOf("C9", kVersions.back());
    spline.common.object.xdata = {shorts(kData, {100, 0})};
    const DescribedGroups later = objectGroups(spline, Version::AC1032, context());
    EXPECT_EQ(std::ranges::count(later.groups, 1001, &core::RawGroup::code), 1);
}

TEST(DwgSpline, ASeamWithEveryDerivativeIsSmooth) {
    const SplineEntity spline = splineOf("15F", kVersions.back());
    const std::vector<double>& knots = spline.knots;
    const std::vector<SplineControlPoint>& control = spline.controlPoints;
    ASSERT_EQ(control.size(), 8U);
    EXPECT_TRUE(seamIsSmooth(3, knots, control));
    for (std::size_t index = 0; index < control.size(); ++index) {
        std::vector<SplineControlPoint> moved = control;
        moved[index].point[1] += 1e-6;
        // Those in the middle have no part in the seam.
        EXPECT_EQ(seamIsSmooth(3, knots, moved), index == 3 || index == 4) << index;
    }
    EXPECT_FALSE(seamIsSmooth(3, knots, {control.begin(), control.end() - 1}));
    EXPECT_FALSE(seamIsSmooth(3, {}, {}));
    EXPECT_FALSE(seamIsSmooth(3, std::vector<double>(knots.size(), 0.0), control));
    // A loop of one span, and a polygon, have a corner there.
    const std::vector<SplineControlPoint> loop{control[0], control[1], control[2], control[0]};
    EXPECT_FALSE(seamIsSmooth(3, {0, 0, 0, 0, 1, 1, 1, 1}, loop));
    EXPECT_FALSE(seamIsSmooth(1, {0, 0, 1, 2, 3, 3}, loop));
}

}  // namespace
}  // namespace tg::io::dwg
