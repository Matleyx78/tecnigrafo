// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Field references: ACadSharp 4ef6c6a, DwgObjectReader.cs (readHatch, readCadImage)
// and DwgObjectReader.Objects.cs (readWipeoutVariables).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Field references: LibreDWG 0.15 (a8f182c), src/dwg.spec (HATCH) and
// src/dwg2.spec (WIPEOUT, WIPEOUTVARIABLES).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_hatches.hpp"

#include "../dxf_entities.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"
#include "dwg_tables.hpp"
#include "tg/core/math.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace tg::io::dwg {
namespace {

constexpr int kPolylineLoop = 2;
constexpr int kDerivedLoop = 4;
constexpr int kBitCodeMinBits = 2;  // A BS, BL or BD can encode zero in two bits.
constexpr int kRawPointBits = 128;  // Two raw 64-bit doubles.
constexpr int kHandleMinBits = 8;   // Code and byte count, even for a null handle.
constexpr std::string_view kHatchSubclass = "AcDbHatch";
constexpr std::string_view kWipeoutSubclass = "AcDbWipeout";
constexpr auto kMaxList = std::numeric_limits<std::int32_t>::max();
constexpr auto kMaxShortList = std::numeric_limits<std::int16_t>::max();

void setHatchAngle(double& radians, const core::RawGroup* group, GroupsReader& groups) {
    const double degrees = group == nullptr ? 0.0 : groups.real(*group);
    if (toDegrees(radians) != degrees) {
        radians = core::degreesToRadians(degrees);
    }
    if (!std::isfinite(radians)) {
        groups.fail("HATCH angle is outside the angle range");
    }
}

/// Boundary group codes repeat within a path and within an edge. Walk the
/// records in DXF order to give GroupsIn the right list and field layout.
class HatchPathGroups {
public:
    HatchPathGroups(const core::RawGroup* first, const core::RawGroup* end, GroupsReader& groups)
        : m_next(first), m_end(end), m_groups(groups) {}

    [[nodiscard]] const core::RawGroup* take(Dxf code) {
        skipApplicationGroups();
        return m_next != m_end && m_next->code == code ? m_next++ : nullptr;
    }

    const core::RawGroup* need(Dxf code) {
        const auto* const group = take(code);
        if (group == nullptr) {
            m_groups.fail("HATCH boundary is missing group " + std::to_string(code));
        }
        return group;
    }

    [[nodiscard]] std::int32_t integer(Dxf code, std::int32_t max = kMaxList) {
        const auto* const group = need(code);
        return group == nullptr ? 0 : static_cast<std::int32_t>(m_groups.integer(*group, 0, max));
    }

    [[nodiscard]] std::int32_t count(Dxf code) { return boundedCount(need(code)); }

    [[nodiscard]] std::int32_t optionalCount(Dxf code) { return boundedCount(take(code)); }

    void point(Dxf code) {
        need(code);
        need(static_cast<Dxf>(code + 10));
    }

    void optionalPoint(Point2& point, Dxf code) {
        const auto* const x = take(code);
        const auto* const y = take(static_cast<Dxf>(code + 10));
        point = {x == nullptr ? 0.0 : m_groups.real(*x), y == nullptr ? 0.0 : m_groups.real(*y)};
        for (const double& component : point) {
            m_groups.filled(component);
        }
    }

    [[nodiscard]] bool done() {
        skipApplicationGroups();
        return m_next == m_end;
    }

private:
    [[nodiscard]] std::int32_t boundedCount(const core::RawGroup* group) {
        if (group == nullptr) {
            return 0;
        }
        const auto available = std::min<std::ptrdiff_t>(m_end - m_next, kMaxList);
        return static_cast<std::int32_t>(m_groups.integer(*group, 0, available));
    }

    void skipApplicationGroups() {
        std::size_t depth = 0;
        while (m_next != m_end && (depth != 0 || m_next->code == 102)) {
            if (m_next->code == 102) {
                if (trimDxf(m_next->value).starts_with('{')) {
                    ++depth;
                } else if (depth != 0) {
                    --depth;
                }
            }
            ++m_next;
        }
    }

