// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/intersections.hpp"

#include "solid_space/geom2d/any_curve.hpp"
#include "solid_space/geom2d/ellipse.hpp"
#include "solid_space/geom2d/intersection.hpp"
#include "solid_space/geom2d/side.hpp"
#include "solid_space/robust/trigonometry.hpp"
#include "solid_space_bridge.hpp"
#include "tg/core/arc_geometry.hpp"
#include "tg/core/curve_parts.hpp"
#include "tg/core/math.hpp"
#include "tg/core/proximity.hpp"
#include "tg/core/spline.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

namespace g = bridge::g;

constexpr std::size_t kNone = std::numeric_limits<std::size_t>::max();

// ---------------------------------------------------------------------------
// The curves of an entity, with the part of each that takes part

/// Which points off a piece belong to the entity (docs/adr/0035, point 1):
/// the points before its start, after its end, or neither.
struct Reach {
    bool before{false};
    bool after{false};

    [[nodiscard]] bool extended() const { return before || after; }
};

/// The pieces of an entity, in order, and how far each reaches. An ellipse
/// and a spline have one piece and no curve of curves.hpp: their curve comes
/// from bridge::anyCurveOf(), and `pieces` stays empty.
struct EntityCurves {
    std::vector<g::Curve> pieces;
    std::vector<Reach> reach;  ///< one per piece
    /// For a polyline: segment i is followed by i + 1, and the last by 0 when
    /// closed. Other entities have a single piece.
    bool closed{false};
    /// Some pieces reach beyond themselves and others do not: an open
    /// polyline of more than one segment, extended.
    bool mixed{false};
    /// Pieces that are exactly a point: solid-space refuses them and they
    /// meet nothing (they do not separate their neighbours).
    std::vector<bool> isPoint;

    [[nodiscard]] std::size_t size() const { return reach.size(); }

    [[nodiscard]] bool empty() const { return reach.empty(); }

    /// The extension of piece i in a call where it is the host.
    [[nodiscard]] g::Extension extensionOf(std::size_t i) const {
        return reach[i].extended() ? g::Extension::extended : g::Extension::none;
    }

    /// The single extension of all the pieces in a call where they are the
    /// cutters: extended when any reaches beyond itself; the points that
    /// this adds to the others are filtered out by allows().
    [[nodiscard]] g::Extension cutterExtension() const {
        return std::ranges::any_of(reach, &Reach::extended) ? g::Extension::extended
                                                            : g::Extension::none;
    }

    /// Whether a point at `location` of piece i belongs to the entity.
    [[nodiscard]] bool allows(std::size_t i, g::Location location) const {
        switch (location) {
            case g::Location::beforeStart:
                return reach[i].before;
            case g::Location::afterEnd:
                return reach[i].after;
            case g::Location::atStart:
            case g::Location::inside:
            case g::Location::atEnd:
                return true;
        }
        return false;
    }

    /// The piece that follows piece i, skipping pieces that are exactly a
    /// point; kNone at the end of an open polyline.
    [[nodiscard]] std::size_t next(std::size_t i) const {
        for (std::size_t step = 1; step < size(); ++step) {
            const std::size_t j = i + step;
            if (j >= size() && !closed) {
                return kNone;
            }
            const std::size_t k = j % size();
            if (!isPoint[k]) {
                return k;
            }
        }
        return kNone;
    }

    /// The piece before piece i, in the same way.
    [[nodiscard]] std::size_t previous(std::size_t i) const {
        for (std::size_t step = 1; step < size(); ++step) {
            if (step > i && !closed) {
                return kNone;
            }
            const std::size_t k = (i + size() - step) % size();
            if (!isPoint[k]) {
                return k;
            }
        }
        return kNone;
    }
};

bool isExactlyAPoint(const g::Curve& curve) {
    const auto ends = g::endpoints(curve);
    return !ends.hasValue() && ends.diagnosis().code == g::DiagnosisCode::degenerateCurve;
}

EntityCurves curvesOf(const Entity& entity, Extension extension) {
    EntityCurves curves;
    const bool extend = extension == Extension::Extended;
    if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        for (const g::PolylineSegment& piece : bridge::piecesOf(*polyline)) {
            curves.pieces.emplace_back(piece);
        }
        curves.reach.resize(curves.pieces.size());
        curves.closed = polyline->isClosed();
    } else if (std::optional<g::Curve> curve = bridge::curveOf(entity)) {
        const bool isCircle = std::holds_alternative<g::Circle>(*curve);
        curves.pieces.push_back(*curve);
        curves.reach.push_back(extend && !isCircle ? Reach{true, true} : Reach{});
    } else if (std::holds_alternative<Ellipse>(entity) || std::holds_alternative<Spline>(entity)) {
        // The whole ellipse of an elliptical arc, the two rays of an open
        // spline (any_curve.hpp); a whole ellipse and a closed spline have
        // no points beyond themselves.
        curves.reach.push_back(extend ? Reach{true, true} : Reach{});
    }
    curves.isPoint.reserve(curves.size());
    for (const g::Curve& piece : curves.pieces) {
        curves.isPoint.push_back(isExactlyAPoint(piece));
    }
    curves.isPoint.resize(curves.size(), false);
    if (std::holds_alternative<Polyline>(entity) && extend && !curves.closed) {
        // The first and the last segment that are not exactly a point: a
        // piece that is a point meets nothing, so it cannot carry the
        // extension. Before the start of the first: its line, or the rest of
        // its circle (afterEnd in solid-space); after the end of the last.
        std::vector<std::size_t> segments;
        for (std::size_t i = 0; i < curves.size(); ++i) {
            if (!curves.isPoint[i]) {
                segments.push_back(i);
            }
        }
        if (!segments.empty()) {
            const std::size_t first = segments.front();
            if (std::get<g::PolylineSegment>(curves.pieces[first]).bulge == 0.0) {
                curves.reach[first].before = true;
            } else {
                curves.reach[first].after = true;
            }
            curves.reach[segments.back()].after = true;
            curves.mixed = segments.size() > 1;
        }
    }
    return curves;
}

