// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/generated.hpp"

#include "dimension_graphics.hpp"
#include "insert_snap.hpp"
#include "tg/core/arc_geometry.hpp"
#include "tg/core/attribute_definition.hpp"
#include "tg/core/dimension.hpp"
#include "tg/core/hatch.hpp"
#include "tg/core/insert.hpp"
#include "tg/core/mtext.hpp"
#include "tg/core/proximity.hpp"
#include "tg/core/text_affine.hpp"
#include "tg/core/text_metrics.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// The five entities of before the 0.8, which answer by themselves.
template <typename T>
constexpr bool kAnswersByItself =
    std::is_same_v<T, Polyline> || std::is_same_v<T, Line> || std::is_same_v<T, Circle> ||
    std::is_same_v<T, Arc> || std::is_same_v<T, Text>;

/// The shape types that are also entities and answer as shapes by
/// themselves, without the document (solid.hpp, ellipse.hpp, spline.hpp).
template <typename T>
constexpr bool kShapeOfItsOwn =
    std::is_same_v<T, Solid> || std::is_same_v<T, Ellipse> || std::is_same_v<T, Spline>;

bool isIdentity(const Transform2D& transform) {
    return transform.apply(Vec2{}) == Vec2{} &&
           transform.applyToVector({1.0, 0.0}) == Vec2{1.0, 0.0} &&
           transform.applyToVector({0.0, 1.0}) == Vec2{0.0, 1.0};
}

/// An entity of a shape type as the shape.
GeneratedShape shapeOf(const Entity& entity) {
    return std::visit(
        [](const auto& value) -> GeneratedShape {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_constructible_v<GeneratedShape, const T&>) {
                return value;
            } else {
                // Never: transformed() keeps the type of a shape.
                return Polyline{};
            }
        },
        entity);
}

// --- Formatted pieces: the parallelogram of formattedTextBox() --------------

// The roundoff allowance of the text box in proximity.cpp, relative to the
// operands: a FormattedText answers as a Text with the same box would.
constexpr double kRoundoff = 32.0 * std::numeric_limits<double>::epsilon();

bool inRange(double value, double lower, double upper) {
    const double tolerance =
        kRoundoff * std::max({std::abs(value), std::abs(lower), std::abs(upper)});
    return value >= lower - tolerance && value <= upper + tolerance;
}

bool overlaps(double lowerA, double upperA, double lowerB, double upperB) {
    const double tolerance = kRoundoff * std::max({std::abs(lowerA), std::abs(upperA),
                                                   std::abs(lowerB), std::abs(upperB)});
    return upperA >= lowerB - tolerance && upperB >= lowerA - tolerance;
}

/// The lowest and highest projections of `points` on `axis`.
template <std::size_t N>
std::array<double, 2> project(const std::array<Vec2, N>& points, const Vec2& axis) {
    double lower = dot(points.front(), axis);
    double upper = lower;
    for (const Vec2& point : points) {
        lower = std::min(lower, dot(point, axis));
        upper = std::max(upper, dot(point, axis));
    }
    return {lower, upper};
}

BBox formattedBoundingBox(const FormattedText& piece) {
    BBox box;
    for (const Vec2& corner : formattedTextBox(piece)) {
        box.expand(corner);
    }
    return box;
}

/// As the distance of a Text from its box (proximity.cpp): 0 inside the
/// parallelogram, otherwise the distance from its nearest side.
double formattedDistance(const FormattedText& piece, const Vec2& point) {
    const TextFrame frame = textFrame(piece.text);
    const std::array<Vec2, 4> box = formattedTextBox(piece);
    const std::array<Vec2, 2> normals{frame.xAxis.perpendicular(), frame.yAxis.perpendicular()};
    const bool inside = std::ranges::all_of(normals, [&](const Vec2& normal) {
        const auto [lower, upper] = project(box, normal);
        return inRange(dot(point, normal), lower, upper);
    });
    if (inside) {
        return 0.0;
    }
    double nearest = kInfinity;
    for (std::size_t i = 0; i < box.size(); ++i) {
        const PolylineSegment side{box.at(i), box.at((i + 1) % box.size())};
        nearest = std::min(nearest, distance(side, point));
    }
    return nearest;
}

