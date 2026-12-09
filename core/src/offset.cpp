// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/offset.hpp"

#include "solid_space/geom2d/free_offset.hpp"
#include "solid_space/geom2d/offset.hpp"
#include "solid_space_bridge.hpp"
#include "tg/core/arc.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/intersections.hpp"
#include "tg/core/line.hpp"
#include "tg/core/math.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/proximity.hpp"
#include "tg/core/spline.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

namespace g = solid_space::geom2d;

OffsetResult withOutcome(OffsetOutcome outcome) {
    return OffsetResult{outcome, std::nullopt, false, {}};
}

/// The entity of the curve offsetCurve gives for `input`: the same type as
/// the input (curveOf gives a Segment for a Line, a Circle for a Circle, an
/// Arc for an Arc, and offsetCurve keeps the kind of curve).
Entity entityOf(const Entity& input, const g::Curve& curve) {
    if (std::holds_alternative<Line>(input)) {
        const auto& segment = std::get<g::Segment>(curve);
        return Line{bridge::fromPoint(segment.start), bridge::fromPoint(segment.end)};
    }
    if (std::holds_alternative<Circle>(input)) {
        const auto& circle = std::get<g::Circle>(curve);
        return Circle{bridge::fromPoint(circle.center), circle.radius};
    }
    // The same start and end angles as the input, bit for bit: offsetCurve
    // keeps the start angle and the sweep of the arc, so start + sweep would
    // only add a rounding (docs/tappe/0.7/P17-curva-parallela.md).
    const auto& inputArc = std::get<Arc>(input);
    const auto& arc = std::get<g::Arc>(curve);
    return Arc{bridge::fromPoint(arc.center), arc.radius, inputArc.startAngle, inputArc.endAngle};
}

OffsetResult offsetCurveEntity(const Entity& entity, double signedDistance) {
    const std::optional<g::Curve> curve = bridge::curveOf(entity);
    assert(curve.has_value());
    const auto offset = g::offsetCurve(*curve, signedDistance);
    if (!offset.hasValue()) {
        return withOutcome(OffsetOutcome::Failed);
    }
    const g::CurveOffset& result = offset.value();
    switch (result.outcome) {
        case g::OffsetOutcome::done:
            return OffsetResult{OffsetOutcome::Done, entityOf(entity, result.curve), false, {}};
        case g::OffsetOutcome::vanished:
            return withOutcome(OffsetOutcome::Vanished);
        case g::OffsetOutcome::failed:
            return withOutcome(OffsetOutcome::Failed);
    }
    return withOutcome(OffsetOutcome::Failed);
}

/// The polyline of solid-space for `polyline`, with the positions and bulges
/// of its vertices; a segment that PolylineSegment::isArc() considers straight
/// passes with bulge 0, as in bridge::piecesOf (docs/adr/0035, point 1).
g::Polyline polylineCurveOf(const Polyline& polyline) {
    g::Polyline curve;
    curve.closed = polyline.isClosed();
    curve.vertices.reserve(polyline.vertexCount());
    for (const PolylineVertex& vertex : polyline.vertices()) {
        curve.vertices.push_back(g::PolylineVertex{bridge::toPoint(vertex.position), vertex.bulge});
    }
    for (std::size_t i = 0; i < polyline.segmentCount(); ++i) {
        if (!polyline.segment(i).isArc()) {
            curve.vertices[i].bulge = 0.0;
        }
    }
    return curve;
}

/// The copy of `input` with the vertices of `offset` (docs/adr/0035, point 11).
/// Segment i of the copy starts at vertex i and comes from origins[i].
/// Widths come from `origins`, one entry per segment of the copy, never from
/// the position of a vertex: pieces of the input may have vanished or been
/// removed, and joint arcs come in between.
Polyline polylineOf(const Polyline& input, const g::PolylineOffset& offset) {
    const std::span<const PolylineVertex> source = input.vertices();
    std::vector<PolylineVertex> vertices;
    vertices.reserve(offset.polyline.vertices.size());
    for (const g::PolylineVertex& vertex : offset.polyline.vertices) {
        // Widths 0: a joint arc and the last vertex of an open copy.
        vertices.push_back(PolylineVertex{bridge::fromPoint(vertex.position), vertex.bulge});
    }
    for (std::size_t i = 0; i < offset.origins.size(); ++i) {
        const g::OffsetPiece& piece = offset.origins[i];
        if (piece.origin == g::PieceOrigin::source) {
            assert(i < vertices.size() && piece.index < input.segmentCount());
            vertices[i].startWidth = source[piece.index].startWidth;
            vertices[i].endWidth = source[piece.index].endWidth;
        }
    }
    Polyline result{std::move(vertices), offset.polyline.closed};
    assert(offset.origins.size() == result.segmentCount());
    result.setConstantWidth(input.constantWidth());
    result.setContinuousLinetype(input.continuousLinetype());
    return result;
}