// ---------------------------------------------------------------------------
// From the answers of solid-space to the types of Tecnigrafo

using bridge::locationOf;

Contact contactOf(g::Contact contact) {
    switch (contact) {
        case g::Contact::crossing:
            return Contact::Crossing;
        case g::Contact::touching:
            return Contact::Touching;
        case g::Contact::sameCurve:
            return Contact::SameCurve;
    }
    return Contact::Crossing;
}

CurvePosition positionOf(std::size_t segment, const g::CurvePosition& position) {
    return CurvePosition{segment, locationOf(position.location), position.station};
}

/// Clears `complete` for what solid-space refused or left out: data beyond
/// its domain. A piece that is exactly a point meets nothing and costs
/// nothing. `Found` is g::HostIntersections or g::AnyHostIntersections.
template <typename Found>
void noteRefusals(const Found& found, bool& complete) {
    if (found.omittedBeyondDomain > 0) {
        complete = false;
    }
    for (const g::SkippedCutter& skipped : found.skipped) {
        if (skipped.diagnosis.code != g::DiagnosisCode::degenerateCurve) {
            complete = false;
        }
    }
}

// ---------------------------------------------------------------------------
// One call of intersectAlong for each piece of the host

/// What solid-space answered for one piece of the host: with intersectAlong
/// of intersection.hpp (HostRun) or of any_curve.hpp (AnyHostRun).
template <typename CutT, typename OverlapT>
struct RunOf {
    bool answered{false};
    std::vector<CutT> cuts;
    std::vector<OverlapT> overlaps;
};

using HostRun = RunOf<g::Cut, g::CutterOverlap>;
using AnyHostRun = RunOf<g::AnyCut, g::AnyCutterOverlap>;

/// Calls intersectAlong for each piece of `host` against `cutters`, a piece
/// at a time and in order (docs/adr/0035, point 1). `cuttersOf(i)` gives the
/// cutters for host piece i and `cutterExtension` their extension. The
/// shared stretches come from a second call without extensions when either
/// side is mixed (see Extension::Extended).
template <typename CuttersOf>
std::vector<HostRun> runAlong(const EntityCurves& host, CuttersOf cuttersOf,
                              g::Extension cutterExtension, bool cuttersMixed, bool& complete) {
    std::vector<HostRun> runs(host.size());
    for (std::size_t i = 0; i < host.size(); ++i) {
        if (host.isPoint[i]) {
            continue;  // a piece that is exactly a point meets nothing
        }
        const std::vector<g::Curve>& cutters = cuttersOf(i);
        const g::Extension hostExtension = host.extensionOf(i);
        auto found = g::intersectAlong(host.pieces[i], hostExtension, cutters, cutterExtension);
        if (!found.hasValue()) {
            complete = false;  // beyond the domain of solid-space, or invalid
            continue;
        }
        noteRefusals(found.value(), complete);
        HostRun& run = runs[i];
        run.answered = true;
        run.cuts = found.value().cuts;
        if (!host.mixed && !cuttersMixed) {
            run.overlaps = found.value().overlaps;
            continue;
        }
        auto onSegments =
            g::intersectAlong(host.pieces[i], host.mixed ? g::Extension::none : hostExtension,
                              cutters, cuttersMixed ? g::Extension::none : cutterExtension);
        if (onSegments.hasValue()) {
            run.overlaps = onSegments.value().overlaps;
        }
    }
    return runs;
}

/// A vertex of the host lies at the end of one piece and at the start of the
/// piece that follows: it is kept once, at the start of the one that follows
/// (docs/adr/0035, point 1; for a closed polyline, the start of piece 0).
template <typename Run>
void keepVerticesOnce(const EntityCurves& host, std::vector<Run>& runs) {
    for (std::size_t i = 0; i < runs.size(); ++i) {
        const std::size_t following = host.next(i);
        if (!runs[i].answered || following == kNone || !runs[following].answered) {
            continue;
        }
        const bool startsThere = std::ranges::any_of(runs[following].cuts, [](const auto& cut) {
            return cut.onHost.location == g::Location::atStart;
        });
        if (startsThere) {
            std::erase_if(runs[i].cuts, [](const auto& cut) {
                return cut.onHost.location == g::Location::atEnd;
            });
        }
    }
}

/// Every vertex of a host that cuts itself is a cut, also the two ends of an
/// open polyline and the ends of the pieces next to one that is exactly a
/// point. A missing vertex goes where its location puts it: after the points
/// before the start, or before the points after the end. Precondition: the
/// host is a polyline (`host.pieces` holds its pieces).
template <typename Run>
void addVertexCuts(const EntityCurves& host, std::vector<Run>& runs) {
    using CutT = typename decltype(Run::cuts)::value_type;
    for (std::size_t i = 0; i < runs.size(); ++i) {
        if (!runs[i].answered) {
            continue;
        }
        std::vector<CutT>& cuts = runs[i].cuts;
        const auto has = [&cuts](g::Location location) {
            return std::ranges::any_of(
                cuts, [location](const CutT& cut) { return cut.onHost.location == location; });
        };
        const auto ends = g::endpoints(host.pieces[i]);
        assert(ends.hasValue() && "an answered piece is a curve");
        if (!has(g::Location::atStart)) {
            const auto at = std::ranges::find_if(cuts, [](const CutT& cut) {
                return cut.onHost.location != g::Location::beforeStart;
            });
            cuts.insert(at, CutT{ends.value().start, {g::Location::atStart, 0.0}, {}});
        }
        if (!has(g::Location::atEnd)) {
            const auto length = g::length(host.pieces[i]);
            const double station = length.hasValue() ? length.value() : 0.0;
            const auto at = std::ranges::find_if(
                cuts, [](const CutT& cut) { return cut.onHost.location == g::Location::afterEnd; });
            cuts.insert(at, CutT{ends.value().end, {g::Location::atEnd, station}, {}});
        }
    }
}

