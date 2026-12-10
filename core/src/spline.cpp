// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/spline.hpp"

#include "solid_space/geom2d/any_tangency.hpp"
#include "solid_space/geom2d/arc_length.hpp"
#include "solid_space_bridge.hpp"
#include "tg/core/curve_parts.hpp"
#include "tg/core/document.hpp"
#include "tg/core/effective_properties.hpp"
#include "tg/core/generated.hpp"
#include "tg/core/grips.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/math.hpp"
#include "tg/core/similarity.hpp"
#include "tg/core/snap_points.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/core/splinedit.hpp"
#include "tg/core/text_affine.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

// The SPLINE in the model (docs/adr/0059, points 1-4;
// docs/tappe/0.8.2/PT6-spline-core.md). Selection and snap ask solid-space
// (docs/tappe/0.8.2/PT13-selezione-snap.md); a spline it refuses is chosen
// only with a window, by the box of its control points (decision D12).
namespace tg::core {
namespace {

namespace g = bridge::g;

/// The degrees of docs/adr/0059, point 1, those of AutoCAD.
constexpr int kMinDegree = 1;
constexpr int kMaxDegree = 10;
/// The points of one step of de Boor's algorithm: degree + 1 at most.
constexpr std::size_t kMaxSpanPoints = kMaxDegree + 1;
/// No control point: a point of de Boor's algorithm that was combined.
constexpr std::size_t kCombined = std::numeric_limits<std::size_t>::max();

/// The bits of group 70 that say how the fit data were made
/// (docs/adr/0059, point 4): they go with the fit points.
constexpr std::uint32_t kFitDataFlags =
    kSplineFitMethod | kSplineKnotsChord | kSplineKnotsSquareRoot | kSplineKnotsUniform;

/// Bit 256 of group 70, which AutoCAD sets when a command edits a spline
/// made from fit points and keeps kSplineFitMethod (docs/adr/0059, point 4).
constexpr std::uint32_t kFitDataEdited = 256;

bool isFinite(const Vec2& point) {
    return std::isfinite(point.x) && std::isfinite(point.y);
}

bool isFinite(const std::optional<Vec2>& point) {
    return !point || isFinite(*point);
}

bool allFinite(const std::vector<Vec2>& points) {
    return std::ranges::all_of(points, [](const Vec2& point) { return isFinite(point); });
}

void insertKnot(std::vector<Vec2>& points, std::vector<double>& knots, int degree, double knot) {
    const auto p = static_cast<std::size_t>(degree);
    const std::size_t oldCount = points.size();
    const auto upper = std::upper_bound(knots.begin(), knots.end(), knot);
    const auto span = static_cast<std::size_t>(std::distance(knots.begin(), upper) - 1);
    const auto multiplicity =
        static_cast<std::size_t>(std::count(knots.begin(), knots.end(), knot));
    std::vector<Vec2> result(oldCount + 1);
    for (std::size_t i = 0; i <= span - p; ++i) {
        result.at(i) = points.at(i);
    }
    for (std::size_t i = span - multiplicity; i < oldCount; ++i) {
        result.at(i + 1) = points.at(i);
    }
    for (std::size_t i = span - p + 1; i <= span - multiplicity; ++i) {
        const double alpha = (knot - knots.at(i)) / (knots.at(i + p) - knots.at(i));
        result.at(i) = (points.at(i - 1) * (1.0 - alpha)) + (points.at(i) * alpha);
    }
    points = std::move(result);
    knots.insert(knots.begin() + static_cast<std::ptrdiff_t>(span + 1), knot);
}

/// The knots of docs/adr/0059, point 1: as many as the control points plus
/// the degree plus 1, finite, non-decreasing, with a non-empty domain.
bool validKnots(const Spline& spline) {
    const auto degree = static_cast<std::size_t>(spline.degree);
    const std::size_t count = spline.controlPoints.size();
    const std::vector<double>& knots = spline.knots;
    if (knots.size() != count + degree + 1) {
        return false;
    }
    if (!std::ranges::all_of(knots, [](double knot) { return std::isfinite(knot); })) {
        return false;
    }
    return std::ranges::is_sorted(knots) && knots.at(degree) < knots.at(count);
}

bool validWeights(const Spline& spline) {
    if (spline.weights.empty()) {
        return true;
    }
    return spline.weights.size() == spline.controlPoints.size() &&
           std::ranges::all_of(spline.weights,
                               [](double weight) { return std::isfinite(weight) && weight > 0.0; });
}

/// The index k of the knot span [knots[k], knots[k + 1]], non-empty, from
/// which de Boor's algorithm evaluates `u` (already in the domain), with k
/// from degree to controlPoints.size() - 1.
std::size_t spanOf(const Spline& spline, double u, KnotSide side) {
    const auto degree = static_cast<std::ptrdiff_t>(spline.degree);
    const auto count = static_cast<std::ptrdiff_t>(spline.controlPoints.size());
    const auto first = spline.knots.begin();
    const std::array<double, 2> range = domain(spline);
    std::ptrdiff_t span = 0;
    if (side == KnotSide::After) {
        // The last span beginning at or before u; at the end of the domain
        // the last non-empty one, which ends there.
        const auto end = u < range.at(1) ? std::upper_bound(first + degree, first + count, u)
                                         : std::lower_bound(first + degree, first + count, u);
        span = std::distance(first, end) - 1;
    } else {
        // The first span ending at or after u; at the start of the domain the
        // first non-empty one, which begins there.
        const auto end = u > range.at(0)
                             ? std::lower_bound(first + degree + 1, first + count + 1, u)
                             : std::upper_bound(first + degree + 1, first + count + 1, u);
        span = std::distance(first, end) - 1;
    }
    assert(span >= degree && span < count);
    return static_cast<std::size_t>(span);
}

/// `direction` through the linear part of `m`, a unit vector again; one the
/// map leaves unchanged stays bit for bit, one of length 0 stays (0, 0).
std::optional<Vec2> mappedDirection(const std::optional<Vec2>& direction, const Transform2D& m) {
    if (!direction) {
        return std::nullopt;
    }
    const Vec2 mapped = m.applyToVector(*direction);
    if (mapped == *direction) {
        return direction;
    }
    const double length = hypot(mapped.x, mapped.y);
    if (!(length > 0.0)) {
        return mapped;
    }
    return Vec2{mapped.x / length, mapped.y / length};
}

/// The spline under the similarity `m` of scale `scale`: fit data kept
/// (docs/adr/0059, point 4; decision D4).
Spline similarImage(const Spline& spline, const Transform2D& m, double scale) {
    Spline result = spline;
    for (Vec2& point : result.controlPoints) {
        point = m.apply(point);
    }
    for (Vec2& point : result.fitPoints) {
        point = m.apply(point);
    }
    result.startTangent = mappedDirection(spline.startTangent, m);
    result.endTangent = mappedDirection(spline.endTangent, m);
    if (!spline.fitPoints.empty() && (spline.flags & kSplineKnotsChord) != 0) {
        // AutoCAD rebuilds Chord knots from the distances between the fit
        // points when it reads the file: they grow with the scale.
        for (double& knot : result.knots) {
            knot *= scale;
        }
    }
    return result;
}

/// The box of the control points, which holds the curve because the
/// weights are positive: the box of a spline solid-space refuses (D12).
BBox controlBox(const Spline& spline) {
    BBox box;
    for (const Vec2& point : spline.controlPoints) {
        box.expand(point);
    }
    return box;
}

/// nearest() of solid-space, or std::nullopt for a spline it refuses (D12)
/// and for a diagnosis.
std::optional<g::SplineNearest> nearestOn(const Spline& spline, const Vec2& point) {
    if (!acceptedBySolidSpace(spline)) {
        return std::nullopt;
    }
    auto found = g::nearest(bridge::splineOf(spline), bridge::toPoint(point));
    if (!found.hasValue()) {
        return std::nullopt;
    }
    return std::move(found).value();
}

/// True when the first control point is the last one, the same doubles: the
/// seam of a closed spline, which has a single grip (as
/// splineWithControlPoint() moves the two together).
bool repeatsFirstControlPoint(const Spline& spline) {
    const std::vector<Vec2>& points = spline.controlPoints;
    return points.size() >= 2 && points.front().x == points.back().x &&
           points.front().y == points.back().y;
}

}  // namespace

bool supported(const Spline& spline) {
    if (spline.degree < kMinDegree || spline.degree > kMaxDegree) {
        return false;
    }
    if (spline.controlPoints.size() < static_cast<std::size_t>(spline.degree) + 1) {
        return false;
    }
    return validKnots(spline) && validWeights(spline) && allFinite(spline.controlPoints) &&
           allFinite(spline.fitPoints) && isFinite(spline.startTangent) &&
           isFinite(spline.endTangent) && std::isfinite(spline.knotTolerance) &&
           std::isfinite(spline.controlTolerance) &&
           (!spline.fitTolerance || std::isfinite(*spline.fitTolerance)) && std::isfinite(spline.z);
}

std::array<double, 2> domain(const Spline& spline) {
    assert(supported(spline));
    return {spline.knots.at(static_cast<std::size_t>(spline.degree)),
            spline.knots.at(spline.controlPoints.size())};
}

Vec2 pointAt(const Spline& spline, double u) {
    return pointAt(spline, u, KnotSide::After);
}

Vec2 pointAt(const Spline& spline, double u, KnotSide side) {
    assert(supported(spline));
    const std::array<double, 2> range = domain(spline);
    // Clamped into the domain; a NaN goes to its start.
    const double t = u > range.at(0) ? std::min(u, range.at(1)) : range.at(0);
    const auto degree = static_cast<std::size_t>(spline.degree);
    const std::size_t span = spanOf(spline, t, side);
    const bool rational = !spline.weights.empty();
    const std::vector<double>& knots = spline.knots;

    // The points of the span, in homogeneous coordinates (x·w, y·w, w) when
    // there are weights; `source` keeps the control point each one still is
    // unchanged, so that a point the algorithm only copies comes back bit
    // for bit.
    std::array<Vec2, kMaxSpanPoints> points{};
    std::array<double, kMaxSpanPoints> weights{};
    std::array<std::size_t, kMaxSpanPoints> source{};
    for (std::size_t j = 0; j <= degree; ++j) {
        const std::size_t index = span - degree + j;
        const double weight = rational ? spline.weights.at(index) : 1.0;
        points.at(j) =
            rational ? spline.controlPoints.at(index) * weight : spline.controlPoints.at(index);
        weights.at(j) = weight;
        source.at(j) = index;
    }
    for (std::size_t r = 1; r <= degree; ++r) {
        for (std::size_t j = degree; j >= r; --j) {
            const double left = knots.at(span - degree + j);
            const double right = knots.at(span + 1 + j - r);
            const double alpha = (t - left) / (right - left);
            if (alpha == 0.0) {
                points.at(j) = points.at(j - 1);
                weights.at(j) = weights.at(j - 1);
                source.at(j) = source.at(j - 1);
            } else if (alpha != 1.0) {
                points.at(j) = (points.at(j - 1) * (1.0 - alpha)) + (points.at(j) * alpha);
                weights.at(j) = (weights.at(j - 1) * (1.0 - alpha)) + (weights.at(j) * alpha);
                source.at(j) = kCombined;
            }
        }
    }
    if (source.at(degree) != kCombined) {
        return spline.controlPoints.at(source.at(degree));
    }
    const Vec2& point = points.at(degree);
    if (!rational) {
        return point;
    }
    const double weight = weights.at(degree);
    return {point.x / weight, point.y / weight};
}

Spline droppingFitData(Spline spline, FitDataDrop how) {
    const bool keepsMethod = how == FitDataDrop::Edit && (spline.flags & kSplineFitMethod) != 0U;
    spline.fitPoints.clear();
    spline.startTangent.reset();
    spline.endTangent.reset();
    spline.fitTolerance.reset();
    spline.flags &= ~kFitDataFlags;
    if (keepsMethod) {
        spline.flags |= kSplineFitMethod | kFitDataEdited;
    }
    spline.fitByTecnigrafo = false;
    return spline;
}

Spline withoutFitData(Spline spline) {
    return droppingFitData(std::move(spline), FitDataDrop::Purge);
}

bool acceptedBySolidSpace(const Spline& spline) {
    assert(supported(spline));
    const g::Spline curve = bridge::splineOf(spline);
    return g::magnitude(curve).hasValue() && g::isClosed(curve).hasValue();
}

bool isClosed(const Spline& spline) {
    assert(acceptedBySolidSpace(spline));
    const auto closed = g::isClosed(bridge::splineOf(spline));
    return closed.hasValue() && closed.value();
}

Spline controlSpline(std::span<const Vec2> points, int degree, bool closed) {
    assert(degree >= kMinDegree && degree <= kMaxDegree);
    assert(points.size() >= 2);
    const int actualDegree = std::min(degree, static_cast<int>(points.size()) - 1);
    const auto p = static_cast<std::size_t>(actualDegree);
    Spline result;
    result.degree = actualDegree;
    result.flags = kSplinePlanar;
    if (!closed) {
        result.controlPoints.assign(points.begin(), points.end());
        const std::size_t last = points.size() - p;
        result.knots.insert(result.knots.end(), p + 1, 0.0);
        for (std::size_t knot = 1; knot < last; ++knot) {
            result.knots.push_back(static_cast<double>(knot));
        }
        result.knots.insert(result.knots.end(), p + 1, static_cast<double>(last));
        return result;
    }

    result.flags |= kSplineClosed | kSplinePeriodic | 2048U;
    // Rotate the periodic control polygon so its seam depends on the last p
    // input points, then insert the two seam knots until both are clamped.
    for (std::size_t i = 0; i < points.size() + p; ++i) {
        result.controlPoints.push_back(points[(points.size() - p + i) % points.size()]);
    }
    result.knots.resize(result.controlPoints.size() + p + 1);
    for (std::size_t i = 0; i < result.knots.size(); ++i) {
        result.knots.at(i) = static_cast<double>(i);
    }
    const auto first = static_cast<double>(p);
    const auto last = static_cast<double>(points.size() + p);
    for (std::size_t i = 0; i < p; ++i) {
        insertKnot(result.controlPoints, result.knots, actualDegree, first);
    }
    for (std::size_t i = 0; i < p; ++i) {
        insertKnot(result.controlPoints, result.knots, actualDegree, last);
    }
    const std::size_t outputCount = points.size() + p;
    result.controlPoints = std::vector<Vec2>(
        result.controlPoints.begin() + actualDegree,
        result.controlPoints.begin() + actualDegree + static_cast<std::ptrdiff_t>(outputCount));
    const std::size_t knotCount = outputCount + p + 1;
    std::vector<double> clamped(
        result.knots.begin() + actualDegree,
        result.knots.begin() + actualDegree + static_cast<std::ptrdiff_t>(knotCount));
    for (double& value : clamped) {
        value -= first;
    }
    result.knots = std::move(clamped);
    return result;
}

Spline transformed(const Spline& spline, const Transform2D& m) {
    assert(supported(spline));
    if (const std::optional<Similarity> similarity = similarityOf(m)) {
        return similarImage(spline, m, similarity->scale());
    }
    // Not a similarity: the control points give exactly the image, and the
    // fit data go, as AutoCAD drops them (autocad-spline-blocco, I2 and I3).
    Spline result = withoutFitData(spline);
    for (Vec2& point : result.controlPoints) {
        point = m.apply(point);
    }
    return result;
}

Spline transformed(const Spline& spline, const Similarity& similarity) {
    assert(supported(spline));
    return similarImage(spline, similarity.matrix(), similarity.scale());
}

BBox boundingBox(const Spline& spline) {
    assert(supported(spline));
    if (acceptedBySolidSpace(spline)) {
        const auto box = g::bounds(bridge::splineOf(spline));
        if (box.hasValue()) {
            return BBox{bridge::fromPoint(box.value().min), bridge::fromPoint(box.value().max)};
        }
    }
    return controlBox(spline);
}

double distance(const Spline& spline, const Vec2& point) {
    assert(supported(spline));
    const std::optional<g::SplineNearest> nearest = nearestOn(spline, point);
    return nearest ? nearest->distance : std::numeric_limits<double>::infinity();
}

std::optional<Vec2> closestPoint(const Spline& spline, const Vec2& point) {
    assert(supported(spline));
    const std::optional<g::SplineNearest> nearest = nearestOn(spline, point);
    if (!nearest) {
        return std::nullopt;
    }
    return bridge::fromPoint(nearest->point);
}

std::optional<CurvePoint> closestPosition(const Spline& spline, const Vec2& point) {
    assert(supported(spline));
    const std::optional<g::SplineNearest> nearest = nearestOn(spline, point);
    if (!nearest) {
        return std::nullopt;
    }
    return CurvePoint{bridge::fromPoint(nearest->point), bridge::positionOf(nearest->position)};
}

bool intersects(const Spline& spline, const BBox& rectangle) {
    assert(supported(spline));
    if (rectangle.isEmpty() || !acceptedBySolidSpace(spline)) {
        return false;
    }
    const auto met = g::meetsRectangle(bridge::splineOf(spline), bridge::toPoint(rectangle.min()),
                                       bridge::toPoint(rectangle.max()));
    return met.hasValue() && met.value();
}

double distanceOf(const Spline& spline, const Vec2& point) {
    return distance(spline, point);
}

bool isInsideOf(const Spline& spline, const BBox& rectangle) {
    assert(supported(spline));
    if (rectangle.isEmpty()) {
        return false;
    }
    if (!acceptedBySolidSpace(spline)) {
        // Chosen with a window by its control points (D12).
        const BBox box = controlBox(spline);
        return rectangle.contains(box.min()) && rectangle.contains(box.max());
    }
    const auto within =
        g::withinRectangle(bridge::splineOf(spline), bridge::toPoint(rectangle.min()),
                           bridge::toPoint(rectangle.max()));
    return within.hasValue() && within.value();
}

bool intersectsOf(const Spline& spline, const BBox& rectangle) {
    return intersects(spline, rectangle);
}

void appendSnapPointsOf(const Spline& spline, const SnapModes& modes, std::vector<SnapPoint>& out,
                        const std::optional<Vec2>& from) {
    assert(supported(spline));
    if (!acceptedBySolidSpace(spline)) {
        return;  // no snap point (D12)
    }
    const g::Spline curve = bridge::splineOf(spline);
    if (modes.endpoint) {
        // The ends of solid-space, which nearest() gives bit for bit; a
        // closed spline has none (docs/adr/0059, point 3).
        const auto closed = g::isClosed(curve);
        const auto ends = g::endpoints(curve);
        if (closed.hasValue() && !closed.value() && ends.hasValue()) {
            out.push_back({bridge::fromPoint(ends.value().start), SnapKind::Endpoint});
            out.push_back({bridge::fromPoint(ends.value().end), SnapKind::Endpoint});
        }
    }
    if (modes.midpoint) {
        // Half the length from the start, also on a closed spline
        // (arc_length.hpp, pointAtDistance()).
        const auto length = g::length(curve);
        if (length.hasValue()) {
            const auto middle =
                g::pointAtDistance(curve, g::MeasuredFrom::start, length.value() / 2.0);
            if (middle.hasValue()) {
                out.push_back({bridge::fromPoint(middle.value().point), SnapKind::Midpoint});
            }
        }
    }
    if (modes.perpendicular && from) {
        // The isolated feet only: a stretch of feet gives no point, as a
        // shared stretch gives no intersection (docs/adr/0033, point 3).
        const auto feet = g::perpendicularFeet(bridge::toPoint(*from), curve);
        if (feet.hasValue()) {
            for (const g::SplinePoint& foot : feet.value().points) {
                out.push_back({bridge::fromPoint(foot.point), SnapKind::Perpendicular});
            }
        }
    }
}

std::vector<GeneratedItem> generateOf(const Document& document, const EntityRecord& record,
                                      const Spline& spline) {
    assert(supported(spline));
    const Layer* layer = document.layer(record.properties.layer);
    if (layer != nullptr && layer->frozen) {
        return {};
    }
    return {GeneratedItem{spline, effectiveProperties(document, record)}};
}

BBox extentOf(const Document& document, const EntityRecord& record, const Spline& spline) {
    assert(supported(spline));
    return extentOfItems(generateOf(document, record, spline));
}

double distanceOf(const Document& document, const EntityRecord& record, const Spline& spline,
                  const Vec2& point) {
    assert(supported(spline));
    return distanceToDrawnItems(generateOf(document, record, spline), point);
}

bool isInsideOf(const Document& document, const EntityRecord& record, const Spline& spline,
                const BBox& rectangle) {
    assert(supported(spline));
    return drawnItemsInside(generateOf(document, record, spline), rectangle);
}

bool intersectsOf(const Document& document, const EntityRecord& record, const Spline& spline,
                  const BBox& rectangle) {
    assert(supported(spline));
    return drawnItemsIntersect(generateOf(document, record, spline), rectangle);
}

void appendOwnSnapPointsOf(const Document& /*document*/, const EntityRecord& /*record*/,
                           [[maybe_unused]] const Spline& spline, const SnapModes& /*modes*/,
                           std::vector<SnapPoint>& /*out*/, const std::optional<Vec2>& /*from*/) {
    assert(supported(spline));
}

TransformOutcome transformedOf(const Document& /*document*/, const Spline& spline,
                               const Similarity& similarity, MirrorText /*mirrorText*/) {
    assert(supported(spline));
    return {Entity{transformed(spline, similarity)}, {}};
}

std::vector<Vec2> gripPointsOf(const Spline& spline) {
    assert(supported(spline));
    if (!acceptedBySolidSpace(spline)) {
        return {};  // D12: a spline solid-space refuses has no grip
    }
    if (std::optional<FitInput> fit = fitInputOf(spline)) {
        return std::move(fit->points);
    }
    std::vector<Vec2> points = spline.controlPoints;
    if (repeatsFirstControlPoint(spline)) {
        points.pop_back();  // the seam: one grip for the first and the last
    }
    return points;
}

GripResult moveGripOf(const Document& /*document*/, const Spline& spline, std::size_t index,
                      const Vec2& target) {
    assert(supported(spline));
    assert(index < gripPointsOf(spline).size());
    std::optional<Spline> moved;
    if (std::optional<FitInput> fit = fitInputOf(spline)) {
        // Fit data Move (F10 of autocad-splinedit).
        fit->points.at(index) = target;
        moved = refittedSpline(spline, *fit);
    } else {
        // Move vertex (V4, V6); grip 0 of the seam moves the last point too.
        moved = splineWithControlPoint(spline, index, target);
    }
    if (!moved || !supported(*moved) || !acceptedBySolidSpace(*moved)) {
        return {GripOutcome::Invalid, Entity{spline}, {}};
    }
    return {GripOutcome::Moved, Entity{std::move(*moved)}, {}};
}

}  // namespace tg::core
