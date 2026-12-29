// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a and LibreDWG 0.15 (a8f182c): see dwg_spline.hpp.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_spline.hpp"

#include "tg/core/spline_fit.hpp"
#include "tg/core/vec2.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

/// Bits of group 70 that core does not name: the knots are not those of a
/// method, and Close of the new SPLINE.
constexpr std::uint32_t kKnotsCustom = 256;
constexpr std::uint32_t kClosedPeriodic = 2048;

/// The tolerance that AutoCAD writes for 0 (fitInputOf()).
constexpr double kConventionalFitTolerance = 1e-10;

/// The band of rule N1 (docs/REGOLE-NUMERICHE.md, section 5), relative to the
/// largest coordinate: kRelativeFitError of solid_space/geom2d/spline_fit.hpp,
/// which only core includes.
constexpr double kBand = 0x1p-44;

/// The highest degree of a valid spline (docs/adr/0059, point 1).
constexpr int kHighestDegree = 10;

core::Vec2 flat(const Point3& point) {
    return {point[0], point[1]};
}

/// The bits of group 70 that say the method.
std::uint32_t methodFlags(const SplineMethod& method) {
    std::uint32_t flags = method.closed ? kClosedPeriodic : 0;
    if (!method.fit) {
        return flags;
    }
    flags |= core::kSplineFitMethod;
    switch (method.knots) {
        case SplineMethod::kChord:
            return flags | core::kSplineKnotsChord;
        case SplineMethod::kSquareRoot:
            return flags | core::kSplineKnotsSquareRoot;
        case SplineMethod::kUniform:
            return flags | core::kSplineKnotsUniform;
        case SplineMethod::kCustom:
            return flags | kKnotsCustom;
        default:
            return flags;
    }
}

/// The value after `key` in the pairs of 1070 of an application.
std::int32_t valueOf(const XdataApp* app, std::int16_t key, std::int32_t missing) {
    if (app == nullptr) {
        return missing;
    }
    const auto isShort = [](const XdataItem& item) {
        return item.code == XdataItem::kShort;
    };
    for (std::size_t index = 0; index + 1 < app->items.size(); index += 2) {
        const XdataItem& name = app->items[index];
        const XdataItem& value = app->items[index + 1];
        if (isShort(name) && name.shortValue == key && isShort(value)) {
            return value.shortValue;
        }
    }
    return missing;
}

/// The fit data without the tangents.
std::optional<core::FitInput> fitInput(const SplineEntity& spline, const SplineMethod& method) {
    core::FitInput fit;
    switch (method.knots) {
        case SplineMethod::kChord:
            fit.knots = core::KnotMethod::Chord;
            break;
        case SplineMethod::kSquareRoot:
            fit.knots = core::KnotMethod::SquareRoot;
            break;
        case SplineMethod::kUniform:
            fit.knots = core::KnotMethod::Uniform;
            break;
        default:
            return std::nullopt;
    }
    const auto sameZ = [&spline](const Point3& point) {
        return point[2] == spline.fitPoints.front()[2];
    };
    if (!std::ranges::all_of(spline.fitPoints, sameZ) || spline.startTangent[2] != 0.0 ||
        spline.endTangent[2] != 0.0) {
        return std::nullopt;
    }
    std::ranges::transform(spline.fitPoints, std::back_inserter(fit.points), flat);
    fit.closed = method.closed;
    if (fit.closed && fit.points.size() > 1 && fit.points.front() == fit.points.back()) {
        fit.points.pop_back();  // the DWG repeats the first point, FitInput does not
    }
    if (spline.fitTolerance != kConventionalFitTolerance) {
        fit.tolerance = spline.fitTolerance;
    }
    return fit;
}

