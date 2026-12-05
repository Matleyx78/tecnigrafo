// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/lengthen.hpp"

#include "tg/core/circle.hpp"
#include "tg/core/math.hpp"

#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace tg::core {
namespace {

constexpr auto kZeroLength = "Results in zero length geometry.";
constexpr auto kInvalidAngle = "Invalid angle.";
constexpr auto kAngleOnLine = "Cannot LENGTHEN this object by angle.";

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
    return {};
}

}  // namespace tg::core