/// The cuts of cutsAlong() from the runs of each piece of the host:
/// `ownerOf[i][k]` is the cutter entity of cutter k of the call for host
/// piece i (kNone for another piece of the host itself), and
/// `positionAt(i, onHost)` the CurvePosition of a position on piece i.
template <typename Run, typename PositionAt>
void collectCuts(const EntityCurves& curves, const std::vector<Run>& runs,
                 const std::vector<std::vector<std::size_t>>& ownerOf, bool selfCuts,
                 PositionAt positionAt, HostCuts& result) {
    for (std::size_t i = 0; i < runs.size(); ++i) {
        for (const auto& overlap : runs[i].overlaps) {
            const std::size_t owner = ownerOf[i][overlap.cutter];
            if (owner != kNone) {
                result.overlapping.push_back(owner);
            }
        }
    }
    std::ranges::sort(result.overlapping);
    const auto [last, end] = std::ranges::unique(result.overlapping);
    result.overlapping.erase(last, end);

    for (std::size_t i = 0; i < runs.size(); ++i) {
        for (const auto& cut : runs[i].cuts) {
            const g::Location location = cut.onHost.location;
            if (!curves.allows(i, location)) {
                continue;
            }
            const bool onTheHost = location == g::Location::atStart ||
                                   location == g::Location::inside ||
                                   location == g::Location::atEnd;
            Cut found{bridge::fromPoint(cut.point), positionAt(i, cut.onHost), {}};
            bool selfCut = selfCuts && onTheHost &&
                           (location == g::Location::atStart || location == g::Location::atEnd);
            for (const auto& contact : cut.cutters) {
                const std::size_t owner = ownerOf[i][contact.cutter];
                if (owner == kNone) {
                    selfCut = selfCut || onTheHost;
                } else if (!std::ranges::binary_search(result.overlapping, owner)) {
                    found.cutters.push_back(owner);
                }
            }
            std::ranges::sort(found.cutters);
            const auto [repeated, tail] = std::ranges::unique(found.cutters);
            found.cutters.erase(repeated, tail);
            if (!found.cutters.empty() || selfCut) {
                result.cuts.push_back(std::move(found));
            }
        }
    }
}

/// The contacts of a cut that belong to the cutter entity, with a vertex of
/// it kept once, on the piece that follows it.
std::vector<g::CutterContact> contactsOn(const EntityCurves& cutter, const g::Cut& cut) {
    std::vector<g::CutterContact> kept;
    for (const g::CutterContact& contact : cut.cutters) {
        if (cutter.allows(contact.cutter, contact.onCutter.location)) {
            kept.push_back(contact);
        }
    }
    // Decided on the whole list first, then removed: the test reads the
    // other contacts.
    std::vector<bool> drop(kept.size(), false);
    for (std::size_t k = 0; k < kept.size(); ++k) {
        if (kept[k].onCutter.location != g::Location::atEnd) {
            continue;
        }
        const std::size_t following = cutter.next(kept[k].cutter);
        drop[k] = std::ranges::any_of(kept, [following](const g::CutterContact& other) {
            return other.cutter == following && other.onCutter.location == g::Location::atStart;
        });
    }
    std::vector<g::CutterContact> once;
    for (std::size_t k = 0; k < kept.size(); ++k) {
        if (!drop[k]) {
            once.push_back(kept[k]);
        }
    }
    return once;
}

SharedStretch stretchOf(std::size_t hostPiece, std::size_t cutterPiece, const g::Overlap& overlap) {
    SharedStretch stretch;
    stretch.whole = overlap.whole;
    stretch.from = bridge::fromPoint(overlap.from.point);
    stretch.to = bridge::fromPoint(overlap.to.point);
    stretch.fromOnA = positionOf(hostPiece, overlap.from.onFirst);
    stretch.toOnA = positionOf(hostPiece, overlap.to.onFirst);
    stretch.fromOnB = positionOf(cutterPiece, overlap.from.onSecond);
    stretch.toOnB = positionOf(cutterPiece, overlap.to.onSecond);
    return stretch;
}

// ---------------------------------------------------------------------------
// Ellipses (docs/tappe/0.8/PT50-ellisse-selezione-snap.md, point 4)

g::Extension kernelExtension(Extension extension) {
    return extension == Extension::Extended ? g::Extension::extended : g::Extension::none;
}

/// The answer of solid-space, or std::nullopt when it refused the data. A
/// curve that is exactly a point meets nothing and costs nothing; any other
/// refusal, and points beyond the domain, clear `complete` (docs/adr/0035,
/// point 23).
std::optional<g::EllipseIntersections> answerOf(g::Result<g::EllipseIntersections> found,
                                                bool& complete) {
    if (!found.hasValue()) {
        if (found.diagnosis().code != g::DiagnosisCode::degenerateCurve) {
            complete = false;
        }
        return std::nullopt;
    }
    if (found.value().omittedBeyondDomain > 0) {
        complete = false;
    }
    return std::move(found).value();
}

/// A position on the ellipse, or on piece `segment` of the other curve: the
/// station is not given by solid-space, and it is only information (0).
CurvePosition positionAt(std::size_t segment, g::Location location) {
    return CurvePosition{segment, locationOf(location), 0.0};
}