/// True when `derivative`, from the end `end` of the curve to its next control
/// point `next` over the knots `span`, gives that control point within the
/// band of rule N1.
bool hasDerivative(const core::Vec2& end, const core::Vec2& next, double span,
                   const core::Vec2& derivative, double magnitude) {
    const double x = end.x + derivative.x * span;
    const double y = end.y + derivative.y * span;
    return std::abs(x - next.x) <= kBand * magnitude && std::abs(y - next.y) <= kBand * magnitude;
}

/// The curve of the fit data, with the tangents that it was given.
///
/// The two vectors of the DWG are 0,0,0 or the derivatives of the curve at its
/// ends, whether the user gave a tangent there or not: those of 8C and 8D are
/// the derivatives of the natural ends, not unit vectors, and as tangents they
/// would give another curve. So an end has its vector as tangent, or none, and
/// the right choice is the one whose curve has these derivatives. With a
/// tolerance the curve is not that of AutoCAD (decision D3 of the 0.8.2), and
/// only a tangent can be checked. std::nullopt when no choice is right: the
/// curve has derivatives that no tangent gives, since only the direction of a
/// tangent counts for fittedSpline() (a piece of another curve, as B5 of
/// autocad-curve-modifica).
std::optional<core::Spline> fittedCurve(const SplineEntity& spline, const core::FitInput& fit) {
    const core::Vec2 start = flat(spline.startTangent);
    const core::Vec2 end = flat(spline.endTangent);
    const bool hasStart = spline.startTangent != Point3{};
    const bool hasEnd = spline.endTangent != Point3{};
    double magnitude = 0.0;
    for (const core::Vec2& point : fit.points) {
        magnitude = std::max({magnitude, std::abs(point.x), std::abs(point.y)});
    }
    for (const auto& [givenStart, givenEnd] :
         {std::pair{true, true}, {true, false}, {false, true}, {false, false}}) {
        if ((givenStart && !hasStart) || (givenEnd && !hasEnd)) {
            continue;
        }
        core::FitInput tried = fit;
        tried.startTangent = givenStart ? std::optional{start} : std::nullopt;
        tried.endTangent = givenEnd ? std::optional{end} : std::nullopt;
        std::optional<core::Spline> curve = core::fittedSpline(tried, spline.fitPoints.front()[2]);
        if (!curve || curve->degree != spline.degree) {
            continue;
        }
        const auto p = static_cast<std::size_t>(curve->degree);
        const auto& points = curve->controlPoints;
        const auto& knots = curve->knots;
        const std::size_t last = points.size() - 1;
        const bool exact = fit.tolerance == 0.0;
        const bool startFits =
            !hasStart || (!givenStart && !exact) ||
            hasDerivative(points.front(), points[1], (knots[p + 1] - knots[1]) / curve->degree,
                          start, magnitude);
        const bool endFits =
            !hasEnd || (!givenEnd && !exact) ||
            hasDerivative(points[last], points[last - 1],
                          (knots[last] - knots[last + p]) / curve->degree, end, magnitude);
        if (startFits && endFits) {
            curve->startTangent = tried.startTangent;
            curve->endTangent = tried.endTangent;
            return curve;
        }
    }
    return std::nullopt;
}

std::optional<SplineGroups> fitGroups(const SplineEntity& spline, const SplineMethod& method) {
    if (spline.fitPoints.empty()) {
        return std::nullopt;
    }
    const std::optional<core::FitInput> fit = fitInput(spline, method);
    std::optional<core::Spline> fitted = fit ? fittedCurve(spline, *fit) : std::nullopt;
    if (!fitted) {
        return std::nullopt;
    }
    SplineGroups groups;
    groups.planar = true;
    groups.degree = spline.degree;
    groups.flags = core::kSplinePlanar | methodFlags(method);
    if (method.closed) {
        groups.flags |= core::kSplineClosed | core::kSplinePeriodic;
    } else if (spline.fitPoints.front() == spline.fitPoints.back()) {
        groups.flags |= core::kSplineClosed;
        if (fitted->startTangent && fitted->startTangent == fitted->endTangent) {
            groups.flags |= core::kSplinePeriodic;
        }
        // From here on the spline is closed for the model: fitInputOf().
        fitted->fitPoints.pop_back();
    }
    groups.withFitData = !method.closed && method.knots == SplineMethod::kChord;
    groups.knots = fitted->knots;
    for (const core::Vec2& point : fitted->controlPoints) {
        groups.controlPoints.push_back({{point.x, point.y, fitted->z}, 1.0});
    }
    fitted->flags = groups.flags;
    fitted->fitTolerance = spline.fitTolerance;
    fitted->fitByTecnigrafo = false;
    groups.fitted = std::move(fitted);
    return groups;
}

