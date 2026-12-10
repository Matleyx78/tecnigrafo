// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/join.hpp"

#include "solid_space/geom2d/any_curve.hpp"
#include "solid_space/geom2d/coincidence.hpp"
#include "solid_space/geom2d/ellipse.hpp"
#include "solid_space/geom2d/spline.hpp"
#include "solid_space/geom2d/spline_fit.hpp"
#include "solid_space/robust/predicates.hpp"
#include "solid_space/robust/trigonometry.hpp"
#include "solid_space_bridge.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/math.hpp"
#include "tg/core/spline.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <ranges>
#include <type_traits>
#include <utility>
#include <variant>

namespace tg::core {
namespace {

namespace g = bridge::g;
using Policy = solid_space::robust::TolerancePolicy;

struct Piece {
    PolylineVertex start;
    Vec2 end;
};

bool inDomain(Vec2 point) {
    using solid_space::robust::kMaxCoordinate;
    return std::abs(point.x) <= kMaxCoordinate && std::abs(point.y) <= kMaxCoordinate;
}

g::PolylineSegment curveOf(const Piece& piece) {
    return {bridge::toPoint(piece.start.position), bridge::toPoint(piece.end), piece.start.bulge};
}

// Use the exact direction tests in the Arc contract, rather than
// comparing the rounded endpoint positions.
bool isWholeCircle(const g::Arc& arc) {
    if (arc.sweep >= g::kFullTurn) {
        return true;
    }
    if (arc.sweep < g::kThreeQuarterTurn) {
        return false;
    }
    namespace robust = solid_space::robust;
    const auto first = robust::sinCos(arc.startAngle);
    const auto last = robust::sinCos(arc.startAngle + arc.sweep);
    const g::Point2 end{last.cosine, last.sine};
    return robust::orient2d({}, {first.cosine, first.sine}, end) != robust::Sign::negative &&
           robust::orient2d({}, {first.sine, -first.cosine}, end) != robust::Sign::negative;
}

std::optional<g::Endpoints> arcEnds(const g::Arc& arc) {
    const auto ends = g::endpoints(arc);
    if (!ends.hasValue() || isWholeCircle(arc)) {
        return std::nullopt;
    }
    const auto& result = ends.value();
    if (!inDomain(bridge::fromPoint(result.start)) || !inDomain(bridge::fromPoint(result.end))) {
        return std::nullopt;
    }
    return result;
}

std::vector<Piece> piecesOf(const Entity& entity, const Policy& policy) {
    std::vector<Piece> pieces;
    if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        if (polyline->isClosed()) {
            return {};
        }
        for (std::size_t i = 0; i < polyline->segmentCount(); ++i) {
            const auto segment = polyline->segment(i);
            const auto curve = bridge::pieceOf(segment);
            const auto straight = g::isStraight(curve, policy);
            if (!straight.hasValue()) {
                return {};
            }
            if (segment.start == segment.end) {
                continue;
            }
            auto vertex = polyline->vertices()[i];
            vertex.bulge = straight.value() ? 0.0 : curve.bulge;
            if (vertex.startWidth == 0.0 && vertex.endWidth == 0.0) {
                vertex.startWidth = polyline->constantWidth();
                vertex.endWidth = polyline->constantWidth();
            }
            pieces.push_back({vertex, segment.end});
        }
    } else if (const auto* line = std::get_if<Line>(&entity)) {
        if (inDomain(line->start) && inDomain(line->end) && line->start != line->end) {
            pieces.push_back({PolylineVertex{line->start}, line->end});
        }
    } else if (std::holds_alternative<Arc>(entity)) {
        const auto curve = bridge::curveOf(entity);
        if (!curve) {
            return {};
        }
        const auto& arc = std::get<g::Arc>(*curve);
        if (const auto ends = arcEnds(arc)) {
            Piece piece{{bridge::fromPoint(ends->start), tg::core::tan(arc.sweep / 4.0)},
                        bridge::fromPoint(ends->end)};
            const auto straight = g::isStraight(curveOf(piece), policy);
            if (straight.hasValue()) {
                if (straight.value()) {
                    piece.start.bulge = 0.0;
                }
                pieces.push_back(piece);
            }
        }
    }
    return pieces;
}

void reverse(std::vector<Piece>& pieces) {
    std::ranges::reverse(pieces);
    for (auto& piece : pieces) {
        std::swap(piece.start.position, piece.end);
        std::swap(piece.start.startWidth, piece.start.endWidth);
        piece.start.bulge = -piece.start.bulge;
    }
}

bool checkPieces(std::vector<Piece>& pieces) {
    std::erase_if(pieces, [](const Piece& piece) { return piece.start.position == piece.end; });
    return !pieces.empty() && std::ranges::all_of(pieces, [](const Piece& piece) {
        return g::magnitude(curveOf(piece)).hasValue();
    });
}

std::optional<JoinResult> joinChain(std::span<const Entity> entities, const ToleranceRule& rule,
                                    const Policy& policy) {
    auto chain = piecesOf(entities.front(), policy);
    if (!checkPieces(chain)) {
        return std::nullopt;
    }
    std::vector<std::vector<Piece>> candidates;
    candidates.reserve(entities.size() - 1);
    for (const auto& entity : entities.subspan(1)) {
        candidates.push_back(piecesOf(entity, policy));
    }

    JoinResult result;
    bool closed = false;
    for (const bool tail : {true, false}) {
        while (!closed) {
            bool added = false;
            const Vec2 free = tail ? chain.back().end : chain.front().start.position;
            for (std::size_t i = 0; i < candidates.size(); ++i) {
                const auto& candidate = candidates[i];
                if (candidate.empty()) {
                    continue;
                }
                const bool atStart = rule.coincident(free, candidate.front().start.position);
                if (!atStart && !rule.coincident(free, candidate.back().end)) {
                    continue;
                }
                auto oriented = candidate;
                if (atStart != tail) {
                    reverse(oriented);
                }
                auto joined = tail ? chain : oriented;
                const auto& following = tail ? oriented : chain;
                joined.back().end = following.front().start.position;
                joined.insert(joined.end(), following.begin(), following.end());

                const Vec2 first = joined.front().start.position;
                const bool closes = rule.coincident(first, joined.back().end);
                if (closes) {
                    joined.back().end = first;
                }
                if (!checkPieces(joined)) {
                    continue;
                }
                closed = closes;
                chain = std::move(joined);
                candidates[i].clear();
                result.consumed.push_back(i + 1);
                added = true;
                break;
            }
            if (!added) {
                break;
            }
        }
    }

    if (result.consumed.empty()) {
        return std::nullopt;
    }
    std::vector<PolylineVertex> vertices;
    vertices.reserve(chain.size() + (closed ? 0 : 1));
    const double width = chain.front().start.startWidth;
    const bool constantWidth = std::ranges::all_of(chain, [width](const Piece& piece) {
        return piece.start.startWidth == width && piece.start.endWidth == width;
    });
    for (const auto& piece : chain) {
        vertices.push_back(piece.start);
    }
    if (!closed) {
        vertices.push_back(PolylineVertex{chain.back().end});
    }
    Polyline polyline{std::move(vertices), closed};
    if (constantWidth) {
        polyline.setConstantWidth(width);
    }
    if (const auto* source = std::get_if<Polyline>(&entities.front())) {
        polyline.setContinuousLinetype(source->continuousLinetype());
        result.source = std::move(polyline);
    } else {
        result.created = std::move(polyline);
    }
    return result;
}

std::optional<JoinResult> joinLines(std::span<const Entity> entities, const Policy& policy,
                                    bool sourceOnly) {
    const auto& line = std::get<Line>(entities.front());
    const g::Segment source{bridge::toPoint(line.start), bridge::toPoint(line.end)};
    std::vector<g::Segment> others;
    JoinResult result;
    for (std::size_t i = 1; i < entities.size(); ++i) {
        if (const auto* other = std::get_if<Line>(&entities[i])) {
            const g::Segment segment{bridge::toPoint(other->start), bridge::toPoint(other->end)};
            const auto aligned = g::areAligned(source, segment, policy);
            if (aligned.hasValue() && aligned.value()) {
                others.push_back(segment);
                result.consumed.push_back(i);
                continue;
            }
        }
        if (!sourceOnly) {
            return std::nullopt;
        }
    }
    if (others.empty()) {
        return std::nullopt;
    }
    const auto joined = g::joinAligned(source, others);
    if (!joined.hasValue()) {
        return std::nullopt;
    }
    const auto& segment = joined.value();
    result.source = Line{bridge::fromPoint(segment.start), bridge::fromPoint(segment.end)};
    return result;
}

std::optional<JoinResult> joinArcs(std::span<const Entity> entities, const Policy& policy,
                                   bool sourceOnly, bool close) {
    const auto sourceCurve = bridge::curveOf(entities.front());
    if (!sourceCurve) {
        return std::nullopt;
    }
    const auto& source = std::get<Arc>(entities.front());
    const auto& arc = std::get<g::Arc>(*sourceCurve);
    if (!arcEnds(arc)) {
        return std::nullopt;
    }

    JoinResult result;
    double farthest = arc.sweep;
    for (std::size_t i = 1; i < entities.size(); ++i) {
        if (std::holds_alternative<Arc>(entities[i])) {
            const auto other = bridge::curveOf(entities[i]);
            if (other && arcEnds(std::get<g::Arc>(*other))) {
                const auto same = g::onSameCircle(*sourceCurve, *other, policy);
                if (same.hasValue() && same.value()) {
                    const auto& candidate = std::get<g::Arc>(*other);
                    const double start = normalizeAngle(candidate.startAngle - arc.startAngle);
                    farthest = std::max(farthest, start + candidate.sweep);
                    result.consumed.push_back(i);
                    continue;
                }
            }
        }
        if (!sourceOnly) {
            return std::nullopt;
        }
    }
    if (!close && result.consumed.empty()) {
        return std::nullopt;
    }
    const double end = normalizeAngle(arc.startAngle + farthest);
    if (close || farthest >= g::kFullTurn || end == arc.startAngle) {
        result.created = Circle{source.center, source.radius};
        result.formsCircle = !close;
    } else {
        result.source = Arc{source.center, source.radius, source.startAngle, end};
    }
    return result;
}

// ---------------------------------------------------------------------------
// Elliptical arcs of one ellipse (docs/tappe/0.8.2/PT21-join.md, point 1)

bool isWholeEllipse(const Ellipse& ellipse) {
    return parameterSpan(ellipse) == kTwoPi;
}

/// The ends of an elliptical arc that joins, from solid-space: std::nullopt
/// for a whole ellipse and for one that solid-space refuses.
std::optional<g::Endpoints> ellipticalArcEnds(const Ellipse& ellipse) {
    if (isWholeEllipse(ellipse)) {
        return std::nullopt;
    }
    const auto ends = g::endpoints(bridge::ellipseOf(ellipse));
    if (!ends.hasValue()) {
        return std::nullopt;
    }
    return ends.value();
}

/// The parameter of `point` on the carrying ellipse of `source`, read in the
/// coordinates of the axes of the source: with d = point - centre,
/// d = cos t * a + sin t * b, so tan t = (d . perp(a)) / (ratio * (d . a)).
double parameterOn(const Ellipse& source, const Vec2& point) {
    const Vec2 d = point - source.center;
    return solid_space::robust::atan2(dot(d, source.majorAxis.perpendicular()),
                                      source.ratio * dot(d, source.majorAxis));
}

/// The arc from the start of the source, counterclockwise, that the source
/// and `other` cover, both on the same ellipse: the largest offset reached
/// from the start of the source. The ends of `other` are those of solid-space,
/// carried onto the parameters of the source; an end that coincides with an
/// end of the source by the tolerance rule takes the parameter of that end, so
/// that arcs that meet are not split by the rounding of the mapping.
double reachOf(const Ellipse& source, const g::Endpoints& sourceEnds, const g::Endpoints& otherEnds,
               const ToleranceRule& rule) {
    const Vec2 first = bridge::fromPoint(sourceEnds.start);
    const Vec2 last = bridge::fromPoint(sourceEnds.end);
    const double span = parameterSpan(source);
    const auto offsetOf = [&](const Vec2& point) {
        return normalizeAngle(parameterOn(source, point) - source.startParameter);
    };
    const Vec2 start = bridge::fromPoint(otherEnds.start);
    const Vec2 end = bridge::fromPoint(otherEnds.end);
    double startOffset = 0.0;
    if (rule.coincident(start, last)) {
        startOffset = span;
    } else if (!rule.coincident(start, first)) {
        startOffset = offsetOf(start);
    }
    double endOffset = span;
    if (rule.coincident(end, first)) {
        endOffset = 0.0;
    } else if (!rule.coincident(end, last)) {
        endOffset = offsetOf(end);
    }
    if (endOffset <= startOffset) {
        endOffset += kTwoPi;
    }
    return endOffset;
}

std::optional<JoinResult> joinEllipticalArcs(std::span<const Entity> entities,
                                             const ToleranceRule& rule, const Policy& policy,
                                             bool sourceOnly, bool close) {
    const auto& source = std::get<Ellipse>(entities.front());
    const auto sourceEnds = ellipticalArcEnds(source);
    if (!sourceEnds) {
        return std::nullopt;
    }
    const g::Ellipse sourceCurve = bridge::ellipseOf(source);

    JoinResult result;
    double farthest = parameterSpan(source);
    for (std::size_t i = 1; i < entities.size(); ++i) {
        if (const auto* other = std::get_if<Ellipse>(&entities[i])) {
            if (const auto otherEnds = ellipticalArcEnds(*other)) {
                const auto same = g::onSameEllipse(sourceCurve, bridge::ellipseOf(*other), policy);
                if (same.hasValue() && same.value()) {
                    farthest = std::max(farthest, reachOf(source, *sourceEnds, *otherEnds, rule));
                    result.consumed.push_back(i);
                    continue;
                }
            }
        }
        if (!sourceOnly) {
            return std::nullopt;
        }
    }
    if (!close && result.consumed.empty()) {
        return std::nullopt;
    }
    const double start = normalizeAngle(source.startParameter);
    const double end = normalizeAngle(source.startParameter + farthest);
    Ellipse joined = source;
    if (close || farthest >= kTwoPi || end == start) {
        // A whole ellipse, without the question of the circle (J1 of
        // autocad-curve-modifica-2): formsCircle stays false.
        joined.startParameter = 0.0;
        joined.endParameter = kTwoPi;
    } else {
        joined.endParameter = end;
    }
    result.source = joined;
    return result;
}

// ---------------------------------------------------------------------------
// A chain of curves into one spline (docs/tappe/0.8.2/PT21-join.md, point 2)

/// A piece of an entity as it enters joinToSpline(), with its ends from
/// endpoints() of solid-space, in its own direction.
struct CurvePiece {
    g::JoinedCurve curve;
    Vec2 start;
    Vec2 end;
};

std::optional<g::Endpoints> endsOf(const g::JoinedCurve& curve) {
    return std::visit(
        [](const auto& kind) -> std::optional<g::Endpoints> {
            using Kind = std::decay_t<decltype(kind)>;
            const auto ends = [&kind] {
                if constexpr (std::is_same_v<Kind, g::Ellipse> || std::is_same_v<Kind, g::Spline>) {
                    return g::endpoints(kind);
                } else {
                    return g::endpoints(g::Curve{kind});
                }
            }();
            if (!ends.hasValue()) {
                return std::nullopt;
            }
            return ends.value();
        },
        curve);
}

/// The curves with which an entity enters a joined spline: a line, an arc,
/// an elliptical arc, an open spline, or the segments of an open polyline in
/// their order (bridge::anyPiecesOf), the segments of length zero left out.
/// Empty for any other entity, for a closed curve (a whole circle, a whole
/// ellipse, a closed polyline or spline) and for a spline that solid-space
/// refuses (decision D12).
std::vector<g::JoinedCurve> joinedCurvesOf(const Entity& entity) {
    std::vector<g::JoinedCurve> curves;
    if (const auto* line = std::get_if<Line>(&entity)) {
        curves.emplace_back(g::Segment{bridge::toPoint(line->start), bridge::toPoint(line->end)});
    } else if (std::holds_alternative<Arc>(entity)) {
        const auto curve = bridge::curveOf(entity);
        if (!curve || !arcEnds(std::get<g::Arc>(*curve))) {
            return {};
        }
        curves.emplace_back(std::get<g::Arc>(*curve));
    } else if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        if (polyline->isClosed()) {
            return {};
        }
        for (const auto& piece : bridge::anyPiecesOf(*polyline)) {
            const auto& segment = std::get<g::PolylineSegment>(piece);
            if (bridge::fromPoint(segment.start) != bridge::fromPoint(segment.end)) {
                curves.emplace_back(segment);
            }
        }
    } else if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        if (isWholeEllipse(*ellipse)) {
            return {};
        }
        curves.emplace_back(bridge::ellipseOf(*ellipse));
    } else if (const auto* spline = std::get_if<Spline>(&entity)) {
        if (!supported(*spline) || !acceptedBySolidSpace(*spline) || isClosed(*spline)) {
            return {};
        }
        curves.emplace_back(bridge::splineOf(*spline));
    }
    return curves;
}

