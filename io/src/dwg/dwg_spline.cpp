// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a and LibreDWG 0.15 (a8f182c): see dwg_spline.hpp.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_spline.hpp"

#include "dwg_groups_in.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/core/vec2.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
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

/// The keys of the pairs of 1070 in the XDATA of the method, and the values
/// of the first one.
constexpr std::int16_t kMethodKey = 100;
constexpr std::int16_t kFrameKey = 101;
constexpr std::int16_t kKnotsKey = 102;
constexpr std::int16_t kClosedKey = 103;
constexpr std::int16_t kClosedKnotsKey = 104;
constexpr std::int32_t kThroughFitPoints = 0;
constexpr std::int32_t kByControlVertices = 1;

/// Which of its two vectors a spline has as tangents, in the order to try.
constexpr std::array<std::pair<bool, bool>, 4> kGivenTangents{
    {{true, true}, {true, false}, {false, true}, {false, false}}};

core::Vec2 flat(const Point3& point) {
    return {point[0], point[1]};
}

/// The largest coordinate of `points`, for the band of rule N1.
double largest(const std::vector<Point3>& points) {
    double magnitude = 0.0;
    for (const Point3& point : points) {
        for (const double coordinate : point) {
            magnitude = std::max(magnitude, std::abs(coordinate));
        }
    }
    return magnitude;
}

/// True when two points are the same within `band` on each axis.
bool near(const Point3& left, const Point3& right, double band) {
    return std::ranges::equal(left, right,
                              [band](double a, double b) { return std::abs(a - b) <= band; });
}

bool isPlanar(const std::vector<SplineControlPoint>& points) {
    return std::ranges::all_of(points, [&points](const SplineControlPoint& each) {
        return each.point[2] == points.front().point[2];
    });
}

