// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// The operations of SPLINEDIT on the spline itself (docs/adr/0059, point 6;
// docs/tappe/0.8.2/PT15-splinedit-core.md), one function per operation. The
// steps on the data (reversing, dropping the fit data, a weight, a control
// point moved or removed) are Tecnigrafo's; the constructions (closing,
// interpolating, a knot, the degree, the polyline, a kink) are solid-space's.
//
// Each function takes a spline that solid-space accepts (decision D12: the
// command refuses the others before) and gives the new spline, or
// std::nullopt when solid-space refuses the construction or the result: a
// spline comes back only when acceptedBySolidSpace() accepts it. The
// properties of the entity do not pass through here: the command replaces
// the spline in its record. Flags and kept data are those of the files of
// AutoCAD, operation by operation (autocad-splinedit, autocad-splinedit-2,
// autocad-spline-razionali).
//
// "Dropping the fit data" without more is droppingFitData(…,
// FitDataDrop::Purge) (spline.hpp). The steps on the data keep everything
// else of the spline, the tolerances 42 and 43 and the unknown bits of 70
// included; the constructions of fittedSpline() (spline_fit.hpp) and
// controlSpline() (spline.hpp) give their own flags and AutoCAD's
// tolerances, with the Z of the spline.

#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/core/vec2.hpp"

#include <cstddef>
#include <optional>

namespace tg::core {

/// Close. For a spline with fit points (fitInputOf() gives a value): the
/// fittedSpline() of the same fit data closed without tangents (decision
/// D14: the periodic spline, 3115, even when the open spline had
/// tangents), fit points kept, Z of the spline. For a spline by control
/// vertices: controlSpline(controlPoints, degree, true), the uniform periodic
/// spline on the closed polygon of the control points written clamped
/// (70 = 2059), whatever its knots and its weights were, with the Z of the
/// spline (1A0 and 1A2 of autocad-splinedit-2).
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> closedSpline(const Spline& spline);

/// Open. For a spline with fit points: the fittedSpline() of the same fit
/// data open (F2 of autocad-splinedit comes back as the base). The last fit
/// point goes only when it repeats the first one, as in a DXF (fitInputOf());
/// the others stay in order: S6 of autocad-spline-passaggi keeps four and
/// ends at the fourth. For a spline by control vertices: it needs the first
/// control point repeated as the last one, the same doubles (a closed spline
/// of PEDIT or of Close), and std::nullopt without it; then that last point,
/// its weight (if there are weights) and the last inner knot,
/// knots[controlPoints.size() - 1], go; kSplineClosed, kSplinePeriodic and
/// bit 2048 are cleared and every other datum stays (1A4 and 1A7: 70 = 8).
/// The return to the copy before a Close in the same SPLINEDIT is the
/// command's (PT16).
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> openedSpline(const Spline& spline);

/// Reverse: the control points and the weights in reverse order; each knot u
/// becomes u_0 + u_last - u, in reverse order (u_0 and u_last the first and
/// the last knot); the fit points in reverse order, still from the first one
/// for a closed spline that does not repeat it (FitInput); the start tangent
/// is the end one reversed, and the other way round; flags and every other
/// datum as they were (F6 of autocad-splinedit).
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> reversedSpline(const Spline& spline);

/// Fit data Add, Delete, Move, Tangents and toLerance: fittedSpline(fit) with
/// the Z of the spline; the command changes `fit`, from fitInputOf(). The
/// knots are those of the method of the spline (decision D18): after Add
/// AutoCAD puts the new knot halfway between its neighbours (F7), Tecnigrafo
/// does not. fitByTecnigrafo as fittedSpline() gives it (decision D11).
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> refittedSpline(const Spline& spline, const FitInput& fit);

/// Fit data Kink at fit point `index`: kinkSpline() of solid-space on the
/// fit data of the spline, then droppingFitData(…, FitDataDrop::Edit)
/// (70 = 1288 from 1064, F9 of autocad-splinedit). std::nullopt for a spline
/// without fit points and for an index solid-space refuses (an end of an open
/// spline, a point beyond the last).
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> kinkedSpline(const Spline& spline, std::size_t index);

/// Fit data Purge: withoutFitData() (70 = 8 from 1064, F11).
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> purgedSpline(const Spline& spline);

/// Refine Add: insertKnot() of solid-space at the parameter of the position
/// that closestPosition(spline, pick) gives, as it gives it, never computed
/// again; fit data dropped (V1). The ends of the domain cannot be inserted,
/// nor a knot already repeated degree times: std::nullopt.
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> splineWithKnotAt(const Spline& spline, const Vec2& pick);

/// Refine Delete: control point `index` goes, with its weight (if there are
/// weights) and the knot knots[min(index + degree, controlPoints.size() -
/// 1)], the last inner knot at most; the other points, their weights and the
/// other data stay, and the fit data are dropped (70 = 8 stays 8: V2; 1A9-1AC
/// of autocad-splinedit-2). std::nullopt for an index beyond the points, and
/// for a result with fewer than degree + 1 points.
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> splineWithoutControlPoint(const Spline& spline,
                                                              std::size_t index);

/// Refine Elevate order: elevateDegree() of solid-space to order - 1, fit
/// data dropped (V3: AutoCAD asks for the order, degree + 1). The order goes
/// from the current one, which changes nothing and gives the spline back bit
/// for bit, fit data included, to kMaxSplineOrder; outside: std::nullopt.
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> splineWithOrder(const Spline& spline, int order);

/// The highest order of Elevate order: the highest degree, 10, plus 1.
inline constexpr int kMaxSplineOrder = 11;

/// Move vertex and Refine Move: control point `index` goes to `point`, fit
/// data dropped (V4, V6). On a spline whose first control point is the last
/// one, the same doubles, moving point 0 moves the last one to the same place
/// and its two neighbours, 1 and controlPoints.size() - 2, by the same vector
/// (1A6 of autocad-splinedit-2, degree 3; the other degrees follow the same
/// rule). std::nullopt for an index beyond the points, or when solid-space
/// refuses the result (a curve that becomes a single point).
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> splineWithControlPoint(const Spline& spline, std::size_t index,
                                                           const Vec2& point);

/// Refine Weight: all the weights 1 when there are none, then `weight` for
/// control point `index`; kSplineRational set and kSplinePeriodic cleared,
/// fit data dropped (V5; R1-R4 of autocad-spline-razionali). std::nullopt
/// for an index beyond the points, a weight that is not finite or not above
/// 0, or a ratio of the weights that solid-space refuses (beyond 2^20).
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<Spline> splineWithWeight(const Spline& spline, std::size_t index,
                                                     double weight);

/// The polyline of convert to Polyline, and the elevation it takes: the Z
/// of the spline. A Polyline has no elevation of its own (the group 38 of an
/// LWPOLYLINE is in the extras of its record), so the command writes it.
struct SplinePolyline {
    Polyline polyline;
    double elevation{0.0};
};

/// convert to Polyline: the vertices of toPolyline() of solid-space with
/// `precision` (0 to 99), closed when the spline is closed, bulges and widths
/// 0; the Z of the spline as elevation (F4, F5). std::nullopt for a
/// precision outside 0..99.
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] std::optional<SplinePolyline> polylineOf(const Spline& spline, int precision);

}  // namespace tg::core
