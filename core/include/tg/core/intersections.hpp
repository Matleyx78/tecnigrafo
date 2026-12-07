// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// Where curves meet and on which side a point lies, decided by solid-space,
// the kernel of Tecnigrafo (docs/adr/0035, point 1; docs/adr/0030). This is
// a facade: it only translates. Every "they meet", "where", "in which order"
// and "on which side" comes from solid-space; the facade never compares
// stations and adds no threshold of its own.

#include "tg/core/document.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/vec2.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace tg::core {

/// Which part of an entity takes part (docs/adr/0035, points 1 and 6).
enum class Extension : std::uint8_t {
    None,  ///< the entity as it is
    /// A line: its whole line. An arc: its whole circle. An open polyline: the
    /// line or circle of its first segment, for the points before its start,
    /// and of its last segment, for the points after its end; a segment that
    /// is exactly a point meets nothing, so these are the first and the last
    /// segment that are not. An ellipse: its whole ellipse. An open spline:
    /// the two rays along the tangents at its ends (spline.hpp of
    /// solid-space); a closed spline: the curve. Circles, closed polylines
    /// and texts: as None.
    ///
    /// For an open polyline of more than one segment the shared stretches
    /// (SharedStretch, HostCuts::overlapping) are searched on its segments
    /// only, without the extension: solid-space extends every cutter of a call
    /// alike, and cutting a stretch found on the whole line of a middle
    /// segment back to the allowed part would need comparing stations
    /// (decision of the maintainer, #357).
    Extended,
};

/// Where a point lies on a segment of an entity, as solid-space gives it:
/// exact for lines, arcs, circles and polylines, within the band of
/// spline.hpp for a spline; never deduced from stations.
enum class Location : std::uint8_t { BeforeStart, AtStart, Inside, AtEnd, AfterEnd };

/// A position on the curve of an entity.
struct CurvePosition {
    /// For a polyline, the index of the segment (Polyline::segment); else 0.
    std::size_t segment{0};
    Location location{Location::Inside};
    /// Arc length from the start of the segment (for an arc, counter-clockwise
    /// from its start angle; for a circle, from angle 0), as solid-space gives
    /// it: rounded, for information only, never to order or compare points.
    /// For an ellipse and a spline the station is 0: the measure along the
    /// curve is `parameter`. Where an ellipse meets a curve through
    /// ellipse.hpp of solid-space, both positions have station 0
    /// (docs/tappe/0.8/PT50-ellisse-selezione-snap.md, point 4).
    double station{0.0};
    /// For an ellipse, the parameter t of solid-space (AnyPosition::parameter,
    /// in [0, 2π) for a point of the carrying ellipse); for a spline, the
    /// parameter u (SplinePosition::parameter, on the curve or on a ray of its
    /// extension); 0 for the other curves. Rounded, like station: never used to
    /// decide; partOf() and extendTo() take the ends of an elliptical arc and of
    /// a spline from it, and TRIM uses it only to place a pick among the cuts
    /// (docs/adr/0035, point 5).
    double parameter{0.0};
    friend bool operator==(const CurvePosition&, const CurvePosition&) = default;
};

/// How two curves meet at a point, decided exactly.
enum class Contact : std::uint8_t {
    Crossing,   ///< different tangent directions
    Touching,   ///< the same tangent line, different curves
    SameCurve,  ///< on the same line or circle, meeting only there
};

struct Crossing {
    Vec2 point;  ///< within the error solid-space declares
    Contact contact{Contact::Crossing};
    CurvePosition onA;
    CurvePosition onB;
};

/// A stretch two curves share, from its end nearer the start of A, in the
/// direction of A. With an ellipse, the stretch solid-space gives
/// (EllipseOverlap): its ends as it orders them, along the ellipse, and
/// reversed when A is a clockwise polyline arc and the ellipse is B.
struct SharedStretch {
    /// The whole line or circle (extended lines, equal circles), or the whole
    /// ellipse; from and to are then the start of the ellipse when one takes
    /// part (EllipseOverlap::whole).
    bool whole{false};
    Vec2 from;
    Vec2 to;
    CurvePosition fromOnA, toOnA, fromOnB, toOnB;
};

