// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/break.hpp"

#include "tg/core/arc.hpp"
#include "tg/core/arc_geometry.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/curve_parts.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/intersections.hpp"
#include "tg/core/line.hpp"
#include "tg/core/math.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/proximity.hpp"
#include "tg/core/spline.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <variant>

namespace tg::core {
namespace {

Vec2 projectedPoint(const Entity& entity, const Vec2& point, const CurvePosition& position) {
    if (const auto* line = std::get_if<Line>(&entity)) {
        return closestPoint(PolylineSegment{line->start, line->end}, point);
    }
    if (const auto* arc = std::get_if<Arc>(&entity)) {
        return closestPoint(arc->geometry(), point);
    }
    if (const auto* circle = std::get_if<Circle>(&entity)) {
        return closestPoint(circle->geometry(), point);
    }
    if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        return closestPoint(polyline->segment(position.segment), point);
    }
    if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        return pointAt(*ellipse, position.parameter);
    }
    return pointAt(std::get<Spline>(entity), position.parameter);
}

std::optional<CurvePoint> place(const Entity& entity, const Vec2& point) {
    const auto found = nearestPosition(entity, point);
    if (!found) {
        return std::nullopt;
    }
    CurvePosition position = *found;
    const Vec2 projected = projectedPoint(entity, point, position);
    if (const auto* polyline = std::get_if<Polyline>(&entity);
        polyline != nullptr && position.location == Location::AtEnd &&
        (position.segment + 1 < polyline->segmentCount() || polyline->isClosed())) {
        position.segment = (position.segment + 1) % polyline->segmentCount();
        position.location = Location::AtStart;
        position.station = 0.0;
    }
    return CurvePoint{projected, position};
}

bool before(const CurvePosition& a, const CurvePosition& b) {
    if (a.segment != b.segment) {
        return a.segment < b.segment;
    }
    return a.station != b.station ? a.station < b.station : a.parameter < b.parameter;
}

bool beforeOnEllipseArc(const Ellipse& ellipse, const CurvePosition& a, const CurvePosition& b) {
    return normalizeAngle(a.parameter - ellipse.startParameter) <
           normalizeAngle(b.parameter - ellipse.startParameter);
}

bool samePlace(const CurvePosition& a, const CurvePosition& b) {
    return a.segment == b.segment && a.station == b.station && a.parameter == b.parameter;
}

bool sameSplinePlace(const Spline& spline, const CurvePosition& a, const CurvePosition& b) {
    if (samePlace(a, b)) {
        return true;
    }
    const auto limits = domain(spline);
    return isClosed(spline) && ((a.parameter == limits[0] && b.parameter == limits[1]) ||
                                (a.parameter == limits[1] && b.parameter == limits[0]));
}

bool addPart(BreakResult& result, PartResult part, const ToleranceRule& rule) {
    if (part.outcome == PartOutcome::NotRepresentable) {
        result = {BreakOutcome::Refused, {}, "Cannot break this object."};
        return false;
    }
    if (part.entity && !isDegenerate(*part.entity, rule)) {
        result.pieces.push_back(std::move(*part.entity));
    }
    return true;
}

double orientedArea(const Polyline& polyline) {
    double twiceArea = 0.0;
    for (std::size_t i = 0; i < polyline.segmentCount(); ++i) {
        const PolylineSegment segment = polyline.segment(i);
        twiceArea += segment.start.x * segment.end.y - segment.end.x * segment.start.y;
        if (segment.isArc() && segment.start != segment.end) {
            const ArcGeometry arc = arcFromBulge(segment.start, segment.end, segment.bulge);
            const double theta = 4.0 * std::atan(segment.bulge);
            twiceArea += arc.radius * arc.radius * (theta - std::sin(theta));
        }
    }
    return twiceArea / 2.0;
}

BreakResult breakOpen(const Entity& entity, CurvePoint first, CurvePoint second,
                      const ToleranceRule& rule, bool orderByPosition = true) {
    if (orderByPosition && before(second.position, first.position)) {
        std::swap(first, second);
    }
    BreakResult result{BreakOutcome::Done, {}, {}};
    if (!addPart(result, partOf(entity, std::nullopt, first, PartCourse::Direct), rule)) {
        return result;
    }
    if (!addPart(result, partOf(entity, second, std::nullopt, PartCourse::Direct), rule)) {
        return result;
    }
    return result;
}

}  // namespace

