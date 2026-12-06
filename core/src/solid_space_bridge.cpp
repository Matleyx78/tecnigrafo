// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "solid_space_bridge.hpp"

#include "tg/core/math.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>

namespace tg::core::bridge {
namespace {

// Keep the exact axis endpoints from #422: the ill-conditioned grip case
// grip/degeneri depends on them. The adjustment stays within the kernel's
// declared point error.
std::optional<Vec2> axisEndpoint(const ArcGeometry& arc, double angle) {
    const double normalized = normalizeAngle(angle);
    if (normalized == 0.0) {
        return Vec2{arc.center.x + arc.radius, arc.center.y};
    }
    if (normalized == kPi / 2.0) {
        return Vec2{arc.center.x, arc.center.y + arc.radius};
    }
    if (normalized == kPi) {
        return Vec2{arc.center.x - arc.radius, arc.center.y};
    }
    if (normalized == 3.0 * kPi / 2.0) {
        return Vec2{arc.center.x, arc.center.y - arc.radius};
    }
    return std::nullopt;
}

g::Location kernelLocationOf(Location location) {
    switch (location) {
        case Location::BeforeStart:
            return g::Location::beforeStart;
        case Location::AtStart:
            return g::Location::atStart;
        case Location::Inside:
            return g::Location::inside;
        case Location::AtEnd:
            return g::Location::atEnd;
        case Location::AfterEnd:
            return g::Location::afterEnd;
    }
    return g::Location::inside;
}

}  // namespace

std::optional<g::AnyCurve> anyCurveOf(const Entity& entity) {
    if (std::optional<g::Curve> curve = curveOf(entity)) {
        return std::visit([](const auto& kind) { return g::AnyCurve{kind}; }, *curve);
    }
    if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        return g::AnyCurve{ellipseOf(*ellipse)};
    }
    if (const auto* spline = std::get_if<Spline>(&entity)) {
        return g::AnyCurve{splineOf(*spline)};
    }
    return std::nullopt;
}

std::vector<g::AnyCurve> anyPiecesOf(const Polyline& polyline) {
    std::vector<g::AnyCurve> curves;
    const std::vector<g::PolylineSegment> pieces = piecesOf(polyline);
    curves.reserve(pieces.size());
    for (const g::PolylineSegment& piece : pieces) {
        curves.emplace_back(piece);
    }
    return curves;
}

g::Point2 toPoint(const Vec2& point) {
    return g::Point2{point.x, point.y};
}

Vec2 fromPoint(const g::Point2& point) {
    return Vec2{point.x, point.y};
}

g::Polyline closedPolylineOf(const Polyline& polyline) {
    const Polyline closed{{polyline.vertices().begin(), polyline.vertices().end()}, true};
    g::Polyline curve;
    curve.closed = true;
    curve.vertices.reserve(closed.vertexCount());
    for (std::size_t i = 0; i < closed.vertexCount(); ++i) {
        const bool arc = i < closed.segmentCount() && closed.segment(i).isArc();
        curve.vertices.push_back(g::PolylineVertex{toPoint(closed.vertices()[i].position),
                                                   arc ? closed.vertices()[i].bulge : 0.0});
    }
    return curve;
}

std::optional<g::Curve> curveOf(const Entity& entity) {
    if (const auto* line = std::get_if<Line>(&entity)) {
        return g::Curve{g::Segment{toPoint(line->start), toPoint(line->end)}};
    }
    if (const auto* circle = std::get_if<Circle>(&entity)) {
        return g::Curve{g::Circle{toPoint(circle->center), circle->radius}};
    }
    if (const auto* arc = std::get_if<Arc>(&entity)) {
        double sweep = arc->endAngle - arc->startAngle;
        if (!(sweep > 0.0)) {
            sweep += g::kFullTurn;
        }
        return g::Curve{g::Arc{toPoint(arc->center), arc->radius, arc->startAngle, sweep}};
    }
    return std::nullopt;
}

g::Ellipse ellipseOf(const Ellipse& ellipse) {
    return g::Ellipse{toPoint(ellipse.center), toPoint(ellipse.majorAxis), ellipse.ratio,
                      ellipse.startParameter, ellipse.endParameter};
}

std::pair<Vec2, Vec2> arcEndpoints(const Arc& arc) {
    const auto geometry = arc.geometry();
    const auto curve = curveOf(arc);
    assert(curve.has_value());  // An Arc always has a kernel curve.
    const auto ends = g::endpoints(*curve);
    Vec2 start = ends.hasValue() ? fromPoint(ends.value().start) : startPoint(geometry);
    Vec2 end = ends.hasValue() ? fromPoint(ends.value().end) : endPoint(geometry);
    start = axisEndpoint(geometry, geometry.startAngle).value_or(start);
    end = axisEndpoint(geometry, geometry.startAngle + geometry.sweep).value_or(end);
    return {start, end};
}