std::vector<Point3> positionsOf(const std::vector<SplineControlPoint>& points) {
    std::vector<Point3> positions;
    positions.reserve(points.size());
    std::ranges::transform(points, std::back_inserter(positions), &SplineControlPoint::point);
    return positions;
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

/// Where the pair of 1070 with `key` begins in an application.
std::optional<std::size_t> pairAt(const XdataApp& app, std::int16_t key) {
    const auto isShort = [](const XdataItem& item) {
        return item.code == XdataItem::kShort;
    };
    for (std::size_t index = 0; index + 1 < app.items.size(); index += 2) {
        const XdataItem& name = app.items[index];
        if (isShort(name) && name.shortValue == key && isShort(app.items[index + 1])) {
            return index;
        }
    }
    return std::nullopt;
}

/// The value after `key` in the pairs of 1070 of an application.
std::int32_t valueOf(const XdataApp* app, std::int16_t key, std::int32_t missing) {
    const std::optional<std::size_t> index = app == nullptr ? std::nullopt : pairAt(*app, key);
    return index ? app->items[*index + 1].shortValue : missing;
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
    // The DWG repeats the first point, FitInput does not. After a change AutoCAD
    // rounds the two apart: 91 of dwg-spline-modificate-2013 and 2018.
    if (fit.closed && fit.points.size() > 1 &&
        near(spline.fitPoints.front(), spline.fitPoints.back(),
             kBand * largest(spline.fitPoints))) {
        fit.points.pop_back();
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
    for (const auto& [givenStart, givenEnd] : kGivenTangents) {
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

/// The knots around a span that is not empty, 2 * degree, and its degree + 1
/// control points.
struct Span {
    std::vector<double> knots;
    std::vector<Point3> points;
};

/// The span `index` of a closed spline in the compact form, whose knots and
/// points go on beyond the seam as a ring.
Span spanOfRing(const std::vector<double>& knots, const std::vector<SplineControlPoint>& points,
                std::size_t degree, std::size_t index) {
    const std::size_t count = points.size();
    const double period = knots.back() - knots.front();
    Span span;
    for (std::size_t each = index + 1; each <= index + 2 * degree; ++each) {
        // The knot each - degree of the ring.
        if (each < degree) {
            span.knots.push_back(knots[each + count - degree] - period);
        } else if (each - degree > count) {
            span.knots.push_back(knots[each - degree - count] + period);
        } else {
            span.knots.push_back(knots[each - degree]);
        }
    }
    for (std::size_t each = index; each <= index + degree; ++each) {
        span.points.push_back(points[(each + count - degree) % count].point);
    }
    return span;
}

/// The clamped form of a closed spline in the compact form, or false.
///
/// The compact form has the knots k0 … kn and, as the point j, the one of the
/// knots k(j+1) … k(j+degree), which go on beyond kn as a ring. The clamped
/// form is the same curve with k0 and kn repeated degree + 1 times: the points
/// far from the ends are the same, the others come from the first span and the
/// last one (polar()).
bool clamp(const SplineEntity& spline, SplineGroups& groups) {
    const std::vector<double>& knots = spline.knots;
    const std::size_t count = spline.controlPoints.size();
    if (spline.weighted || !groups.planar || spline.degree < 1 || spline.degree > kHighestDegree ||
        spline.controlCount <= spline.degree || !std::ranges::is_sorted(knots) ||
        !(knots[0] < knots[1]) || !(knots[count - 1] < knots[count])) {
        return false;
    }
    const auto p = static_cast<std::size_t>(spline.degree);
    const double z = spline.controlPoints.front().point[2];
    std::vector<SplineControlPoint> clamped;
    bool uniform = true;
    for (std::size_t index = 0; index < knots.size(); ++index) {
        uniform = uniform && knots[index] == static_cast<double>(index);
    }
    if (uniform) {
        // The one that the new SPLINE makes, as core does.
        std::vector<core::Vec2> points;
        points.reserve(count);
        for (const SplineControlPoint& control : spline.controlPoints) {
            points.push_back(flat(control.point));
        }
        const core::Spline made = core::controlSpline(points, spline.degree, true);
        groups.knots = made.knots;
        for (const core::Vec2& point : made.controlPoints) {
            clamped.push_back({{point.x, point.y, z}, 1.0});
        }
        groups.controlPoints = std::move(clamped);
        return true;
    }
    std::vector<double> ends(p, knots.front());
    ends.insert(ends.end(), knots.begin(), knots.end());
    ends.insert(ends.end(), p, knots.back());
    const Span first = spanOfRing(knots, spline.controlPoints, p, 0);
    const Span last = spanOfRing(knots, spline.controlPoints, p, count - 1);
    for (std::size_t index = 0; index < count + p; ++index) {
        if (index + 1 >= p && index <= count) {
            clamped.push_back({spline.controlPoints[(index + count - p) % count].point, 1.0});
            continue;
        }
        const Span& span = index < p ? first : last;
        const Point3 point = polar(span.knots, span.points, std::span{ends}.subspan(index + 1, p));
        clamped.push_back({{point[0], point[1], z}, 1.0});
    }
    groups.knots = std::move(ends);
    groups.controlPoints = std::move(clamped);
    return true;
}

std::optional<SplineGroups> controlGroups(const SplineEntity& spline, Version version,
                                          const SplineMethod& method) {
    SplineGroups groups;
    groups.degree = spline.degree;
    groups.knots = spline.knots;
    groups.controlPoints = spline.controlPoints;
    groups.weighted = spline.weighted;
    groups.planar = isPlanar(spline.controlPoints);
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

// ---------------------------------------------------------------------------
// From the groups to the fields
// ---------------------------------------------------------------------------

constexpr std::string_view kSubclass = "AcDbSpline";

/// What the groups after AcDbSpline say. The flags of `curve` are those of
/// group 70, as given.
struct Wanted {
    SplineGroups curve;
    double knotTolerance{SplineEntity{}.knotTolerance};
    double controlTolerance{SplineEntity{}.controlTolerance};
    double fitTolerance{SplineEntity{}.fitTolerance};
    Point3 startTangent{};
    Point3 endTangent{};
    std::vector<Point3> fitPoints;

    /// The bit 4, which says nothing of the weights.
    [[nodiscard]] bool rational() const { return (curve.flags & core::kSplineRational) != 0; }
};

std::vector<double> realsOf(GroupsReader& groups, Dxf code) {
    std::vector<double> values;
    for (const core::RawGroup* const group : groups.all(code, kSubclass)) {
        values.push_back(groups.real(*group));
    }
    return values;
}

/// The value of a group, or `missing`.
double realOf(GroupsReader& groups, Dxf code, double missing) {
    const core::RawGroup* const group = groups.first(code, kSubclass);
    return group == nullptr ? missing : groups.real(*group);
}

std::int64_t integerOf(GroupsReader& groups, Dxf code, std::int64_t missing) {
    const core::RawGroup* const group = groups.first(code, kSubclass);
    return group == nullptr ? missing
                            : groups.integer(*group, std::numeric_limits<std::int32_t>::min(),
                                             std::numeric_limits<std::int32_t>::max());
}

/// The points of `code`, `code` + 10 and `code` + 20; without any of the last
/// ones their Z is 0.
std::vector<Point3> pointsOf(GroupsReader& groups, Dxf code) {
    constexpr int kAxis = 10;
    const std::vector<double> x = realsOf(groups, code);
    const std::vector<double> y = realsOf(groups, static_cast<Dxf>(code + kAxis));
    std::vector<double> z = realsOf(groups, static_cast<Dxf>(code + 2 * kAxis));
    if (z.empty()) {
        z.resize(x.size(), 0.0);
    }
    if (y.size() != x.size() || z.size() != x.size()) {
        groups.fail("a point of group " + std::to_string(code) + " is not whole");
        return {};
    }
    std::vector<Point3> points;
    points.reserve(x.size());
    for (std::size_t index = 0; index < x.size(); ++index) {
        points.push_back({x[index], y[index], z[index]});
    }
    return points;
}

/// The tangent of `code`, 12 or 13; without it 0,0,0, as the DWG has it.
Point3 tangentOf(GroupsReader& groups, Dxf code) {
    const std::vector<Point3> tangents = pointsOf(groups, code);
    return tangents.empty() ? Point3{} : tangents.front();
}

/// The inverse of 72, 73 and 74: they say nothing that the lists do not.
void checkCount(GroupsReader& groups, Dxf code, std::size_t size) {
    const std::int64_t count = integerOf(groups, code, static_cast<std::int64_t>(size));
    if (std::cmp_not_equal(count, size)) {
        groups.fail("a list of " + std::to_string(size) + " items has the count " +
                    std::to_string(count));
    }
}

/// Reads every group of a spline, except 210, 220 and 230 of a planar one:
/// GroupsIn checks that they are 0, 0, 1. Other points have no normal in the
/// DWG (SplineGroups::planar).
Wanted wantedGroups(GroupsReader& groups) {
    Wanted wanted;
    SplineGroups& curve = wanted.curve;
    curve.flags = static_cast<std::uint32_t>(integerOf(groups, 70, 0));
    curve.degree = static_cast<std::int32_t>(integerOf(groups, 71, SplineEntity{}.degree));
    wanted.knotTolerance = realOf(groups, 42, wanted.knotTolerance);
    wanted.controlTolerance = realOf(groups, 43, wanted.controlTolerance);
    wanted.fitTolerance = realOf(groups, 44, wanted.fitTolerance);
    wanted.startTangent = tangentOf(groups, 12);
    wanted.endTangent = tangentOf(groups, 13);
    curve.knots = realsOf(groups, 40);
    for (const Point3& point : pointsOf(groups, 10)) {
        curve.controlPoints.push_back({point, 1.0});
    }
    wanted.fitPoints = pointsOf(groups, 11);
    checkCount(groups, 72, curve.knots.size());
    checkCount(groups, 73, curve.controlPoints.size());
    checkCount(groups, 74, wanted.fitPoints.size());

    const std::vector<double> weights = realsOf(groups, 41);
    curve.weighted = !weights.empty();
    if (curve.weighted && weights.size() != curve.controlPoints.size()) {
        groups.fail("it has " + std::to_string(curve.controlPoints.size()) +
                    " control points and " + std::to_string(weights.size()) + " weights");
        return wanted;
    }
    for (std::size_t index = 0; index < weights.size(); ++index) {
        curve.controlPoints[index].weight = weights[index];
    }
    curve.planar = isPlanar(curve.controlPoints);
    if (!curve.planar) {
        for (const Dxf code : std::to_array<Dxf>({210, 220, 230})) {
            static_cast<void>(groups.all(code, kSubclass));
        }
    }
    return wanted;
}

/// Why no DWG can hold the curve of `wanted`, or nullptr. Without knots and
/// control points the curve is that of the fit points.
const char* defectOf(const Wanted& wanted) {
    const SplineGroups& curve = wanted.curve;
    if (curve.degree < 1) {
        return "its degree is not positive";
    }
    if (curve.knots.empty() && curve.controlPoints.empty()) {
        return wanted.fitPoints.empty() ? "it has neither control points nor fit points" : nullptr;
    }
    const auto degree = static_cast<std::size_t>(curve.degree);
    if (curve.controlPoints.size() <= degree) {
        return "it has too few control points for its degree";
    }
    if (curve.knots.size() != curve.controlPoints.size() + degree + 1) {
        return "its knots are not as many as its control points, plus its degree, plus 1";
    }
    if (!std::ranges::is_sorted(curve.knots) || !(curve.knots.front() < curve.knots.back())) {
        return "its knots do not grow";
    }
    const auto isPositive = [](const SplineControlPoint& control) {
        return control.weight > 0.0;
    };
    return std::ranges::all_of(curve.controlPoints, isPositive) ? nullptr
                                                                : "a weight is not positive";
}

/// True when the fields, which give the groups `now`, already give the wanted
/// ones, and so keep their bits: the fit points or the compact form that the
/// DXF does not have.
bool alreadyGives(const SplineEntity& spline, const std::optional<SplineGroups>& now,
                  const Wanted& wanted) {
    if (!now) {
        return false;
    }
    const bool sameFit =
        spline.fitPoints == wanted.fitPoints && spline.fitTolerance == wanted.fitTolerance &&
        spline.startTangent == wanted.startTangent && spline.endTangent == wanted.endTangent;
    return now->flags == wanted.curve.flags && now->degree == wanted.curve.degree &&
           now->knots == wanted.curve.knots && now->weighted == wanted.curve.weighted &&
           now->controlPoints == wanted.curve.controlPoints &&
           spline.knotTolerance == wanted.knotTolerance &&
           spline.controlTolerance == wanted.controlTolerance &&
           (sameFit || (wanted.fitPoints.empty() && !now->withFitData));
}

/// The inverse of methodFlags(). The fit method without the knots of a method,
/// nor the bit of those changed later, is no method of AutoCAD.
SplineMethod methodOf(std::uint32_t flags) {
    SplineMethod method;
    method.closed = (flags & kClosedPeriodic) != 0;
    if ((flags & core::kSplineKnotsChord) != 0) {
        method.knots = SplineMethod::kChord;
    } else if ((flags & core::kSplineKnotsSquareRoot) != 0) {
        method.knots = SplineMethod::kSquareRoot;
    } else if ((flags & core::kSplineKnotsUniform) != 0) {
        method.knots = SplineMethod::kUniform;
    }
    method.fit = (flags & core::kSplineFitMethod) != 0 &&
                 (method.knots != SplineMethod::kCustom || (flags & kKnotsCustom) != 0);
    return method;
}

/// How far the knots of the fit points may be from those of the groups.
enum class KnotBand : std::uint8_t {
    Strict,  ///< rule N1: relative to the last knot
    Points,  ///< as the control points: relative to the largest coordinate
};

/// The band for the knots `wanted` of a spline that had the knots `before`, or
/// none. The chords of points far from the origin are rounded as the points
/// are, by more than rule N1 allows: a spline moved there keeps its fit points,
/// since nobody changed its knots. Those of a scaled one are all times the same
/// number, which does not change the curve.
KnotBand knotBandOf(const std::vector<double>& before, const std::vector<double>& wanted) {
    if (before.empty() || before.size() != wanted.size() || !(before.front() < before.back())) {
        return KnotBand::Strict;
    }
    const double scale = (wanted.back() - wanted.front()) / (before.back() - before.front());
    const double band = kBand * std::abs(wanted.back());
    const auto isKept = [&](double old, double knot) {
        return std::abs(wanted.front() + (old - before.front()) * scale - knot) <= band;
    };
    return std::ranges::equal(before, wanted, isKept) ? KnotBand::Points : KnotBand::Strict;
}

/// True when `made` is the wanted curve, within the bands of rule N1: one for
/// the control points, one for the knots (`knotBand`). The knots Square root of
/// a spline that was scaled are those of the wanted one times a number: the
/// curve is the same.
bool isCurve(const core::Spline& made, const SplineGroups& wanted, std::int32_t knots,
             double magnitude, KnotBand knotBand) {
    if (wanted.weighted || !wanted.planar || made.degree != wanted.degree ||
        made.knots.size() != wanted.knots.size() ||
        made.controlPoints.size() != wanted.controlPoints.size()) {
        return false;
    }
    const double first = wanted.knots.front();
    const double scale =
        knots == SplineMethod::kSquareRoot
            ? (wanted.knots.back() - first) / (made.knots.back() - made.knots.front())
            : 1.0;
    const double lastKnot = std::abs(wanted.knots.back());
    const double band =
        kBand * (knotBand == KnotBand::Points ? std::max(magnitude, lastKnot) : lastKnot);
    for (std::size_t index = 0; index < made.knots.size(); ++index) {
        const double knot = first + (made.knots[index] - made.knots.front()) * scale;
        if (!(std::abs(knot - wanted.knots[index]) <= band)) {
            return false;
        }
    }
    const auto same = [&made, magnitude](const core::Vec2& left, const SplineControlPoint& right) {
        return near({left.x, left.y, made.z}, right.point, kBand * magnitude);
    };
    return std::ranges::equal(made.controlPoints, wanted.controlPoints, same);
}

/// The derivatives of a clamped curve at its two ends.
struct EndVectors {
    Point3 start{};
    Point3 end{};
};

EndVectors endVectors(int degree, const std::vector<double>& knots,
                      const std::vector<core::Vec2>& points) {
    const auto p = static_cast<std::size_t>(degree);
    const std::size_t last = points.size() - 1;
    const auto vector = [degree](const core::Vec2& from, const core::Vec2& to, double span) {
        return Point3{degree * (to.x - from.x) / span, degree * (to.y - from.y) / span, 0.0};
    };
    return {vector(points[0], points[1], knots[p + 1] - knots[1]),
            vector(points[last - 1], points[last], knots[last + p] - knots[last])};
}

EndVectors endVectors(const core::Spline& curve) {
    return endVectors(curve.degree, curve.knots, curve.controlPoints);
}

/// True when a curve leaves its end `end` towards its next control point `next`
/// in the direction `direction`, within the band of rule N1 for that point.
bool hasDirection(const core::Vec2& end, const core::Vec2& next, const core::Vec2& direction,
                  double magnitude) {
    const double length = std::hypot(direction.x, direction.y);
    const core::Vec2 unit{direction.x / length, direction.y / length};
    const double along = (next.x - end.x) * unit.x + (next.y - end.y) * unit.y;
    return along > 0.0 && hasDerivative(end, next, along, unit, magnitude);
}

/// True when the tangents of `spline`, at the ends that have one, are those of
/// the curve.
bool hasTangents(const core::Spline& curve, const SplineEntity& spline, double magnitude) {
    const std::vector<core::Vec2>& points = curve.controlPoints;
    const std::size_t last = points.size() - 1;
    const core::Vec2 start = flat(spline.startTangent);
    const core::Vec2 end = flat(spline.endTangent);
    return (spline.startTangent == Point3{} ||
            hasDirection(points[0], points[1], start, magnitude)) &&
           (spline.endTangent == Point3{} ||
            hasDirection(points[last], points[last - 1], {-end.x, -end.y}, magnitude));
}

/// True when the fit data of `spline` give the wanted curve, or any curve if
/// `anyCurve`. A tangent is a direction: if the curve has another derivative
/// with that direction there, the field takes it, as AutoCAD writes it
/// (splineGroups()). With another direction the curve is not that of the fit
/// data.
bool settleFitData(SplineEntity& spline, const SplineMethod& method, const SplineGroups& wanted,
                   bool anyCurve, KnotBand knotBand) {
    const std::optional<core::FitInput> fit =
        spline.fitPoints.empty() ? std::nullopt : fitInput(spline, method);
    if (!fit) {
        return false;
    }
    const double magnitude = largest(spline.fitPoints);
    const auto isAccepted = [&](const core::Spline& curve) {
        return curve.degree == spline.degree &&
               (anyCurve || isCurve(curve, wanted, method.knots, magnitude, knotBand));
    };
    if (const auto curve = fittedCurve(spline, *fit); curve && isAccepted(*curve)) {
        return true;
    }
    const bool hasStart = spline.startTangent != Point3{};
    const bool hasEnd = spline.endTangent != Point3{};
    for (const auto& [givenStart, givenEnd] : kGivenTangents) {
        if ((givenStart && !hasStart) || (givenEnd && !hasEnd)) {
            continue;
        }
        core::FitInput tried = *fit;
        tried.startTangent = givenStart ? std::optional{flat(spline.startTangent)} : std::nullopt;
        tried.endTangent = givenEnd ? std::optional{flat(spline.endTangent)} : std::nullopt;
        const auto curve = core::fittedSpline(tried, spline.fitPoints.front()[2]);
        if (!curve || !isAccepted(*curve) || !hasTangents(*curve, spline, magnitude)) {
            continue;
        }
        const EndVectors vectors = endVectors(*curve);  // as AutoCAD writes them
        SplineEntity settled = spline;
        settled.startTangent = hasStart ? vectors.start : Point3{};
        settled.endTangent = hasEnd ? vectors.end : Point3{};
        if (const auto again = fittedCurve(settled, *fit); again && isAccepted(*again)) {
            spline = std::move(settled);
            return true;
        }
    }
    return false;
}

/// The fit points of a curve through fit points: its points at its knots, as
/// AutoCAD has them for the spline 8C of dwg-spline-2018. Empty for a curve
/// that no fit points give.
std::vector<Point3> pointsAtKnots(const SplineGroups& curve) {
    constexpr int kFitDegree = 3;
    const auto p = static_cast<std::size_t>(kFitDegree);
    const std::size_t count = curve.controlPoints.size();
    if (curve.degree != kFitDegree || curve.weighted || !curve.planar || count <= p) {
        return {};
    }
    const std::vector<Point3> control = positionsOf(curve.controlPoints);
    std::vector<Point3> points;
    for (std::size_t index = p; index < count; ++index) {
        if (!(curve.knots[index] < curve.knots[index + 1])) {
            return {};
        }
        const auto first = control.begin() + static_cast<std::ptrdiff_t>(index - p);
        const std::vector<double> at(p, curve.knots[index]);
        Point3 point = polar(std::span{curve.knots}.subspan(index - p + 1, 2 * p),
                             {first, first + kFitDegree + 1}, at);
        point[2] = control.front()[2];
        points.push_back(point);
    }
    points.push_back(control.back());
    return points;
}

void setFitData(SplineEntity& spline, std::vector<Point3> points, const EndVectors& tangents,
                double tolerance) {
    spline.fitCount = static_cast<std::int32_t>(points.size());
    spline.fitPoints = std::move(points);
    spline.startTangent = tangents.start;
    spline.endTangent = tangents.end;
    spline.fitTolerance = tolerance;
}

/// The fit data of the group 11, with their method, if they give the curve of
/// the groups. `knotsBefore` are the knots that the spline had in the fit form.
std::optional<SplineEntity> fittedFromDocument(const Wanted& wanted, SplineMethod& method,
                                               const std::vector<double>& knotsBefore) {
    if (!wanted.curve.controlPoints.empty() && (wanted.curve.weighted || wanted.rational())) {
        return std::nullopt;  // the fit form has a place for neither
    }
    method.fit = true;
    if (method.knots == SplineMethod::kCustom) {
        method.knots = SplineMethod::kChord;  // the only ones of the old SPLINE
    }
    std::vector<Point3> points = wanted.fitPoints;
    if (method.closed && !near(points.front(), points.back(), kBand * largest(points))) {
        points.push_back(points.front());
    }
    const double tolerance =
        wanted.fitTolerance == 0.0 ? kConventionalFitTolerance : wanted.fitTolerance;
    SplineEntity fitted;
    fitted.degree = wanted.curve.degree;
    setFitData(fitted, std::move(points), {wanted.startTangent, wanted.endTangent}, tolerance);
    // With a tolerance the curve is not that of AutoCAD (decision D3 of the
    // 0.8.2), and the fit data are good all the same.
    const bool anyCurve =
        wanted.curve.controlPoints.empty() || tolerance != kConventionalFitTolerance;
    const KnotBand band = knotBandOf(knotsBefore, wanted.curve.knots);
    return settleFitData(fitted, method, wanted.curve, anyCurve, band) ? std::optional{fitted}
                                                                       : std::nullopt;
}

/// The fit data that the DXF does not have, with the knots Square root and
/// Uniform or for a closed spline of the new SPLINE: those of `before`, if it
/// has the fit form and the curve is still theirs, or the points of the curve
/// at its knots, when it was moved. std::nullopt for a curve that no fit
/// points give: it was changed. Without `before` they only confirm the method:
/// the spline has the control form, with the knots of the groups.
std::optional<SplineEntity> hiddenFit(const SplineEntity* before, const SplineGroups& curve,
                                      const SplineMethod& method,
                                      const std::vector<double>& knotsBefore) {
    const bool isHidden = method.closed || method.knots != SplineMethod::kChord;
    if (!method.fit || method.knots == SplineMethod::kCustom || !isHidden ||
        curve.controlPoints.empty()) {
        return std::nullopt;
    }
    const KnotBand band =
        before == nullptr ? KnotBand::Points : knotBandOf(knotsBefore, curve.knots);
    SplineEntity fitted;
    fitted.degree = curve.degree;
    if (before != nullptr) {
        setFitData(fitted, before->fitPoints, {before->startTangent, before->endTangent},
                   before->fitTolerance);
        if (settleFitData(fitted, method, curve, false, band)) {
            return fitted;
        }
    }
    std::vector<Point3> points = pointsAtKnots(curve);
    if (points.empty()) {
        return std::nullopt;
    }
    EndVectors vectors;
    if (method.closed) {
        points.back() = points.front();
    } else {
        std::vector<core::Vec2> control;
        control.reserve(curve.controlPoints.size());
        for (const SplineControlPoint& each : curve.controlPoints) {
            control.push_back(flat(each.point));
        }
        vectors = endVectors(curve.degree, curve.knots, control);
        if (before != nullptr && before->startTangent == Point3{}) {
            vectors.start = {};
        }
        if (before != nullptr && before->endTangent == Point3{}) {
            vectors.end = {};
        }
    }
    setFitData(fitted, std::move(points), vectors, kConventionalFitTolerance);
    return settleFitData(fitted, method, curve, false, band) ? std::optional{fitted} : std::nullopt;
}

/// The inverse of clamp(): the compact form of a closed spline, or
/// std::nullopt when the curve does not cross its seam as any other knot, and
/// no compact form gives it.
std::optional<SplineEntity> compactOf(const SplineGroups& curve) {
    const std::vector<double>& knots = curve.knots;
    if (curve.degree < 1 || curve.degree > kHighestDegree || curve.weighted || !curve.planar) {
        return std::nullopt;
    }
    const auto p = static_cast<std::size_t>(curve.degree);
    if (curve.controlPoints.size() <= 2 * p) {
        return std::nullopt;  // no more points in the ring than the degree
    }
    const std::size_t count = curve.controlPoints.size() - p;
    if (knots.front() != knots[p] || knots[p + count] != knots.back() ||
        !(knots[p] < knots[p + 1]) || !(knots[p + count - 1] < knots[p + count])) {
        return std::nullopt;
    }
    const std::vector<Point3> points = positionsOf(curve.controlPoints);
    const std::vector<Point3> lastSpan(points.end() - static_cast<std::ptrdiff_t>(p + 1),
                                       points.end());
    const double period = knots.back() - knots.front();
    SplineEntity compact;
    compact.degree = curve.degree;
    compact.periodic = true;
    compact.knots.assign(knots.begin() + static_cast<std::ptrdiff_t>(p),
                         knots.end() - static_cast<std::ptrdiff_t>(p));
    for (std::size_t index = 0; index < count; ++index) {
        Point3 point{};
        if (index + p <= count) {
            point = points[index + p];
        } else if (index + 1 == count) {
            point = points[p - 1];
        } else {
            std::vector<double> at;
            for (std::size_t each = index + 1; each <= index + p; ++each) {
                at.push_back(each <= count ? compact.knots[each]
                                           : compact.knots[each - count] + period);
            }
            point = polar(std::span{knots}.subspan(count, 2 * p), lastSpan, at);
            point[2] = points.front()[2];
        }
        compact.controlPoints.push_back({point, 1.0});
    }
    compact.knotCount = static_cast<std::int32_t>(compact.knots.size());
    compact.controlCount = static_cast<std::int32_t>(compact.controlPoints.size());

    SplineGroups again;
    again.planar = true;
    const double band = kBand * largest(points);
    const auto same = [band](const SplineControlPoint& left, const Point3& right) {
        return near(left.point, right, band);
    };
    const bool isSame =
        clamp(compact, again) && std::ranges::equal(again.controlPoints, points, same);
    return isSame ? std::optional{compact} : std::nullopt;
}

/// The application `name` of the extended data, or nullptr.
const XdataApp* applicationOf(const Xdata& xdata, std::string_view name,
                              const GroupsReader& groups) {
    const auto& handleOf = groups.context().handleOf;
    const std::optional<std::uint64_t> handle = handleOf ? handleOf("APPID", name) : std::nullopt;
    if (!handle) {
        return nullptr;
    }
    const auto found = std::ranges::find_if(
        xdata, [&handle](const XdataApp& app) { return app.application.value == *handle; });
    return found == xdata.end() ? nullptr : &*found;
}

/// The method of the fields, of which 2010 has the XDATA.
SplineMethod methodBefore(const SplineEntity& spline, const GroupsReader& groups) {
    if (groups.version() >= Version::AC1027 || spline.hasFitForm(groups.version())) {
        return splineMethod(spline, groups.version());
    }
    const Xdata& xdata = spline.common.object.xdata;
    return splineMethod(applicationOf(xdata, kSplineData, groups),
                        applicationOf(xdata, kSplineClosedData, groups));
}

/// A pair of 1070 of the XDATA of the method.
struct MethodPair {
    std::int16_t key{0};
    std::int32_t value{0};
};

XdataItem shortItem(std::int32_t value) {
    XdataItem item;
    item.code = XdataItem::kShort;
    item.shortValue = static_cast<std::int16_t>(value);
    return item;
}

/// Gives `app` the pair: with its new value, or, if it is missing, before the
/// other items, since those that the codec does not know may not be pairs.
/// `next` is the place after the pair that was set before this one.
void setPair(XdataApp& app, const MethodPair& pair, std::size_t& next) {
    if (const std::optional<std::size_t> at = pairAt(app, pair.key)) {
        app.items[*at + 1] = shortItem(pair.value);
        next = *at + 2;
        return;
    }
    app.items.insert(app.items.begin() + static_cast<std::ptrdiff_t>(next),
                     {shortItem(pair.key), shortItem(pair.value)});
    next += 2;
}

/// Gives the pairs to the application `name`. What else it holds stays, in its
/// order.
void setPairs(Xdata& xdata, std::string_view name, std::span<const MethodPair> pairs,
              GroupsReader& groups) {
    constexpr Dxf kApplication = 1001;
    const std::uint64_t handle = groups.handleOf("APPID", name);
    const auto isNamed = [handle](const XdataApp& app) {
        return app.application.value == handle;
    };
    auto app = std::ranges::find_if(xdata, isNamed);
    if (app == xdata.end()) {
        app = xdata.insert(app, XdataApp{{handleCode(kApplication), handle}, {}});
    }
    std::size_t next = 0;
    for (const MethodPair& pair : pairs) {
        setPair(*app, pair, next);
    }
    if (xdataBytes(*app) > kHighestXdataBytes) {
        groups.fail("the extended data of " + std::string{name} + " are too long");
    }
}

/// Takes the pairs away from the application `name`, and the application too if
/// it holds nothing else.
void removePairs(Xdata& xdata, std::string_view name, std::span<const MethodPair> pairs,
                 const GroupsReader& groups) {
    const XdataApp* const found = applicationOf(xdata, name, groups);
    if (found == nullptr) {
        return;
    }
    const auto app = xdata.begin() + (found - xdata.data());
    for (const MethodPair& pair : pairs) {
        if (const std::optional<std::size_t> at = pairAt(*app, pair.key)) {
            const auto first = app->items.begin() + static_cast<std::ptrdiff_t>(*at);
            app->items.erase(first, first + 2);
        }
    }
    if (app->items.empty()) {
        xdata.erase(app);
    }
}

/// The inverse of splineMethod(data, closedData), as in dwg-spline-2010: 100
/// to 102 for the fit points of 8C and for the closed 90, also 103 and 104 for
/// the closed ones; nothing for the other splines by control vertices, nor for
/// the fit form, which says its method by itself, unless the frame of the
/// control vertices is on: no group says it.
void setMethodData(SplineEntity& spline, const SplineMethod& method, bool fitForm,
                   GroupsReader& groups) {
    Xdata& xdata = spline.common.object.xdata;
    const XdataApp* const data = applicationOf(xdata, kSplineData, groups);
    const XdataApp* const closedData = applicationOf(xdata, kSplineClosedData, groups);
    if (!fitForm && splineMethod(data, closedData) == method) {
        return;
    }
    const std::int32_t frame = valueOf(data, kFrameKey, 0);
    const std::int32_t by = method.fit ? kThroughFitPoints : kByControlVertices;
    const std::array<MethodPair, 3> pairs{
        {{kMethodKey, by}, {kFrameKey, frame}, {kKnotsKey, method.knots}}};
    if (frame != 0 || (!fitForm && (method.fit || method.closed))) {
        setPairs(xdata, kSplineData, pairs, groups);
    } else {
        removePairs(xdata, kSplineData, pairs, groups);
    }
    const std::array<MethodPair, 2> closedPairs{{{kClosedKey, 1}, {kClosedKnotsKey, method.knots}}};
    if (method.closed) {
        setPairs(xdata, kSplineClosedData, closedPairs, groups);
    } else {
        removePairs(xdata, kSplineClosedData, closedPairs, groups);
    }
}

/// The method in the fields of 2013 and 2018, as in dwg-spline-2018: 9 and the
/// knots for the fit form, 13 for the closed 91; 4 and 15 for the closed 90; 0
/// and 15 for the other splines by control vertices. The fit method without
/// its points has no bit 8: no DWG of AutoCAD has it, and ACadSharp and
/// LibreDWG, as hasFitForm(), read the bit 1 alone as control points.
void setMethodFields(SplineEntity& spline, const SplineMethod& method, bool fitForm,
                     Version version) {
    if (spline.hasFitForm(version) == fitForm && splineMethod(spline, version) == method) {
        return;
    }
    constexpr std::int32_t kKnown =
        SplineEntity::kFitMethod | SplineEntity::kClosed | SplineEntity::kUseKnotMethod;
    spline.methodFlags =
        (spline.methodFlags & ~kKnown) | (method.fit ? SplineEntity::kFitMethod : 0) |
        (method.closed ? SplineEntity::kClosed : 0) | (fitForm ? SplineEntity::kUseKnotMethod : 0);
    spline.knotMethod = method.knots;
}

/// The fit form. The data of the other form are those of SplineEntity{}, as
/// BitIn leaves them.
void setFitForm(SplineEntity& spline, const SplineEntity& fitted) {
    const SplineEntity empty;
    spline.degree = fitted.degree;
    spline.rational = empty.rational;
    spline.closed = empty.closed;
    spline.periodic = empty.periodic;
    spline.knotTolerance = empty.knotTolerance;
    spline.controlTolerance = empty.controlTolerance;
    spline.weighted = empty.weighted;
    spline.knotCount = empty.knotCount;
    spline.knots = empty.knots;
    spline.controlCount = empty.controlCount;
    spline.controlPoints = empty.controlPoints;
    setFitData(spline, fitted.fitPoints, {fitted.startTangent, fitted.endTangent},
               fitted.fitTolerance);
}

/// The control form, in the same way.
void setControlForm(SplineEntity& spline, const Wanted& wanted, bool closed, bool periodic) {
    const SplineGroups& curve = wanted.curve;
    spline.degree = curve.degree;
    spline.rational = wanted.rational();
    spline.closed = closed;
    spline.periodic = periodic;
    spline.knotTolerance = wanted.knotTolerance;
    spline.controlTolerance = wanted.controlTolerance;
    spline.weighted = curve.weighted;
    spline.knotCount = static_cast<std::int32_t>(curve.knots.size());
    spline.knots = curve.knots;
    spline.controlCount = static_cast<std::int32_t>(curve.controlPoints.size());
    spline.controlPoints = curve.controlPoints;
    setFitData(spline, {}, {}, SplineEntity{}.fitTolerance);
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
    if (io.before(Version::AC1027)) {
        const Xdata& xdata = spline.common.object.xdata;
        const XdataApp* data = io.takeXdata(xdata, kSplineData);
        const XdataApp* closedData = io.takeXdata(xdata, kSplineClosedData);
        if (!method.fit) {  // the fit form says it by itself
            method = splineMethod(data, closedData);
        }
    }
    return splineGroups(spline, io.version(), method);
}

void fromGroups(SplineEntity& spline, GroupsReader& groups) {
    Wanted wanted = wantedGroups(groups);
    if (groups.failure()) {
        return;
    }
    const Version version = groups.version();
    const std::optional<SplineGroups> now =
        splineGroups(spline, version, methodBefore(spline, groups));
    if (alreadyGives(spline, now, wanted)) {
        return;
    }
    if (const char* const defect = defectOf(wanted); defect != nullptr) {
        groups.fail(defect);
        return;
    }
    SplineGroups& curve = wanted.curve;
    const bool since2013 = version >= Version::AC1027;
    const bool hadFitForm = spline.hasFitForm(version);
    const bool hadHiddenFit = since2013 && hadFitForm;
    const std::vector<double> knotsBefore = hadFitForm && now ? now->knots : std::vector<double>{};
    SplineMethod method = methodOf(curve.flags);
    const std::optional<SplineEntity> fitted =
        wanted.fitPoints.empty()
            ? hiddenFit(hadHiddenFit ? &spline : nullptr, curve, method, knotsBefore)
            : fittedFromDocument(wanted, method, knotsBefore);
    if (fitted && curve.controlPoints.empty()) {
        if (auto made = fitGroups(*fitted, method)) {
            curve = std::move(*made);
        }
    }
    if (curve.controlPoints.empty()) {
        groups.fail("its fit points give no curve");
        return;
    }
    if (!fitted && method.knots != SplineMethod::kCustom) {
        method = {false, method.closed, SplineMethod::kCustom};
    }

    const bool fitForm = fitted && !wanted.rational() &&
                         (since2013 ? hadHiddenFit || !wanted.fitPoints.empty()
                                    : method.knots == SplineMethod::kChord && !method.closed);
    if (fitForm) {
        if (wanted.knotTolerance != SplineEntity{}.knotTolerance ||
            wanted.controlTolerance != SplineEntity{}.controlTolerance) {
            groups.fail("the values of groups 42 and 43 cannot be kept through fit points");
            return;
        }
        setFitForm(spline, *fitted);
    } else {
        std::optional<SplineEntity> compact = method.closed ? compactOf(curve) : std::nullopt;
        if (method.closed && !compact) {
            method = {false, false, SplineMethod::kCustom};
        }
        const bool closed = compact || (curve.flags & core::kSplineClosed) != 0;
        const bool periodic =
            compact || (!since2013 && closed && !curve.weighted && !wanted.rational() &&
                        seamIsSmooth(curve.degree, curve.knots, curve.controlPoints));
        if (since2013 && compact) {
            curve.knots = std::move(compact->knots);
            curve.controlPoints = std::move(compact->controlPoints);
        }
        setControlForm(spline, wanted, closed, periodic);
    }

    if (since2013) {
        spline.form = SplineEntity::kControlForm;
        setMethodFields(spline, method, fitForm, version);
    } else {
        spline.form = fitForm ? SplineEntity::kFitForm : SplineEntity::kControlForm;
        if (!fitForm || !hadFitForm) {
            setMethodData(spline, method, fitForm, groups);
        }
    }
    if (!groups.failure() && !splineGroups(spline, version, methodBefore(spline, groups))) {
        groups.fail("its groups give no curve");
    }
}

}  // namespace tg::io::dwg
