// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/intersections.hpp"
#include "tg/core/spline.hpp"

#include <cstdint>
#include <optional>

namespace tg::core {

/// A place on the curve of an entity, as intersect(), cutsAlong() and the
/// constructions of solid-space give it: the point and its position.
struct CurvePoint {
    Vec2 point;
    CurvePosition position;
};

/// How the part runs from `from` to `to`. The caller knows it exactly, from
/// the order of HostCuts::cuts or from a construction; partOf never deduces it
/// from points or stations, which are rounded (#359).
enum class PartCourse : std::uint8_t {
    Direct,       ///< `from` comes before `to`, without passing the start
    AcrossStart,  ///< a circle, a closed polyline, a whole ellipse or a closed
                  ///< spline, passing its start (angle 0, vertex 0,
                  ///< parameter 0, the first parameter of the domain)
    SamePlace,    ///< `from` and `to` are the same place: nothing in between
};

enum class PartOutcome : std::uint8_t {
    Done,              ///< `entity` holds the part
    Empty,             ///< nothing is left: the part does not stay
    NotRepresentable,  ///< the exact part exists, but the model cannot hold it
};

struct PartResult {
    PartOutcome outcome{PartOutcome::Empty};
    std::optional<Entity> entity;  ///< with Done
};

/// The part of `entity` from `from` to `to`, each std::nullopt for its start
/// or its end (docs/adr/0035, point 5):
/// - Line: from `from` to `to`;
/// - Arc: counter-clockwise from `from` to `to`;
/// - Circle: the arc counter-clockwise from `from` to `to` (both required);
/// - Polyline: the vertices between the two places, with the cut segments
///   ending at the given points; a closed polyline becomes open, running from
///   `from` to `to`, across its vertex 0 with AcrossStart (both required);
/// - Ellipse, an elliptical arc: counter-clockwise from `from` to `to`, with
///   startParameter and endParameter taken from CurvePosition::parameter of
///   the places, bit for bit (those of the arc where a place is missing). A
///   whole ellipse: as a circle, both places required, AcrossStart when the
///   part passes parameter 0. Two parameters that are the same angle: Empty
///   with Direct, NotRepresentable with AcrossStart (an arc never becomes a
///   whole ellipse) (docs/tappe/0.8.2/PT18-trim-extend.md, point 3);
/// - Spline: part() of solid-space between the positions of the places
///   (bridge::splinePositionOf), where a place is missing AtStart with the
///   first parameter of domain() or AtEnd with the last; on a closed spline
///   (both required) the stretch from `from` to `to` in the direction of the
///   spline, across its start with AcrossStart. The result has the flags of
///   the spline without kSplineClosed and kSplinePeriodic, then
///   droppingFitData() with `drop` (docs/adr/0059, point 4): TRIM leaves
///   Purge, the commands that edit pass Edit. A stretch that is a single
///   point (degenerateCurve) is Empty; any other diagnosis, and a spline
///   solid-space refuses (decision D12), NotRepresentable.
/// `drop` counts only for a spline.
/// Every supplied boundary point replaces the endpoint or vertex exactly,
/// including AtStart/AtEnd at an existing vertex. Supplied arc endpoints are
/// also rebuilt, even at AtStart/AtEnd; omitted endpoints keep their angles.
/// New arc angles come from solid_space::robust::atan2
/// of (point - centre), brought into [0, 2π) with normalizeAngle: the ends of
/// an arc lie within the error, not exactly on the given points. A cut
/// polyline arc gets the bulge of its new included angle; the widths of a cut
/// polyline segment are interpolated by length (docs/adr/0031, point 9), with
/// stations measured from its start in either direction. An interior end cut
/// copies the following original vertex's bulge and widths to the final,
/// non-drawing vertex, replacing only its position.
/// Every other property of the entity stays.
/// Empty with SamePlace, before anything else (on a closed spline part()
/// would give the whole curve), and when the part is a single arc (an Arc, a part of
/// a Circle, or a part of a polyline within one curved segment) whose two
/// angles, or two vertices, come out equal while the exact part is the short
/// one (Direct, on one segment); NotRepresentable when they come out equal
/// and the exact part is the long one (AcrossStart): it never becomes a
/// circle. If computed angles contradict PartCourse or containment in the
/// original arc, use the minimum angular correction restoring both facts:
/// collapse the two angles, or move one or both angles to original endpoints
/// (for a circle, to the side of the 0/2*pi cut required by PartCourse). Minimize
/// the sum of circular angular displacements with exact computed comparisons,
/// no threshold; ties prefer the original start, then the part's start.
/// This applies to either direction of curved polyline segments. A collapsed
/// cut arc within several segments has bulge 0 and keeps the supplied points.
/// Circle cut band (solid-space ADR 0013, point 4): when both exact places
/// are within the declared error of the 0/2*pi cut, on opposite sides, the
/// minimum correction has a free but deterministic outcome, which may be
/// the opposite piece to the exact one, for Direct and AcrossStart alike.
/// Precondition: not a Text; no place is BeforeStart or AfterEnd (extendTo
/// takes those); with Direct, `from` does not come after `to` in the order of
/// cutsAlong; AcrossStart only for a circle, a closed polyline, a whole
/// ellipse or a spline (closed), with `to` not after `from`. A polyline vertex is AtStart of the
/// following segment (vertex 0 is segment 0, also on a closed polyline); only the final vertex of
/// an open polyline is AtEnd of its last segment.
[[nodiscard]] PartResult partOf(const Entity& entity, const std::optional<CurvePoint>& from,
                                const std::optional<CurvePoint>& to, PartCourse course,
                                FitDataDrop drop = FitDataDrop::Purge);

enum class EntityEnd : std::uint8_t { Start, End };

/// `entity` with its end `end` brought to `to`, beyond that end (EXTEND, and
/// FILLET and CHAMFER when the point is BeforeStart or AfterEnd; docs/adr/0035,
/// point 6):
/// - Line: along its line, `to` BeforeStart for the start, AfterEnd for the end;
/// - Arc: along its circle, `to` AfterEnd for both ends: for the start the
///   circle is run backwards from the start;
/// - open Polyline: its first or last segment that is not exactly a point
///   (as Extension::Extended, P14), the same way as a line or an arc; the
///   vertices of the segments exactly a point between that segment and the
///   end take the new point and keep all their other data (docs/adr/0006);
/// - Ellipse, an elliptical arc: along its ellipse, the new parameter that
///   of CurvePosition::parameter of `to`, bit for bit, AfterEnd for both
///   ends as for an arc; parameters that come out the same angle are
///   NotRepresentable;
/// - open Spline: part() of solid-space from the other end to the position
///   of `to` on the ray of this end (BeforeStart for the start, AfterEnd for
///   the end), then as partOf(), with `drop`
///   (docs/tappe/0.8.2/PT18-trim-extend.md, point 3).
/// The new point of a line and of a polyline is `to`, exactly; a new arc
/// angle comes as in partOf, with the same minimum angular correction when
/// it contradicts extension: the allowed interval is the complement of the
/// original arc. Choose between the minimum extension (the changed original
/// endpoint) and closing the full turn (the other endpoint); ties prefer the
/// original arc's start, in either direction. The latter is NotRepresentable.
/// A whole ellipse and a closed spline are not extended.
/// Precondition: a Line, an Arc, an open Polyline, an elliptical arc or an
/// open Spline; `to` is on the segment above, BeforeStart or AfterEnd as said.
[[nodiscard]] PartResult extendTo(const Entity& entity, EntityEnd end, const CurvePoint& to,
                                  FitDataDrop drop = FitDataDrop::Purge);

}  // namespace tg::core
