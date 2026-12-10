// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// The parallel curve of an entity, as OFFSET makes it (docs/adr/0035, points
// 10-12), decided and built by solid-space (solid_space/geom2d/offset.hpp,
// its ADR 0012; free_offset.hpp for ellipses and splines, its ADR 0022).
// This is a facade: it only translates. Whether the copy vanishes, where the
// joints are and whether the result is valid all come from solid-space;
// Tecnigrafo adds no threshold of its own and promises no more than
// solid-space does ("What is guaranteed" in offset.hpp of solid-space). The
// side of an ellipse or a spline is the one exception: free_offset.hpp leaves
// it to the caller, so Tecnigrafo reads it from the pick (decisions D13 and
// D17, docs/DECISIONI.md, 2026-12-02).

#include "tg/core/document.hpp"
#include "tg/core/tolerance.hpp"
#include "tg/core/vec2.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace tg::core {

enum class OffsetOutcome : std::uint8_t {
    Done,      ///< `entity` holds the copy
    Vanished,  ///< nothing is left at that distance
    Failed,    ///< solid-space could not make the copy (its outcome failed)
    NoSide,    ///< the side point lies exactly on the line or circle, or
               ///< gives no side of an ellipse or a spline
};

struct OffsetResult {
    OffsetOutcome outcome{OffsetOutcome::Failed};
    std::optional<Entity> entity;  ///< with Done: the same type as the input
    /// With Done for a polyline: solid-space's PolylineOffset::simple.
    bool simple{false};
    /// With Done for an ellipse or a spline: the pieces after `entity`, in the
    /// order of solid-space (along the curve; a piece through the start of a
    /// closed curve last). Empty for the other types.
    std::vector<Entity> more;
};

/// OFFSET (docs/adr/0035, points 10-12): the curve at `distance` (> 0) from
/// `entity`, on the side of `sidePoint`.
///
/// The side is sideOf(entity, sidePoint): Left gives the signed distance
/// +distance, Right -distance, for a polyline along the direction of its
/// vertices (the side is the one of its segment nearest to the point). On
/// gives NoSide; no side at all (a curve that is exactly a point, a polyline
/// without segments or with only segments that are exactly a point, data
/// solid-space refuses) gives Failed. In neither case is solid-space asked
/// for the copy.
///
/// - Line, arc, circle: offsetCurve. The copy has the curve solid-space gives;
///   an arc keeps the start and end angles of the input, bit for bit, with
///   the new radius.
/// - Polyline: offsetPolyline with the rule `rule`. The copy is open or closed
///   as the input, with the positions and bulges solid-space gives. Each
///   segment that comes from a segment of the input (PieceOrigin::source)
///   takes its start and end widths; a joint arc (PieceOrigin::gap) has
///   widths 0. The last vertex of an open copy has widths 0. Constant width,
///   linetype generation and every other property stay those of the input.
///
/// - Ellipse, elliptical arc, spline: offsetCurve of free_offset.hpp, with the
///   side read by Tecnigrafo (D13). One call to nearest() of solid-space gives
///   the point q nearest to `sidePoint`; with its distance exactly 0 the
///   result is NoSide, before any offset. The tangent at q is Tecnigrafo's:
///   for an ellipse -sin t * a + cos t * b, with t from q by robust::atan2 in
///   the coordinates of the axes and core::sinCos; for a spline the derivative
///   of the NURBS at the parameter of q (de Boor, rational form). The sign of
///   cross(tangent, sidePoint - q), compared exactly with 0, gives Left
///   (positive), Right (negative) or NoSide (zero, or a zero tangent). At a
///   corner of a spline (q at an inner knot repeated at least degree times,
///   or at the seam of a closed spline, where the two one-sided derivatives
///   do not point the same way) D17 decides: the side both one-sided products
///   give; with one of them 0, the side of the other; with opposite signs,
///   the outer side of the turn, opposite to the sign of cross(arriving,
///   leaving); with no turn (the curve goes back on itself), NoSide.
///   Each piece is a Spline (bridge::splineFrom) with flags kSplinePlanar,
///   plus kSplineClosed for a closed piece, and the Z of the input spline (0
///   for an ellipse); the first piece goes in `entity`, the others in `more`.
///   A spline that solid-space refuses (decision D12) gives Failed without
///   asking it; so does a diagnosis of nearest().
///
/// vanished gives Vanished, failed (whatever the reason) and any diagnosis of
/// solid-space give Failed.
/// Precondition: not a Text; distance finite and > 0.
[[nodiscard]] OffsetResult offsetEntity(const Entity& entity, double distance,
                                        const Vec2& sidePoint, const ToleranceRule& rule);

/// OFFSET with Through (docs/adr/0035, point 10): the copy through
/// `sidePoint`, at its distance from `entity` and on its side, as
/// offsetEntity.
///
/// - Ellipse, elliptical arc, spline: the one call to nearest() that gives
///   the point q and the side also gives the distance (docs/tappe/0.8.2/
///   PT19-offset.md, point 1): the point is never projected again. Its
///   distance exactly 0 gives NoSide, before any offset.
/// - The other types: the distance is distance(entity, sidePoint) of
///   proximity.hpp. Exactly 0 gives NoSide; a distance that is not finite (a
///   polyline without vertices) gives Failed. Otherwise offsetEntity with that
///   distance.
///
/// Precondition: not a Text.
[[nodiscard]] OffsetResult offsetThrough(const Entity& entity, const Vec2& sidePoint,
                                         const ToleranceRule& rule);

}  // namespace tg::core