/// Window selection of a Text (proximity.cpp): its box inside.
bool formattedIsInside(const FormattedText& piece, const BBox& rectangle) {
    const BBox box = formattedBoundingBox(piece);
    return !box.isEmpty() && !rectangle.isEmpty() && rectangle.contains(box.min()) &&
           rectangle.contains(box.max());
}

/// Crossing selection of a Text (proximity.cpp): separating axes, those of
/// the rectangle and the normals of the sides of the parallelogram.
bool formattedIntersects(const FormattedText& piece, const BBox& rectangle) {
    const BBox bounds = formattedBoundingBox(piece);
    if (bounds.isEmpty() || rectangle.isEmpty() ||
        !overlaps(bounds.min().x, bounds.max().x, rectangle.min().x, rectangle.max().x) ||
        !overlaps(bounds.min().y, bounds.max().y, rectangle.min().y, rectangle.max().y)) {
        return false;
    }
    if (formattedIsInside(piece, rectangle)) {
        return true;
    }
    const std::array<Vec2, 4> box = formattedTextBox(piece);
    const Vec2 low = rectangle.min();
    const Vec2 high = rectangle.max();
    const std::array<Vec2, 4> corners{low, Vec2{high.x, low.y}, high, Vec2{low.x, high.y}};
    const TextFrame frame = textFrame(piece.text);
    const std::array<Vec2, 4> axes{Vec2{1.0, 0.0}, Vec2{0.0, 1.0}, frame.xAxis.perpendicular(),
                                   frame.yAxis.perpendicular()};
    return std::ranges::all_of(axes, [&](const Vec2& axis) {
        const auto [pieceLower, pieceUpper] = project(box, axis);
        const auto [rectangleLower, rectangleUpper] = project(corners, axis);
        return overlaps(pieceLower, pieceUpper, rectangleLower, rectangleUpper);
    });
}

// --- Curves: the shapes other than a filled region ---------------------------

double curveDistance(const GeneratedShape& shape, const Vec2& point) {
    return std::visit(
        [&](const auto& value) -> double {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, FilledRegion>) {
                return kInfinity;  // never asked: see shapeDistance()
            } else if constexpr (std::is_same_v<T, FormattedText>) {
                return formattedDistance(value, point);
            } else if constexpr (std::is_same_v<T, TextLine>) {
                return distance(Entity{value.line}, point);
            } else if constexpr (kShapeOfItsOwn<T>) {
                return distanceOf(value, point);
            } else {
                return distance(Entity{value}, point);
            }
        },
        shape);
}

bool curveIsInside(const GeneratedShape& shape, const BBox& rectangle) {
    return std::visit(
        [&](const auto& value) -> bool {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, FilledRegion>) {
                return false;  // never asked: see shapeIsInside()
            } else if constexpr (std::is_same_v<T, FormattedText>) {
                return formattedIsInside(value, rectangle);
            } else if constexpr (std::is_same_v<T, TextLine>) {
                return isInside(Entity{value.line}, rectangle);
            } else if constexpr (kShapeOfItsOwn<T>) {
                return isInsideOf(value, rectangle);
            } else {
                return isInside(Entity{value}, rectangle);
            }
        },
        shape);
}

bool curveIntersects(const GeneratedShape& shape, const BBox& rectangle) {
    return std::visit(
        [&](const auto& value) -> bool {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, FilledRegion>) {
                return false;  // never asked: see shapeIntersects()
            } else if constexpr (std::is_same_v<T, FormattedText>) {
                return formattedIntersects(value, rectangle);
            } else if constexpr (std::is_same_v<T, TextLine>) {
                return intersects(Entity{value.line}, rectangle);
            } else if constexpr (kShapeOfItsOwn<T>) {
                return intersectsOf(value, rectangle);
            } else {
                return intersects(Entity{value}, rectangle);
            }
        },
        shape);
}

// --- Filled regions ----------------------------------------------------------

