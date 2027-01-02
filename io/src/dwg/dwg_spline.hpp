// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs
// (readSpline).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/dwg.spec (SPLINE).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

// SPLINE (docs/tappe/0.8.3/PT24-spline.md), with the groups that AutoCAD
// computes for the DXF (docs/adr/0062, point 4): the DWG does not have the
// control points of a spline through fit points, nor most bits of group 70,
// nor the normal. The values are those of the AutoCAD twins dwg-spline-2010,
// 2013 and 2018 of Matleyx78/dxf-test-file at 7cd064d.

#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_io.hpp"
#include "tg/core/spline.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <type_traits>
#include <vector>

namespace tg::io::dwg {

class GroupsReader;

/// The APPID of the XDATA that hold the method of a spline in the DWG 2010: a
/// drawing written from scratch must have them for its splines.
inline constexpr std::string_view kSplineData = "ACAD_SPLINE_DATA";
inline constexpr std::string_view kSplineClosedData = "ACAD_SPLINE_DATA2";

struct SplineControlPoint {
    Point3 point{};
    double weight{1.0};  ///< in the bits only of a spline with weights

    friend bool operator==(const SplineControlPoint&, const SplineControlPoint&) = default;
};

/// How a spline was made: the fields of the DWG since 2013, the XDATA
/// ACAD_SPLINE_DATA and ACAD_SPLINE_DATA2 of the DWG 2010.
struct SplineMethod {
    static constexpr std::int32_t kChord = 0;
    static constexpr std::int32_t kSquareRoot = 1;
    static constexpr std::int32_t kUniform = 2;
    static constexpr std::int32_t kCustom = 15;  ///< the knots do not come from fit points

    bool fit{false};     ///< through fit points, not by control vertices
    bool closed{false};  ///< Close of the new SPLINE: periodic
    std::int32_t knots{kCustom};

    friend bool operator==(const SplineMethod&, const SplineMethod&) = default;
};

struct SplineEntity {
    /// The values of `form`.
    static constexpr std::int32_t kControlForm = 1;
    static constexpr std::int32_t kFitForm = 2;
    /// The bits of `methodFlags`; 2, the frame of the control vertices, has
    /// no DXF group.
    static constexpr std::int32_t kFitMethod = 1;
    static constexpr std::int32_t kClosed = 4;
    static constexpr std::int32_t kUseKnotMethod = 8;

    CommonEntity common;
    /// Which data follow, in 2010; since 2013 it is always kControlForm and
    /// methodFlags and knotMethod tell it (hasFitForm()).
    std::int32_t form{kControlForm};
    std::int32_t methodFlags{0};                     ///< since AC1027
    std::int32_t knotMethod{SplineMethod::kCustom};  ///< since AC1027
    std::int32_t degree{3};                          ///< 71

    // By control vertices.
    bool rational{false};
    bool closed{false};
    /// Since 2013 set only in the compact form of a closed spline: one knot
    /// more than the control points, neither of them repeated.
    bool periodic{false};
    double knotTolerance{1e-9};      ///< 42
    double controlTolerance{1e-10};  ///< 43
    std::int32_t knotCount{0};
    std::int32_t controlCount{0};
    bool weighted{false};
    std::vector<double> knots;
    std::vector<SplineControlPoint> controlPoints;

    // Through fit points.
    double fitTolerance{1e-10};  ///< 44
    /// 12: 0,0,0, or the derivative of the curve there, also at an end without
    /// a given tangent (splineGroups()).
    Point3 startTangent{};
    Point3 endTangent{};  ///< 13
    std::int32_t fitCount{0};
    std::vector<Point3> fitPoints;  ///< 11

    /// True when the bits hold the fit data, false for the control points.
    [[nodiscard]] bool hasFitForm(Version version) const;