/// Appends what solid-space found between the ellipse, A, and piece `piece`
/// of B, in its order.
void appendEllipseAnswer(const g::EllipseIntersections& found, std::size_t piece,
                         Intersections& result) {
    for (const g::EllipseIntersectionPoint& point : found.points) {
        result.crossings.push_back(Crossing{bridge::fromPoint(point.point),
                                            contactOf(point.contact), positionAt(0, point.onFirst),
                                            positionAt(piece, point.onSecond)});
    }
    for (const g::EllipseOverlap& overlap : found.overlaps) {
        SharedStretch stretch;
        stretch.whole = overlap.whole;
        stretch.from = bridge::fromPoint(overlap.from.point);
        stretch.to = bridge::fromPoint(overlap.to.point);
        stretch.fromOnA = positionAt(0, overlap.from.onFirst);
        stretch.toOnA = positionAt(0, overlap.to.onFirst);
        stretch.fromOnB = positionAt(piece, overlap.from.onSecond);
        stretch.toOnB = positionAt(piece, overlap.to.onSecond);
        result.shared.push_back(stretch);
    }
}

/// Where an ellipse, A, meets `other`, B: another ellipse in a single call, a
/// curve piece by piece (bridge::piecesOf for a polyline), the pieces in
/// order. A vertex of B where two consecutive pieces meet the ellipse
/// (atEnd on one, atStart on the one that follows, decided exactly) is kept
/// once, on the piece that follows, as keepVerticesOnce() does; points of
/// pieces that are not consecutive are never merged.
Intersections intersectEllipse(const Ellipse& ellipse, Extension extendEllipse, const Entity& other,
                               Extension extendOther) {
    Intersections result;
    const g::Ellipse first = bridge::ellipseOf(ellipse);
    const g::Extension firstExtension = kernelExtension(extendEllipse);
    if (const auto* second = std::get_if<Ellipse>(&other)) {
        const auto found = answerOf(g::intersect(first, firstExtension, bridge::ellipseOf(*second),
                                                 kernelExtension(extendOther)),
                                    result.complete);
        if (found) {
            appendEllipseAnswer(*found, 0, result);
        }
        return result;
    }
    const EntityCurves curves = curvesOf(other, extendOther);
    std::vector<std::optional<g::EllipseIntersections>> runs(curves.size());
    for (std::size_t i = 0; i < curves.size(); ++i) {
        if (curves.isPoint[i]) {
            continue;  // a piece that is exactly a point meets nothing
        }
        const g::Extension pieceExtension = curves.extensionOf(i);
        auto found = answerOf(g::intersect(first, firstExtension, curves.pieces[i], pieceExtension),
                              result.complete);
        if (!found) {
            continue;
        }
        if (curves.mixed) {
            // The shared stretches of an open polyline that is extended are
            // searched on its segments only (Extension::Extended).
            const auto onSegment =
                g::intersect(first, firstExtension, curves.pieces[i], g::Extension::none);
            found->overlaps = onSegment.hasValue() ? onSegment.value().overlaps
                                                   : std::vector<g::EllipseOverlap>{};
        }
        std::erase_if(found->points, [&curves, i](const g::EllipseIntersectionPoint& point) {
            return !curves.allows(i, point.onSecond);
        });
        runs[i] = std::move(found);
    }
    for (std::size_t i = 0; i < runs.size(); ++i) {
        const std::size_t following = curves.next(i);
        if (following == kNone) {
            continue;
        }
        std::optional<g::EllipseIntersections>& here = runs[i];
        const std::optional<g::EllipseIntersections>& there = runs[following];
        if (!here.has_value() || !there.has_value()) {
            continue;
        }
        const bool startsThere =
            std::ranges::any_of(there->points, [](const g::EllipseIntersectionPoint& point) {
                return point.onSecond == g::Location::atStart;
            });
        if (startsThere) {
            std::erase_if(here->points, [](const g::EllipseIntersectionPoint& point) {
                return point.onSecond == g::Location::atEnd;
            });
        }
    }
    for (std::size_t i = 0; i < runs.size(); ++i) {
        if (const std::optional<g::EllipseIntersections>& run = runs[i]; run.has_value()) {
            appendEllipseAnswer(*run, i, result);
        }
    }
    return result;
}

/// True when segment `index` of entity `a` runs clockwise: a polyline arc
/// with a negative bulge. Lines, circles and arcs do not.
bool runsClockwise(const Entity& a, std::size_t index) {
    const auto* polyline = std::get_if<Polyline>(&a);
    if (polyline == nullptr || index >= polyline->segmentCount()) {
        return false;
    }
    const PolylineSegment segment = polyline->segment(index);
    return segment.isArc() && segment.bulge < 0.0;
}

/// The answer of intersectEllipse(B, A) for a curve A and an ellipse B: the
/// same points, with the positions swapped and in the same order; each shared
/// stretch in the direction of A (its ends swapped on a clockwise segment).
Intersections swapped(Intersections found, const Entity& a) {
    for (Crossing& crossing : found.crossings) {
        std::swap(crossing.onA, crossing.onB);
    }
    for (SharedStretch& stretch : found.shared) {
        std::swap(stretch.fromOnA, stretch.fromOnB);
        std::swap(stretch.toOnA, stretch.toOnB);
        if (runsClockwise(a, stretch.fromOnA.segment)) {
            std::swap(stretch.from, stretch.to);
            std::swap(stretch.fromOnA, stretch.toOnA);
            std::swap(stretch.fromOnB, stretch.toOnB);
        }
    }
    return found;
}

// ---------------------------------------------------------------------------
// Splines (docs/tappe/0.8.2/PT13-selezione-snap.md, point 3)

/// The answer of any_curve.hpp, or std::nullopt when it refused the data,
/// with `complete` as answerOf() sets it.
std::optional<g::AnyIntersections> anyAnswerOf(g::Result<g::AnyIntersections> found,
                                               bool& complete) {
    if (!found.hasValue()) {
        if (found.diagnosis().code != g::DiagnosisCode::degenerateCurve) {
            complete = false;
        }
        return std::nullopt;
    }
    if (found.value().omittedBeyondDomain > 0) {
        complete = false;
    }
    return std::move(found).value();
}

