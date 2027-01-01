// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/array_command.hpp"

#include "tg/cmd/command_registry.hpp"
#include "tg/core/generated.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <memory>
#include <numeric>
#include <sstream>
#include <utility>
#include <variant>

namespace tg::cmd {
namespace {

// MaxArray counts placements after the original, regardless of the number of sources.
constexpr int kMaxCopies = 100000;
constexpr double kFullTurnDegrees = 360.0;

constexpr const char* kTypePrompt = "Enter the type of array [Rectangular/Polar] <{default}>:";
constexpr const char* kRowsPrompt = "Enter the number of rows (---) <1>:";
constexpr const char* kColumnsPrompt = "Enter the number of columns (|||) <1>";
constexpr const char* kRowDistancePrompt =
    "Enter the distance between rows or specify unit cell (---):";
constexpr const char* kCornerPrompt = "Specify opposite corner:";
constexpr const char* kColumnDistancePrompt = "Specify the distance between columns (|||):";
constexpr const char* kCenterOrBasePrompt = "Specify center point of array or [Base]:";
constexpr const char* kBasePrompt = "Specify the base point of objects:";
constexpr const char* kCenterPrompt = "Specify center point of array:";
constexpr const char* kItemsPrompt = "Enter the number of items in the array:";
constexpr const char* kFillPrompt = "Specify the angle to fill (+=ccw, -=cw) <360>:";
constexpr const char* kStepPrompt = "Angle between items:";
constexpr const char* kRotatePrompt = "Rotate arrayed objects? [Yes/No] <Y>:";

std::vector<Keyword> typeKeywords() {
    return {{"Rectangular", "R"}, {"Polar", "P"}};
}

std::vector<Keyword> rotateKeywords() {
    return {{"Yes", "Y"}, {"No", "N"}};
}

std::pair<core::Vec2, core::Vec2> hatchEdgeEndpoints(const core::HatchEdge& edge) {
    if (const auto* line = std::get_if<core::Line>(&edge.curve)) {
        return {line->start, line->end};
    }
    const auto polyline = core::toPolyline(std::get<core::Arc>(edge.curve));
    const auto vertices = polyline.vertices();
    return {vertices[0].position, vertices[1].position};
}

double distanceToEnds(const core::Vec2& point, const std::pair<core::Vec2, core::Vec2>& ends) {
    return std::min(core::distance(point, ends.first), core::distance(point, ends.second));
}

struct ReferencePoint {
    core::Vec2 operator()(const core::Line& line) const { return line.start; }

    core::Vec2 operator()(const core::Circle& circle) const { return circle.center; }

    core::Vec2 operator()(const core::Arc& arc) const { return arc.center; }

    core::Vec2 operator()(const core::Ellipse& ellipse) const { return ellipse.center; }

    core::Vec2 operator()(const core::Text& text) const { return core::textFrame(text).insertion; }

    core::Vec2 operator()(const core::MText& text) const { return text.insertion; }

    core::Vec2 operator()(const core::Insert& insert) const { return insert.insertion; }

    core::Vec2 operator()(const core::AttributeDefinition& attribute) const {
        return (*this)(attribute.text);
    }

    core::Vec2 operator()(const core::Dimension& dimension) const {
        const auto& definition = dimension.definition;
        if (definition.kind == core::DimensionKind::Linear ||
            definition.kind == core::DimensionKind::Aligned) {
            return definition.point13;
        }
        if (definition.kind == core::DimensionKind::Diameter) {
            return {std::midpoint(definition.linePoint.x, definition.point15.x),
                    std::midpoint(definition.linePoint.y, definition.point15.y)};
        }
        return definition.linePoint;
    }

    core::Vec2 operator()(const core::Polyline& polyline) const {
        const auto vertices = polyline.vertices();
        return vertices.empty() ? core::Vec2{} : vertices.front().position;
    }

    core::Vec2 operator()(const core::Solid& solid) const { return solid.vertices.front(); }

    core::Vec2 operator()(const core::Spline& spline) const { return spline.controlPoints.front(); }