/// The clamped form of a closed spline in the compact form.
bool clamp(const SplineEntity& spline, SplineGroups& groups) {
    for (std::size_t index = 0; index < spline.knots.size(); ++index) {
        if (spline.knots[index] != static_cast<double>(index)) {
            return false;
        }
    }
    if (spline.weighted || !groups.planar || spline.degree < 1 || spline.degree > kHighestDegree ||
        spline.controlCount <= spline.degree) {
        return false;
    }
    std::vector<core::Vec2> points;
    points.reserve(spline.controlPoints.size());
    for (const SplineControlPoint& control : spline.controlPoints) {
        points.push_back(flat(control.point));
    }
    const core::Spline clamped = core::controlSpline(points, spline.degree, true);
    const double z = spline.controlPoints.front().point[2];
    groups.knots = clamped.knots;
    groups.controlPoints.clear();
    for (const core::Vec2& point : clamped.controlPoints) {
        groups.controlPoints.push_back({{point.x, point.y, z}, 1.0});
    }
    return true;
}

std::optional<SplineGroups> controlGroups(const SplineEntity& spline, Version version,
                                          const SplineMethod& method) {
    SplineGroups groups;
    groups.degree = spline.degree;
    groups.knots = spline.knots;
    groups.controlPoints = spline.controlPoints;
    groups.weighted = spline.weighted;
    groups.planar =
        std::ranges::all_of(spline.controlPoints, [&spline](const SplineControlPoint& each) {
            return each.point[2] == spline.controlPoints.front().point[2];
        });
    if (spline.periodic && spline.knotCount == spline.controlCount + 1 && !clamp(spline, groups)) {
        return std::nullopt;
    }
    const bool periodic =
        spline.periodic ||
        (version >= Version::AC1027 && spline.closed && !spline.rational && !spline.weighted &&
         seamIsSmooth(spline.degree, spline.knots, spline.controlPoints));
    groups.flags = methodFlags(method) | (groups.planar ? core::kSplinePlanar : 0) |
                   (spline.closed ? core::kSplineClosed : 0) |
                   (periodic ? core::kSplinePeriodic : 0) |
                   (spline.rational ? core::kSplineRational : 0);
    return groups;
}

/// The control point that the polynomial of a span has for the knots `at`, as
/// many as its degree (its polar form, by de Boor's algorithm). `knots` are
/// the 2 * degree knots around the span, `points` its degree + 1 points.
Point3 polar(std::span<const double> knots, std::vector<Point3> points,
             std::span<const double> at) {
    const std::size_t degree = at.size();
    for (std::size_t level = 0; level < degree; ++level) {
        for (std::size_t index = 0; index + level < degree; ++index) {
            const double first = knots[index + level];
            const double t = (at[level] - first) / (knots[index + degree] - first);
            for (std::size_t axis = 0; axis < points[index].size(); ++axis) {
                points[index].at(axis) =
                    (1.0 - t) * points[index].at(axis) + t * points[index + 1].at(axis);
            }
        }
    }
    return points.front();
}

}  // namespace

bool SplineEntity::hasFitForm(Version version) const {
    if (version < Version::AC1027) {
        return form == kFitForm;
    }
    return (methodFlags & kUseKnotMethod) != 0 && knotMethod != SplineMethod::kCustom;
}