/// Appends what solid-space found between `first`, a curve of A (piece
/// `firstPiece` of a polyline), and `second`, a curve of B (piece
/// `secondPiece`), in its order. The positions come from bridge::positionOf:
/// the station for lines, arcs, circles and polyline pieces, the parameter
/// for ellipses and splines.
void appendAnyAnswer(const g::AnyIntersections& found, const g::AnyCurve& first,
                     std::size_t firstPiece, const g::AnyCurve& second, std::size_t secondPiece,
                     Intersections& result) {
    const auto onA = [&](const g::AnyPosition& position) {
        return bridge::positionOf(position, first, firstPiece);
    };
    const auto onB = [&](const g::AnyPosition& position) {
        return bridge::positionOf(position, second, secondPiece);
    };
    for (const g::AnyIntersectionPoint& point : found.points) {
        result.crossings.push_back(Crossing{bridge::fromPoint(point.point),
                                            contactOf(point.contact), onA(point.onFirst),
                                            onB(point.onSecond)});
    }
    for (const g::AnyOverlap& overlap : found.overlaps) {
        SharedStretch stretch;
        stretch.whole = overlap.whole;
        stretch.from = bridge::fromPoint(overlap.from.point);
        stretch.to = bridge::fromPoint(overlap.to.point);
        stretch.fromOnA = onA(overlap.from.onFirst);
        stretch.toOnA = onA(overlap.to.onFirst);
        stretch.fromOnB = onB(overlap.from.onSecond);
        stretch.toOnB = onB(overlap.to.onSecond);
        result.shared.push_back(stretch);
    }
}

/// Where `a` meets `b` when at least one is a spline: intersect() of
/// any_curve.hpp with A first, so that its order is along A (it is
/// symmetric, #342). A polyline goes piece by piece (bridge::anyPiecesOf), as
/// with an ellipse: a vertex where two consecutive pieces meet the other
/// curve (atEnd on one, atStart on the one that follows) is kept once, on
/// the piece that follows; points of other pieces are never merged. A
/// spline solid-space refuses meets nothing and makes the answer incomplete
/// (decision D12).
Intersections intersectWithSpline(const Entity& a, Extension extendA, const Entity& b,
                                  Extension extendB) {
    Intersections result;
    for (const Entity* entity : {&a, &b}) {
        const auto* spline = std::get_if<Spline>(entity);
        if (spline != nullptr && !acceptedBySolidSpace(*spline)) {
            result.complete = false;
            return result;
        }
    }
    const auto* polylineA = std::get_if<Polyline>(&a);
    const auto* polylineB = std::get_if<Polyline>(&b);
    if (polylineA == nullptr && polylineB == nullptr) {
        const std::optional<g::AnyCurve> first = bridge::anyCurveOf(a);
        const std::optional<g::AnyCurve> second = bridge::anyCurveOf(b);
        if (!first || !second) {
            return result;  // a text, or another type without a curve
        }
        const auto found = anyAnswerOf(
            g::intersect(*first, kernelExtension(extendA), *second, kernelExtension(extendB)),
            result.complete);
        if (found) {
            appendAnyAnswer(*found, *first, 0, *second, 0, result);
        }
        return result;
    }
    // One polyline, piece by piece, and one spline.
    const bool polylineFirst = polylineA != nullptr;
    const Polyline& polyline = polylineFirst ? *polylineA : *polylineB;
    const EntityCurves curves = curvesOf(polylineFirst ? a : b, polylineFirst ? extendA : extendB);
    const std::vector<g::AnyCurve> pieces = bridge::anyPiecesOf(polyline);
    assert(pieces.size() == curves.size());
    const std::optional<g::AnyCurve> otherCurve = bridge::anyCurveOf(polylineFirst ? b : a);
    if (!otherCurve) {
        return result;  // never: the other entity is an accepted spline
    }
    const g::AnyCurve& other = *otherCurve;
    const g::Extension otherExtension = kernelExtension(polylineFirst ? extendB : extendA);
    const auto call = [&](std::size_t i, g::Extension pieceExtension) {
        return polylineFirst ? g::intersect(pieces[i], pieceExtension, other, otherExtension)
                             : g::intersect(other, otherExtension, pieces[i], pieceExtension);
    };
    const auto onPiece = [polylineFirst](const g::AnyPosition& first,
                                         const g::AnyPosition& second) {
        return polylineFirst ? first.location : second.location;
    };
    std::vector<std::optional<g::AnyIntersections>> runs(pieces.size());
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        if (curves.isPoint[i]) {
            continue;  // a piece that is exactly a point meets nothing
        }
        auto found = anyAnswerOf(call(i, curves.extensionOf(i)), result.complete);
        if (!found) {
            continue;
        }
        if (curves.mixed) {
            // The shared stretches of an open polyline that is extended are
            // searched on its segments only (Extension::Extended).
            const auto onSegment = call(i, g::Extension::none);
            found->overlaps =
                onSegment.hasValue() ? onSegment.value().overlaps : std::vector<g::AnyOverlap>{};
        }
        std::erase_if(found->points, [&](const g::AnyIntersectionPoint& point) {
            return !curves.allows(i, onPiece(point.onFirst, point.onSecond));
        });
        runs[i] = std::move(found);
    }
    for (std::size_t i = 0; i < runs.size(); ++i) {
        const std::size_t following = curves.next(i);
        if (following == kNone) {
            continue;
        }
        std::optional<g::AnyIntersections>& here = runs[i];
        const std::optional<g::AnyIntersections>& there = runs[following];
        if (!here.has_value() || !there.has_value()) {
            continue;
        }
        const bool startsThere =
            std::ranges::any_of(there->points, [&](const g::AnyIntersectionPoint& point) {
                return onPiece(point.onFirst, point.onSecond) == g::Location::atStart;
            });
        if (startsThere) {
            std::erase_if(here->points, [&](const g::AnyIntersectionPoint& point) {
                return onPiece(point.onFirst, point.onSecond) == g::Location::atEnd;
            });
        }
    }
    for (std::size_t i = 0; i < runs.size(); ++i) {
        if (const std::optional<g::AnyIntersections>& run = runs[i]; run.has_value()) {
            if (polylineFirst) {
                appendAnyAnswer(*run, pieces[i], i, other, 0, result);
            } else {
                appendAnyAnswer(*run, other, 0, pieces[i], i, result);
            }
        }
    }
    return result;
}

