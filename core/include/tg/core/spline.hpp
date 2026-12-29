// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/bbox.hpp"
#include "tg/core/transform2d.hpp"
#include "tg/core/vec2.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace tg::core {

class Document;
class Similarity;
struct CurvePoint;
struct EntityRecord;
struct GeneratedItem;
struct GripResult;
struct SnapModes;
struct SnapPoint;
struct TransformOutcome;
enum class MirrorText : std::uint8_t;

/// Bits of group 70 of a SPLINE (docs/adr/0059, point 1). The model keeps
/// the whole value: bits it does not name are written back as read.
inline constexpr std::uint32_t kSplineClosed = 1;
inline constexpr std::uint32_t kSplinePeriodic = 2;
inline constexpr std::uint32_t kSplineRational = 4;
inline constexpr std::uint32_t kSplinePlanar = 8;
inline constexpr std::uint32_t kSplineLinear = 16;
inline constexpr std::uint32_t kSplineKnotsChord = 32;
inline constexpr std::uint32_t kSplineKnotsSquareRoot = 64;
inline constexpr std::uint32_t kSplineKnotsUniform = 128;
inline constexpr std::uint32_t kSplineFitMethod = 1024;

/// DXF SPLINE in the plane (docs/adr/0059). The curve is the NURBS of
/// `degree` given by knots, controlPoints and weights; the fit data say how
/// it was made.
struct Spline {
    int degree{3};                       ///< 71, 1 to 10
    std::uint32_t flags{kSplinePlanar};  ///< 70, every bit kept
    std::vector<double> knots;           ///< 72 and 40, in file order
    std::vector<Vec2> controlPoints;     ///< 73 and 10/20
    std::vector<double> weights;         ///< 41: empty, or one per control point
    /// 74 and 11/21. A closed spline read from a DXF repeats the first one at
    /// the end; one made by Tecnigrafo or read from a DWG does not:
    /// fitInputOf() gives the junction once in both cases.
    std::vector<Vec2> fitPoints;
    std::optional<Vec2> startTangent;    ///< 12/22, as in the file
    std::optional<Vec2> endTangent;      ///< 13/23, as in the file
    double knotTolerance{1e-9};          ///< 42, AutoCAD's value
    double controlTolerance{1e-10};      ///< 43
    std::optional<double> fitTolerance;  ///< 44, present with fit data
    double z{0.0};                       ///< 30 and 31: the common Z
    /// Not in the file: the control points were interpolated by
    /// Tecnigrafo with a fit tolerance above 0 (decision D11): the DXF
    /// writer leaves the fit data out, so that AutoCAD keeps this curve.
    bool fitByTecnigrafo{false};

    friend bool operator==(const Spline&, const Spline&) = default;
};

/// True when the spline is valid (docs/adr/0059, point 1): degree 1 to 10;
/// at least degree + 1 control points; as many knots as control points plus
/// degree plus 1, finite and non-decreasing, with knots[degree] <
/// knots[controlPoints.size()]; weights empty or one per control point, each
/// finite and above 0; every coordinate, tangent, tolerance and the Z
/// finite. The flags are not checked: any valid vector of weights is used
/// with or without kSplineRational, because the flags describe the file and
/// do not change the curve. Normal and Z of the single points are checked by
/// the DXF reader.
[[nodiscard]] bool supported(const Spline& spline);

/// The parameter range of the curve: knots[degree] to
/// knots[controlPoints.size()]. Precondition: supported(spline).
[[nodiscard]] std::array<double, 2> domain(const Spline& spline);

/// The side from which to evaluate an internal knot.
enum class KnotSide : std::uint8_t { Before, After };

/// The point of parameter `u`, clamped into domain(), by de Boor's
/// algorithm in homogeneous coordinates (weights, when there are any).
/// For drawing on screen only (docs/adr/0059, point 2): no selection, snap
/// or command decides with it. Precondition: supported(spline).
///
/// At an internal knot it is the value from After; at the end of the domain
/// the last non-empty knot span. A point where the algorithm takes a control
/// point unchanged (the ends of a clamped spline, the vertices of degree 1 at
/// their knots) is that control point, bit for bit.
[[nodiscard]] Vec2 pointAt(const Spline& spline, double u);

/// The one-sided value at `u`: Before uses the last non-empty knot span
/// ending at an internal knot, After the first one beginning there. Away
/// from an internal knot both sides equal pointAt(). For drawing only,
/// with the same precondition as pointAt(). Before at the start of the
/// domain and After at its end use the first and the last non-empty span.
[[nodiscard]] Vec2 pointAt(const Spline& spline, double u, KnotSide side);

/// How a command drops the fit data of a spline, as the files of AutoCAD
/// show (docs/adr/0059, point 4). Both remove the fit points, the tangents
/// and the fit tolerance and clear bits 32, 64 and 128; Purge also clears
/// kSplineFitMethod (TRIM, Purge, Refine, a weight: 70 = 8 from 1064); Edit
/// keeps kSplineFitMethod, when it is set, and sets bit 256 (EXTEND, FILLET,
/// BREAK, LENGTHEN Total, Kink: 70 = 1288 from 1064); without
/// kSplineFitMethod it sets nothing (a spline by control vertices: 70 = 8
/// stays 8). fitByTecnigrafo becomes false. Knots, control points, weights and the other bits stay.
enum class FitDataDrop : std::uint8_t { Purge, Edit };
[[nodiscard]] Spline droppingFitData(Spline spline, FitDataDrop how);

