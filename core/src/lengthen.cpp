// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/lengthen.hpp"

#include "solid_space/geom2d/arc_length.hpp"
#include "solid_space_bridge.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/math.hpp"
#include "tg/core/spline.hpp"

#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace tg::core {
namespace {

constexpr auto kZeroLength = "Results in zero length geometry.";
constexpr auto kInvalidAngle = "Invalid angle.";
constexpr auto kAngleOnLine = "Cannot LENGTHEN this object by angle.";
constexpr auto kCannotLengthen = "Cannot LENGTHEN this object.";

double requestedLength(double current, const LengthenChange& change) {
    switch (change.kind) {
        case LengthenKind::Delta:
            return current + change.value;
        case LengthenKind::Percent:
            return current * change.value / 100.0;
        case LengthenKind::Total:
            return change.value;
        case LengthenKind::DeltaAngle:
        case LengthenKind::TotalAngle:
            return current;
    }
    return current;
}

double requestedSweep(double current, double radius, const LengthenChange& change) {
    switch (change.kind) {
        case LengthenKind::Delta:
            return current + change.value / radius;
        case LengthenKind::DeltaAngle:
            return current + change.value;
        case LengthenKind::Percent:
            return current * change.value / 100.0;
        case LengthenKind::Total:
            return change.value / radius;
        case LengthenKind::TotalAngle:
            return change.value;
    }
    return current;
}

LengthenResult refused(const char* message) {
    return {.outcome = LengthenOutcome::Refused, .entity = std::nullopt, .message = message};
}

LengthenResult finish(Entity entity, const ToleranceRule& rule) {
    if (isDegenerate(entity, rule)) {
        return refused(kZeroLength);
    }
    return {.outcome = LengthenOutcome::Done, .entity = std::move(entity), .message = {}};
}

LengthenResult lengthenLine(const Line& line, EntityEnd end, const LengthenChange& change,
                            const ToleranceRule& rule) {
    if (change.kind == LengthenKind::DeltaAngle || change.kind == LengthenKind::TotalAngle) {
        return refused(kAngleOnLine);
    }
    const double oldLength = line.length();
    const double newLength = requestedLength(oldLength, change);
    if (!(newLength > 0.0) || !(oldLength > 0.0)) {
        return refused(kZeroLength);
    }
    const Vec2 direction = (line.end - line.start) * (1.0 / oldLength);
    Line changed = line;
    if (end == EntityEnd::End) {
        changed.end = line.start + direction * newLength;
    } else {
        changed.start = line.end - direction * newLength;
    }
    return finish(changed, rule);
}

LengthenResult lengthenArc(const Arc& arc, EntityEnd end, const LengthenChange& change,
                           const ToleranceRule& rule) {
    const double sweep = arc.geometry().sweep;
    const double newSweep = requestedSweep(sweep, arc.radius, change);
    if (!(newSweep > 0.0)) {
        return refused(kZeroLength);
    }
    if (newSweep >= kTwoPi || kTwoPi - newSweep < kCardinalSnap) {
        return refused(kInvalidAngle);
    }
    Arc changed = arc;
    if (end == EntityEnd::End) {
        changed.endAngle = normalizeAngle(arc.startAngle + newSweep);
    } else {
        changed.startAngle = normalizeAngle(arc.endAngle - newSweep);
    }
    return finish(changed, rule);
}

Polyline copiedWithVertices(const Polyline& source, std::vector<PolylineVertex> vertices) {
    Polyline result{std::move(vertices), source.isClosed()};
    result.setConstantWidth(source.constantWidth());
    result.setContinuousLinetype(source.continuousLinetype());
    return result;
}

LengthenResult lengthenPolyline(const Polyline& polyline, EntityEnd end,
                                const LengthenChange& change, const ToleranceRule& rule) {
    if (polyline.isClosed() || polyline.segmentCount() == 0) {
        return {};
    }
    const std::size_t segmentIndex = end == EntityEnd::Start ? 0 : polyline.segmentCount() - 1;
    const PolylineSegment segment = polyline.segment(segmentIndex);
    const double segmentLength = segment.length();
    const double otherLength = polyline.length() - segmentLength;
    double newLength = segmentLength;
    if (change.kind == LengthenKind::Delta) {
        newLength += change.value;
    } else if (change.kind == LengthenKind::Percent) {
        newLength = polyline.length() * change.value / 100.0 - otherLength;
    } else if (change.kind == LengthenKind::Total) {
        newLength = change.value - otherLength;
    }

    std::vector<PolylineVertex> vertices{polyline.vertices().begin(), polyline.vertices().end()};
    if (!segment.isArc()) {
        if (change.kind == LengthenKind::DeltaAngle || change.kind == LengthenKind::TotalAngle) {
            return refused(kAngleOnLine);
        }
        if (!(newLength > 0.0) || !(segmentLength > 0.0)) {
            return refused(kZeroLength);
        }
        const Vec2 direction = (segment.end - segment.start) * (1.0 / segmentLength);
        if (end == EntityEnd::End) {
            vertices.back().position = segment.start + direction * newLength;
        } else {
            vertices.front().position = segment.end - direction * newLength;
        }
    } else {
        const ArcGeometry geometry = arcFromBulge(segment.start, segment.end, segment.bulge);
        const double signedSweep = 4.0 * atan(segment.bulge);
        const double sweep = std::abs(signedSweep);
        const double newSweep =
            change.kind == LengthenKind::DeltaAngle || change.kind == LengthenKind::TotalAngle
                ? requestedSweep(sweep, geometry.radius, change)
                : newLength / geometry.radius;
        if (!(newSweep > 0.0)) {
            return refused(kZeroLength);
        }
        if (newSweep >= kTwoPi || kTwoPi - newSweep < kCardinalSnap) {
            return refused(kInvalidAngle);
        }
        const double sign = std::copysign(1.0, signedSweep);
        const double startAngle =
            atan2(segment.start.y - geometry.center.y, segment.start.x - geometry.center.x);
        const double endAngle =
            atan2(segment.end.y - geometry.center.y, segment.end.x - geometry.center.x);
        if (end == EntityEnd::End) {
            const SinCos direction = sinCos(startAngle + sign * newSweep);
            vertices.back().position =
                geometry.center + Vec2{direction.cosine, direction.sine} * geometry.radius;
        } else {
            const SinCos direction = sinCos(endAngle - sign * newSweep);
            vertices.front().position =
                geometry.center + Vec2{direction.cosine, direction.sine} * geometry.radius;
        }
        vertices[segmentIndex].bulge = sign * tan(newSweep / 4.0);
    }
    return finish(copiedWithVertices(polyline, std::move(vertices)), rule);
}

LengthenResult lengthenEllipse(const Ellipse& ellipse, EntityEnd end, const LengthenChange& change,
                               const ToleranceRule& rule) {
    if (parameterSpan(ellipse) == kTwoPi) {
        return {};
    }
    const bool angle =
        change.kind == LengthenKind::DeltaAngle || change.kind == LengthenKind::TotalAngle;
    if (angle) {
        const double span = parameterSpan(ellipse);
        const double newSpan =
            change.kind == LengthenKind::DeltaAngle ? span + change.value : change.value;
        if (!(newSpan > 0.0)) {
            return refused(kZeroLength);
        }
        if (newSpan >= kTwoPi) {
            return refused(kInvalidAngle);
        }
        Ellipse changed = ellipse;
        if (end == EntityEnd::End) {
            changed.endParameter = ellipse.startParameter + newSpan;
        } else {
            changed.startParameter = ellipse.endParameter - newSpan;
        }
        return finish(changed, rule);
    }

    const bridge::g::Ellipse curve = bridge::ellipseOf(ellipse);
    const auto measured = bridge::g::length(curve);
    if (!measured.hasValue()) {
        return {};
    }
    const double newLength = requestedLength(measured.value(), change);
    if (!(newLength > 0.0)) {
        return refused(kZeroLength);
    }
    Ellipse whole = ellipse;
    whole.startParameter = 0.0;
    whole.endParameter = kTwoPi;
    const auto circumference = bridge::g::length(bridge::ellipseOf(whole));
    if (!circumference.hasValue()) {
        return {};
    }
    if (newLength > circumference.value()) {
        return {.outcome = LengthenOutcome::Done, .entity = ellipse, .message = {}};
    }
    const auto station = bridge::g::pointAtDistance(
        curve,
        end == EntityEnd::End ? bridge::g::MeasuredFrom::start : bridge::g::MeasuredFrom::end,
        newLength);
    if (!station.hasValue()) {
        return {};
    }
    Ellipse changed = ellipse;
    if (end == EntityEnd::End) {
        changed.endParameter = station.value().parameter;
        if (changed.endParameter <= changed.startParameter) {
            changed.endParameter += kTwoPi;
        }
    } else {
        changed.startParameter = station.value().parameter;
        if (changed.startParameter >= changed.endParameter) {
            changed.startParameter -= kTwoPi;
        }
    }
    return finish(changed, rule);
}

LengthenResult lengthenSpline(const Spline& spline, EntityEnd end, const LengthenChange& change,
                              const ToleranceRule& rule) {
    if (!acceptedBySolidSpace(spline) || isClosed(spline)) {
        return {};
    }
    const auto curve = bridge::splineOf(spline);
    const auto measured = bridge::g::length(curve);
    if (!measured.hasValue()) {
        return {};
    }
    const double newLength = requestedLength(measured.value(), change);
    if (!(newLength > 0.0)) {
        return refused(kZeroLength);
    }
    if (change.kind != LengthenKind::Total || newLength > measured.value()) {
        return refused(kCannotLengthen);
    }
    if (newLength == measured.value()) {
        return {.outcome = LengthenOutcome::Done, .entity = spline, .message = {}};
    }
    const auto station = bridge::g::pointAtDistance(
        curve,
        end == EntityEnd::End ? bridge::g::MeasuredFrom::start : bridge::g::MeasuredFrom::end,
        newLength);
    if (!station.hasValue()) {
        return {};
    }
    const CurvePoint cut{bridge::fromPoint(station.value().point),
                         bridge::positionOf(station.value().position)};
    const PartResult part =
        end == EntityEnd::End
            ? partOf(spline, std::nullopt, cut, PartCourse::Direct, FitDataDrop::Edit)
            : partOf(spline, cut, std::nullopt, PartCourse::Direct, FitDataDrop::Edit);
    if (part.outcome != PartOutcome::Done || !part.entity) {
        return {};
    }
    return finish(*part.entity, rule);
}

}  // namespace