SplineMethod splineMethod(const SplineEntity& spline, Version version) {
    const bool fitForm = spline.hasFitForm(version);
    if (version < Version::AC1027) {
        return {fitForm, false, fitForm ? SplineMethod::kChord : SplineMethod::kCustom};
    }
    return {fitForm || (spline.methodFlags & SplineEntity::kFitMethod) != 0,
            (spline.methodFlags & SplineEntity::kClosed) != 0, spline.knotMethod};
}

SplineMethod splineMethod(const XdataApp* data, const XdataApp* closedData) {
    constexpr std::int16_t kMethodKey = 100;
    constexpr std::int16_t kKnotsKey = 102;
    constexpr std::int16_t kClosedKey = 103;
    constexpr std::int32_t kThroughFitPoints = 0;
    constexpr std::int32_t kByControlVertices = 1;
    return {valueOf(data, kMethodKey, kByControlVertices) == kThroughFitPoints,
            valueOf(closedData, kClosedKey, 0) != 0,
            valueOf(data, kKnotsKey, SplineMethod::kCustom)};
}

std::optional<SplineGroups> splineGroups(const SplineEntity& spline, Version version,
                                         const SplineMethod& method) {
    return spline.hasFitForm(version) ? fitGroups(spline, method)
                                      : controlGroups(spline, version, method);
}

bool seamIsSmooth(int degree, const std::vector<double>& knots,
                  const std::vector<SplineControlPoint>& points) {
    // The work grows with the cube of the degree, which a file can declare as
    // high as it wants.
    if (degree < 2 || degree > kHighestDegree) {
        return false;
    }
    if (points.size() <= static_cast<std::size_t>(degree) ||
        knots.size() != points.size() + static_cast<std::size_t>(degree) + 1) {
        return false;
    }
    const auto p = static_cast<std::size_t>(degree);
    const double start = knots[p];
    const double end = knots[points.size()];
    // The last span that is not empty: knots[last] < knots[last + 1] == end.
    std::size_t last = points.size() - 1;
    while (last > p && !(knots[last] < end)) {
        --last;
    }
    if (!(knots[last] < end) || !std::ranges::is_sorted(knots)) {
        return false;
    }
    double magnitude = 0.0;
    for (const SplineControlPoint& control : points) {
        for (const double coordinate : control.point) {
            magnitude = std::max(magnitude, std::abs(coordinate));
        }
    }
    const std::span<const double> around = std::span{knots}.subspan(last - p + 1, 2 * p);
    std::vector<Point3> span;
    for (std::size_t index = last - p; index <= last; ++index) {
        span.push_back(points[index].point);
    }
    // The control point `index` of the clamped start is that of the knots
    // start, … and the first `index` knots after it; beyond the seam the same
    // knots follow the end.
    std::vector<double> at(p, end);
    for (std::size_t index = 0; index < p; ++index) {
        if (index > 0) {
            at[index - 1] = end + (knots[p + index] - start);
        }
        const Point3 continued = polar(around, span, at);
        for (std::size_t axis = 0; axis < continued.size(); ++axis) {
            const double difference = continued.at(axis) - points[index].point.at(axis);
            if (!(std::abs(difference) <= kBand * magnitude)) {
                return false;
            }
        }
    }
    return true;
}

std::optional<SplineGroups> takeSplineGroups(GroupsOut& io, const SplineEntity& spline) {
    SplineMethod method = splineMethod(spline, io.version());
    if (io.before(Version::AC1027) && !method.fit) {
        const Xdata& xdata = spline.common.object.xdata;
        const XdataApp* data = io.takeXdata(xdata, "ACAD_SPLINE_DATA");
        const XdataApp* closedData = io.takeXdata(xdata, "ACAD_SPLINE_DATA2");
        method = splineMethod(data, closedData);
    }
    return splineGroups(spline, io.version(), method);
}

}  // namespace tg::io::dwg