    core::Vec2 operator()(const core::Hatch& hatch) const {
        if (hatch.loops.empty()) {
            return {};
        }
        const core::HatchLoop& loop = hatch.loops.front();
        if (loop.polyline) {
            return (*this)(*loop.polyline);
        }
        const auto [start, end] = hatchEdgeEndpoints(loop.edges.front());
        if (loop.edges.size() == 1) {
            return start;
        }
        // Per PT30, the first edge ends nearest the second edge. Ties keep
        // the written direction.
        const auto nextEnds = hatchEdgeEndpoints(loop.edges[1]);
        return distanceToEnds(start, nextEnds) < distanceToEnds(end, nextEnds) ? end : start;
    }
};

void copyEntity(CommandContext& context, core::EntityId id, const core::Entity& original,
                const core::Similarity& transform) {
    auto result = core::transformedIn(context.editor.document(), original, transform,
                                      core::MirrorText::Readable);
    if (!result.refusal.empty()) {
        context.message(std::move(result.refusal));
    } else if (result.entity) {
        context.editor.addCopy(id, std::move(*result.entity));
    }
}

std::optional<double> positiveCount(CommandContext& context, const Input& input) {
    if (const auto* number = std::get_if<ValueInput>(&input)) {
        const double count = number->value;
        if (count > 0.0 && std::isfinite(count) && count == std::floor(count)) {
            return count;
        }
        context.message("Requires a positive integer.");
    }
    return std::nullopt;
}

bool fullTurn(double degrees) {
    return std::abs(degrees) == kFullTurnDegrees;
}

double polarIntervals(double fill, double spacing) {
    const double intervals = std::abs(fill) / spacing;
    if (!std::isfinite(intervals)) {
        return intervals;
    }
    // Allow for rounding in the two angles and their division at an integer.
    constexpr double kRelativeRoundoff = 2.0 * std::numeric_limits<double>::epsilon();
    const double nearest = std::round(intervals);
    if (std::abs(intervals - nearest) <= kRelativeRoundoff * intervals) {
        return nearest;
    }
    return intervals;
}

bool finitePoint(const core::Vec2& point) {
    return std::isfinite(point.x) && std::isfinite(point.y);
}

Status rejectDisplacement(CommandContext& context) {
    context.message("Array displacement is out of range.");
    context.editor.rollback();
    return Status::Finished;
}

class ArrayCommand final : public Command {
public:
    void start(CommandContext& context) override;
    Status handle(CommandContext& context, const Input& input) override;

    void pointerMoved(const core::Vec2& /*point*/) override {}

    [[nodiscard]] Prompt prompt() const override;

    [[nodiscard]] std::span<const core::Entity> preview() const override { return {}; }

    [[nodiscard]] bool needsSelection() const override { return true; }

    [[nodiscard]] std::optional<core::Vec2> basePoint() const override;

private:
    enum class Stage : std::uint8_t {
        Selection,
        Type,
        Rows,
        Columns,
        RowDistance,
        CellCorner,
        ColumnDistance,
        CenterOrBase,
        Base,
        Center,
        Items,
        Fill,
        Step,
        Rotate
    };

    struct Source {
        core::EntityId id;
        core::Entity entity;
    };

    Status chooseGridSize(CommandContext& context, const Input& input);
    Status gridSpacing(CommandContext& context, const Input& input);
    Status polarLayout(CommandContext& context, const Input& input);
    Status checkCopies(CommandContext& context, double copies, Stage next);
    Status applyGrid(CommandContext& context);
    Status applyPolar(CommandContext& context, bool rotate);

