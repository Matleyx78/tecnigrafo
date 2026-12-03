// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/bbox.hpp"
#include "tg/core/vec2.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace tg::core {

class Document;
class Similarity;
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
    std::vector<Vec2> fitPoints;         ///< 74 and 11/21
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

// The functions of Spline that the common visits call, one line per type
// (docs/adr/0044, point 1; docs/tappe/0.8.2/PT5-scheletro.md, point 3), with
// the signatures of those of Ellipse. Each one but supported() has the
// precondition supported(spline), which is checked: until
// docs/tappe/0.8.2/PT6-spline-core.md their bodies are never reached.

/// False: the type is not realized yet (docs/adr/0044, point 1), so a
/// SPLINE stays unhandled. docs/tappe/0.8.2/PT6-spline-core.md changes it.
[[nodiscard]] bool supported(const Spline& spline);

// Spline is also a shape of the generated geometry (generated.hpp): the
// questions on a shape, which do not depend on the document.

/// The bounding box. It does not depend on the document.
[[nodiscard]] BBox boundingBox(const Spline& spline);

/// Distance from `point`, as distance(const Entity&, const Vec2&).
[[nodiscard]] double distanceOf(const Spline& spline, const Vec2& point);

/// Window selection, as isInside(const Entity&, const BBox&).
[[nodiscard]] bool isInsideOf(const Spline& spline, const BBox& rectangle);

/// Crossing selection, as intersects(const Entity&, const BBox&).
[[nodiscard]] bool intersectsOf(const Spline& spline, const BBox& rectangle);

/// Appends the enabled snap points, as appendSnapPoints(const Entity&, …).
void appendSnapPointsOf(const Spline& spline, const SnapModes& modes, std::vector<SnapPoint>& out,
                        const std::optional<Vec2>& from);

// The questions on the entity, as those of Ellipse (ellipse.hpp).

/// Every shape of the entity, in drawing coordinates, with its effective
/// properties, except those on frozen layers (docs/adr/0044, point 2).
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

/// The entity transformed by `similarity`, or a refusal (docs/adr/0044).
[[nodiscard]] TransformOutcome transformedOf(const Document& document, const Spline& spline,
                                             const Similarity& similarity, MirrorText mirrorText);

/// The grips, in order.
[[nodiscard]] std::vector<Vec2> gripPointsOf(const Spline& spline);

/// Moves grip `index` to `target`.
/// Precondition: index < gripPointsOf().size().
[[nodiscard]] GripResult moveGripOf(const Document& document, const Spline& spline,
                                    std::size_t index, const Vec2& target);

}  // namespace tg::core
