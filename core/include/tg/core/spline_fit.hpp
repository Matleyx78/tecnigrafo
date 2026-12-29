// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// The SPLINE through fit points (docs/adr/0059, points 1 and 5;
// docs/tappe/0.8.2/PT14-spline-fit.md): control points and knots from
// fitSpline() of solid-space, fit data kept in the model.

#include "tg/core/spline.hpp"
#include "tg/core/vec2.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace tg::core {

enum class KnotMethod : std::uint8_t { Chord, SquareRoot, Uniform };

/// What the Fit method of SPLINE collects (docs/adr/0059, point 5), and what
/// SPLINEDIT changes (PT15).
struct FitInput {
    std::vector<Vec2> points;  ///< in order; a closed spline does not repeat the first
    KnotMethod knots{KnotMethod::Chord};
    std::optional<Vec2> startTangent;  ///< the direction the curve leaves its first point
    std::optional<Vec2> endTangent;    ///< the direction it arrives at its last point
    bool closed{false};
    double tolerance{0.0};

    friend bool operator==(const FitInput&, const FitInput&) = default;
};

/// The SPLINE of the Fit method: degree 3, control points and knots from
/// fitSpline() of solid-space, and the fit data kept in the model (fit
/// points, unit tangents through hypot, fitTolerance), with the flags that
/// AutoCAD writes:
/// - open: kSplinePlanar | kSplineFitMethod and the bit of the knots (1064,
///   1096, 1160, as K1–K3 of autocad-spline-a-mano);
/// - closed without a start tangent (the periodic spline of the new SPLINE):
///   also kSplineClosed, kSplinePeriodic and bit 2048 (3115 with Chord, F2 of
///   autocad-spline-cv-a-mano);
/// - closed with a start tangent (the old SPLINE): 1067, as S6–S8 of
///   autocad-spline-passaggi; the end tangent is the start one.
/// std::nullopt when solid-space refuses the data (fewer than two points,
/// three for a closed one, two consecutive equal points, values beyond its
/// domain).
///
/// The tangents go to solid-space as unit vectors, those that the DXF keeps,
/// so that the curve is the one AutoCAD makes again when it reads the file
/// (decisions D7 and D11). A tangent that is the zero vector or not finite
/// goes to solid-space as given, never divided by its length, and its
/// diagnosis gives std::nullopt. The end tangent of a closed spline is not
/// used (spline_fit.hpp of solid-space). fitTolerance is the given tolerance,
/// or AutoCAD's 1e-10 for tolerance 0 (S1 of autocad-spline-passaggi);
/// fitByTecnigrafo is true for any tolerance other than 0, 1e-10 included
/// (decision D11).
[[nodiscard]] std::optional<Spline> fittedSpline(const FitInput& fit, double z = 0.0);

/// The fit data of a spline that keeps them (kSplineFitMethod and fit
/// points), for SPLINEDIT: points, knot method from the bits, tangents,
/// closed from kSplineClosed, tolerance (0 without fitTolerance and with
/// AutoCAD's conventional 1e-10 when the effective tolerance was 0). The
/// effective tolerance is carried separately: a user-entered positive 1e-10
/// remains positive and is never confused with that conventional group 44.
/// A closed spline read from a DXF has its first fit point again as the last
/// one, the same doubles (S6 of autocad-spline-passaggi): here it is given
/// once, as FitInput asks, so that the junction has one grip and moves whole.
/// std::nullopt for a spline without fit points.
///
/// The effective tolerance is the one fitByTecnigrafo records: with
/// fitByTecnigrafo it is fitTolerance, whatever its value; without, a
/// fitTolerance of exactly 1e-10 is AutoCAD's 0. Without any of bits 32, 64
/// and 128 the knots are Chord, the only ones of the old SPLINE; with more
/// than one, the first of 32, 64 and 128. A closed
/// spline gives no end tangent, since only the start one is used; the
/// tangents are given as stored.
[[nodiscard]] std::optional<FitInput> fitInputOf(const Spline& spline);

}  // namespace tg::core