    const core::RawGroup* m_next;
    const core::RawGroup* m_end;
    GroupsReader& m_groups;
};

void readSplineLayout(HatchSplineEdge& spline, HatchPathGroups& path, GroupsReader& groups) {
    path.need(94);
    spline.rational = path.integer(73, 1) != 0;
    path.need(74);
    spline.knotCount = path.count(95);
    spline.controlCount = path.count(96);
    spline.knots.resize(static_cast<std::size_t>(spline.knotCount));
    spline.controls.resize(static_cast<std::size_t>(spline.controlCount));
    for (std::size_t i = 0; i < spline.knots.size() && !groups.failure(); ++i) {
        path.need(40);
    }
    std::vector<double> weights;
    const auto readWeights = [&] {
        while (const auto* const weight = path.take(42)) {
            weights.push_back(groups.real(*weight));
        }
    };
    for (std::size_t i = 0; i < spline.controls.size() && !groups.failure(); ++i) {
        path.point(10);
        readWeights();
    }
    if (!weights.empty() && (!spline.rational || weights.size() != spline.controls.size())) {
        groups.fail("HATCH spline weights do not match its rational control points");
        return;
    }
    if (spline.rational) {
        for (std::size_t i = 0; i < spline.controls.size(); ++i) {
            auto& weight = spline.controls[i].weight;
            weight = weights.empty() ? 1.0 : weights[i];
            groups.filled(weight);
        }
    }
    spline.fitCount = path.count(97);
    groups.filled(spline.fitCount);
    spline.fits.resize(static_cast<std::size_t>(spline.fitCount));
    for (std::size_t i = 0; i < spline.fits.size() && !groups.failure(); ++i) {
        path.point(11);
    }
    if (spline.fitCount > 0) {
        path.optionalPoint(spline.startTangent, 12);
        path.optionalPoint(spline.endTangent, 13);
    }
}

void readEdgeLayout(HatchEdge& edge, HatchPathGroups& path, GroupsReader& groups) {
    using Kind = HatchEdge::Kind;
    edge.kind = static_cast<std::uint8_t>(path.integer(72, static_cast<int>(Kind::Spline)));
    switch (static_cast<Kind>(edge.kind)) {
        case Kind::Line:
            path.point(10);
            path.point(11);
            break;
        case Kind::Arc:
        case Kind::Ellipse:
            path.point(10);
            if (edge.kind == static_cast<std::uint8_t>(Kind::Ellipse)) {
                path.point(11);
            }
            path.need(40);
            setHatchAngle(edge.startAngle, path.need(50), groups);
            setHatchAngle(edge.endAngle, path.need(51), groups);
            path.need(73);
            break;
        case Kind::Spline:
            readSplineLayout(edge.spline, path, groups);
            break;
        default:
            groups.fail("unknown HATCH boundary edge type");
            break;
    }
}

void readLoopLayout(HatchLoop& loop, HatchPathGroups& path, GroupsReader& groups) {
    loop.flags = path.integer(92);
    if ((loop.flags & kPolylineLoop) != 0) {
        loop.hasBulges = path.integer(72, 1) != 0;
        path.need(73);
    }
    loop.elementCount = path.count(93);
    if ((loop.flags & kPolylineLoop) != 0) {
        loop.edges.clear();
        loop.vertices.resize(static_cast<std::size_t>(loop.elementCount));
        for (auto& vertex : loop.vertices) {
            if (groups.failure()) {
                break;
            }
            path.point(10);
            const auto* const bulge = path.take(42);
            vertex.bulge = bulge == nullptr ? 0.0 : groups.real(*bulge);
            if (vertex.bulge != 0.0 && !loop.hasBulges) {
                groups.fail("HATCH polyline has a bulge but its group 72 is zero");
            }
            groups.filled(vertex.bulge);
        }
    } else {
        loop.vertices.clear();
        loop.edges.resize(static_cast<std::size_t>(loop.elementCount));
        for (auto& edge : loop.edges) {
            if (groups.failure()) {
                break;
            }
            readEdgeLayout(edge, path, groups);
        }
    }
    // Older Tecnigrafo DXF has no 97 for a path with no source objects (F14).
    loop.sourceCount = path.optionalCount(97);
    groups.filled(loop.sourceCount);
    loop.sources.resize(static_cast<std::size_t>(loop.sourceCount));
    for (std::size_t i = 0; i < loop.sources.size() && !groups.failure(); ++i) {
        path.need(330);
    }
    if (!path.done()) {
        groups.fail("unexpected groups at the end of a HATCH boundary path");
    }
}

void readHatchLoops(HatchObject& hatch, GroupsReader& groups) {
    const auto paths = groups.all(92, kHatchSubclass);
    const auto* const count = groups.first(91, kHatchSubclass);
    const auto* const end = groups.first(75, kHatchSubclass);
    hatch.loopCount =
        count == nullptr ? 0 : static_cast<std::int32_t>(groups.integer(*count, 0, kMaxList));
    if (paths.size() != static_cast<std::size_t>(hatch.loopCount) ||
        (!paths.empty() && (end == nullptr || count >= paths.front() || paths.back() >= end))) {
        groups.fail("HATCH boundary path count does not match group 91");
        return;
    }
    hatch.loops.resize(paths.size());
    for (std::size_t i = 0; i < paths.size() && !groups.failure(); ++i) {
        HatchPathGroups path(paths[i], i + 1 == paths.size() ? end : paths[i + 1], groups);
        readLoopLayout(hatch.loops[i], path, groups);
    }
    // These are assigned inside their path, where their repeated codes have meaning.
    for (const Dxf code :
         {Dxf{42}, Dxf{50}, Dxf{51}, Dxf{97}, Dxf{12}, Dxf{22}, Dxf{13}, Dxf{23}}) {
        for (const auto* const group : groups.all(code, kHatchSubclass)) {
            if (paths.empty() || group < paths.front() || group >= end) {
                groups.fail("a HATCH boundary group is outside its path");
            }
        }
    }
}

void readHatchPattern(HatchObject& hatch, GroupsReader& groups) {
    if (hatch.solid) {
        hatch.lines.clear();
        hatch.lineCount = 0;
        return;
    }
    setHatchAngle(hatch.angle, groups.first(52, kHatchSubclass), groups);
    const auto lines = groups.all(53, kHatchSubclass);
    const auto counts = groups.all(79, kHatchSubclass);
    const auto dashes = groups.all(49, kHatchSubclass);
    const auto* const count = groups.first(78, kHatchSubclass);
    hatch.lineCount =
        count == nullptr ? 0 : static_cast<std::int16_t>(groups.integer(*count, 0, kMaxShortList));
    if (lines.size() != static_cast<std::size_t>(hatch.lineCount) ||
        counts.size() != lines.size()) {
        groups.fail("HATCH pattern line count does not match group 78");
        return;
    }
    hatch.lines.resize(lines.size());
    auto dash = dashes.begin();
    for (std::size_t i = 0; i < lines.size(); ++i) {
        auto& line = hatch.lines[i];
        setHatchAngle(line.angle, lines[i], groups);
        line.dashCount = static_cast<std::int16_t>(groups.integer(*counts[i], 0, kMaxShortList));
        const auto end = i + 1 == lines.size() ? dashes.end()
                                               : std::lower_bound(dash, dashes.end(), lines[i + 1]);
        if (counts[i] <= lines[i] || (i + 1 < lines.size() && counts[i] >= lines[i + 1]) ||
            (dash != end && *dash <= counts[i]) || end - dash != line.dashCount) {
            groups.fail("HATCH pattern dash count does not match group 79");
            return;
        }
        // The DXF line data already includes the pattern's rotation and scale.
        line.dashes.resize(static_cast<std::size_t>(line.dashCount));
        dash = end;
    }
    if (dash != dashes.end()) {
        groups.fail("a HATCH pattern dash is outside its line");
    }
}

void readHatchGradient(HatchObject& hatch, GroupsReader& groups) {
    auto& gradient = hatch.gradient;
    const auto* const enabled = groups.first(450, kHatchSubclass);
    const auto wasEnabled = gradient.enabled != 0;
    gradient.enabled =
        enabled == nullptr ? 0 : static_cast<std::int32_t>(groups.integer(*enabled, 0, 1));
    if (!hatch.solid && gradient.enabled == 0) {
        // A pattern's disabled gradient is DWG-only. Leave its fields as read.
        if (wasEnabled) {
            gradient = HatchGradient{};
        }
        return;
    }
    const auto stops = groups.all(463, kHatchSubclass);
    const auto* const count = groups.first(453, kHatchSubclass);
    gradient.stopCount =
        count == nullptr ? 0 : static_cast<std::int32_t>(groups.integer(*count, 0, kMaxList));
    if (stops.size() != static_cast<std::size_t>(gradient.stopCount)) {
        groups.fail("HATCH gradient stop count does not match group 453");
        return;
    }
    gradient.stops.resize(stops.size());
    // GroupsIn pairs each optional colour group against the stops that expose
    // it. Set presence from the positions in the DXF before it pairs values.
    constexpr std::uint32_t kTrueColor = 0xC2000000;
    constexpr std::uint32_t kColorMethod = 0xFF000000;
    const auto indices = groups.all(63, kHatchSubclass);
    if (!indices.empty() && indices.size() != stops.size()) {
        groups.fail("HATCH gradient colour indices must be associated with every stop when given");
        return;
    }
    const auto atStops = [&](const auto& values, auto setPresence) {
        auto next = values.begin();
        for (std::size_t i = 0; i < stops.size(); ++i) {
            const bool present =
                next != values.end() && (i + 1 == stops.size() || *next < stops[i + 1]);
            if (present && *next++ <= stops[i]) {
                groups.fail("a HATCH gradient colour group is out of place");
            }
            setPresence(gradient.stops[i].color, present);
        }
        if (next != values.end()) {
            groups.fail("a HATCH gradient colour group is out of place");
        }
    };
    atStops(indices, [](CmColor&, bool) {});
    atStops(groups.all(421, kHatchSubclass), [](CmColor& color, bool present) {
        const bool hadRgb = (color.rgb & kColorMethod) == kTrueColor;
        if (present != hadRgb) {
            color.rgb = present ? kTrueColor : 0U;
        }
    });
    atStops(groups.all(431, kHatchSubclass), [](CmColor& color, bool present) {
        if (present && !color.name) {
            color.name.emplace();
        } else if (!present) {
            color.name.reset();
            color.bookName.reset();
        }
    });
}

void readHatchSeeds(HatchObject& hatch, GroupsReader& groups) {
    const auto* const firstPath = groups.first(92, kHatchSubclass);
    const auto* const islandStyle = groups.first(75, kHatchSubclass);
    const auto* const count = groups.first(98, kHatchSubclass);
    const auto* const gradient = groups.first(450, kHatchSubclass);
    hatch.seedCount =
        count == nullptr ? 0 : static_cast<std::int32_t>(groups.integer(*count, 0, kMaxList));
    const auto coordinates = [&](Dxf axis) {
        auto values = groups.all(axis, kHatchSubclass);
        if (values.empty() || (islandStyle != nullptr && values.front() >= islandStyle) ||
            (firstPath != nullptr && values.front() >= firstPath) ||
            (count != nullptr && values.front() >= count) || groups.real(*values.front()) != 0.0) {
            groups.fail("HATCH requires a zero X and Y in its elevation point");
            return std::vector<const core::RawGroup*>{};
        }
        values.erase(values.begin());
        std::erase_if(values, [&](const core::RawGroup* group) {
            return firstPath != nullptr && islandStyle != nullptr && group >= firstPath &&
                   group < islandStyle;
        });
        if (values.size() != static_cast<std::size_t>(hatch.seedCount) ||
            (!values.empty() &&
             (values.front() <= count || (gradient != nullptr && values.back() >= gradient)))) {
            groups.fail("HATCH seed point count does not match group 98");
        }
        return values;
    };
    const auto xs = coordinates(10);
    const auto ys = coordinates(20);
    if (groups.failure()) {
        return;
    }
    for (std::size_t i = 0; i < xs.size(); ++i) {
        if (xs[i] >= ys[i] || (i + 1 < xs.size() && ys[i] >= xs[i + 1])) {
            groups.fail("HATCH seed point needs a Y coordinate for each X coordinate");
            return;
        }
    }
    hatch.seeds.resize(xs.size());
}

template <class Io>
void angleInDegrees(Io& io, double& radians, Dxf group) {
    io.bd(radians, kNoDxf);
    io.dxfOnly(group, [&radians] { return toDegrees(radians); });
}

template <class Io>
void describeGradient(Io& io, HatchGradient& gradient) {
    io.bl(gradient.enabled, 450);
    io.bl(gradient.reserved, 451);
    io.bd(gradient.angle, 460);  // Gradient rotation is in radians in DXF too.
    io.bd(gradient.shift, 461);
    io.bl(gradient.singleColor, 452);
    io.bd(gradient.tint, 462);
    io.bl(gradient.stopCount, 453);
    // Each stop is at least BD + CMC (BS, BL, RC).
    io.resize(gradient.stops, gradient.stopCount, Stream::Data, 3 * kBitCodeMinBits + 8);
    for (auto& stop : gradient.stops) {
        io.bd(stop.position, 463);
        io.color(stop.color, ColorGroups{63, 421, 431, kNoDxf});
    }
    io.text(gradient.name, 470);
}

template <class Io>
void describeSpline(Io& io, HatchSplineEdge& spline) {
    io.bl(spline.degree, 94);
    io.b(spline.rational, 73);
    io.b(spline.periodic, 74);
    io.bl(spline.knotCount, 95);
    io.bl(spline.controlCount, 96);
    io.resize(spline.knots, spline.knotCount, Stream::Data, kBitCodeMinBits);
    for (auto& knot : spline.knots) {
        io.bd(knot, 40);
    }
    io.resize(spline.controls, spline.controlCount, Stream::Data,
              kRawPointBits + (spline.rational ? kBitCodeMinBits : 0));
    for (auto& control : spline.controls) {
        io.rd2(control.point, 10);
        if (spline.rational) {
            io.bd(control.weight, 42);
        }
    }
    io.bl(spline.fitCount, 97);
    io.resize(spline.fits, spline.fitCount, Stream::Data, kRawPointBits);
    if (spline.fitCount > 0) {
        for (auto& fit : spline.fits) {
            io.rd2(fit, 11);
        }
        io.rd2(spline.startTangent, 12);
        io.rd2(spline.endTangent, 13);
    }
}

template <class Io>
void describeEdge(Io& io, HatchEdge& edge) {
    io.rc(edge.kind, 72);
    switch (static_cast<HatchEdge::Kind>(edge.kind)) {
        case HatchEdge::Kind::Line:
            io.rd2(edge.first, 10);
            io.rd2(edge.second, 11);
            break;
        case HatchEdge::Kind::Arc:
        case HatchEdge::Kind::Ellipse:
            io.rd2(edge.first, 10);
            if (edge.kind == static_cast<std::uint8_t>(HatchEdge::Kind::Ellipse)) {
                io.rd2(edge.second, 11);
            }
            io.bd(edge.radiusOrRatio, 40);
            angleInDegrees(io, edge.startAngle, 50);
            angleInDegrees(io, edge.endAngle, 51);
            io.b(edge.counterClockwise, 73);
            break;
        case HatchEdge::Kind::Spline:
            describeSpline(io, edge.spline);
            break;
        default:
            static_cast<void>(io.require(false, "unknown HATCH boundary edge type"));
            break;
    }
}

template <class Io>
void describeLoop(Io& io, HatchLoop& loop) {
    io.bl(loop.flags, 92);
    if ((loop.flags & kPolylineLoop) != 0) {
        io.b(loop.hasBulges, 72);
        io.b(loop.closed, 73);
        io.bl(loop.elementCount, 93);
        io.resize(loop.vertices, loop.elementCount, Stream::Data,
                  kRawPointBits + (loop.hasBulges ? kBitCodeMinBits : 0));
        for (auto& vertex : loop.vertices) {
            io.rd2(vertex.point, 10);
            if (loop.hasBulges) {
                io.bd(vertex.bulge, 42);
            }
        }
    } else {
        io.bl(loop.elementCount, 93);
        // A spline with zero knots, controls and fit points needs only its header.
        io.resize(loop.edges, loop.elementCount, Stream::Data, 8 + 4 * kBitCodeMinBits + 2);
        for (auto& edge : loop.edges) {
            describeEdge(io, edge);
        }
    }
    io.bl(loop.sourceCount, 97);
    io.resize(loop.sources, loop.sourceCount, Stream::Handles, kHandleMinBits);
    for (auto& source : loop.sources) {
        io.handle(source, 330);
    }
}

template <class Io>
void describePatternLine(Io& io, HatchPatternLine& line) {
    angleInDegrees(io, line.angle, 53);
    io.bd(line.base[0], 43);
    io.bd(line.base[1], 44);
    io.bd(line.offset[0], 45);
    io.bd(line.offset[1], 46);
    io.bs(line.dashCount, 79);
    io.resize(line.dashes, line.dashCount, Stream::Data, kBitCodeMinBits);
    for (auto& dash : line.dashes) {
        io.bd(dash, 49);
    }
}

}  // namespace

