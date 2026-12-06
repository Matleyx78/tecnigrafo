// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// The translation between the entities of Tecnigrafo and the curves of
// solid-space (docs/adr/0035, point 1). Internal to core: no header outside
// core/src includes it, so that no other module sees solid-space.

#include "solid_space/geom2d/any_curve.hpp"
#include "solid_space/geom2d/curves.hpp"
#include "solid_space/geom2d/ellipse.hpp"
#include "solid_space/geom2d/intersection.hpp"
#include "solid_space/geom2d/spline.hpp"
#include "solid_space/geom2d/spline_fit.hpp"
#include "solid_space/robust/tolerance.hpp"
#include "tg/core/document.hpp"
#include "tg/core/intersections.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/core/tolerance.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace tg::core::bridge {
namespace g = solid_space::geom2d;

/// The curve of an entity as an AnyCurve: curveOf() for a Line, an Arc and a
/// Circle, ellipseOf() for an Ellipse, splineOf() for a Spline.
/// std::nullopt for a Polyline (anyPiecesOf()) and for the types without a
/// curve. Nothing is checked.
[[nodiscard]] std::optional<g::AnyCurve> anyCurveOf(const Entity& entity);

/// The pieces of a polyline as AnyCurve alternatives, one per
/// Polyline::segment(), as piecesOf().
[[nodiscard]] std::vector<g::AnyCurve> anyPiecesOf(const Polyline& polyline);

/// The closed polyline of solid-space for a polyline of Tecnigrafo taken as
/// closed, whatever its flag says: the same vertices, with the bulge of
/// vertex i set to 0 when Polyline::segment(i).isArc() is false
/// (docs/adr/0036, point 7), and `closed` set. The segments are those of the
/// polyline closed, so the last one runs back to the first vertex; a single
/// vertex has no segment and gets bulge 0.
[[nodiscard]] g::Polyline closedPolylineOf(const Polyline& polyline);

/// The curve of a Line, Arc or Circle (docs/adr/0035, point 1). An Arc gets
/// sweep = endAngle - startAngle, plus g::kFullTurn when not positive,
/// computed in double in this order. std::nullopt for a Polyline or a Text.
[[nodiscard]] std::optional<g::Curve> curveOf(const Entity& entity);

/// The ellipse of solid-space for an Ellipse of Tecnigrafo (docs/adr/0052,
/// point 1): the same doubles, field by field (end parameter 0 and start 0
/// are the whole ellipse there too: equal parameters, ellipse.hpp).
[[nodiscard]] g::Ellipse ellipseOf(const Ellipse& ellipse);

/// Arc endpoints from solid-space, with the exact axis endpoints of #422
/// retained within its declared point error. For a diagnosis, use the
/// ArcGeometry endpoints, with the same axis adjustment.
[[nodiscard]] std::pair<Vec2, Vec2> arcEndpoints(const Arc& arc);

/// The Location of Tecnigrafo for a location of solid-space, the same value.
[[nodiscard]] Location locationOf(g::Location location);

/// The piece of one polyline segment: its bulge, or 0 when
/// PolylineSegment::isArc() is false (docs/adr/0036, point 7).
[[nodiscard]] g::PolylineSegment pieceOf(const PolylineSegment& segment);

/// The pieces of a polyline (g::pieces), one per Polyline::segment(), in the
/// same order. A segment whose PolylineSegment::isArc() is false gets bulge 0
/// (docs/adr/0036, point 7).
[[nodiscard]] std::vector<g::PolylineSegment> piecesOf(const Polyline& polyline);

/// solid-space's tolerance rule for a ToleranceRule.
[[nodiscard]] solid_space::robust::TolerancePolicy policyOf(const ToleranceRule& rule);

/// A position of solid-space on `curve`, the segment `segment` of an entity:
/// its Location, unchanged, and AnyPosition::parameter where it belongs by the kind of
/// curve (any_curve.hpp, AnyPosition): for a line, an arc, a circle and a
/// polyline segment it is the station of curves.hpp, so it goes to station
/// and parameter stays 0; for an ellipse and a spline it goes to parameter
/// and station stays 0.
[[nodiscard]] CurvePosition positionOf(const g::AnyPosition& position, const g::AnyCurve& curve,
                                       std::size_t segment = 0);
/// A position of solid-space on a spline: its Location, unchanged, and its
/// parameter; segment 0 and station 0.
[[nodiscard]] CurvePosition positionOf(const g::SplinePosition& position);

/// A Spline of Tecnigrafo for a spline built by solid-space (part(),
/// insertKnot(), elevateDegree(), fitSpline(), kinkSpline(), joinToSpline(),
/// the pieces of offsetCurve()): the same doubles; `flags` as given, with
/// kSplineRational set when weights is not empty and cleared otherwise;
/// no fit data, the tolerances of AutoCAD (1e-9 and 1e-10) and `z`.
[[nodiscard]] Spline splineFrom(const g::Spline& spline, std::uint32_t flags, double z);

/// The spline of solid-space for a Spline of Tecnigrafo (docs/adr/0059,
/// point 1): degree, knots, control points and weights, the same doubles;
/// weights as stored (empty, or one per control point) whatever the flags
/// say. Flags, fit data, tolerances and Z stay in Tecnigrafo.
[[nodiscard]] g::Spline splineOf(const Spline& spline);

/// The fit data of solid-space for a FitInput (docs/tappe/0.8.2/PT14):
/// points, tangents and tolerance with the same doubles, the knot method
/// and closed as given. Nothing is checked: fitSpline() checks.
[[nodiscard]] g::FitData fitDataOf(const FitInput& fit);

/// The position on a spline that part() takes, from a CurvePosition on it:
/// its Location and its parameter.
[[nodiscard]] g::SplinePosition splinePositionOf(const CurvePosition& position);

/// The point of solid-space for a point of Tecnigrafo, and back.
[[nodiscard]] g::Point2 toPoint(const Vec2& point);
[[nodiscard]] Vec2 fromPoint(const g::Point2& point);

}  // namespace tg::core::bridge