// ---------------------------------------------------------------------------
// Side and nearest point

Side sideFrom(g::Side side) {
    switch (side) {
        case g::Side::left:
            return Side::Left;
        case g::Side::on:
            return Side::On;
        case g::Side::right:
            return Side::Right;
    }
    return Side::On;
}

std::optional<Side> sideOfCurve(const g::Curve& curve, const Vec2& point) {
    const auto side = g::side(curve, bridge::toPoint(point));
    if (!side.hasValue()) {
        return std::nullopt;  // exactly a point, or data beyond the domain
    }
    return sideFrom(side.value());
}

/// The polyline segment nearest to `point`, with Tecnigrafo's projection;
/// on a tie the first. Precondition: the polyline has a segment.
std::size_t nearestSegment(const Polyline& polyline, const Vec2& point) {
    assert(polyline.segmentCount() > 0);
    std::size_t nearest = 0;
    double best = distance(polyline.segment(0), point);
    for (std::size_t i = 1; i < polyline.segmentCount(); ++i) {
        const double candidate = distance(polyline.segment(i), point);
        if (candidate < best) {
            best = candidate;
            nearest = i;
        }
    }
    return nearest;
}

/// The position of `nearest`, a point of `arc` found by closestPoint.
CurvePosition positionOnArc(std::size_t segment, const ArcGeometry& arc, const Vec2& nearest) {
    if (nearest == startPoint(arc) && std::abs(arc.sweep) < kTwoPi) {
        return CurvePosition{segment, Location::AtStart, 0.0};
    }
    const double length = arc.radius * std::abs(arc.sweep);
    if (nearest == endPoint(arc) && std::abs(arc.sweep) < kTwoPi) {
        return CurvePosition{segment, Location::AtEnd, length};
    }
    const Vec2 radial = nearest - arc.center;
    const double angle = atan2(radial.y, radial.x);
    const double turned = arc.sweep >= 0.0 ? normalizeAngle(angle - arc.startAngle)
                                           : normalizeAngle(arc.startAngle - angle);
    return CurvePosition{segment, Location::Inside, std::min(arc.radius * turned, length)};
}

CurvePosition positionOnSegment(std::size_t index, const PolylineSegment& segment,
                                const Vec2& point) {
    const Vec2 nearest = closestPoint(segment, point);
    if (segment.isArc()) {
        return positionOnArc(index, arcFromBulge(segment.start, segment.end, segment.bulge),
                             nearest);
    }
    if (nearest == segment.start) {
        return CurvePosition{index, Location::AtStart, 0.0};
    }
    if (nearest == segment.end) {
        return CurvePosition{index, Location::AtEnd, distance(segment.start, segment.end)};
    }
    return CurvePosition{index, Location::Inside, distance(segment.start, nearest)};
}

// ---------------------------------------------------------------------------
// Cuts with an ellipse or a spline (docs/tappe/0.8.2/PT18-trim-extend.md,
// point 1)

bool isEllipseOrSpline(const Entity& entity) {
    return std::holds_alternative<Ellipse>(entity) || std::holds_alternative<Spline>(entity);
}

bool isRefusedSpline(const Entity& entity) {
    const auto* spline = std::get_if<Spline>(&entity);
    return spline != nullptr && !acceptedBySolidSpace(*spline);
}

/// The pieces of an entity as AnyCurve alternatives: one per segment of a
/// polyline, the curve of the others; none for the types without a curve.
std::vector<g::AnyCurve> anyPiecesOfEntity(const Entity& entity) {
    if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        return bridge::anyPiecesOf(*polyline);
    }
    std::vector<g::AnyCurve> pieces;
    if (std::optional<g::AnyCurve> curve = bridge::anyCurveOf(entity)) {
        pieces.push_back(std::move(*curve));
    }
    return pieces;
}