void fromGroups(HatchObject& hatch, GroupsReader& groups) {
    const auto* const solid = groups.first(70, kHatchSubclass);
    hatch.solid = solid != nullptr && groups.integer(*solid, 0, 1) != 0;
    readHatchLoops(hatch, groups);
    if (groups.failure()) {
        return;
    }
    readHatchPattern(hatch, groups);
    readHatchGradient(hatch, groups);
    readHatchSeeds(hatch, groups);
    const bool derived = std::ranges::any_of(
        hatch.loops, [](const HatchLoop& loop) { return (loop.flags & kDerivedLoop) != 0; });
    if (derived && groups.first(47, kHatchSubclass) == nullptr) {
        // Same default as addHatchGroups() for an older DXF with a derived path.
        hatch.pixelSize = 1.0;
        groups.keep(hatch.pixelSize);
    }
}

void fromGroups(WipeoutObject& wipeout, GroupsReader& groups) {
    constexpr int kRectangle = 1;
    constexpr int kPolygon = 2;
    const auto* const type = groups.first(71, kWipeoutSubclass);
    wipeout.boundaryType =
        type == nullptr ? kRectangle
                        : static_cast<std::int16_t>(groups.integer(*type, kRectangle, kPolygon));
    const auto* const count = groups.first(91, kWipeoutSubclass);
    const auto xs = groups.all(14, kWipeoutSubclass);
    const auto ys = groups.all(24, kWipeoutSubclass);
    if (xs.size() != ys.size() || xs.size() > static_cast<std::size_t>(kMaxList) ||
        (count != nullptr &&
         groups.integer(*count, 0, kMaxList) != static_cast<std::int64_t>(xs.size()))) {
        groups.fail("WIPEOUT boundary vertex count does not match group 91");
        return;
    }
    for (std::size_t i = 0; i < xs.size(); ++i) {
        if (xs[i] >= ys[i] || (i + 1 < xs.size() && ys[i] >= xs[i + 1])) {
            groups.fail("WIPEOUT boundary needs a Y coordinate for each X coordinate");
            return;
        }
    }
    std::size_t size = xs.size();
    if (wipeout.boundaryType == kPolygon) {
        if (size > 1 && groups.real(*xs.front()) == groups.real(*xs.back()) &&
            groups.real(*ys.front()) == groups.real(*ys.back())) {
            --size;  // DWG leaves the closing vertex implicit.
        }
        wipeout.polygonCount = static_cast<std::int32_t>(size);
    } else if (size != 2) {
        groups.fail("a rectangular WIPEOUT boundary needs two vertices");
        return;
    } else {
        wipeout.polygonCount = 0;
    }
    wipeout.boundary.resize(size);
}