OffsetResult offsetPolylineEntity(const Polyline& polyline, double signedDistance,
                                  const ToleranceRule& rule) {
    const auto offset =
        g::offsetPolyline(polylineCurveOf(polyline), signedDistance, bridge::policyOf(rule));
    if (!offset.hasValue()) {
        return withOutcome(OffsetOutcome::Failed);
    }
    const g::PolylineOffset& result = offset.value();
    switch (result.outcome) {
        case g::OffsetOutcome::done:
            return OffsetResult{
                OffsetOutcome::Done, Entity{polylineOf(polyline, result)}, result.simple, {}};
        case g::OffsetOutcome::vanished:
            return withOutcome(OffsetOutcome::Vanished);
        case g::OffsetOutcome::failed:
            return withOutcome(OffsetOutcome::Failed);
    }
    return withOutcome(OffsetOutcome::Failed);
}

// ---------------------------------------------------------------------------
// Ellipses and splines (docs/tappe/0.8.2/PT19-offset.md; decisions D12, D13
// and D17, docs/DECISIONI.md, 2026-12-02)

/// The side that a pick gives on an ellipse or a spline.
enum class PickSide : std::uint8_t { Left, Right, None };

/// The side of a cross product compared exactly with 0 (D13): positive is
/// Left, negative Right, zero no side.
PickSide sideOfSign(double value) {
    if (value > 0.0) {
        return PickSide::Left;
    }
    if (value < 0.0) {
        return PickSide::Right;
    }
    return PickSide::None;
}

/// D17: the side of `toPoint` (the pick minus the corner) at a corner where
/// the curve arrives along `arriving` and leaves along `leaving`. The side
/// both products give; with one of them 0, the side of the other; with
/// opposite sides, the outer side of the turn, opposite to the sign of
/// cross(arriving, leaving); with no turn, no side.
PickSide cornerSide(const Vec2& arriving, const Vec2& leaving, const Vec2& toPoint) {
    const PickSide before = sideOfSign(cross(arriving, toPoint));
    const PickSide after = sideOfSign(cross(leaving, toPoint));
    if (before == after) {
        return before;
    }
    if (before == PickSide::None) {
        return after;
    }
    if (after == PickSide::None) {
        return before;
    }
    switch (sideOfSign(cross(arriving, leaving))) {
        case PickSide::Left:
            return PickSide::Right;
        case PickSide::Right:
            return PickSide::Left;
        case PickSide::None:
            break;
    }
    return PickSide::None;
}

/// A point of the homogeneous curve of a NURBS: (w x, w y, w).
struct Homogeneous {
    double x{0.0};
    double y{0.0};
    double w{1.0};
};

Homogeneous mix(const Homogeneous& a, const Homogeneous& b, double alpha) {
    return {((1.0 - alpha) * a.x) + (alpha * b.x), ((1.0 - alpha) * a.y) + (alpha * b.y),
            ((1.0 - alpha) * a.w) + (alpha * b.w)};
}

/// The direction of the tangent of `spline` at `u` (clamped into domain()),
/// only to read the side of a pick (docs/tappe/0.8.2/PT19-offset.md, point
/// 1): the derivative of the NURBS by de Boor's algorithm in homogeneous
/// coordinates, times a positive factor. At an inner knot Before uses the
/// last non-empty span ending there and After the first one beginning
/// there; at the start of the domain both use the first non-empty span, at
/// its end the last one. (0, 0) where the derivative vanishes.
/// Precondition: supported(spline).
Vec2 splineTangent(const Spline& spline, double u, KnotSide side) {
    const auto degree = static_cast<std::size_t>(spline.degree);
    const std::vector<double>& knots = spline.knots;
    const std::size_t count = spline.controlPoints.size();
    const std::array<double, 2> range = domain(spline);
    u = std::clamp(u, range[0], range[1]);
    // The span [knots[k], knots[k + 1]) of u, not empty.
    std::size_t span = degree;
    bool found = false;
    if (side == KnotSide::After) {
        for (std::size_t i = degree; i < count; ++i) {
            if (knots[i] < knots[i + 1] && (!found || knots[i] <= u)) {
                span = i;
                found = true;
            }
        }
    } else {
        for (std::size_t i = count; i-- > degree;) {
            if (knots[i] < knots[i + 1] && (!found || u <= knots[i + 1])) {
                span = i;
                found = true;
            }
        }
    }
    assert(found);
    std::vector<Homogeneous> points(degree + 1);
    for (std::size_t j = 0; j <= degree; ++j) {
        const std::size_t index = j + span - degree;
        const double weight = spline.weights.empty() ? 1.0 : spline.weights[index];
        const Vec2& point = spline.controlPoints[index];
        points[j] = Homogeneous{point.x * weight, point.y * weight, weight};
    }
    // The levels 1 to degree - 1 of de Boor's triangle: the last two points
    // are then the ends of the tangent of the homogeneous curve at u.
    for (std::size_t level = 1; level < degree; ++level) {
        for (std::size_t j = degree; j >= level; --j) {
            const double low = knots[j + span - degree];
            const double high = knots[j + 1 + span - level];
            points[j] = mix(points[j - 1], points[j], (u - low) / (high - low));
        }
    }
    const Homogeneous& first = points[degree - 1];
    const Homogeneous& second = points[degree];
    const Homogeneous at = mix(first, second, (u - knots[span]) / (knots[span + 1] - knots[span]));
    const Homogeneous derivative{second.x - first.x, second.y - first.y, second.w - first.w};
    // (w C)' = w' C + w C', so w^2 C' = w (w C)' - w' (w C): the same
    // direction as C', since w > 0.
    return {(at.w * derivative.x) - (derivative.w * at.x),
            (at.w * derivative.y) - (derivative.w * at.y)};
}