/// The spline without its fit data, as AutoCAD drops it: no fit points,
/// tangents or fit tolerance, and none of bits 1024, 32, 64 and 128 in
/// flags; fitByTecnigrafo false; knots, control points and weights
/// unchanged. The same as droppingFitData(spline, FitDataDrop::Purge).
[[nodiscard]] Spline withoutFitData(Spline spline);

/// True when solid-space accepts the curve of the spline: magnitude() and
/// isClosed() of spline.hpp of solid-space give no diagnosis. A supported
/// spline that solid-space refuses (an inner knot repeated so that the curve
/// breaks, a coordinate or knot beyond 2^50, a weight ratio beyond 2^20, a
/// curve that is a single point) is drawn, kept, transformed and chosen with
/// a window, but never picked, snapped or modified (decision D12,
/// docs/DECISIONI.md, 2026-12-02). Precondition: supported(spline).
[[nodiscard]] bool acceptedBySolidSpace(const Spline& spline);

/// True when the curve is closed: its exact start and end are the same point
/// (isClosed() of solid-space), whatever kSplineClosed says.
/// Precondition: acceptedBySolidSpace(spline).
[[nodiscard]] bool isClosed(const Spline& spline);

/// The spline made by SPLINE with Method CV. The open curve uses the given
/// points as control points and uniform clamped knots. The closed curve is
/// the uniform periodic B-spline of the points in a ring, represented with
/// clamped knots as AutoCAD writes it. A degree above points.size() - 1 is
/// reduced to that value. Preconditions: 1 <= degree <= 10 and at least two
/// points.
[[nodiscard]] Spline controlSpline(std::span<const Vec2> points, int degree, bool closed);

/// The spline that the affine map `m` makes of `spline`: the control
/// points mapped; under a similarity (similarityOf) also the fit points,
/// and the tangents through the linear part, made unit vectors again with
/// hypot; under any other map withoutFitData(), which removes only the
/// four fit-data bits and leaves every other, including unknown, flag.
/// Weights are always unchanged; flags are unchanged only under a
/// similarity. Knots are unchanged too, except that a similarity of scale s
/// multiplies by s the knots of a spline that keeps fit points and has
/// kSplineKnotsChord, as AutoCAD writes them (docs/adr/0059, point 4).
/// A tangent the linear part leaves unchanged (a move) stays bit for bit,
/// one of length 0, which no file of AutoCAD has, stays (0, 0). A
/// singular `m` gives a spline whose control points lie on a line or a
/// point: transformedShape() gives nothing for it.
/// Precondition: supported(spline).
[[nodiscard]] Spline transformed(const Spline& spline, const Transform2D& m);

/// The same under a similarity known as such (the commands): fit data
/// kept, through similarity.matrix(), without asking similarityOf.
/// Precondition: supported(spline).
[[nodiscard]] Spline transformed(const Spline& spline, const Similarity& similarity);

// The questions of solid-space's spline.hpp (docs/adr/0059, point 3;
// docs/tappe/0.8.2/PT13-selezione-snap.md, point 1). A spline that
// solid-space refuses (decision D12, acceptedBySolidSpace() false) is never
// passed to it: no distance, no nearest point, no crossing, no snap point,
// and a window by the box of its control points. A diagnosis of nearest(),
// meetsRectangle() or withinRectangle() on a spline it accepts gives the
// same answers (infinity, std::nullopt, false), without that window.

/// Distance from `point` to the spline as given, never its extension
/// (docs/adr/0059, point 3): solid-space's nearest(), within its declared
/// error. Infinite for a spline solid-space refuses (D12).
/// Precondition: supported(spline).
[[nodiscard]] double distance(const Spline& spline, const Vec2& point);

/// The point of the spline nearest to `point` (nearest()); an end of an open
/// spline is the end of endpoints(), bit for bit. Among candidates almost at
/// the same distance any may come back (the band of nearest()).
/// std::nullopt for a spline solid-space refuses. Precondition: supported().
[[nodiscard]] std::optional<Vec2> closestPoint(const Spline& spline, const Vec2& point);

/// The same, with its position: Location and parameter of SplinePosition
/// (bridge::positionOf). For choosing by a pick (TRIM, BREAK, LENGTHEN,
/// SPLINEDIT Add), not an exact decision (docs/adr/0035, point 5).
[[nodiscard]] std::optional<CurvePoint> closestPosition(const Spline& spline, const Vec2& point);

/// Crossing selection, borders included: meetsRectangle(). False for a
/// spline solid-space refuses. An empty rectangle is false.
/// Precondition: supported(spline).
[[nodiscard]] bool intersects(const Spline& spline, const BBox& rectangle);

// The functions of Spline that the common visits call, one line per type
// (docs/adr/0044, point 1), with the signatures of those of Ellipse. Each
// one has the precondition supported(spline), which is checked.