Location locationOf(g::Location location) {
    switch (location) {
        case g::Location::beforeStart:
            return Location::BeforeStart;
        case g::Location::atStart:
            return Location::AtStart;
        case g::Location::inside:
            return Location::Inside;
        case g::Location::atEnd:
            return Location::AtEnd;
        case g::Location::afterEnd:
            return Location::AfterEnd;
    }
    return Location::Inside;
}

g::PolylineSegment pieceOf(const PolylineSegment& segment) {
    return g::PolylineSegment{toPoint(segment.start), toPoint(segment.end),
                              segment.isArc() ? segment.bulge : 0.0};
}

std::vector<g::PolylineSegment> piecesOf(const Polyline& polyline) {
    g::Polyline curve;
    curve.closed = polyline.isClosed();
    curve.vertices.reserve(polyline.vertexCount());
    for (const PolylineVertex& vertex : polyline.vertices()) {
        curve.vertices.push_back(g::PolylineVertex{toPoint(vertex.position), vertex.bulge});
    }
    std::vector<g::PolylineSegment> pieces = g::pieces(curve);
    assert(pieces.size() == polyline.segmentCount());
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        if (!polyline.segment(i).isArc()) {
            pieces[i].bulge = 0.0;
        }
    }
    return pieces;
}

solid_space::robust::TolerancePolicy policyOf(const ToleranceRule& rule) {
    auto policy = solid_space::robust::TolerancePolicy::forUnit(unitInMeters(rule.units()));
    // forUnit gives a value for each of the 25 units of INSUNITS
    // (docs/tappe/0.7/P14-intersezioni.md): a diagnosis here is a bug.
    assert(policy.hasValue());
    return std::move(policy).value();
}

CurvePosition positionOf(const g::AnyPosition& position, const g::AnyCurve& curve,
                         std::size_t segment) {
    CurvePosition result{segment, locationOf(position.location), 0.0};
    if (std::holds_alternative<g::Ellipse>(curve) || std::holds_alternative<g::Spline>(curve)) {
        result.parameter = position.parameter;
    } else {
        result.station = position.parameter;
    }
    return result;
}

CurvePosition positionOf(const g::SplinePosition& position) {
    CurvePosition result{0, locationOf(position.location), 0.0};
    result.parameter = position.parameter;
    return result;
}

Spline splineFrom(const g::Spline& spline, std::uint32_t flags, double z) {
    Spline result;
    result.degree = spline.degree;
    result.flags = spline.weights.empty() ? (flags & ~kSplineRational) : (flags | kSplineRational);
    result.knots = spline.knots;
    result.controlPoints.reserve(spline.controlPoints.size());
    for (const g::Point2& point : spline.controlPoints) {
        result.controlPoints.push_back(fromPoint(point));
    }
    result.weights = spline.weights;
    result.knotTolerance = 1e-9;
    result.controlTolerance = 1e-10;
    result.z = z;
    return result;
}

g::Spline splineOf(const Spline& spline) {
    g::Spline result;
    result.degree = spline.degree;
    result.knots = spline.knots;
    result.controlPoints.reserve(spline.controlPoints.size());
    for (const Vec2& point : spline.controlPoints) {
        result.controlPoints.push_back(toPoint(point));
    }
    result.weights = spline.weights;
    return result;
}

g::FitData fitDataOf(const FitInput& fit) {
    g::FitData result;
    result.points.reserve(fit.points.size());
    for (const Vec2& point : fit.points) {
        result.points.push_back(toPoint(point));
    }
    if (fit.knots == KnotMethod::SquareRoot) {
        result.knots = g::KnotParameterization::squareRoot;
    } else if (fit.knots == KnotMethod::Uniform) {
        result.knots = g::KnotParameterization::uniform;
    } else {
        result.knots = g::KnotParameterization::chord;
    }
    if (fit.startTangent) {
        result.startTangent = toPoint(*fit.startTangent);
    }
    if (fit.endTangent) {
        result.endTangent = toPoint(*fit.endTangent);
    }
    result.closed = fit.closed;
    result.tolerance = fit.tolerance;
    return result;
}

g::SplinePosition splinePositionOf(const CurvePosition& position) {
    return g::SplinePosition{kernelLocationOf(position.location), position.parameter};
}

}  // namespace tg::core::bridge