/// The side of `point` with respect to the line from `start` to `end`: the
/// sign of cross(end - start, point - start), positive on the left. It is
/// computed from the endpoints in a fixed order, so the reversed segment gives
/// exactly the opposite value. A point on the line goes where the ray test of
/// crossSegment() puts it: moved right (+X), then up (+Y), so that neither an
/// edge through it nor a vertex at its height counts.
double sideOf(const Vec2& start, const Vec2& end, const Vec2& point) {
    const bool inOrder = start.x < end.x || (start.x == end.x && start.y < end.y);
    double side = inOrder ? cross(end - start, point - start) : -cross(start - end, point - end);
    if (side == 0.0) {
        const Vec2 chord = end - start;
        side = chord.y != 0.0 ? -chord.y : chord.x;
    }
    return side;
}

/// Flips `inside` when the ray from `point` towards +X crosses the segment
/// from `start` to `end` with `bulge`: once for its chord, once more when the
/// point lies between the chord and the arc. Both decisions use the same side
/// of the chord (sideOf()), whichever the direction of the loop. `bulge` is 0
/// for a segment that PolylineSegment::isArc() takes as straight
/// (docs/adr/0036, point 7).
void crossSegment(const Vec2& start, const Vec2& end, double bulge, const Vec2& point,
                  bool& inside) {
    const double pointSide = sideOf(start, end, point);
    if ((start.y > point.y) != (end.y > point.y)) {
        // The chord crosses the height of the point: to its right when the
        // point is left of a chord going up, or right of one going down.
        const bool up = end.y > start.y;
        if (up ? pointSide > 0.0 : pointSide < 0.0) {
            inside = !inside;
        }
    }
    if (bulge == 0.0) {
        return;
    }
    const ArcGeometry arc = arcFromBulge(start, end, bulge);
    const Vec2 chord = end - start;
    // A positive bulge runs counter-clockwise: the arc lies right of the chord.
    const Vec2 middle = ((start + end) * 0.5) + (Vec2{chord.y, -chord.x} * (bulge * 0.5));
    const double arcSide = cross(chord, middle - start);
    if (distance(point, arc.center) < arc.radius &&
        ((pointSide > 0.0 && arcSide > 0.0) || (pointSide < 0.0 && arcSide < 0.0))) {
        inside = !inside;
    }
}

/// Even-odd parity of `point` for one loop, closed even when its flag is not.
bool loopEncloses(const Polyline& loop, const Vec2& point) {
    bool inside = false;
    for (std::size_t i = 0; i < loop.segmentCount(); ++i) {
        const PolylineSegment segment = loop.segment(i);
        crossSegment(segment.start, segment.end, segment.isArc() ? segment.bulge : 0.0, point,
                     inside);
    }
    if (!loop.isClosed() && loop.vertexCount() > 1) {
        crossSegment(loop.vertices().back().position, loop.vertices().front().position, 0.0, point,
                     inside);
    }
    return inside;
}

/// True where the region is filled: the even-odd rule over all its loops.
bool regionFilledAt(const FilledRegion& region, const Vec2& point) {
    const std::optional<Transform2D> inverse = region.transform.inverted();
    if (!inverse) {
        return false;
    }
    const Vec2 local = inverse->apply(point);
    bool filled = false;
    for (const Polyline& loop : region.loops) {
        if (loopEncloses(loop, local)) {
            filled = !filled;
        }
    }
    return filled;
}

/// The boundary of a region, in drawing coordinates: curves only, never a
/// filled region.
std::vector<GeneratedShape> regionBoundary(const FilledRegion& region) {
    std::vector<GeneratedShape> boundary;
    const bool identity = isIdentity(region.transform);
    for (const Polyline& loop : region.loops) {
        if (identity) {
            boundary.emplace_back(loop);
            continue;
        }
        for (GeneratedShape& piece : transformedShape(loop, region.transform)) {
            boundary.push_back(std::move(piece));
        }
    }
    return boundary;
}

BBox regionBoundingBox(const FilledRegion& region) {
    BBox box;
    const bool identity = isIdentity(region.transform);
    for (const Polyline& loop : region.loops) {
        const BBox own = loop.boundingBox();
        if (own.isEmpty()) {
            continue;
        }
        if (identity) {
            box.expand(own);
            continue;
        }
        const std::array corners{own.min(), Vec2{own.max().x, own.min().y}, own.max(),
                                 Vec2{own.min().x, own.max().y}};
        for (const Vec2& corner : corners) {
            box.expand(region.transform.apply(corner));
        }
    }
    return box;
}