// Spline is also a shape of the generated geometry (generated.hpp): the
// questions on a shape, which do not depend on the document.

/// The bounding box of the curve: bounds() of solid-space, which holds the
/// curve and not its control points, rounded outward. For a spline
/// solid-space refuses (D12), the box of the control points, which holds
/// the curve because the weights are positive (decision D2). It does not
/// depend on the document.
[[nodiscard]] BBox boundingBox(const Spline& spline);

/// Distance from `point`, as distance(const Entity&, const Vec2&):
/// distance(const Spline&, const Vec2&).
[[nodiscard]] double distanceOf(const Spline& spline, const Vec2& point);

/// Window selection, as isInside(const Entity&, const BBox&):
/// withinRectangle() of solid-space, the curve and not its control points.
/// For a spline solid-space refuses (D12), true when the box of the control
/// points lies in `rectangle`, borders included. An empty rectangle is false.
[[nodiscard]] bool isInsideOf(const Spline& spline, const BBox& rectangle);

/// Crossing selection, as intersects(const Entity&, const BBox&):
/// intersects(const Spline&, const BBox&).
[[nodiscard]] bool intersectsOf(const Spline& spline, const BBox& rectangle);

/// Appends the enabled snap points, as appendSnapPoints(const Entity&, …),
/// in this order (docs/adr/0059, point 3): Endpoint at the start and at the
/// end of an open spline (isClosed() false), from endpoints() of
/// solid-space, so that they are the ends that nearest() gives bit for bit;
/// Midpoint at half the length() of solid-space, by pointAtDistance() from
/// the start (on a closed spline from its start too); with `from`, the
/// Perpendicular feet of perpendicularFeet(), in its order, without its
/// stretches (docs/adr/0033, point 3). No Center and no Quadrant. Tangent
/// and Intersection come from findSnap() (document_query.hpp), through
/// tangentPoints() (fillet.hpp) and intersect() (intersections.hpp). A
/// spline solid-space refuses (D12) gives none; a mode for which solid-space
/// gives a diagnosis gives none either.
void appendSnapPointsOf(const Spline& spline, const SnapModes& modes, std::vector<SnapPoint>& out,
                        const std::optional<Vec2>& from);

// The questions on the entity, as those of Ellipse (ellipse.hpp).

/// Every shape of the entity, in drawing coordinates, with its effective
/// properties, except those on frozen layers (docs/adr/0044, point 2): the
/// spline as it is, as for Ellipse.
[[nodiscard]] std::vector<GeneratedItem> generateOf(const Document& document,
                                                    const EntityRecord& record,
                                                    const Spline& spline);

/// The extent registered in the spatial index: the bounding box of every
/// shape of generateOf(), drawn or not.
[[nodiscard]] BBox extentOf(const Document& document, const EntityRecord& record,
                            const Spline& spline);

/// The distance from `point`: the least distance of the drawn shapes,
/// infinity without any.
[[nodiscard]] double distanceOf(const Document& document, const EntityRecord& record,
                                const Spline& spline, const Vec2& point);

/// Window selection: every drawn shape inside `rectangle`, and at least one.
[[nodiscard]] bool isInsideOf(const Document& document, const EntityRecord& record,
                              const Spline& spline, const BBox& rectangle);

/// Crossing selection: a drawn shape that crosses `rectangle`.
[[nodiscard]] bool intersectsOf(const Document& document, const EntityRecord& record,
                                const Spline& spline, const BBox& rectangle);

/// Appends the snap points that none of its shapes gives: none.
void appendOwnSnapPointsOf(const Document& document, const EntityRecord& record,
                           const Spline& spline, const SnapModes& modes,
                           std::vector<SnapPoint>& out, const std::optional<Vec2>& from);

/// The entity transformed by `similarity`: transformed(spline, similarity),
/// never a refusal (docs/adr/0044).
[[nodiscard]] TransformOutcome transformedOf(const Document& document, const Spline& spline,
                                             const Similarity& similarity, MirrorText mirrorText);

/// The grips, in order (docs/adr/0059, point 7): the fit points of a spline
/// that has them (fitInputOf() gives a value), one per fit point; otherwise
/// the control points, with a single grip for the first and the last when
/// they are the same doubles (the seam of a closed spline). A spline that
/// solid-space refuses has none (decision D12). The shapes of the generated
/// geometry have no grip: grips belong to the entity.
[[nodiscard]] std::vector<Vec2> gripPointsOf(const Spline& spline);

/// Moves grip `index` to `target`: for a fit point, Fit data Move,
/// refittedSpline() with that point at `target` (F10 of autocad-splinedit);
/// for a control point, Move vertex, splineWithControlPoint() (V4, V6), which
/// on the seam moves the last point and the two neighbours too. Invalid, with
/// the spline unchanged and no refusal, when that function gives
/// std::nullopt or a spline that is not supported() or that solid-space
/// refuses. Precondition: index < gripPointsOf().size().
[[nodiscard]] GripResult moveGripOf(const Document& document, const Spline& spline,
                                    std::size_t index, const Vec2& target);

}  // namespace tg::core