/// cutsAlong() when the host or a cutter is an ellipse or a spline: the same
/// steps with intersectAlong of any_curve.hpp, which gives for the other
/// curves the answer of intersection.hpp bit for bit. A spline solid-space
/// refuses (decision D12) takes no cuts as the host and gives none as a
/// cutter: either way the answer is incomplete, as for data beyond the domain
/// (docs/adr/0035, point 23).
HostCuts cutsAlongAny(const Entity& host, Extension extendHost, std::span<const Entity> cutters,
                      bool selfCuts) {
    HostCuts result;
    if (isRefusedSpline(host)) {
        result.complete = false;
        return result;
    }
    const EntityCurves curves = curvesOf(host, extendHost);
    const std::vector<g::AnyCurve> hostPieces = anyPiecesOfEntity(host);
    if (hostPieces.empty()) {
        return result;
    }
    assert(hostPieces.size() == curves.size());

    std::vector<g::AnyCurve> cutterPieces;
    std::vector<std::size_t> owners;
    for (std::size_t e = 0; e < cutters.size(); ++e) {
        if (isRefusedSpline(cutters[e])) {
            result.complete = false;
            continue;
        }
        for (g::AnyCurve& piece : anyPiecesOfEntity(cutters[e])) {
            cutterPieces.push_back(std::move(piece));
            owners.push_back(e);
        }
    }
    std::vector<std::vector<g::AnyCurve>> callCutters(curves.size(), cutterPieces);
    std::vector<std::vector<std::size_t>> ownerOf(curves.size(), owners);
    if (selfCuts) {
        for (std::size_t i = 0; i < curves.size(); ++i) {
            for (std::size_t j = 0; j < curves.size(); ++j) {
                if (j != i) {
                    callCutters[i].push_back(hostPieces[j]);
                    ownerOf[i].push_back(kNone);
                }
            }
        }
    }
    std::vector<AnyHostRun> runs(curves.size());
    for (std::size_t i = 0; i < curves.size(); ++i) {
        if (curves.isPoint[i]) {
            continue;  // a piece that is exactly a point meets nothing
        }
        const g::Extension hostExtension = curves.extensionOf(i);
        auto found =
            g::intersectAlong(hostPieces[i], hostExtension, callCutters[i], g::Extension::none);
        if (!found.hasValue()) {
            // An elliptical arc that solid-space reduces to a point meets
            // nothing, as in intersect(); any other refusal is a gap.
            if (found.diagnosis().code != g::DiagnosisCode::degenerateCurve) {
                result.complete = false;
            }
            continue;
        }
        noteRefusals(found.value(), result.complete);
        AnyHostRun& run = runs[i];
        run.answered = true;
        run.cuts = found.value().cuts;
        if (!curves.mixed) {
            run.overlaps = found.value().overlaps;
            continue;
        }
        // The shared stretches of an open polyline that is extended are
        // searched on its segments only (Extension::Extended).
        auto onSegments = g::intersectAlong(hostPieces[i], g::Extension::none, callCutters[i],
                                            g::Extension::none);
        if (onSegments.hasValue()) {
            run.overlaps = onSegments.value().overlaps;
        }
    }
    if (selfCuts) {
        addVertexCuts(curves, runs);
    }
    keepVerticesOnce(curves, runs);
    collectCuts(
        curves, runs, ownerOf, selfCuts,
        [&hostPieces](std::size_t i, const g::AnyPosition& position) {
            return bridge::positionOf(position, hostPieces[i], i);
        },
        result);
    return result;
}

/// The position of the point of an ellipse nearest to `point`: the point and
/// the Location of nearest() of solid-space, the parameter computed here from
/// the point, with robust::atan2 in the coordinates of the axes, brought into
/// [0, 2π). Only to place a pick among the cuts (docs/adr/0035, point 5).
std::optional<CurvePosition> nearestOnEllipse(const Ellipse& ellipse, const Vec2& point) {
    const auto found = g::nearest(bridge::ellipseOf(ellipse), bridge::toPoint(point));
    if (!found.hasValue()) {
        return std::nullopt;
    }
    const Vec2 offset = bridge::fromPoint(found.value().point) - ellipse.center;
    const Vec2 major = ellipse.majorAxis;
    const Vec2 minor = major.perpendicular() * ellipse.ratio;
    const double x = dot(offset, major) / dot(major, major);
    const double y = dot(offset, minor) / dot(minor, minor);
    CurvePosition position{0, locationOf(found.value().location), 0.0};
    position.parameter = normalizeAngle(solid_space::robust::atan2(y, x));
    return position;
}

}  // namespace

// ---------------------------------------------------------------------------

Intersections intersect(const Entity& a, Extension extendA, const Entity& b, Extension extendB) {
    if (std::holds_alternative<Spline>(a) || std::holds_alternative<Spline>(b)) {
        return intersectWithSpline(a, extendA, b, extendB);
    }
    if (const auto* ellipse = std::get_if<Ellipse>(&a)) {
        return intersectEllipse(*ellipse, extendA, b, extendB);
    }
    if (const auto* ellipse = std::get_if<Ellipse>(&b)) {
        return swapped(intersectEllipse(*ellipse, extendB, a, extendA), a);
    }
    Intersections result;
    const EntityCurves first = curvesOf(a, extendA);
    const EntityCurves second = curvesOf(b, extendB);
    if (first.empty() || second.empty()) {
        return result;
    }
    std::vector<HostRun> runs = runAlong(
        first, [&second](std::size_t) -> const std::vector<g::Curve>& { return second.pieces; },
        second.cutterExtension(), second.mixed, result.complete);
    keepVerticesOnce(first, runs);
    for (std::size_t i = 0; i < runs.size(); ++i) {
        for (const g::Cut& cut : runs[i].cuts) {
            if (!first.allows(i, cut.onHost.location)) {
                continue;
            }
            const std::vector<g::CutterContact> contacts = contactsOn(second, cut);
            if (contacts.empty()) {
                continue;
            }
            // One crossing per exact point: the contacts are by increasing
            // index, and a vertex of B is already on the piece that follows.
            const g::CutterContact& contact = contacts.front();
            result.crossings.push_back(
                Crossing{bridge::fromPoint(cut.point), contactOf(contact.contact),
                         positionOf(i, cut.onHost), positionOf(contact.cutter, contact.onCutter)});
        }
        for (const g::CutterOverlap& overlap : runs[i].overlaps) {
            result.shared.push_back(stretchOf(i, overlap.cutter, overlap.overlap));
        }
    }
    return result;
}