/// How many knots of the spline are exactly `u`.
std::size_t knotCopies(const Spline& spline, double u) {
    return static_cast<std::size_t>(std::ranges::count(spline.knots, u));
}

/// The side of `pick` on a spline solid-space accepts, from q, the point of
/// nearest() at parameter `u` (D13 and D17).
PickSide splineSide(const Spline& spline, double u, const Vec2& q, const Vec2& pick) {
    const Vec2 toPoint = pick - q;
    const std::array<double, 2> range = domain(spline);
    std::optional<std::pair<Vec2, Vec2>> corner;
    if (u > range[0] && u < range[1] &&
        knotCopies(spline, u) >= static_cast<std::size_t>(spline.degree)) {
        corner.emplace(splineTangent(spline, u, KnotSide::Before),
                       splineTangent(spline, u, KnotSide::After));
    } else if ((u <= range[0] || u >= range[1]) && isClosed(spline)) {
        // The seam of a closed spline: the curve arrives at its end and
        // leaves from its start.
        corner.emplace(splineTangent(spline, range[1], KnotSide::Before),
                       splineTangent(spline, range[0], KnotSide::After));
    }
    if (corner) {
        const auto& [arriving, leaving] = *corner;
        const bool sameWay = cross(arriving, leaving) == 0.0 && dot(arriving, leaving) > 0.0;
        if (!sameWay) {
            return cornerSide(arriving, leaving, toPoint);
        }
    }
    return sideOfSign(cross(splineTangent(spline, u, KnotSide::After), toPoint));
}

/// The side of `pick` on an ellipse, from q, the point of nearest() (D13):
/// the parameter t of q by robust::atan2 in the coordinates of the axes, as
/// nearestPosition() of intersections.hpp, and the tangent
/// -sin t * a + cos t * b.
PickSide ellipseSide(const Ellipse& ellipse, const Vec2& q, const Vec2& pick) {
    const Vec2 major = ellipse.majorAxis;
    const Vec2 minor = major.perpendicular() * ellipse.ratio;
    const Vec2 offset = q - ellipse.center;
    const double x = dot(offset, major) / dot(major, major);
    const double y = dot(offset, minor) / dot(minor, minor);
    const SinCos angle = sinCos(atan2(y, x));
    const Vec2 tangent = (-angle.sine * major) + (angle.cosine * minor);
    return sideOfSign(cross(tangent, pick - q));
}

/// The pieces of free_offset.hpp as entities: the first in `entity`, the
/// others in `more`. Each is a Spline with kSplinePlanar, and kSplineClosed
/// when it is closed (its first and last control points are the same).
OffsetResult piecesResult(const g::SplineOffset& offset, double z) {
    switch (offset.outcome) {
        case g::OffsetOutcome::done:
            break;
        case g::OffsetOutcome::vanished:
            return withOutcome(OffsetOutcome::Vanished);
        case g::OffsetOutcome::failed:
            return withOutcome(OffsetOutcome::Failed);
    }
    if (offset.pieces.empty()) {
        return withOutcome(OffsetOutcome::Failed);  // done has at least one piece
    }
    OffsetResult result = withOutcome(OffsetOutcome::Done);
    result.more.reserve(offset.pieces.size() - 1);
    for (const g::Spline& piece : offset.pieces) {
        const bool closed = !piece.controlPoints.empty() &&
                            piece.controlPoints.front().x == piece.controlPoints.back().x &&
                            piece.controlPoints.front().y == piece.controlPoints.back().y;
        Entity copy = bridge::splineFrom(piece, kSplinePlanar | (closed ? kSplineClosed : 0U), z);
        if (!result.entity) {
            result.entity = std::move(copy);
        } else {
            result.more.push_back(std::move(copy));
        }
    }
    return result;
}