double regionDistance(const FilledRegion& region, const Vec2& point) {
    if (regionFilledAt(region, point)) {
        return 0.0;
    }
    double nearest = kInfinity;
    for (const GeneratedShape& piece : regionBoundary(region)) {
        nearest = std::min(nearest, curveDistance(piece, point));
    }
    return nearest;
}

bool regionInside(const FilledRegion& region, const BBox& rectangle) {
    const std::vector<GeneratedShape> boundary = regionBoundary(region);
    return !boundary.empty() && std::ranges::all_of(boundary, [&](const GeneratedShape& piece) {
        return curveIsInside(piece, rectangle);
    });
}

bool regionIntersects(const FilledRegion& region, const BBox& rectangle) {
    if (rectangle.isEmpty()) {
        return false;
    }
    const std::vector<GeneratedShape> boundary = regionBoundary(region);
    return std::ranges::any_of(
               boundary,
               [&](const GeneratedShape& piece) { return curveIntersects(piece, rectangle); }) ||
           regionFilledAt(region, rectangle.min());
}

/// The exact ellipse that `transform` makes of a circle, an arc or an
/// ellipse (docs/adr/0052, point 2), or std::nullopt for the other shapes.
/// Nothing for a singular map, whose image is not an ellipse.
std::optional<std::vector<GeneratedShape>> transformedConic(const GeneratedShape& shape,
                                                            const Transform2D& transform) {
    std::optional<Ellipse> ellipse;
    if (const auto* circle = std::get_if<Circle>(&shape)) {
        ellipse = asEllipse(*circle);
    } else if (const auto* arc = std::get_if<Arc>(&shape)) {
        ellipse = asEllipse(*arc);
    } else if (const auto* own = std::get_if<Ellipse>(&shape)) {
        ellipse = *own;
    }
    if (!ellipse) {
        return std::nullopt;
    }
    const Ellipse result = transformed(*ellipse, transform);
    if (!supported(result)) {
        return std::vector<GeneratedShape>{};
    }
    return std::vector<GeneratedShape>{result};
}

/// The exact image of a polyline under an affine map that is not a
/// similarity (docs/tappe/0.8/PT16-blocchi-core.md, point 3). Without arcs, a
/// polyline through the mapped vertices; with arcs, its segments in order,
/// lines and elliptical arcs. The widths are lost on every piece
/// (docs/DECISIONI.md, 2026-11-14, "Secondo giro delle revisioni PT4 e PT5",
/// P8).
std::vector<GeneratedShape> affinePolyline(const Polyline& polyline, const Transform2D& transform) {
    std::vector<GeneratedShape> pieces;
    bool hasArc = false;
    for (std::size_t i = 0; i < polyline.segmentCount(); ++i) {
        hasArc = hasArc || polyline.segment(i).isArc();
    }
    if (!hasArc) {
        std::vector<PolylineVertex> vertices;
        vertices.reserve(polyline.vertexCount());
        for (const PolylineVertex& vertex : polyline.vertices()) {
            vertices.push_back({transform.apply(vertex.position), 0.0, 0.0, 0.0});
        }
        Polyline mapped{std::move(vertices), polyline.isClosed()};
        mapped.setContinuousLinetype(polyline.continuousLinetype());
        pieces.emplace_back(std::move(mapped));
        return pieces;
    }
    for (std::size_t i = 0; i < polyline.segmentCount(); ++i) {
        const PolylineSegment segment = polyline.segment(i);
        if (!segment.isArc()) {
            pieces.emplace_back(Line{transform.apply(segment.start), transform.apply(segment.end)});
            continue;
        }
        // The arc counter-clockwise from its start angle: a clockwise
        // segment (negative sweep) runs from its end.
        const ArcGeometry geometry = arcFromBulge(segment.start, segment.end, segment.bulge);
        const double from =
            geometry.sweep > 0.0 ? geometry.startAngle : geometry.startAngle + geometry.sweep;
        const double to =
            geometry.sweep > 0.0 ? geometry.startAngle + geometry.sweep : geometry.startAngle;
        const Arc arc{geometry.center, geometry.radius, normalizeAngle(from), normalizeAngle(to)};
        for (GeneratedShape& piece :
             transformedConic(arc, transform).value_or(std::vector<GeneratedShape>{})) {
            pieces.push_back(std::move(piece));
        }
    }
    return pieces;
}

}  // namespace