Intersections selfIntersections(const Polyline& polyline) {
    Intersections result;
    const EntityCurves curves = curvesOf(Entity{polyline}, Extension::None);
    if (curves.size() < 2) {
        return result;
    }
    // For host piece i the cutters are all the other pieces; others[i][k] is
    // the index in the polyline of cutter k.
    std::vector<std::vector<g::Curve>> cutters(curves.size());
    std::vector<std::vector<std::size_t>> others(curves.size());
    for (std::size_t i = 0; i < curves.size(); ++i) {
        for (std::size_t j = 0; j < curves.size(); ++j) {
            if (j != i) {
                cutters[i].push_back(curves.pieces[j]);
                others[i].push_back(j);
            }
        }
    }
    std::vector<HostRun> runs = runAlong(
        curves, [&cutters](std::size_t i) -> const std::vector<g::Curve>& { return cutters[i]; },
        g::Extension::none, false, result.complete);
    keepVerticesOnce(curves, runs);
    for (std::size_t i = 0; i < runs.size(); ++i) {
        const std::size_t previous = curves.previous(i);
        const std::size_t following = curves.next(i);
        for (const g::Cut& cut : runs[i].cuts) {
            // Renumber the contacts as segments of the polyline, then keep
            // those that come after piece i and are not the vertex it shares
            // with a neighbour; each other pair is found from its first piece.
            g::Cut renumbered = cut;
            for (g::CutterContact& contact : renumbered.cutters) {
                contact.cutter = others[i][contact.cutter];
            }
            std::vector<g::CutterContact> contacts = contactsOn(curves, renumbered);
            std::erase_if(contacts, [&](const g::CutterContact& contact) {
                const bool sharedVertex =
                    (cut.onHost.location == g::Location::atStart && contact.cutter == previous &&
                     contact.onCutter.location == g::Location::atEnd) ||
                    (cut.onHost.location == g::Location::atEnd && contact.cutter == following &&
                     contact.onCutter.location == g::Location::atStart);
                return sharedVertex || contact.cutter < i;
            });
            if (contacts.empty()) {
                continue;
            }
            const g::CutterContact& contact = contacts.front();
            result.crossings.push_back(
                Crossing{bridge::fromPoint(cut.point), contactOf(contact.contact),
                         positionOf(i, cut.onHost), positionOf(contact.cutter, contact.onCutter)});
        }
        for (const g::CutterOverlap& overlap : runs[i].overlaps) {
            const std::size_t j = others[i][overlap.cutter];
            if (j > i) {
                result.shared.push_back(stretchOf(i, j, overlap.overlap));
            }
        }
    }
    return result;
}

HostCuts cutsAlong(const Entity& host, Extension extendHost, std::span<const Entity> cutters,
                   bool hostCutsItself) {
    const bool selfCuts = hostCutsItself && std::holds_alternative<Polyline>(host);
    if (isEllipseOrSpline(host) || std::ranges::any_of(cutters, isEllipseOrSpline)) {
        return cutsAlongAny(host, extendHost, cutters, selfCuts);
    }
    HostCuts result;
    const EntityCurves curves = curvesOf(host, extendHost);
    if (curves.empty()) {
        return result;
    }

    // The pieces of all the cutters, each with the entity it comes from.
    std::vector<g::Curve> cutterPieces;
    std::vector<std::size_t> owners;
    for (std::size_t e = 0; e < cutters.size(); ++e) {
        for (const g::Curve& piece : curvesOf(cutters[e], Extension::None).pieces) {
            cutterPieces.push_back(piece);
            owners.push_back(e);
        }
    }
    // For host piece i, the cutters followed by the other pieces of the host
    // when it cuts itself; ownerOf[i][k] is kNone for those.
    std::vector<std::vector<g::Curve>> callCutters(curves.size(), cutterPieces);
    std::vector<std::vector<std::size_t>> ownerOf(curves.size(), owners);
    if (selfCuts) {
        for (std::size_t i = 0; i < curves.size(); ++i) {
            for (std::size_t j = 0; j < curves.size(); ++j) {
                if (j != i) {
                    callCutters[i].push_back(curves.pieces[j]);
                    ownerOf[i].push_back(kNone);
                }
            }
        }
    }
    std::vector<HostRun> runs = runAlong(
        curves,
        [&callCutters](std::size_t i) -> const std::vector<g::Curve>& { return callCutters[i]; },
        g::Extension::none, false, result.complete);
    if (selfCuts) {
        addVertexCuts(curves, runs);
    }
    keepVerticesOnce(curves, runs);
    collectCuts(
        curves, runs, ownerOf, selfCuts,
        [](std::size_t i, const g::CurvePosition& position) { return positionOf(i, position); },
        result);
    return result;
}

std::optional<Side> sideOf(const Entity& entity, const Vec2& point) {
    if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        if (polyline->segmentCount() == 0) {
            return std::nullopt;
        }
        const PolylineSegment segment = polyline->segment(nearestSegment(*polyline, point));
        return sideOfCurve(g::Curve{bridge::pieceOf(segment)}, point);
    }
    const std::optional<g::Curve> curve = bridge::curveOf(entity);
    if (!curve) {
        return std::nullopt;
    }
    return sideOfCurve(*curve, point);
}

std::optional<CurvePosition> nearestPosition(const Entity& entity, const Vec2& point) {
    assert(!std::holds_alternative<Text>(entity));
    if (const auto* ellipse = std::get_if<Ellipse>(&entity)) {
        return nearestOnEllipse(*ellipse, point);
    }
    if (const auto* spline = std::get_if<Spline>(&entity)) {
        const std::optional<CurvePoint> found = closestPosition(*spline, point);
        if (!found) {
            return std::nullopt;  // a spline solid-space refuses, or a diagnosis
        }
        return found->position;
    }
    if (const auto* polyline = std::get_if<Polyline>(&entity)) {
        if (polyline->segmentCount() == 0) {
            return CurvePosition{0, Location::AtStart, 0.0};
        }
        const std::size_t index = nearestSegment(*polyline, point);
        return positionOnSegment(index, polyline->segment(index), point);
    }
    if (const auto* line = std::get_if<Line>(&entity)) {
        return positionOnSegment(0, PolylineSegment{line->start, line->end}, point);
    }
    if (const auto* arc = std::get_if<Arc>(&entity)) {
        const ArcGeometry geometry = arc->geometry();
        return positionOnArc(0, geometry, closestPoint(geometry, point));
    }
    const auto& circle = std::get<Circle>(entity);
    const Vec2 radial = point - circle.center;
    // Every point of a circle is inside it (solid-space, Location::inside);
    // the station runs counter-clockwise from angle 0.
    const double angle = radial == Vec2{} ? 0.0 : normalizeAngle(atan2(radial.y, radial.x));
    return CurvePosition{0, Location::Inside, circle.radius * angle};
}

}  // namespace tg::core