/// The pieces of an entity that joins into a spline, each accepted by
/// joinToSpline() of solid-space on its own, so that a chain is refused only
/// for what the pieces make together. Empty when the entity does not join.
std::vector<CurvePiece> curvePiecesOf(const Entity& entity) {
    std::vector<CurvePiece> pieces;
    for (auto& curve : joinedCurvesOf(entity)) {
        const g::ChainPiece alone{curve, false};
        if (!g::joinToSpline(std::span{&alone, 1}).hasValue()) {
            return {};
        }
        const auto ends = endsOf(curve);
        if (!ends) {
            return {};
        }
        pieces.push_back(
            {std::move(curve), bridge::fromPoint(ends->start), bridge::fromPoint(ends->end)});
    }
    return pieces;
}

/// An entity of the chain, taken in its direction or reversed.
struct Link {
    std::size_t index;
    bool reversed;
};

/// True when the source or a consumed entity is a spline or an elliptical
/// arc: a multiple JOIN gives a spline only then (docs/adr/0060, point 4).
bool holdsCurve(std::span<const Entity> entities, const JoinResult& result) {
    const auto isCurve = [&entities](std::size_t index) {
        return std::holds_alternative<Spline>(entities[index]) ||
               std::holds_alternative<Ellipse>(entities[index]);
    };
    return isCurve(0) || std::ranges::any_of(result.consumed, isCurve);
}

