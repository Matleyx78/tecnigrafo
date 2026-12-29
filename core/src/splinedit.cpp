// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/splinedit.hpp"

#include "solid_space_bridge.hpp"
#include "tg/core/curve_parts.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

// The operations of SPLINEDIT (docs/tappe/0.8.2/PT15-splinedit-core.md): the
// steps on the data here, the constructions from solid-space.
namespace tg::core {
namespace {

namespace g = bridge::g;

/// Bit 2048 of group 70, which AutoCAD writes for the periodic spline of
/// Close (3115 and 2059) and clears with Open (1A4 and 1A7 of
/// autocad-splinedit-2: 70 = 8).
constexpr std::uint32_t kSplineClosedPeriodic = 2048;

/// The spline, when it is valid and solid-space accepts it: every result
/// goes through here (docs/tappe/0.8.2/PT15-splinedit-core.md).
std::optional<Spline> accepted(Spline spline) {
    if (!supported(spline) || !acceptedBySolidSpace(spline)) {
        return std::nullopt;
    }
    return spline;
}

/// `base` with the curve that solid-space built: degree, knots, control
/// points and weights, and kSplineRational as the weights say
/// (bridge::splineFrom); every other datum of `base` stays.
Spline withCurve(Spline base, const g::Spline& curve) {
    Spline built = bridge::splineFrom(curve, base.flags, base.z);
    base.degree = built.degree;
    base.flags = built.flags;
    base.knots = std::move(built.knots);
    base.controlPoints = std::move(built.controlPoints);
    base.weights = std::move(built.weights);
    return base;
}

/// The first control point repeated as the last one, the same doubles: the
/// closed spline by control vertices as PEDIT and Close write it. A check of
/// the data, not a geometric decision: the file stores the same digits.
bool repeatsFirstPoint(const Spline& spline) {
    const std::vector<Vec2>& points = spline.controlPoints;
    return points.size() >= 2 && points.front().x == points.back().x &&
           points.front().y == points.back().y;
}

}  // namespace

std::optional<Spline> closedSpline(const Spline& spline) {
    assert(acceptedBySolidSpace(spline));
    if (std::optional<FitInput> fit = fitInputOf(spline)) {
        // D14: the periodic spline, 3115. fittedSpline() keeps a start
        // tangent as the closed spline of the old SPLINE (1067), so Close
        // drops the tangents first.
        fit->closed = true;
        fit->startTangent.reset();
        fit->endTangent.reset();
        const std::optional<Spline> fitted = fittedSpline(*fit, spline.z);
        return fitted ? accepted(*fitted) : std::nullopt;
    }
    Spline closed = controlSpline(spline.controlPoints, spline.degree, true);
    closed.z = spline.z;
    return accepted(std::move(closed));
}

std::optional<Spline> openedSpline(const Spline& spline) {
    assert(acceptedBySolidSpace(spline));
    if (std::optional<FitInput> fit = fitInputOf(spline)) {
        fit->closed = false;
        const std::optional<Spline> fitted = fittedSpline(*fit, spline.z);
        return fitted ? accepted(*fitted) : std::nullopt;
    }
    if (!repeatsFirstPoint(spline)) {
        return std::nullopt;
    }
    Spline opened = spline;
    const std::size_t count = opened.controlPoints.size();
    opened.controlPoints.pop_back();
    if (!opened.weights.empty()) {
        opened.weights.pop_back();
    }
    // The last inner knot, knots[count - 1]: knots[degree + 1] to
    // knots[count - 1] are inside the domain (1A4: 0,0,0,0,1,2,3,4,5,5,5,5
    // gives 0,0,0,0,1,2,3,5,5,5,5).
    opened.knots.erase(opened.knots.begin() + static_cast<std::ptrdiff_t>(count - 1));
    opened.flags &= ~(kSplineClosed | kSplinePeriodic | kSplineClosedPeriodic);
    return accepted(std::move(opened));
}

std::optional<Spline> reversedSpline(const Spline& spline) {
    assert(acceptedBySolidSpace(spline));
    Spline reversed = spline;
    std::ranges::reverse(reversed.controlPoints);
    std::ranges::reverse(reversed.weights);
    std::ranges::reverse(reversed.fitPoints);
    if ((spline.flags & kSplineClosed) != 0 && !spline.fitPoints.empty() &&
        spline.fitPoints.front() != spline.fitPoints.back()) {
        // The closing point is left out (FitInput): the curve still starts at
        // the first fit point, where the seam and the start tangent are.
        std::ranges::rotate(reversed.fitPoints, reversed.fitPoints.end() - 1);
    }
    const double first = spline.knots.front();
    const double last = spline.knots.back();
    std::ranges::reverse(reversed.knots);
    for (double& knot : reversed.knots) {
        knot = first + last - knot;
    }
    const auto opposite = [](const std::optional<Vec2>& tangent) -> std::optional<Vec2> {
        if (!tangent) {
            return std::nullopt;
        }
        return -*tangent;
    };
    reversed.startTangent = opposite(spline.endTangent);
    reversed.endTangent = opposite(spline.startTangent);
    return accepted(std::move(reversed));
}

std::optional<Spline> refittedSpline(const Spline& spline, const FitInput& fit) {
    assert(acceptedBySolidSpace(spline));
    const std::optional<Spline> fitted = fittedSpline(fit, spline.z);
    return fitted ? accepted(*fitted) : std::nullopt;
}

std::optional<Spline> kinkedSpline(const Spline& spline, std::size_t index) {
    assert(acceptedBySolidSpace(spline));
    const std::optional<FitInput> fit = fitInputOf(spline);
    if (!fit) {
        return std::nullopt;
    }
    const g::Result<g::Spline> kinked = g::kinkSpline(bridge::fitDataOf(*fit), index);
    if (!kinked.hasValue()) {
        return std::nullopt;
    }
    return accepted(withCurve(droppingFitData(spline, FitDataDrop::Edit), kinked.value()));
}

std::optional<Spline> purgedSpline(const Spline& spline) {
    assert(acceptedBySolidSpace(spline));
    return accepted(withoutFitData(spline));
}

std::optional<Spline> splineWithKnotAt(const Spline& spline, const Vec2& pick) {
    assert(acceptedBySolidSpace(spline));
    const std::optional<CurvePoint> position = closestPosition(spline, pick);
    if (!position) {
        return std::nullopt;
    }
    const g::Result<g::Spline> refined =
        g::insertKnot(bridge::splineOf(spline), position->position.parameter);
    if (!refined.hasValue()) {
        return std::nullopt;
    }
    return accepted(withCurve(withoutFitData(spline), refined.value()));
}

std::optional<Spline> splineWithoutControlPoint(const Spline& spline, std::size_t index) {
    assert(acceptedBySolidSpace(spline));
    const std::size_t count = spline.controlPoints.size();
    if (index >= count) {
        return std::nullopt;
    }
    Spline result = withoutFitData(spline);
    result.controlPoints.erase(result.controlPoints.begin() + static_cast<std::ptrdiff_t>(index));
    if (!result.weights.empty()) {
        result.weights.erase(result.weights.begin() + static_cast<std::ptrdiff_t>(index));
    }
    const std::size_t knot = std::min(index + static_cast<std::size_t>(spline.degree), count - 1);
    result.knots.erase(result.knots.begin() + static_cast<std::ptrdiff_t>(knot));
    return accepted(std::move(result));
}

std::optional<Spline> splineWithOrder(const Spline& spline, int order) {
    assert(acceptedBySolidSpace(spline));
    if (order < spline.degree + 1 || order > kMaxSplineOrder) {
        return std::nullopt;
    }
    if (order == spline.degree + 1) {
        return spline;
    }
    const g::Result<g::Spline> elevated = g::elevateDegree(bridge::splineOf(spline), order - 1);
    if (!elevated.hasValue()) {
        return std::nullopt;
    }
    return accepted(withCurve(withoutFitData(spline), elevated.value()));
}

std::optional<Spline> splineWithControlPoint(const Spline& spline, std::size_t index,
                                             const Vec2& point) {
    assert(acceptedBySolidSpace(spline));
    const std::size_t count = spline.controlPoints.size();
    if (index >= count) {
        return std::nullopt;
    }
    Spline moved = withoutFitData(spline);
    if (index == 0 && repeatsFirstPoint(spline)) {
        // The seam of a closed spline by control vertices: the last point is
        // the first one, and both neighbours follow it (1A6).
        const Vec2 shift = point - spline.controlPoints.front();
        const std::set<std::size_t> neighbours{1, count - 2};
        for (const std::size_t neighbour : neighbours) {
            if (neighbour != 0 && neighbour != count - 1) {
                moved.controlPoints.at(neighbour) = spline.controlPoints.at(neighbour) + shift;
            }
        }
        moved.controlPoints.back() = point;
    }
    moved.controlPoints.at(index) = point;
    return accepted(std::move(moved));
}

std::optional<Spline> splineWithWeight(const Spline& spline, std::size_t index, double weight) {
    assert(acceptedBySolidSpace(spline));
    if (index >= spline.controlPoints.size() || !std::isfinite(weight) || !(weight > 0.0)) {
        return std::nullopt;
    }
    Spline weighted = withoutFitData(spline);
    if (weighted.weights.empty()) {
        weighted.weights.assign(weighted.controlPoints.size(), 1.0);
    }
    weighted.weights.at(index) = weight;
    weighted.flags = (weighted.flags | kSplineRational) & ~kSplinePeriodic;
    return accepted(std::move(weighted));
}

std::optional<SplinePolyline> polylineOf(const Spline& spline, int precision) {
    assert(acceptedBySolidSpace(spline));
    const g::Result<g::Polyline> converted = g::toPolyline(bridge::splineOf(spline), precision);
    if (!converted.hasValue()) {
        return std::nullopt;
    }
    std::vector<PolylineVertex> vertices;
    vertices.reserve(converted.value().vertices.size());
    for (const g::PolylineVertex& vertex : converted.value().vertices) {
        vertices.push_back(PolylineVertex{bridge::fromPoint(vertex.position)});
    }
    return SplinePolyline{Polyline(std::move(vertices), converted.value().closed), spline.z};
}

}  // namespace tg::core