struct Intersections {
    /// Without an ellipse, in the exact order along A; no two are the same
    /// exact point.
    ///
    /// With an ellipse (docs/tappe/0.8/PT50-ellisse-selezione-snap.md,
    /// point 4) the order is the one solid-space gives along the ellipse:
    /// with the ellipse as A, along it, piece by piece for a polyline B; with
    /// the ellipse as B and a curve as A, the points of intersect(B, A) with
    /// the positions swapped and in the same order, **not** along A, since
    /// solid-space gives no stations on the other curve. Points of different
    /// pieces of a polyline that are not a common vertex are not merged, so
    /// they may be the same exact point. No caller depends on this order:
    /// findSnap() picks the point nearest to the pointer, and cutsAlong()
    /// takes its order from intersectAlong of any_curve.hpp.
    ///
    /// With a spline (docs/tappe/0.8.2/PT13-selezione-snap.md, point 3) the
    /// order is the one of intersect() of solid-space's any_curve.hpp along
    /// A, whichever of the two is the spline: that function is symmetric
    /// (#342), so swapping A and B gives the same points, with the same bits,
    /// in order along the new A, and not the list reversed. A polyline goes
    /// piece by piece: with the polyline as A, along it; with the polyline as
    /// B, along the spline for each piece, the pieces in order. A spline may
    /// pass more than once through a point: each passage is a crossing of its
    /// own. Points of different pieces of a polyline that are not a common
    /// vertex are not merged. Contact is never SameCurve with a spline.
    std::vector<Crossing> crossings;
    /// In the order of their start along A (with an ellipse, as crossings).
    std::vector<SharedStretch> shared;
    /// False when solid-space refused some data (beyond its domain, 2^50),
    /// or left out points beyond it: what it refused is left out
    /// (docs/adr/0035, point 23). Also false with a spline that solid-space
    /// refuses (decision D12), which meets nothing.
    bool complete{true};
};

/// Where the curves of `a` and `b` meet (docs/adr/0035, point 1). A text has no
/// curve: empty. A line of zero length, or a polyline segment that is exactly a
/// point, meets nothing; so does an elliptical arc that solid-space reduces to
/// a point (degenerateCurve). An ellipse meets lines, arcs, circles,
/// polylines and ellipses through solid-space's ellipse.hpp; Extended is the
/// whole ellipse. A spline meets every curve through solid-space's
/// any_curve.hpp (docs/tappe/0.8.2/PT13-selezione-snap.md, point 3), its
/// positions with the parameter (CurvePosition::parameter); the shared
/// stretches come from AnyOverlap, with `whole` as there: true only for two
/// closed splines (or a closed spline and a circle or a whole ellipse) with
/// the same points. Two splines with a stretch in common give it as one
/// shared stretch (docs/tappe/0.8.2/PT18-trim-extend.md, point 5).
///
/// A point where several segments of B meet A (a vertex of B, or a point
/// where B crosses itself) is listed once: at a vertex, on the segment that
/// follows it; otherwise on the segment of B with the lowest index.
[[nodiscard]] Intersections intersect(const Entity& a, Extension extendA, const Entity& b,
                                      Extension extendB);

/// Where a polyline meets itself: the common points of two segments that are
/// not consecutive, and those of two consecutive segments other than their
/// shared vertex. Both positions are on the polyline, onA before onB.
[[nodiscard]] Intersections selfIntersections(const Polyline& polyline);

/// A point of the host where one or more cutters meet it.
struct Cut {
    Vec2 point;
    CurvePosition onHost;
    /// The cutters through this exact point, by increasing index.
    std::vector<std::size_t> cutters;
};