bool hasCurve(std::span<const Entity> entities) {
    return std::ranges::any_of(entities, [](const Entity& entity) {
        return std::holds_alternative<Spline>(entity) || std::holds_alternative<Ellipse>(entity);
    });
}
}  // namespace

std::optional<JoinResult> joinIntoSpline(std::span<const Entity> entities,
                                         const ToleranceRule& rule) {
    if (entities.empty()) {
        return std::nullopt;
    }
    std::vector<std::vector<CurvePiece>> pieces;
    pieces.reserve(entities.size());
    for (const auto& entity : entities) {
        pieces.push_back(curvePiecesOf(entity));
    }
    if (pieces.front().empty()) {
        return std::nullopt;
    }

    // The chain grows from the source, first from its end and then from its
    // start, as the chain of polylines (docs/REGOLE-NUMERICHE.md, section 4,
    // "JOIN", points 1 and 2).
    std::deque<Link> chain{{0, false}};
    Vec2 head = pieces.front().front().start;
    Vec2 tail = pieces.front().back().end;
    std::vector<bool> used(entities.size(), false);
    used.front() = true;
    JoinResult result;
    bool closed = false;
    for (const bool atTail : {true, false}) {
        while (!closed) {
            bool added = false;
            const Vec2 free = atTail ? tail : head;
            for (std::size_t i = 1; i < entities.size(); ++i) {
                if (used[i] || pieces[i].empty()) {
                    continue;
                }
                const Vec2 start = pieces[i].front().start;
                const Vec2 end = pieces[i].back().end;
                const bool atStart = rule.coincident(free, start);
                if (!atStart && !rule.coincident(free, end)) {
                    continue;
                }
                const bool reversed = atStart != atTail;
                if (atTail) {
                    chain.push_back({i, reversed});
                    tail = reversed ? start : end;
                } else {
                    chain.push_front({i, reversed});
                    head = reversed ? end : start;
                }
                used[i] = true;
                result.consumed.push_back(i);
                closed = rule.coincident(head, tail);
                added = true;
                break;
            }
            if (!added) {
                break;
            }
        }
    }
    if (result.consumed.empty()) {
        return std::nullopt;
    }

    std::vector<g::ChainPiece> chainPieces;
    for (const auto& link : chain) {
        const auto& entityPieces = pieces[link.index];
        if (link.reversed) {
            for (const auto& piece : std::views::reverse(entityPieces)) {
                chainPieces.push_back({piece.curve, true});
            }
        } else {
            for (const auto& piece : entityPieces) {
                chainPieces.push_back({piece.curve, false});
            }
        }
    }
    const auto joined = g::joinToSpline(chainPieces);
    if (!joined.hasValue()) {
        return std::nullopt;
    }
    const auto* source = std::get_if<Spline>(&entities.front());
    Spline spline =
        bridge::splineFrom(joined.value(), kSplinePlanar, source != nullptr ? source->z : 0.0);
    if (source != nullptr) {
        result.source = std::move(spline);
    } else {
        result.created = std::move(spline);
    }
    return result;
}