std::array<Vec2, 4> formattedTextBox(const FormattedText& piece) {
    // textBox() with the measures of the face and the tracking.
    const TextFrame frame = textFrame(piece.text);
    const FontMetrics& metrics = fontMetrics(piece.face);
    const double width = textWidth(displayText(piece.text.value), piece.face) * frame.height *
                         frame.widthFactor * piece.tracking;
    const double bottom = metrics.descent * frame.height;
    const double top = metrics.ascent * frame.height;
    const auto place = [&](double x, double y) {
        return frame.origin + frame.xAxis * x + frame.yAxis * y;
    };
    return {place(0.0, bottom), place(width, bottom), place(width, top), place(0.0, top)};
}

namespace {

/// `text` under `transform`, as transformedShape() maps a Text: through
/// transformed() under a similarity, decomposed under another map
/// (docs/tappe/0.8/PT17-attributi-core.md, point 2), nothing under a
/// singular one.
std::optional<Text> mappedText(const Text& text, const Transform2D& transform) {
    if (const std::optional<Similarity> similarity = similarityOf(transform)) {
        return std::get<Text>(transformed(Entity{text}, *similarity, MirrorText::Mirrored));
    }
    if (transform.determinant() == 0.0) {
        return std::nullopt;
    }
    return transformedText(text, transform);
}

}  // namespace

std::vector<GeneratedShape> transformedShape(const GeneratedShape& shape,
                                             const Transform2D& transform) {
    if (const auto* piece = std::get_if<FormattedText>(&shape)) {
        // Its text as a Text is, keeping the variant and the tracking
        // (docs/tappe/0.8.1/PT8-impaginazione-formati.md, point 1).
        std::optional<Text> mapped = mappedText(piece->text, transform);
        if (!mapped) {
            return {};
        }
        return {FormattedText{std::move(*mapped), piece->face, piece->tracking}};
    }
    if (const auto* textLine = std::get_if<TextLine>(&shape)) {
        return {TextLine{
            Line{transform.apply(textLine->line.start), transform.apply(textLine->line.end)}}};
    }
    if (std::holds_alternative<Ellipse>(shape)) {
        // Every affine map, similarities included, on the same exact path.
        return transformedConic(shape, transform).value_or(std::vector<GeneratedShape>{});
    }
    if (const auto* spline = std::get_if<Spline>(&shape)) {
        // Every affine map on the same path, which keeps the fit data only
        // under a similarity (docs/adr/0059, point 4); a singular map, whose
        // image is no curve of the plane, gives nothing.
        if (transform.determinant() == 0.0) {
            return {};
        }
        return {transformed(*spline, transform)};
    }
    if (const auto* region = std::get_if<FilledRegion>(&shape)) {
        // A region keeps the map, whatever it is (docs/adr/0044, point 2).
        return {FilledRegion{region->loops, transform * region->transform}};
    }
    if (const auto* solid = std::get_if<Solid>(&shape)) {
        // Its vertices map exactly under every affine map.
        Solid result = *solid;
        for (Vec2& vertex : result.vertices) {
            vertex = transform.apply(vertex);
        }
        return {result};
    }
    const std::optional<Similarity> similarity = similarityOf(transform);
    if (!similarity) {
        if (const auto* line = std::get_if<Line>(&shape)) {
            return {Line{transform.apply(line->start), transform.apply(line->end)}};
        }
        if (const auto* polyline = std::get_if<Polyline>(&shape)) {
            return affinePolyline(*polyline, transform);
        }
        if (const auto* text = std::get_if<Text>(&shape)) {
            // Decomposed (docs/tappe/0.8/PT17-attributi-core.md, point 2).
            if (transform.determinant() == 0.0) {
                return {};
            }
            return {transformedText(*text, transform)};
        }
        // Circles and arcs become ellipses.
        return transformedConic(shape, transform).value_or(std::vector<GeneratedShape>{});
    }
    const std::optional<Entity> entity = shapeEntity(shape);
    assert(entity.has_value());
    return {shapeOf(transformed(*entity, *similarity, MirrorText::Mirrored))};
}

