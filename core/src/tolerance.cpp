// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/tolerance.hpp"

#include "solid_space/geom2d/coincidence.hpp"
#include "solid_space/geom2d/ellipse.hpp"
#include "solid_space/geom2d/spline.hpp"
#include "solid_space_bridge.hpp"
#include "tg/core/bbox.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/math.hpp"
#include "tg/core/spline.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <optional>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

/// The length in metres of each INSUNITS value, by index (docs/adr/0036,
/// point 1). Each literal is the double nearest the exact definition; the
/// US survey units are quotients of exact integers, rounded once.
constexpr std::array<double, Document::kMaxUnits + 1> kUnitInMeters{
    0.001,                  // 0: no unit, as millimetres
    0.0254,                 // 1: inches
    0.3048,                 // 2: feet
    1609.344,               // 3: miles
    0.001,                  // 4: millimetres
    0.01,                   // 5: centimetres
    1.0,                    // 6: metres
    1000.0,                 // 7: kilometres
    2.54e-8,                // 8: microinches
    2.54e-5,                // 9: mils
    0.9144,                 // 10: yards
    1e-10,                  // 11: angstroms
    1e-9,                   // 12: nanometres
    1e-6,                   // 13: microns
    0.1,                    // 14: decimetres
    10.0,                   // 15: decametres
    100.0,                  // 16: hectometres
    1e9,                    // 17: gigametres
    149597870700.0,         // 18: astronomical units (IAU)
    9460730472580800.0,     // 19: light years (IAU)
    3.0856775814913673e16,  // 20: parsecs, 648000/pi astronomical units
    1200.0 / 3937.0,        // 21: US survey feet
    100.0 / 3937.0,         // 22: US survey inches
    3600.0 / 3937.0,        // 23: US survey yards
    6336000.0 / 3937.0,     // 24: US survey miles
};

// Used only by the assertions, absent in Release.
[[maybe_unused]] bool validUnits(int units) {
    return units >= 0 && units <= Document::kMaxUnits;
}

/// geom2d's answer, or false when it refuses the data (beyond its domain):
/// what cannot be judged is kept, never dropped (docs/adr/0006).
bool degenerate(const bridge::g::Curve& curve, const ToleranceRule& rule) {
    const auto answer = bridge::g::isDegenerate(curve, bridge::policyOf(rule));
    return answer.hasValue() && answer.value();
}

// ---------------------------------------------------------------------------
// Ellipses and splines (docs/tappe/0.8.2/PT18-trim-extend.md, point 4)

namespace g = bridge::g;

/// How many times curveDiameter() halves the pieces at most: 2^8 pieces.
/// Beyond, the curve stays non-degenerate (what cannot be judged is kept).
constexpr int kMaxHalvings = 8;

/// The largest distance between a point of `a` and a point of `b`: the
/// farthest corners. An upper bound of the distance of any two of their
/// points.
double farthest(const BBox& a, const BBox& b) {
    const double dx = std::max(a.max().x - b.min().x, b.max().x - a.min().x);
    const double dy = std::max(a.max().y - b.min().y, b.max().y - a.min().y);
    return std::hypot(dx, dy);
}

/// Two bounds of the diameter of a curve, the largest distance between two
/// of its points.
struct DiameterBounds {
    double lower{0.0};
    double upper{0.0};
};