std::optional<JoinResult> join(std::span<const Entity> entities, const ToleranceRule& rule) {
    if (entities.size() < 2) {
        return std::nullopt;
    }
    const auto policy = bridge::policyOf(rule);
    if (std::holds_alternative<Line>(entities.front())) {
        if (auto result = joinLines(entities, policy, false)) {
            return result;
        }
    } else if (std::holds_alternative<Arc>(entities.front())) {
        if (auto result = joinArcs(entities, policy, false, false)) {
            return result;
        }
    } else if (std::holds_alternative<Ellipse>(entities.front())) {
        if (auto result = joinEllipticalArcs(entities, rule, policy, false, false)) {
            return result;
        }
    }
    if (hasCurve(entities)) {
        if (auto result = joinIntoSpline(entities, rule); result && holdsCurve(entities, *result)) {
            return result;
        }
    }
    return joinChain(entities, rule, policy);
}

std::optional<JoinResult> joinToSource(std::span<const Entity> entities, const ToleranceRule& rule,
                                       bool close) {
    if (entities.empty()) {
        return std::nullopt;
    }
    const auto policy = bridge::policyOf(rule);
    if (std::holds_alternative<Line>(entities.front())) {
        return joinLines(entities, policy, true);
    }
    if (std::holds_alternative<Arc>(entities.front())) {
        return joinArcs(entities, policy, true, close);
    }
    if (std::holds_alternative<Ellipse>(entities.front())) {
        return joinEllipticalArcs(entities, rule, policy, true, close);
    }
    if (std::holds_alternative<Spline>(entities.front())) {
        return joinIntoSpline(entities, rule);
    }
    return joinChain(entities, rule, policy);
}

}  // namespace tg::core