    std::vector<Source> m_sources;
    Stage m_stage{Stage::Selection};
    ArrayType m_type{ArrayType::Rectangular};
    double m_rows{1.0};
    double m_columns{1.0};
    core::Vec2 m_cellCorner;
    core::Vec2 m_spacing;
    core::Vec2 m_center;
    std::optional<core::Vec2> m_base;
    // No item count until the user types it or the fill and step determine it.
    int m_items{0};
    double m_fill{kFullTurnDegrees};
    double m_step{0.0};
};

void ArrayCommand::start(CommandContext& context) {
    m_type = context.defaults.arrayType;
    context.editor.beginTransaction("Array");
}

Status ArrayCommand::handle(CommandContext& context, const Input& input) {
    const auto* keyword = std::get_if<KeywordInput>(&input);
    const auto* point = std::get_if<PointInput>(&input);
    const bool enter = std::holds_alternative<ConfirmInput>(input);
    switch (m_stage) {
        case Stage::Selection:
            if (const auto* selection = std::get_if<SelectionInput>(&input)) {
                m_sources.reserve(selection->ids.size());
                for (const core::EntityId id : selection->ids) {
                    if (const auto* record = context.editor.document().find(id)) {
                        m_sources.push_back({id, record->entity});
                    }
                }
                if (m_sources.empty()) {
                    context.editor.rollback();
                    return Status::Finished;
                }
                m_stage = Stage::Type;
            }
            break;
        case Stage::Type:
            if (enter || keyword != nullptr) {
                if (keyword != nullptr) {
                    m_type =
                        keyword->keyword == "Polar" ? ArrayType::Polar : ArrayType::Rectangular;
                }
                context.defaults.arrayType = m_type;
                m_stage = m_type == ArrayType::Polar ? Stage::CenterOrBase : Stage::Rows;
            }
            break;
        case Stage::Rows:
        case Stage::Columns:
            return chooseGridSize(context, input);
        case Stage::RowDistance:
        case Stage::CellCorner:
        case Stage::ColumnDistance:
            return gridSpacing(context, input);
        case Stage::CenterOrBase:
        case Stage::Center:
            if (point != nullptr) {
                m_center = point->point;
                context.lastPoint = m_center;
                m_stage = Stage::Items;
            } else if (keyword != nullptr && keyword->keyword == "Base") {
                m_stage = Stage::Base;
            }
            break;
        case Stage::Base:
            if (point != nullptr) {
                m_base = point->point;
                context.lastPoint = m_base;
                m_stage = Stage::Center;
            }
            break;
        case Stage::Items:
        case Stage::Fill:
        case Stage::Step:
            return polarLayout(context, input);
        case Stage::Rotate:
            if (enter || keyword != nullptr) {
                return applyPolar(context, enter || keyword->keyword == "Yes");
            }
            break;
    }
    return Status::Continue;
}

Status ArrayCommand::chooseGridSize(CommandContext& context, const Input& input) {
    const auto count = std::holds_alternative<ConfirmInput>(input) ? std::optional{1.0}
                                                                   : positiveCount(context, input);
    if (!count) {
        return Status::Continue;
    }
    if (m_stage == Stage::Rows) {
        m_rows = *count;
        m_stage = Stage::Columns;
        return Status::Continue;
    }

    m_columns = *count;
    return checkCopies(context, (m_rows * m_columns) - 1.0,
                       m_rows > 1.0 ? Stage::RowDistance : Stage::ColumnDistance);
}

Status ArrayCommand::gridSpacing(CommandContext& context, const Input& input) {
    if (const auto* point = std::get_if<PointInput>(&input)) {
        context.lastPoint = point->point;
        if (m_stage == Stage::RowDistance) {
            m_cellCorner = point->point;
            m_stage = Stage::CellCorner;
        } else if (m_stage == Stage::CellCorner) {
            m_spacing = point->point - m_cellCorner;
            return applyGrid(context);
        }
    } else if (const auto* number = std::get_if<ValueInput>(&input)) {
        if (m_stage == Stage::RowDistance) {
            m_spacing.y = number->value;
            if (m_columns > 1.0) {
                m_stage = Stage::ColumnDistance;
                return Status::Continue;
            }
            return applyGrid(context);
        }
        if (m_stage == Stage::ColumnDistance) {
            m_spacing.x = number->value;
            return applyGrid(context);
        }
    }
    return Status::Continue;
}

Status ArrayCommand::polarLayout(CommandContext& context, const Input& input) {
    const bool enter = std::holds_alternative<ConfirmInput>(input);
    if (m_stage == Stage::Items) {
        if (enter) {
            m_stage = Stage::Fill;
        } else if (const auto count = positiveCount(context, input)) {
            const Status status = checkCopies(context, *count - 1.0, Stage::Fill);
            if (status == Status::Continue) {
                m_items = static_cast<int>(*count);
            }
            return status;
        }
        return Status::Continue;
    }

    double degrees = kFullTurnDegrees;
    if (const auto* value = std::get_if<ValueInput>(&input)) {
        degrees = value->value;
    } else if (const auto* point = std::get_if<PointInput>(&input)) {
        const core::Vec2 direction = point->point - m_center;
        if (!finitePoint(direction)) {
            context.message("Array angle is out of range.");
            return Status::Continue;
        }
        degrees = core::radiansToDegrees(core::atan2(direction.y, direction.x));
        context.lastPoint = point->point;
    } else if (m_stage != Stage::Fill || !enter) {
        return Status::Continue;
    }

    if (m_stage == Stage::Fill) {
        m_fill = degrees;
        m_stage = m_items > 0 ? Stage::Rotate : Stage::Step;
        return Status::Continue;
    }

    // The fill specifies the direction, and the included angle sets the spacing.
    const double spacing = std::abs(degrees);
    if (!(spacing > 0.0)) {
        context.message("Value must be nonzero.");
        return Status::Continue;
    }
    // The end of a partial sweep is included. The end of a full turn is the
    // original position, so it is excluded even when the spacing divides it.
    const double intervals = polarIntervals(m_fill, spacing);
    const double copies = fullTurn(m_fill) ? std::ceil(intervals) - 1.0 : std::floor(intervals);
    const Status status = checkCopies(context, copies, Stage::Rotate);
    if (status == Status::Continue) {
        m_items = static_cast<int>(copies) + 1;
        m_step = std::copysign(spacing, m_fill);
    }
    return status;
}

Status ArrayCommand::checkCopies(CommandContext& context, double copies, Stage next) {
    if (copies > kMaxCopies) {
        std::ostringstream count;
        count.imbue(std::locale::classic());
        count << std::fixed << std::setprecision(0) << copies;
        context.message("Request rejected.");
        context.message("This would create approximately " + count.str() +
                        " objects, exceeding the limit of " + std::to_string(kMaxCopies) +
                        " objects imposed by the MaxArray setting.");
    } else if (copies > 0.0) {
        m_stage = next;
        return Status::Continue;
    } else {
        context.message("One-element array, nothing to do.");
    }
    context.editor.rollback();
    return Status::Finished;
}

Status ArrayCommand::applyGrid(CommandContext& context) {
    const int columns = static_cast<int>(m_columns);
    const int rows = static_cast<int>(m_rows);
    if (!finitePoint({(columns - 1) * m_spacing.x, (rows - 1) * m_spacing.y})) {
        return rejectDisplacement(context);
    }
    for (int column = 0; column < columns; ++column) {
        // The indices advance down a column before moving to the next one.
        for (int row = column == 0 ? 1 : 0; row < rows; ++row) {
            const auto translation =
                core::Similarity::translation({column * m_spacing.x, row * m_spacing.y});
            for (const Source& source : m_sources) {
                copyEntity(context, source.id, source.entity, translation);
            }
        }
    }
    context.editor.commit();
    return Status::Finished;
}

Status ArrayCommand::applyPolar(CommandContext& context, bool rotate) {
    const int items = m_items;
    const int divisions = fullTurn(m_fill) ? items : items - 1;
    std::vector<core::Vec2> bases;
    if (!rotate) {
        bases.reserve(m_sources.size());
        for (const Source& source : m_sources) {
            bases.push_back(m_base ? *m_base : std::visit(ReferencePoint{}, source.entity));
        }
    }
    for (int index = 1; index < items; ++index) {
        double degrees = index * m_step;
        if (m_step == 0.0) {
            const double numerator = index * m_fill;
            degrees = std::isfinite(numerator) ? numerator / divisions
                                               : (static_cast<double>(index) / divisions) * m_fill;
        }
        const auto rotation =
            core::Similarity::rotation(core::reducedDegreesToRadians(degrees), m_center);
        if (!finitePoint(rotation.apply({}))) {
            return rejectDisplacement(context);
        }
        for (std::size_t sourceIndex = 0; sourceIndex < m_sources.size(); ++sourceIndex) {
            const Source& source = m_sources[sourceIndex];
            auto transform = rotation;
            if (!rotate) {
                const core::Vec2& base = bases[sourceIndex];
                const core::Vec2 displacement = rotation.apply(base) - base;
                if (!finitePoint(displacement)) {
                    return rejectDisplacement(context);
                }
                transform = core::Similarity::translation(displacement);
            }
            copyEntity(context, source.id, source.entity, transform);
        }
    }
    context.editor.commit();
    return Status::Finished;
}

std::optional<core::Vec2> ArrayCommand::basePoint() const {
    if (m_stage == Stage::CellCorner) {
        return m_cellCorner;
    }
    if (m_stage == Stage::Fill || m_stage == Stage::Step) {
        return m_center;
    }
    return std::nullopt;
}

Prompt ArrayCommand::prompt() const {
    switch (m_stage) {
        case Stage::Selection:
            return {"Select objects:", {}};
        case Stage::Type:
            return {m_type == ArrayType::Polar ? "Enter the type of array [Rectangular/Polar] <P>:"
                                               : "Enter the type of array [Rectangular/Polar] <R>:",
                    typeKeywords()};
        case Stage::Rows:
            return {kRowsPrompt, {}, PromptKind::Number};
        case Stage::Columns:
            return {kColumnsPrompt, {}, PromptKind::Number};
        case Stage::RowDistance:
            return {kRowDistancePrompt, {}, PromptKind::Distance};
        case Stage::CellCorner:
            return {kCornerPrompt, {}};
        case Stage::ColumnDistance:
            return {kColumnDistancePrompt, {}, PromptKind::Distance};
        case Stage::CenterOrBase:
            return {kCenterOrBasePrompt, {{"Base", "B"}}};
        case Stage::Base:
            return {kBasePrompt, {}};
        case Stage::Center:
            return {kCenterPrompt, {}};
        case Stage::Items:
            return {kItemsPrompt, {}, PromptKind::Number};
        case Stage::Fill:
            return {kFillPrompt, {}, PromptKind::Number};
        case Stage::Step:
            return {kStepPrompt, {}, PromptKind::Number};
        case Stage::Rotate:
            return {kRotatePrompt, rotateKeywords()};
    }
    return {};
}

}  // namespace

void registerArrayCommand(CommandRegistry& registry) {
    registry.add(
        {"ARRAY",
         {"AR", "-ARRAY"},
         "Creates a rectangular or polar array of independent copies.",
         true,
         {{"type", kTypePrompt, ValueType::Keyword, typeKeywords(), true},
          {"rows", kRowsPrompt, ValueType::Real, {}, true},
          {"columns", kColumnsPrompt, ValueType::Real, {}, true},
          {"row-distance", kRowDistancePrompt, ValueType::Distance, {}, false},
          {"cell-corner", kCornerPrompt, ValueType::Point, {}, false},
          {"column-distance", kColumnDistancePrompt, ValueType::Distance, {}, false},
          {"center-or-base", kCenterOrBasePrompt, ValueType::Point, {{"Base", "B"}}, false},
          {"base", kBasePrompt, ValueType::Point, {}, false},
          {"center", kCenterPrompt, ValueType::Point, {}, false},
          {"items", kItemsPrompt, ValueType::Real, {}, true},
          {"fill", kFillPrompt, ValueType::Real, {}, true},
          {"step", kStepPrompt, ValueType::Real, {}, false},
          {"rotate", kRotatePrompt, ValueType::Keyword, rotateKeywords(), true}}},
        [] { return std::make_unique<ArrayCommand>(); });
}

}  // namespace tg::cmd