std::vector<GeneratedItem> generate(const Document& document, const EntityRecord& record) {
    assert(isSupported(record.entity));
    return std::visit(
        [&](const auto& value) -> std::vector<GeneratedItem> {
            using T = std::decay_t<decltype(value)>;
            if constexpr (kAnswersByItself<T>) {
                if (!isVisible(document, record)) {
                    return {};
                }
                return {GeneratedItem{value, effectiveProperties(document, record)}};
            } else {
                std::vector<GeneratedItem> items = generateOf(document, record, value);
                std::erase_if(items,
                              [](const GeneratedItem& item) { return !item.properties.visible; });
                return items;
            }
        },
        record.entity);
}

BBox extent(const Document& document, const EntityRecord& record) {
    assert(isSupported(record.entity));
    return std::visit(
        [&](const auto& value) -> BBox {
            if constexpr (kAnswersByItself<std::decay_t<decltype(value)>>) {
                return value.boundingBox();
            } else {
                return extentOf(document, record, value);
            }
        },
        record.entity);
}

double distance(const Document& document, const EntityRecord& record, const Vec2& point) {
    return std::visit(
        [&](const auto& value) -> double {
            if constexpr (kAnswersByItself<std::decay_t<decltype(value)>>) {
                return distance(record.entity, point);
            } else {
                return distanceOf(document, record, value, point);
            }
        },
        record.entity);
}

bool isInside(const Document& document, const EntityRecord& record, const BBox& rectangle) {
    return std::visit(
        [&](const auto& value) -> bool {
            if constexpr (kAnswersByItself<std::decay_t<decltype(value)>>) {
                return isInside(record.entity, rectangle);
            } else {
                return isInsideOf(document, record, value, rectangle);
            }
        },
        record.entity);
}

bool intersects(const Document& document, const EntityRecord& record, const BBox& rectangle) {
    return std::visit(
        [&](const auto& value) -> bool {
            if constexpr (kAnswersByItself<std::decay_t<decltype(value)>>) {
                return intersects(record.entity, rectangle);
            } else {
                return intersectsOf(document, record, value, rectangle);
            }
        },
        record.entity);
}

void appendSnapPoints(const Document& document, const EntityRecord& record, const SnapModes& modes,
                      std::vector<SnapPoint>& out, const std::optional<Vec2>& from) {
    std::visit(
        [&](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (kAnswersByItself<T>) {
                appendSnapPoints(record.entity, modes, out, from);
            } else {
                // The rows of an MTEXT give no snap points of their own: only
                // its insertion point (docs/adr/0046, point 2;
                // docs/tappe/0.8/PT13-mtext-core.md, point 6). A hatch gives
                // none at all, as AutoCAD with OSNAPHATCH 0 (docs/adr/0048,
                // point 4), not even inside a block. Nor the rows of the
                // MTEXT of a dimension: that MTEXT gives its own points
                // (docs/tappe/0.8/PT23-quote-lineari.md, point 7).
                if constexpr (std::is_same_v<T, Insert> || std::is_same_v<T, Dimension>) {
                    for (const GeneratedItem& item : snapItemsOf(document, record, value)) {
                        appendShapeSnapPoints(item.shape, modes, out, from);
                    }
                } else if constexpr (!std::is_same_v<T, MText> && !std::is_same_v<T, Hatch>) {
                    for (const GeneratedItem& item : generate(document, record)) {
                        appendShapeSnapPoints(item.shape, modes, out, from);
                    }
                }
                appendOwnSnapPointsOf(document, record, value, modes, out, from);
            }
        },
        record.entity);
}

TransformOutcome transformedIn(const Document& document, const Entity& entity,
                               const Similarity& similarity, MirrorText mirrorText) {
    assert(isSupported(entity));
    return std::visit(
        [&](const auto& value) -> TransformOutcome {
            if constexpr (kAnswersByItself<std::decay_t<decltype(value)>>) {
                return {transformed(entity, similarity, mirrorText), {}};
            } else {
                return transformedOf(document, value, similarity, mirrorText);
            }
        },
        entity);
}