/// The diameter of the curve of parameters [first, last], between two
/// bounds: below, the farthest two of its points at the ends of its pieces
/// (`pointAt`); above, the farthest corners of the boxes that hold the
/// pieces (`boxOf(from, to)`). The pieces are halved until the upper bound is
/// within `epsilon`, the lower one beyond it, or the two within `epsilon` of
/// each other: in that band the answer is free (docs/adr/0036, point 5).
/// std::nullopt when a point or a box cannot be had, or after kMaxHalvings.
template <typename PointAt, typename BoxOf>
std::optional<DiameterBounds> curveDiameter(double first, double last, double epsilon,
                                            PointAt pointAt, BoxOf boxOf) {
    std::vector<double> ends{first, last};
    for (int halving = 0; halving <= kMaxHalvings; ++halving) {
        std::vector<BBox> boxes;
        for (std::size_t k = 0; k + 1 < ends.size(); ++k) {
            const std::optional<BBox> box = boxOf(ends[k], ends[k + 1]);
            if (!box) {
                return std::nullopt;
            }
            boxes.push_back(*box);
        }
        DiameterBounds bounds;
        for (std::size_t i = 0; i < boxes.size(); ++i) {
            for (std::size_t j = i; j < boxes.size(); ++j) {
                bounds.upper = std::max(bounds.upper, farthest(boxes[i], boxes[j]));
            }
        }
        std::vector<Vec2> points;
        for (const double u : ends) {
            const std::optional<Vec2> point = pointAt(u);
            if (!point) {
                return std::nullopt;
            }
            points.push_back(*point);
        }
        for (std::size_t i = 0; i < points.size(); ++i) {
            for (std::size_t j = i + 1; j < points.size(); ++j) {
                bounds.lower = std::max(bounds.lower, distance(points[i], points[j]));
            }
        }
        if (bounds.upper <= epsilon || bounds.lower > epsilon ||
            bounds.upper - bounds.lower <= epsilon) {
            return bounds;
        }
        std::vector<double> halved{ends.front()};
        for (std::size_t k = 0; k + 1 < ends.size(); ++k) {
            const double middle = ends[k] + ((ends[k + 1] - ends[k]) / 2.0);
            if (middle > ends[k] && middle < ends[k + 1]) {
                halved.push_back(middle);
            }
            halved.push_back(ends[k + 1]);
        }
        if (halved.size() == ends.size()) {
            return std::nullopt;  // the parameters cannot be halved any more
        }
        ends = std::move(halved);
    }
    return std::nullopt;
}

/// Whether the curve is degenerate under epsilon of its magnitude: the
/// upper bound of its diameter within it.
bool degenerateBy(const std::optional<DiameterBounds>& bounds, double epsilon) {
    return bounds.has_value() && bounds->upper <= epsilon;
}

/// An ellipse or an elliptical arc. The whole ellipse has diameter 2 |a|,
/// exactly; an arc, whose diameter has no closed form, by curveDiameter() on
/// its parameters with the exact boxes of its pieces (boundingBox()). Data
/// that solid-space refuses are not degenerate; an arc it reduces to a single
/// point (degenerateCurve) is.
bool degenerateEllipse(const Ellipse& ellipse, const ToleranceRule& rule) {
    if (!supported(ellipse)) {
        return false;
    }
    const g::Ellipse curve = bridge::ellipseOf(ellipse);
    const auto ends = g::endpoints(curve);
    if (!ends.hasValue()) {
        return ends.diagnosis().code == g::DiagnosisCode::degenerateCurve;
    }
    const auto magnitude = g::magnitude(curve);
    if (!magnitude.hasValue()) {
        return false;
    }
    const double epsilon = rule.epsilon(magnitude.value());
    const double span = parameterSpan(ellipse);
    if (span == kTwoPi) {
        return 2.0 * std::hypot(ellipse.majorAxis.x, ellipse.majorAxis.y) <= epsilon;
    }
    const double first = ellipse.startParameter;
    const double last = first + span;
    const auto pointOf = [&ellipse](double t) -> std::optional<Vec2> {
        return pointAt(ellipse, t);
    };
    const auto boxOf = [&ellipse](double from, double to) -> std::optional<BBox> {
        Ellipse piece = ellipse;
        piece.startParameter = from;
        piece.endParameter = to;
        return boundingBox(piece);
    };
    return degenerateBy(curveDiameter(first, last, epsilon, pointOf, boxOf), epsilon);
}

