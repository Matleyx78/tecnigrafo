// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Field references: ACadSharp 4ef6c6a, DwgObjectReader.cs (readHatch, readCadImage)
// and DwgObjectReader.Objects.cs (readWipeoutVariables).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Field references: LibreDWG 0.15 (a8f182c), src/dwg.spec (HATCH) and
// src/dwg2.spec (WIPEOUT, WIPEOUTVARIABLES).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_hatches.hpp"

#include "dwg_io.hpp"
#include "dwg_tables.hpp"

#include <algorithm>
#include <cstdint>
#include <type_traits>

namespace tg::io::dwg {
namespace {

constexpr int kPolylineLoop = 2;
constexpr int kDerivedLoop = 4;
constexpr int kBitCodeMinBits = 2;  // A BS, BL or BD can encode zero in two bits.
constexpr int kRawPointBits = 128;  // Two raw 64-bit doubles.
constexpr int kHandleMinBits = 8;   // Code and byte count, even for a null handle.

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
