// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/bbox.hpp"
#include "tg/core/document.hpp"
#include "tg/core/entity_id.hpp"
#include "tg/core/snap_points.hpp"
#include "tg/core/vec2.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

/// The questions that selection and object snap ask the drawing
/// (docs/adr/0007, docs/adr/0008). Each one takes its candidates from
/// Document::query() and then decides with the exact geometry of
/// proximity.hpp and snap_points.hpp, so the answers are the same as visiting
/// every entity. Layers that are off or frozen are ignored; locked layers
/// remain queryable. The entities answer through the document (generated.hpp):
/// the types of the 0.8 with their drawn shapes.
namespace tg::core {

enum class RectangleMode : std::uint8_t { Window, Crossing };

/// The entity nearest to `point` within `tolerance` (drawing units), or
/// std::nullopt. At equal distance the highest id wins.
/// The distance is to the entity's curve, so a click inside a closed polyline
/// does not pick it; an empty polyline is never picked. A text is a region: a
/// click inside its box is at distance 0.
/// Precondition: tolerance >= 0.
[[nodiscard]] std::optional<EntityId> pickEntity(const Document& document, const Vec2& point,
                                                 double tolerance);

/// The entities selected by `rectangle`: Window takes those isInside(),
/// Crossing those isInside() or intersects(). Sorted by id.
/// An empty rectangle selects nothing.
[[nodiscard]] std::vector<EntityId> selectInRectangle(const Document& document,
                                                      const BBox& rectangle, RectangleMode mode);

/// The object snap for a pointer at `pointer` (docs/adr/0008, docs/adr/0033),
/// or std::nullopt. `aperture` is in drawing units.
///
/// Only segments within `aperture` of the pointer are considered; a polyline
/// with a single vertex counts as a zero-length segment, which offers only its
/// Endpoint. Among their enabled snap points within `aperture` of the pointer
/// (endpoints, intersections, midpoints, quadrants, perpendicular feet and
/// tangent points) the nearest to the pointer wins; at
/// equal distance the order is Endpoint, Intersection, Midpoint, Quadrant,
/// Perpendicular, Tangent (docs/adr/0033, point 5), then the highest id wins,
/// then the earliest segment. If there is none, the centre of the nearest
/// considered arc or the insertion point of the nearest considered text wins
/// (nearest by distance from the pointer to the arc or to the text box, not to
/// the snap point), with the same id and segment order on ties: a text is
/// considered when the pointer is within `aperture` of its box
/// (docs/adr/0013, point 6). With every mode disabled the result is always
/// std::nullopt.
///
/// With `modes.nearest`, between the two levels comes Nearest (docs/adr/0057,
/// point 2): if no snap point is within `aperture`, the point of the curve
/// nearest to the pointer, if within `aperture`, wins over centre and text
/// insertion point. The curves are the visible lines, circles, arcs,
/// polylines, ellipses and splines, and the shapes of the generated geometry of
/// inserts, dimensions and solids; a solid is measured from its sides, in the
/// order v0, v1, v3, v2, not from its filled region. Texts, the rows of an
/// MTEXT, the texts of the generated geometry, filled regions and hatches
/// give no Nearest. On equal distance the highest id wins; within a polyline
/// (or the sides of a solid) the earliest segment, and between the shapes of
/// one entity the first in generation order. The point is closestPoint(), and
/// on an ellipse and a spline solid-space's nearest() (ellipse.hpp,
/// spline.hpp). The insertion point
/// of an insert is a snap point (appendOwnSnapPointsOf()), so within
/// `aperture` it wins over Nearest. Extension and parallel give nothing here:
/// they are guides of the tracking.
///
/// Intersections come from pairs of visible curves within the aperture,
/// ellipses and splines included (intersections.hpp), and from self-intersections of each
/// such polyline, without extensions. Shared
/// stretches offer no intersection points (docs/adr/0033, point 3). A pair's
/// intersection carries its higher entity id; a self-intersection carries
/// the polyline id. These ids decide equal-distance, equal-rank ties.
///
/// The types of the 0.8 offer the points of each of their drawn shapes as
/// above, the shapes of one entity meeting each other too, and the points of
/// their own (appendOwnSnapPointsOf()), each within `aperture` of the
/// pointer like an endpoint. The rows of an MTEXT offer no points: a row
/// within `aperture` of the pointer makes the insertion point of the MTEXT
/// compete as the insertion point of a text, at the distance from the row's
/// box (docs/adr/0046, point 2).
///
/// `from` is the base point of the running command (Command::basePoint()):
/// the Perpendicular points start from it, and without it there are none. A
/// foot of a perpendicular competes only if it is within `aperture` of the
/// pointer, like every other point, not merely its curve.
/// Precondition: aperture >= 0.
[[nodiscard]] std::optional<SnapPoint> findSnap(const Document& document, const Vec2& pointer,
                                                double aperture, const SnapModes& modes,
                                                std::optional<Vec2> from = std::nullopt);

/// A snap point with where it comes from (docs/tappe/0.8.1/PT31, point 1):
/// what the tracking needs to acquire an extension, which SnapPoint lacks.
struct SnapHit {
    SnapPoint snap;
    EntityId entity;                     ///< the entity that gives the point
    std::optional<std::size_t> segment;  ///< for a polyline, the segment
    bool atStart{false};                 ///< an endpoint: the start of the curve or segment

    friend constexpr bool operator==(const SnapHit&, const SnapHit&) = default;
};

/// findSnap() with where the point comes from; findSnap() returns its
/// `snap`. The same candidates, priorities and ties.
///
/// `entity` is the entity of the document: for an intersection the higher
/// id of the pair, for the shapes of an insert or a dimension the insert or
/// the dimension. Only for the lines, arcs and polylines of the document
/// themselves, not for the shapes of the generated geometry, `segment` is
/// the index of the polyline segment that gives the point (the earliest one
/// on ties; 0 for a polyline with a single vertex) and `atStart` tells an
/// Endpoint at the start of the line, of the arc (bridge::arcEndpoints) or
/// of that segment from one at its end. Elsewhere `segment` is empty and
/// `atStart` false.
[[nodiscard]] std::optional<SnapHit> findSnapHit(const Document& document, const Vec2& pointer,
                                                 double aperture, const SnapModes& modes,
                                                 std::optional<Vec2> from = std::nullopt);

}  // namespace tg::core
