// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/tolerance.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace tg::core {

/// The result of JOIN (docs/adr/0035, points 17-20). `source` is the source
/// entity as it becomes, when its type does not change; otherwise empty, and
/// `created` holds the new entity. `consumed` lists the indexes, into the
/// input, of the entities the result absorbs (the source excluded).
struct JoinResult {
    std::optional<Entity> source;
    std::optional<Entity> created;
    std::vector<std::size_t> consumed;
    /// Arcs of the source's circle that reach the whole circle (docs/adr/0035,
    /// point 17): `created` is the circle, which the command applies only if
    /// the user answers Yes to "Convert to circle?"; with No nothing joins.
    /// Never set with `close` of joinToSource, which asks nothing.
    bool formsCircle{false};
};

/// JOIN of `entities`, entities[0] the source, the others in the order they
/// were chosen: aligned lines into a line, when the source and every other
/// entity are lines aligned with the source; arcs of one circle into an arc
/// (or, reaching the whole circle, into a circle: `formsCircle`), when the
/// source and every other entity are arcs on the source's circle; elliptical
/// arcs of one ellipse into an elliptical arc (or, reaching the whole
/// ellipse, into the whole ellipse, without `formsCircle`), when the source
/// and every other entity are elliptical arcs on the source's ellipse
/// (onSameEllipse() of solid-space, docs/tappe/0.8.2/PT21-join.md, point 1);
/// a chain that holds a spline or an elliptical arc into a spline
/// (joinIntoSpline(), docs/adr/0060, point 4); otherwise a chain of
/// contiguous lines, arcs and polylines into a polyline.
/// std::nullopt when nothing joins.
[[nodiscard]] std::optional<JoinResult> join(std::span<const Entity> entities,
                                             const ToleranceRule& rule);

/// The script sequence (docs/adr/0035, point 19): only what the source's type
/// accepts (a line: aligned lines; an arc: arcs of its circle; an elliptical
/// arc: elliptical arcs of its ellipse, never a line; a spline: any open
/// curves, with joinIntoSpline(); a polyline: contiguous lines, arcs and
/// polylines). `close` (arcs and elliptical arcs only) closes the arc into a
/// circle, the elliptical arc into the whole ellipse.
[[nodiscard]] std::optional<JoinResult> joinToSource(std::span<const Entity> entities,
                                                     const ToleranceRule& rule, bool close = false);

/// JOIN with a spline as source, Join of SPLINEDIT and a multiple JOIN with
/// an elliptical arc or a spline among other curves (docs/adr/0060, point
/// 4): `entities[0]` the source: an open spline or an elliptical arc for JOIN
/// with a source and for SPLINEDIT Join; for a multiple JOIN (`join`), the
/// first object chosen, of any type that joins, when the chain holds a spline
/// or an elliptical arc. The others are lines, arcs, elliptical arcs, open
/// polylines and open splines. The contiguous chain grows from `entities[0]`
/// and keeps its direction (docs/adr/0035, point 18, the order fixed), each
/// piece in its direction or reversed; joinToSpline() of solid-space makes one
/// open spline of it, with bridge::splineFrom: kSplinePlanar,
/// kSplineRational when solid-space gives weights (a piece that is not a
/// spline, F3 of autocad-splinedit: 70 = 12), no fit data, the Z of the
/// source. The result is `source` when `entities[0]` is a spline, otherwise
/// `created` (docs/adr/0031, points 6--7). `consumed` indexes into `entities`.
/// std::nullopt when nothing joins, when the source is a closed spline, a
/// whole ellipse or a spline refused by solid-space (decision D12), and when
/// solid-space refuses the chain.
///
/// Two ends touch by the tolerance rule, as in the chain of polylines; where
/// a piece starts, joinToSpline() keeps the end of the piece before it in
/// the chain, without stitching. An entity whose pieces solid-space refuses
/// one by one (a closed or degenerate curve) never joins. A source that is
/// not a spline gives Z 0: the Z of a line, an arc or an elliptical arc is
/// not in the model, and the command keeps it with the properties and the
/// data of the source (Editor::addCopy).
[[nodiscard]] std::optional<JoinResult> joinIntoSpline(std::span<const Entity> entities,
                                                       const ToleranceRule& rule);

}  // namespace tg::core