struct HostCuts {
    /// In the exact order along the host; points of different cutters that are
    /// the same exact point form a single Cut. With a spline, a Cut is one
    /// passage of the host, as AnyHostIntersections::cuts of any_curve.hpp
    /// says.
    std::vector<Cut> cuts;
    /// Cutters that share a stretch with the host, by increasing index. They
    /// give no cuts (docs/adr/0035, point 4).
    std::vector<std::size_t> overlapping;
    bool complete{true};
};

/// The cuts that `cutters` make on `host`, as TRIM and EXTEND need them
/// (docs/adr/0035, points 4-6), from solid-space's intersectAlong. Texts among
/// the cutters cut nothing. With `hostCutsItself`, a polyline host also cuts
/// itself: every vertex is a cut, and so is every point of
/// selfIntersections(); such cuts may have no cutters.
///
/// Ellipses, elliptical arcs and splines cut and are cut (docs/adr/0060,
/// point 1; docs/tappe/0.8.2/PT18-trim-extend.md, point 1). With one of them
/// as the host or among the cutters the cuts come from intersectAlong of
/// any_curve.hpp (a polyline cutter gives one cutter per segment, with the
/// index of its entity; a polyline host goes segment by segment, a vertex
/// common to two segments being one cut, on the segment that follows);
/// without, from intersectAlong of intersection.hpp, which any_curve.hpp
/// gives bit for bit. The positions come from bridge::positionOf: the
/// station for lines, arcs, circles and polyline segments, the parameter for
/// ellipses and splines; the order of the cuts is that of solid-space. A
/// cutter that shares a stretch with the host goes in `overlapping`.
/// Extension::Extended of the host is the one of any_curve.hpp: the whole
/// ellipse for an elliptical arc (cuts after its end are AfterEnd), the two
/// rays of an open spline (BeforeStart and AfterEnd). A cutter solid-space
/// skips (other than a curve exactly a point), points omitted beyond its
/// domain, and a spline it refuses (decision D12), as the host or as a
/// cutter, give `complete` false; a refused spline takes and gives no cuts.
[[nodiscard]] HostCuts cutsAlong(const Entity& host, Extension extendHost,
                                 std::span<const Entity> cutters, bool hostCutsItself = false);

enum class Side : std::uint8_t { Left, On, Right };

/// The side of `point` with respect to the line or circle of the entity
/// (solid-space side()), looking along the curve: for a circle and an arc,
/// left is inside. For a polyline, of its segment nearest to the point
/// (closestPoint; on a tie the first). std::nullopt for a text, an ellipse and
/// a curve that is exactly a point (and for data solid-space refuses).
[[nodiscard]] std::optional<Side> sideOf(const Entity& entity, const Vec2& point);

/// The position of the point of the entity nearest to `point`, with
/// Tecnigrafo's projection (closestPoint; on a tie the first segment): Inside,
/// or AtStart or AtEnd when the nearest point is that end. For choosing among
/// cuts by a pick, not an exact decision (docs/adr/0035, point 5). A polyline
/// without segments gives AtStart of segment 0.
///
/// A spline: closestPosition() (spline.hpp), its Location and parameter. An
/// ellipse: the point and the Location of nearest() of solid-space, and the
/// parameter that Tecnigrafo computes from that point, with robust::atan2 in
/// the coordinates of the axes of the ellipse, brought into [0, 2π)
/// (docs/tappe/0.8.2/PT18-trim-extend.md, point 2). std::nullopt when
/// solid-space gives a diagnosis, or refuses the spline (decision D12): the
/// caller refuses the operation. Lines, arcs, circles and polylines always
/// have a position.
/// Precondition: not a Text (only TRIM, EXTEND, BREAK, FILLET and CHAMFER
/// use it).
[[nodiscard]] std::optional<CurvePosition> nearestPosition(const Entity& entity, const Vec2& point);

}  // namespace tg::core