/// A spline that solid-space accepts (decision D12), by curveDiameter() on
/// its domain, with pointAt() of solid-space for the points and bounds() of
/// solid-space for the boxes, of the whole curve and of its pieces (part()).
/// A spline solid-space refuses is not degenerate.
bool degenerateSpline(const Spline& spline, const ToleranceRule& rule) {
    if (!supported(spline) || !acceptedBySolidSpace(spline)) {
        return false;
    }
    const g::Spline curve = bridge::splineOf(spline);
    const auto magnitude = g::magnitude(curve);
    if (!magnitude.hasValue()) {
        return false;
    }
    const double epsilon = rule.epsilon(magnitude.value());
    const std::array<double, 2> range = domain(spline);
    const double first = range[0];
    const double last = range[1];
    const bool closed = isClosed(spline);
    const auto pointOf = [&curve](double u) -> std::optional<Vec2> {
        const auto point = g::pointAt(curve, u);
        if (!point.hasValue()) {
            return std::nullopt;
        }
        return bridge::fromPoint(point.value());
    };
    const auto boxOf = [&curve, &pointOf, first, last, closed](double from,
                                                               double to) -> std::optional<BBox> {
        const auto box = [](const g::AxisBox& found) {
            return BBox{bridge::fromPoint(found.min), bridge::fromPoint(found.max)};
        };
        if (from == first && to == last) {
            const auto whole = g::bounds(curve);
            return whole.hasValue() ? std::optional<BBox>{box(whole.value())} : std::nullopt;
        }
        const g::SplinePosition start{from == first ? g::Location::atStart : g::Location::inside,
                                      from};
        // The end of a closed spline is its start (spline.hpp, SplinePosition).
        g::SplinePosition end{g::Location::inside, to};
        if (to == last) {
            end = closed ? g::SplinePosition{g::Location::atStart, first}
                         : g::SplinePosition{g::Location::atEnd, last};
        }
        const auto piece = g::part(curve, start, end);
        if (!piece.hasValue()) {
            if (piece.diagnosis().code != g::DiagnosisCode::degenerateCurve) {
                return std::nullopt;
            }
            // A piece that is a single point: its box is that point.
            const std::optional<Vec2> point = pointOf(from);
            return point ? std::optional<BBox>{BBox{*point, *point}} : std::nullopt;
        }
        const auto found = g::bounds(piece.value());
        return found.hasValue() ? std::optional<BBox>{box(found.value())} : std::nullopt;
    };
    return degenerateBy(curveDiameter(first, last, epsilon, pointOf, boxOf), epsilon);
}

}  // namespace

double unitInMeters(int units) {
    assert(validUnits(units));
    return kUnitInMeters.at(static_cast<std::size_t>(units));
}

ToleranceRule::ToleranceRule(int units) : m_units(units) {
    assert(validUnits(units));
}

ToleranceRule ToleranceRule::of(const Document& document) {
    return ToleranceRule{document.units()};
}

int ToleranceRule::units() const {
    return m_units;
}

double ToleranceRule::epsilon(double magnitude) const {
    return bridge::policyOf(*this).epsilon(magnitude);
}

bool ToleranceRule::coincident(const Vec2& a, const Vec2& b) const {
    return bridge::policyOf(*this).coincident(bridge::toPoint(a), bridge::toPoint(b));
}

bool isDegenerate(const Entity& entity, const ToleranceRule& rule) {
    if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        return degenerateEllipse(*ellipse, rule);
    }
    if (const auto* spline = std::get_if<Spline>(&entity)) {
        return degenerateSpline(*spline, rule);
    }
    const std::optional<bridge::g::Curve> curve = bridge::curveOf(entity);
    return curve && degenerate(*curve, rule);
}

bool isDegenerate(const PolylineSegment& segment, const ToleranceRule& rule) {
    return degenerate(bridge::g::Curve{bridge::pieceOf(segment)}, rule);
}

}  // namespace tg::core
