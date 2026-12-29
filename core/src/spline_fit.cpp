// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/spline_fit.hpp"

#include "solid_space_bridge.hpp"
#include "tg/core/math.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

// The SPLINE through fit points (docs/tappe/0.8.2/PT14-spline-fit.md,
// point 1): solid-space builds the curve, Tecnigrafo keeps the fit data and
// the flags that AutoCAD writes.
namespace tg::core {
namespace {

namespace g = bridge::g;

/// Bit 2048 of group 70, which AutoCAD writes for the periodic spline of
/// Close of the new SPLINE (3115, F2 of autocad-spline-cv-a-mano).
constexpr std::uint32_t kSplineClosedPeriodicFit = 2048;

/// The fit tolerance AutoCAD writes in group 44 for a tolerance of 0 (S1 of
/// autocad-spline-passaggi).
constexpr double kConventionalFitTolerance = 1e-10;

/// The unit vector of `vector` through hypot, or std::nullopt for a vector
/// that is zero or not finite, which is never divided by its length. The
/// vector is first scaled by a power of two, exactly, so that hypot never
/// overflows: the result is the one of the unscaled division.
std::optional<Vec2> unitOf(const Vec2& vector) {
    if (!std::isfinite(vector.x) || !std::isfinite(vector.y) ||
        (vector.x == 0.0 && vector.y == 0.0)) {
        return std::nullopt;
    }
    const int exponent = std::ilogb(std::max(std::abs(vector.x), std::abs(vector.y)));
    const Vec2 scaled{std::scalbn(vector.x, -exponent), std::scalbn(vector.y, -exponent)};
    const double length = hypot(scaled.x, scaled.y);
    return Vec2{scaled.x / length, scaled.y / length};
}

/// The tangent as it goes to solid-space and into the model: its unit
/// vector, or the vector as given when it has none (the diagnosis refuses it).
std::optional<Vec2> tangentOf(const std::optional<Vec2>& tangent) {
    if (!tangent) {
        return std::nullopt;
    }
    return unitOf(*tangent).value_or(*tangent);
}

std::uint32_t knotBit(KnotMethod knots) {
    if (knots == KnotMethod::SquareRoot) {
        return kSplineKnotsSquareRoot;
    }
    if (knots == KnotMethod::Uniform) {
        return kSplineKnotsUniform;
    }
    return kSplineKnotsChord;
}

}  // namespace

std::optional<Spline> fittedSpline(const FitInput& fit, double z) {
    FitInput unit = fit;
    unit.startTangent = tangentOf(fit.startTangent);
    unit.endTangent = fit.closed ? std::nullopt : tangentOf(fit.endTangent);
    const g::Result<g::Spline> built = g::fitSpline(bridge::fitDataOf(unit));
    if (!built.hasValue()) {
        return std::nullopt;
    }
    std::uint32_t flags = kSplinePlanar | kSplineFitMethod | knotBit(fit.knots);
    if (fit.closed) {
        flags |= kSplineClosed | kSplinePeriodic;
        if (!unit.startTangent) {
            flags |= kSplineClosedPeriodicFit;
        }
    }
    Spline spline = bridge::splineFrom(built.value(), flags, z);
    spline.fitPoints = fit.points;
    spline.startTangent = unit.startTangent;
    spline.endTangent = fit.closed ? unit.startTangent : unit.endTangent;
    spline.fitTolerance = fit.tolerance != 0.0 ? fit.tolerance : kConventionalFitTolerance;
    spline.fitByTecnigrafo = fit.tolerance != 0.0;
    return spline;
}

std::optional<FitInput> fitInputOf(const Spline& spline) {
    if ((spline.flags & kSplineFitMethod) == 0 || spline.fitPoints.empty()) {
        return std::nullopt;
    }
    FitInput fit;
    fit.points = spline.fitPoints;
    if ((spline.flags & kSplineKnotsChord) != 0) {
        fit.knots = KnotMethod::Chord;
    } else if ((spline.flags & kSplineKnotsSquareRoot) != 0) {
        fit.knots = KnotMethod::SquareRoot;
    } else if ((spline.flags & kSplineKnotsUniform) != 0) {
        fit.knots = KnotMethod::Uniform;
    }
    fit.closed = (spline.flags & kSplineClosed) != 0;
    if (fit.closed && fit.points.size() > 1 && fit.points.front() == fit.points.back()) {
        fit.points.pop_back();  // the junction, which the DXF has twice
    }
    fit.startTangent = spline.startTangent;
    fit.endTangent = fit.closed ? std::nullopt : spline.endTangent;
    if (spline.fitTolerance &&
        (spline.fitByTecnigrafo || *spline.fitTolerance != kConventionalFitTolerance)) {
        fit.tolerance = *spline.fitTolerance;
    }
    return fit;
}

}  // namespace tg::core