GripResult moveGripIn(const Document& document, const Entity& entity, std::size_t index,
                      const Vec2& target) {
    assert(isSupported(entity));
    return std::visit(
        [&](const auto& value) -> GripResult {
            if constexpr (kAnswersByItself<std::decay_t<decltype(value)>>) {
                return moveGrip(entity, index, target);
            } else {
                return moveGripOf(document, value, index, target);
            }
        },
        entity);
}

BBox shapeBoundingBox(const GeneratedShape& shape) {
    return std::visit(
        [](const auto& value) -> BBox {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, FilledRegion>) {
                return regionBoundingBox(value);
            } else if constexpr (std::is_same_v<T, FormattedText>) {
                return formattedBoundingBox(value);
            } else if constexpr (std::is_same_v<T, TextLine>) {
                return value.line.boundingBox();
            } else if constexpr (kShapeOfItsOwn<T>) {
                return boundingBox(value);
            } else {
                return value.boundingBox();
            }
        },
        shape);
}

double shapeDistance(const GeneratedShape& shape, const Vec2& point) {
    if (const auto* region = std::get_if<FilledRegion>(&shape)) {
        return regionDistance(*region, point);
    }
    return curveDistance(shape, point);
}

bool shapeIsInside(const GeneratedShape& shape, const BBox& rectangle) {
    if (const auto* region = std::get_if<FilledRegion>(&shape)) {
        return regionInside(*region, rectangle);
    }
    return curveIsInside(shape, rectangle);
}

bool shapeIntersects(const GeneratedShape& shape, const BBox& rectangle) {
    if (const auto* region = std::get_if<FilledRegion>(&shape)) {
        return regionIntersects(*region, rectangle);
    }
    return curveIntersects(shape, rectangle);
}

void appendShapeSnapPoints(const GeneratedShape& shape, const SnapModes& modes,
                           std::vector<SnapPoint>& out, const std::optional<Vec2>& from) {
    std::visit(
        [&](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, FilledRegion> || std::is_same_v<T, FormattedText> ||
                          std::is_same_v<T, TextLine>) {
                // A piece of a formatted MTEXT gives no snap point
                // (docs/tappe/0.8.1/PT8-impaginazione-formati.md, point 1).
                return;
            } else if constexpr (kShapeOfItsOwn<T>) {
                appendSnapPointsOf(value, modes, out, from);
            } else {
                appendSnapPoints(Entity{value}, modes, out, from);
            }
        },
        shape);
}

std::optional<Entity> shapeEntity(const GeneratedShape& shape) {
    return std::visit(
        [](const auto& value) -> std::optional<Entity> {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, FilledRegion>) {
                return std::nullopt;
            } else if constexpr (std::is_same_v<T, FormattedText>) {
                return Entity{value.text};
            } else if constexpr (std::is_same_v<T, TextLine>) {
                return Entity{value.line};
            } else {
                return Entity{value};
            }
        },
        shape);
}

BBox extentOfItems(std::span<const GeneratedItem> items) {
    BBox box;
    for (const GeneratedItem& item : items) {
        box.expand(shapeBoundingBox(item.shape));
    }
    return box;
}

double distanceToDrawnItems(std::span<const GeneratedItem> items, const Vec2& point) {
    double nearest = kInfinity;
    for (const GeneratedItem& item : items) {
        if (item.properties.visible) {
            nearest = std::min(nearest, shapeDistance(item.shape, point));
        }
    }
    return nearest;
}

bool drawnItemsInside(std::span<const GeneratedItem> items, const BBox& rectangle) {
    bool any = false;
    for (const GeneratedItem& item : items) {
        if (!item.properties.visible) {
            continue;
        }
        if (!shapeIsInside(item.shape, rectangle)) {
            return false;
        }
        any = true;
    }
    return any;
}

bool drawnItemsIntersect(std::span<const GeneratedItem> items, const BBox& rectangle) {
    return std::ranges::any_of(items, [&](const GeneratedItem& item) {
        return item.properties.visible && shapeIntersects(item.shape, rectangle);
    });
}

}  // namespace tg::core