void fromGroups(WipeoutVariablesObject& /*variables*/, GroupsReader& /*groups*/) {}

template <class Io>
void describe(Io& io, HatchObject& hatch) {
    describe(io, hatch.common);
    io.subclass("AcDbHatch");

    // AutoCAD stores the gradient first in DWG and puts it after the seeds
    // in DXF. For a solid fill its DXF includes even the disabled settings.
    io.beginOrder();
    io.rank(1);
    if constexpr (std::is_same_v<Io, GroupsOut>) {
        if (hatch.solid || hatch.gradient.enabled != 0) {
            describeGradient(io, hatch.gradient);
        }
    } else {
        describeGradient(io, hatch.gradient);
    }
    io.rank(0);
    io.dxfOnly(10, 0.0);
    io.dxfOnly(20, 0.0);
    io.bd(hatch.elevation, 30);
    io.bd3(hatch.normal, 210);
    io.text(hatch.pattern, 2);
    io.b(hatch.solid, 70);
    io.b(hatch.associative, 71);
    io.bl(hatch.loopCount, 91);
    io.resize(hatch.loops, hatch.loopCount, Stream::Data, 3 * kBitCodeMinBits);
    for (auto& loop : hatch.loops) {
        describeLoop(io, loop);
    }

    io.bs(hatch.islandStyle, 75);
    io.bs(hatch.patternType, 76);
    if (!hatch.solid) {
        angleInDegrees(io, hatch.angle, 52);
        io.bd(hatch.scale, 41);
        io.b(hatch.doublePattern, 77);
        io.bs(hatch.lineCount, 78);
        io.resize(hatch.lines, hatch.lineCount, Stream::Data, 6 * kBitCodeMinBits);
        for (auto& line : hatch.lines) {
            describePatternLine(io, line);
        }
    }

    if (std::ranges::any_of(
            hatch.loops, [](const HatchLoop& loop) { return (loop.flags & kDerivedLoop) != 0; })) {
        io.bd(hatch.pixelSize, 47);
    }
    io.bl(hatch.seedCount, 98);
    io.resize(hatch.seeds, hatch.seedCount, Stream::Data, kRawPointBits);
    for (auto& seed : hatch.seeds) {
        io.rd2(seed, 10);
    }
    io.endOrder();
}