BreakResult breakEntity(const Entity& entity, const Vec2& first, const Vec2& second,
                        const ToleranceRule& rule) {
    if (!std::holds_alternative<Line>(entity) && !std::holds_alternative<Arc>(entity) &&
        !std::holds_alternative<Circle>(entity) && !std::holds_alternative<Polyline>(entity) &&
        !std::holds_alternative<Ellipse>(entity) && !std::holds_alternative<Spline>(entity)) {
        return {};
    }
    if (const auto* polyline = std::get_if<Polyline>(&entity);
        polyline != nullptr && polyline->segmentCount() == 0) {
        return {};
    }

    const auto firstFound = place(entity, first);
    const auto secondFound = first == second ? firstFound : place(entity, second);
    if (!firstFound || !secondFound) {
        return {};
    }
    CurvePoint firstPlace = *firstFound;
    CurvePoint secondPlace = *secondFound;

    if (const auto* ellipse = std::get_if<Ellipse>(&entity);
        ellipse != nullptr && parameterSpan(*ellipse) == kTwoPi) {
        if (samePlace(firstPlace.position, secondPlace.position)) {
            return {BreakOutcome::Refused,
                    {},
                    "Cannot break a closed, periodic curve at only one point."};
        }
        const bool firstBefore = before(firstPlace.position, secondPlace.position);
        BreakResult result{BreakOutcome::Done, {}, {}};
        addPart(result,
                partOf(entity, secondPlace, firstPlace,
                       firstBefore ? PartCourse::AcrossStart : PartCourse::Direct),
                rule);
        return result;
    }

    if (const auto* spline = std::get_if<Spline>(&entity); spline != nullptr && isClosed(*spline)) {
        if (sameSplinePlace(*spline, firstPlace.position, secondPlace.position)) {
            return {BreakOutcome::Refused,
                    {},
                    "Cannot break a closed, periodic curve at only one point."};
        }
        const bool firstBefore = before(firstPlace.position, secondPlace.position);
        BreakResult result{BreakOutcome::Done, {}, {}};
        addPart(
            result,
            partOf(entity, secondPlace, firstPlace,
                   firstBefore ? PartCourse::AcrossStart : PartCourse::Direct, FitDataDrop::Edit),
            rule);
        return result;
    }

    if (std::holds_alternative<Circle>(entity)) {
        if (samePlace(firstPlace.position, secondPlace.position)) {
            return {BreakOutcome::Refused, {}, "Arc cannot be full 360 degrees"};
        }
        const bool firstBefore = before(firstPlace.position, secondPlace.position);
        BreakResult result{BreakOutcome::Done, {}, {}};
        addPart(result,
                partOf(entity, secondPlace, firstPlace,
                       firstBefore ? PartCourse::AcrossStart : PartCourse::Direct),
                rule);
        return result;
    }

    if (const auto* polyline = std::get_if<Polyline>(&entity);
        polyline != nullptr && polyline->isClosed()) {
        if (samePlace(firstPlace.position, secondPlace.position)) {
            return {BreakOutcome::Refused,
                    {},
                    "Cannot break a closed, periodic curve at only one point."};
        }
        const bool counterClockwise = orientedArea(*polyline) >= 0.0;
        CurvePoint from = counterClockwise ? secondPlace : firstPlace;
        CurvePoint to = counterClockwise ? firstPlace : secondPlace;
        const bool fromBefore = before(from.position, to.position);
        BreakResult result{BreakOutcome::Done, {}, {}};
        addPart(result,
                partOf(entity, from, to, fromBefore ? PartCourse::Direct : PartCourse::AcrossStart),
                rule);
        return result;
    }

    if (std::holds_alternative<Spline>(entity)) {
        if (before(secondPlace.position, firstPlace.position)) {
            std::swap(firstPlace, secondPlace);
        }
        BreakResult result{BreakOutcome::Done, {}, {}};
        if (!addPart(
                result,
                partOf(entity, std::nullopt, firstPlace, PartCourse::Direct, FitDataDrop::Edit),
                rule)) {
            return result;
        }
        addPart(result,
                partOf(entity, secondPlace, std::nullopt, PartCourse::Direct, FitDataDrop::Edit),
                rule);
        return result;
    }
    if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        if (beforeOnEllipseArc(*ellipse, secondPlace.position, firstPlace.position)) {
            std::swap(firstPlace, secondPlace);
        }
        return breakOpen(entity, firstPlace, secondPlace, rule, false);
    }
    return breakOpen(entity, firstPlace, secondPlace, rule);
}

}  // namespace tg::core