std::optional<double> lengthOf(const Entity& entity) {
    if (const auto* line = std::get_if<Line>(&entity)) {
        return line->length();
    }
    if (const auto* arc = std::get_if<Arc>(&entity)) {
        return arc->length();
    }
    if (const auto* circle = std::get_if<Circle>(&entity)) {
        return kTwoPi * circle->radius;
    }
    if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        return polyline->length();
    }
    if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        const auto value = bridge::g::length(bridge::ellipseOf(*ellipse));
        return value.hasValue() ? std::optional{value.value()} : std::nullopt;
    }
    if (const auto* spline = std::get_if<Spline>(&entity)) {
        if (!acceptedBySolidSpace(*spline)) {
            return std::nullopt;
        }
        const auto value = bridge::g::length(bridge::splineOf(*spline));
        return value.hasValue() ? std::optional{value.value()} : std::nullopt;
    }
    return std::nullopt;
}

std::optional<double> includedAngleOf(const Entity& entity) {
    if (const auto* arc = std::get_if<Arc>(&entity)) {
        return arc->geometry().sweep;
    }
    return std::nullopt;
}

LengthenResult lengthened(const Entity& entity, EntityEnd end, const LengthenChange& change,
                          const ToleranceRule& rule) {
    if (const auto* line = std::get_if<Line>(&entity)) {
        return lengthenLine(*line, end, change, rule);
    }
    if (const auto* arc = std::get_if<Arc>(&entity)) {
        return lengthenArc(*arc, end, change, rule);
    }
    if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        return lengthenPolyline(*polyline, end, change, rule);
    }
    if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        return lengthenEllipse(*ellipse, end, change, rule);
    }
    if (const auto* spline = std::get_if<Spline>(&entity)) {
        return lengthenSpline(*spline, end, change, rule);
    }
    return {};
}

}  // namespace tg::core