    friend bool operator==(const SplineEntity&, const SplineEntity&) = default;
};

/// The method of a spline from its fields. One of the DWG 2010 with the fit
/// form is of the old SPLINE, with the chord knots: AutoCAD writes there the
/// others with their control points, and the method in the XDATA.
[[nodiscard]] SplineMethod splineMethod(const SplineEntity& spline, Version version);

/// The method of a spline of the DWG 2010 with the control form from its two
/// XDATA, pairs of 1070: 100 and 0 for fit points or 1 for control vertices,
/// 101 and the frame of the control vertices, 102 and the knots; in the second
/// one 103 and 1 for a closed spline, 104 and the knots again. nullptr for one
/// that the spline does not have; without the first it is by control vertices.
[[nodiscard]] SplineMethod splineMethod(const XdataApp* data, const XdataApp* closedData);

/// The values of the DXF groups of a spline, computed as AutoCAD does.
struct SplineGroups {
    /// 210, 220 and 230 are 0, 0, 1 and group 70 has the bit 8: every point
    /// has the same Z. The plane of other points is not searched: they have
    /// neither (the DXF reader keeps such a spline as an unhandled entity).
    bool planar{false};
    std::uint32_t flags{0};  ///< 70
    std::int32_t degree{3};
    std::vector<double> knots;                      ///< 40
    std::vector<SplineControlPoint> controlPoints;  ///< 10 and 41
    bool weighted{false};
    /// 74, 11, 12, 13 and 44 are in the DXF: not with the knots Square root
    /// and Uniform, nor for the closed spline of the new SPLINE, which
    /// AutoCAD would make again in another way (decisions D7 and D14 of the
    /// 0.8.2).
    bool withFitData{false};
    /// The spline of the document, which keeps its fit data even when the
    /// DXF has none (docs/DECISIONI.md, 2026-12-14). A closed one does not
    /// repeat its first point, as the DWG does (A8, 91): see core::FitInput;
    /// the DXF writer repeats it. fitByTecnigrafo is off with any tolerance
    /// (decision D3 of the 0.8.3).
    std::optional<core::Spline> fitted;
};

/// The groups of a spline, or std::nullopt when nothing tells how AutoCAD
/// writes it, and the object stays raw:
/// - fit data that give no curve in the plane (fittedSpline() refuses them,
///   their Z differ, another degree or an unknown knot method), or a curve
///   without the derivatives that the DWG has at its ends: that of a piece of
///   another spline, which no tangent gives;
/// - a closed spline in the compact form with weights, which no twin has, or
///   with knots that do not grow at its seam.
///
/// - Control points and knots of the fit form: core::fittedSpline(). An end
///   whose vector in the DWG is the derivative of the natural end (8C, 8D) has
///   no tangent in the document, which would change the curve at the next
///   change; the DXF, when it has the fit data, has the vector of the DWG, as
///   AutoCAD writes that of the natural end of B5 of autocad-curve-modifica.
/// - The compact form of the closed splines by control vertices (2013 and
///   2018: 5 points and 6 knots of the spline 90) becomes the clamped one of
///   the DXF and of the DWG 2010 (8 points and 12 knots): with the knots 0,
///   1, 2… it is core::controlSpline(points, degree, true); a closed spline
///   changed in AutoCAD has others (295 of dwg-spline-modificate-2013 and
///   2018). The twins confirm both.
/// - Group 70: 8 for a planar spline; 1, 2 and 4 from the bits; for the fit
///   method 1024 and the bit of the knots, 32, 64, 128 or, for a curve
///   changed after it was made, 256 (docs/adr/0059, point 4); 2048 for Close
///   of the new SPLINE.
/// - A closed spline of the old SPLINE has no bit that says it: its fit
///   points end where they begin, and it is periodic when its two tangents
///   are the same (A8, 1067).
/// - Since 2013 the bit 2 of a closed spline by control vertices in the
///   clamped form is not in its bits either (15F, 11): AutoCAD sets it when
///   the curve crosses its seam as any other knot, with all its derivatives
///   below the degree the same (seamIsSmooth()).
[[nodiscard]] std::optional<SplineGroups> splineGroups(const SplineEntity& spline, Version version,
                                                       const SplineMethod& method);

/// True when the last span of a closed spline without weights, continued
/// beyond the seam, gives the first control points: the curve is periodic,
/// with degree - 1 equal derivatives. The points are compared within the band
/// of rule N1 (docs/REGOLE-NUMERICHE.md, section 5): the DWG holds them
/// rounded. It decides only the bit 2 of group 70, which does not change the
/// curve. It agrees with all the closed splines of the DXF files of AutoCAD
/// among the sources of the cases: 11 and 2059 with it; 9 for a corner, for a
/// smooth seam with other second derivatives (1AA), for degree 1; 13 with
/// weights. False, without looking at the curve, for a degree above 10: the
/// spline is not valid (docs/adr/0059, point 1).
[[nodiscard]] bool seamIsSmooth(int degree, const std::vector<double>& knots,
                                const std::vector<SplineControlPoint>& points);

/// The bits of the control points and knots.
template <class Io>
void describeControlForm(Io& io, SplineEntity& spline) {
    constexpr std::size_t kMinRealBits = 2;  // a BD
    constexpr std::size_t kMinPointBits = 3 * kMinRealBits;
    io.b(spline.rational, kNoDxf);
    io.b(spline.closed, kNoDxf);
    io.b(spline.periodic, kNoDxf);
    io.bd(spline.knotTolerance, kNoDxf);
    io.bd(spline.controlTolerance, kNoDxf);
    io.bl(spline.knotCount, kNoDxf);
    io.bl(spline.controlCount, kNoDxf);
    io.b(spline.weighted, kNoDxf);
    io.resize(spline.knots, spline.knotCount, Stream::Data, kMinRealBits);
    for (double& knot : spline.knots) {
        io.bd(knot, kNoDxf);
    }
    io.resize(spline.controlPoints, spline.controlCount, Stream::Data, kMinPointBits);
    for (SplineControlPoint& control : spline.controlPoints) {
        io.bd3(control.point, kNoDxf);
        if (spline.weighted) {
            io.bd(control.weight, kNoDxf);
        }
    }
}

/// The bits of the fit data.
template <class Io>
void describeFitForm(Io& io, SplineEntity& spline) {
    constexpr std::size_t kMinPointBits = 6;
    io.bd(spline.fitTolerance, kNoDxf);
    io.bd3(spline.startTangent, kNoDxf);
    io.bd3(spline.endTangent, kNoDxf);
    io.bl(spline.fitCount, kNoDxf);
    io.resize(spline.fitPoints, spline.fitCount, Stream::Data, kMinPointBits);
    for (Point3& point : spline.fitPoints) {
        io.bd3(point, kNoDxf);
    }
}

/// A point of the DXF: `code`, `code` + 10 and `code` + 20.
template <class Io>
void describePoint(Io& io, const Point3& point, Dxf code) {
    constexpr Dxf kY = 10;
    constexpr Dxf kZ = 20;
    io.dxfOnly(code, point[0]);
    io.dxfOnly(static_cast<Dxf>(code + kY), point[1]);
    io.dxfOnly(static_cast<Dxf>(code + kZ), point[2]);
}

/// The groups after AcDbSpline, in AutoCAD's order.
template <class Io>
void describeGroups(Io& io, const SplineEntity& spline, const SplineGroups& groups) {
    if (groups.planar) {
        describePoint(io, Point3{0.0, 0.0, 1.0}, 210);
    }
    io.dxfOnly(70, groups.flags);
    io.dxfOnly(71, groups.degree);
    io.dxfOnly(72, groups.knots.size());
    io.dxfOnly(73, groups.controlPoints.size());
    io.dxfOnly(74, groups.withFitData ? spline.fitPoints.size() : 0);
    io.dxfOnly(42, spline.knotTolerance);
    io.dxfOnly(43, spline.controlTolerance);
    if (groups.withFitData) {
        io.dxfOnly(44, spline.fitTolerance);
        if (spline.startTangent != Point3{}) {
            describePoint(io, spline.startTangent, 12);
        }
        if (spline.endTangent != Point3{}) {
            describePoint(io, spline.endTangent, 13);
        }
    }
    for (const double knot : groups.knots) {
        io.dxfOnly(40, knot);
    }
    for (const SplineControlPoint& control : groups.controlPoints) {
        describePoint(io, control.point, 10);
        io.onlyIf(groups.weighted);
        io.dxfOnly(41, control.weight);
    }
    if (groups.withFitData) {
        for (const Point3& point : spline.fitPoints) {
            describePoint(io, point, 11);
        }
    }
}

/// The groups of a spline read from the DWG. The DXF does not have the XDATA
/// of the method (2010), which group 70 tells: they are taken from those that
/// the common data give, also with the fit form, so that a spline that takes it
/// keeps what else they hold. Always a value: BitIn has refused the others.
[[nodiscard]] std::optional<SplineGroups> takeSplineGroups(GroupsOut& io,
                                                           const SplineEntity& spline);

/// The inverse of splineGroups(), since every group after AcDbSpline is
/// computed. A spline whose fields already give the groups is not touched.
///
/// - The fit form, if the spline has fit points whose curve is that of the
///   groups 40 and 10 within the band of rule N1. They are those of the group
///   11, which a caller can give also where the DXF has none (the knots Square
///   root and Uniform, the closed spline of the new SPLINE); without, those of
///   the fields, or the points of the curve at its knots, if the fields had
///   the fit form: a spline moved, turned or scaled, whose knots, if nobody
///   changed them, may be as far from its chords as its points are rounded.
///   With a fit tolerance the points of the group 11 are good with any curve
///   (decision D3 of the 0.8.2). A tangent, 12 or 13, must have the direction
///   of the curve; its length does not count. The fit form has no place for
///   the weights nor for the bit 4: a spline with them has the control points.
///   Nor has it for 42 and 43: other values than 1e-9 and 1e-10, those of
///   AutoCAD, are a failure.
/// - Otherwise the control points. A spline whose curve no fit points give was
///   changed: 70 loses the fit method, as AutoCAD writes it (1064, 1096 and
///   1160 become 8, 3115 becomes 2059: dwg-spline-modificate). One that only
///   lacks its points keeps the method in 70.
/// - The closed spline of the new SPLINE has the compact form since 2013. One
///   whose vertices do not follow each other across the seam any more loses
///   2048 and the bit 2: 2059 becomes 9.
/// - The bits 1, 2, 4 and 8 of group 70 are those of splineGroups(); 16, a
///   straight spline, is not in the DWG.
/// - The bit 4 and the weights, group 41, do not depend on each other, as in
///   the bits (docs/adr/0059, point 1).
/// - In the DWG 2010 the method goes to the XDATA, whose other items stay; it
///   is a failure if the drawing does not have their APPID.
///
/// The fields without a group that a new spline has are those of SplineEntity{}
/// and of dwg-spline-2010, 2013 and 2018: see setMethodData() and
/// setMethodFields() in the source.
void fromGroups(SplineEntity& spline, GroupsReader& groups);

template <class Io>
void describe(Io& io, SplineEntity& spline) {
    std::optional<SplineGroups> groups;
    if constexpr (std::is_same_v<Io, GroupsOut>) {
        groups = takeSplineGroups(io, spline);
    }
    describe(io, spline.common);
    io.subclass("AcDbSpline");
    io.bl(spline.form, kNoDxf);
    if (io.since(Version::AC1027)) {
        io.bl(spline.methodFlags, kNoDxf);
        io.bl(spline.knotMethod, kNoDxf);
    }
    io.bl(spline.degree, kNoDxf);
    if (spline.hasFitForm(io.version())) {
        describeFitForm(io, spline);
    } else if (io.require(spline.form == SplineEntity::kControlForm, "unknown SPLINE form")) {
        describeControlForm(io, spline);
    }
    if constexpr (std::is_same_v<Io, BitIn>) {
        if (io.ok()) {
            const SplineMethod method = splineMethod(spline, io.version());
            static_cast<void>(io.require(splineGroups(spline, io.version(), method).has_value(),
                                         "SPLINE data that give no curve of the DXF"));
        }
    }
    if (groups) {
        describeGroups(io, spline, *groups);
        if (groups->fitted) {
            io.spline([&groups] { return *groups->fitted; });
        }
    }
}

}  // namespace tg::io::dwg