template <class Io>
void describe(Io& io, WipeoutObject& wipeout) {
    describe(io, wipeout.common);
    io.subclass("AcDbWipeout");
    io.bl(wipeout.classVersion, 90);
    io.bd3(wipeout.origin, 10);
    io.bd3(wipeout.uVector, 11);
    io.bd3(wipeout.vVector, 12);
    io.rd2(wipeout.imageSize, 13);
    io.handle(wipeout.definition, 340);
    io.bs(wipeout.displayFlags, 70);
    io.b(wipeout.clipping, 280);
    io.rc(wipeout.brightness, 281);
    io.rc(wipeout.contrast, 282);
    io.rc(wipeout.fade, 283);
    io.b(wipeout.invertClip, 290);
    io.handle(wipeout.reactor, 360);
    io.bs(wipeout.boundaryType, 71);

    constexpr int kRectangle = 1;
    constexpr int kPolygon = 2;
    constexpr int kRectangleVertices = 2;
    const bool polygon = wipeout.boundaryType == kPolygon;
    if (!io.require(wipeout.boundaryType == kRectangle || polygon,
                    "unknown WIPEOUT clipping boundary type")) {
        return;
    }
    if (polygon) {
        io.bl(wipeout.polygonCount, kNoDxf);
    }
    io.resize(wipeout.boundary, polygon ? wipeout.polygonCount : kRectangleVertices, Stream::Data,
              kRawPointBits);
    // The DXF closes a polygon explicitly. The DWG only stores its vertices.
    const bool close = polygon && !wipeout.boundary.empty();
    io.dxfOnly(91, wipeout.boundary.size() + (close ? 1U : 0U));
    for (auto& point : wipeout.boundary) {
        io.rd2(point, 14);
    }
    if (close) {
        io.dxfOnly(14, wipeout.boundary.front()[0]);
        io.dxfOnly(24, wipeout.boundary.front()[1]);
    }
}

template <class Io>
void describe(Io& io, WipeoutVariablesObject& variables) {
    describe(io, variables.common);
    io.subclass("AcDbWipeoutVariables");
    io.bs(variables.displayFrame, 70);
}

template void describe(BitIn&, HatchObject&);
template void describe(BitOut&, HatchObject&);
template void describe(GroupsOut&, HatchObject&);
template void describe(BitIn&, WipeoutObject&);
template void describe(BitOut&, WipeoutObject&);
template void describe(GroupsOut&, WipeoutObject&);
template void describe(BitIn&, WipeoutVariablesObject&);
template void describe(BitOut&, WipeoutVariablesObject&);
template void describe(GroupsOut&, WipeoutVariablesObject&);

}  // namespace tg::io::dwg