double signedOf(PickSide side, double distance) {
    // free_offset.hpp of solid-space: a positive distance is on the left.
    return side == PickSide::Left ? distance : -distance;
}

/// With `distance` empty (Through) the distance is the one of nearest(), the
/// same call that gives the side (docs/tappe/0.8.2/PT19-offset.md, point 1).
OffsetResult offsetEllipseEntity(const Ellipse& ellipse, std::optional<double> distance,
                                 const Vec2& sidePoint) {
    const g::Ellipse curve = bridge::ellipseOf(ellipse);
    const auto found = g::nearest(curve, bridge::toPoint(sidePoint));
    if (!found.hasValue()) {
        return withOutcome(OffsetOutcome::Failed);
    }
    if (found.value().distance == 0.0) {
        return withOutcome(OffsetOutcome::NoSide);
    }
    const PickSide side = ellipseSide(ellipse, bridge::fromPoint(found.value().point), sidePoint);
    if (side == PickSide::None) {
        return withOutcome(OffsetOutcome::NoSide);
    }
    const double size = distance.value_or(found.value().distance);
    const auto offset = g::offsetCurve(curve, signedOf(side, size));
    if (!offset.hasValue()) {
        return withOutcome(OffsetOutcome::Failed);
    }
    return piecesResult(offset.value(), 0.0);
}

/// As offsetEllipseEntity, for a spline.
OffsetResult offsetSplineEntity(const Spline& spline, std::optional<double> distance,
                                const Vec2& sidePoint) {
    if (!acceptedBySolidSpace(spline)) {
        return withOutcome(OffsetOutcome::Failed);  // D12: solid-space is not asked
    }
    const g::Spline curve = bridge::splineOf(spline);
    const auto found = g::nearest(curve, bridge::toPoint(sidePoint));
    if (!found.hasValue()) {
        return withOutcome(OffsetOutcome::Failed);
    }
    const g::SplineNearest& nearest = found.value();
    if (nearest.distance == 0.0) {
        return withOutcome(OffsetOutcome::NoSide);
    }
    const PickSide side =
        splineSide(spline, nearest.position.parameter, bridge::fromPoint(nearest.point), sidePoint);
    if (side == PickSide::None) {
        return withOutcome(OffsetOutcome::NoSide);
    }
    const double size = distance.value_or(nearest.distance);
    const auto offset = g::offsetCurve(curve, signedOf(side, size));
    if (!offset.hasValue()) {
        return withOutcome(OffsetOutcome::Failed);
    }
    return piecesResult(offset.value(), spline.z);
}

}  // namespace

OffsetResult offsetEntity(const Entity& entity, double distance, const Vec2& sidePoint,
                          const ToleranceRule& rule) {
    assert(!std::holds_alternative<Text>(entity));
    assert(std::isfinite(distance) && distance > 0.0);
    if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        return offsetEllipseEntity(*ellipse, distance, sidePoint);
    }
    if (const auto* spline = std::get_if<Spline>(&entity)) {
        return offsetSplineEntity(*spline, distance, sidePoint);
    }
    const std::optional<Side> side = sideOf(entity, sidePoint);
    if (!side) {
        // No side for a curve that is not a text: a curve that is exactly a
        // point, a polyline without segments or with only such segments, or
        // data solid-space refuses (decision B5 of #464).
        return withOutcome(OffsetOutcome::Failed);
    }
    if (*side == Side::On) {
        return withOutcome(OffsetOutcome::NoSide);
    }
    // offset.hpp of solid-space: a positive distance is on the left.
    const double signedDistance = *side == Side::Left ? distance : -distance;
    if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        return offsetPolylineEntity(*polyline, signedDistance, rule);
    }
    return offsetCurveEntity(entity, signedDistance);
}

OffsetResult offsetThrough(const Entity& entity, const Vec2& sidePoint, const ToleranceRule& rule) {
    assert(!std::holds_alternative<Text>(entity));
    if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        return offsetEllipseEntity(*ellipse, std::nullopt, sidePoint);
    }
    if (const auto* spline = std::get_if<Spline>(&entity)) {
        return offsetSplineEntity(*spline, std::nullopt, sidePoint);
    }
    const double through = distance(entity, sidePoint);
    if (through == 0.0) {
        return withOutcome(OffsetOutcome::NoSide);
    }
    if (!(through > 0.0) || !std::isfinite(through)) {
        return withOutcome(OffsetOutcome::Failed);
    }
    return offsetEntity(entity, through, sidePoint, rule);
}

}  // namespace tg::core
