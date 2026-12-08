// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/lengthen_command.hpp"

#include "tg/cmd/value_format.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/math.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"

#include <cmath>
#include <string>
#include <utility>
#include <variant>

namespace tg::cmd {
namespace {

constexpr auto kCannotLengthen = "Cannot LENGTHEN this object.";

std::string modeName(core::LengthenKind kind) {
    switch (kind) {
        case core::LengthenKind::Delta:
        case core::LengthenKind::DeltaAngle:
            return "DElta";
        case core::LengthenKind::Percent:
            return "Percent";
        case core::LengthenKind::Total:
        case core::LengthenKind::TotalAngle:
            return "Total";
    }
    return "Total";
}

core::Vec2 startPoint(const core::Entity& entity) {
    if (const auto* line = std::get_if<core::Line>(&entity)) {
        return line->start;
    }
    if (const auto* arc = std::get_if<core::Arc>(&entity)) {
        const core::SinCos direction = core::sinCos(arc->startAngle);
        return arc->center + core::Vec2{direction.cosine, direction.sine} * arc->radius;
    }
    if (const auto* ellipse = std::get_if<core::Ellipse>(&entity)) {
        return core::pointAt(*ellipse, ellipse->startParameter);
    }
    if (const auto* spline = std::get_if<core::Spline>(&entity)) {
        return core::pointAt(*spline, core::domain(*spline)[0]);
    }
    const auto& polyline = std::get<core::Polyline>(entity);
    return polyline.vertices().front().position;
}

core::Vec2 endPoint(const core::Entity& entity) {
    if (const auto* line = std::get_if<core::Line>(&entity)) {
        return line->end;
    }
    if (const auto* arc = std::get_if<core::Arc>(&entity)) {
        const core::SinCos direction = core::sinCos(arc->endAngle);
        return arc->center + core::Vec2{direction.cosine, direction.sine} * arc->radius;
    }
    if (const auto* ellipse = std::get_if<core::Ellipse>(&entity)) {
        return core::pointAt(*ellipse, ellipse->endParameter);
    }
    if (const auto* spline = std::get_if<core::Spline>(&entity)) {
        return core::pointAt(*spline, core::domain(*spline)[1]);
    }
    const auto& polyline = std::get<core::Polyline>(entity);
    return polyline.vertices().back().position;
}

double squaredDistance(const core::Vec2& first, const core::Vec2& second) {
    const core::Vec2 delta = first - second;
    return delta.x * delta.x + delta.y * delta.y;
}

core::EntityEnd nearestEnd(const core::Entity& entity, const core::Vec2& pick) {
    return squaredDistance(pick, startPoint(entity)) < squaredDistance(pick, endPoint(entity))
               ? core::EntityEnd::Start
               : core::EntityEnd::End;
}

double currentValue(const CommandDefaults& defaults, core::LengthenKind kind) {
    switch (kind) {
        case core::LengthenKind::Delta:
            return defaults.lengthenDelta;
        case core::LengthenKind::DeltaAngle:
            return defaults.lengthenDeltaAngle;
        case core::LengthenKind::Percent:
            return defaults.lengthenPercent;
        case core::LengthenKind::Total:
            return defaults.lengthenTotal;
        case core::LengthenKind::TotalAngle:
            return defaults.lengthenTotalAngle;
    }
    return 0.0;
}

core::LengthenKind kindOf(LengthenMode mode) {
    return static_cast<core::LengthenKind>(mode);
}

LengthenMode modeOf(core::LengthenKind kind) {
    return static_cast<LengthenMode>(kind);
}

std::optional<double> dynamicStation(const core::PolylineSegment& segment, core::EntityEnd end,
                                     const core::Vec2& point) {
    const core::Vec2 fixed = end == core::EntityEnd::End ? segment.start : segment.end;
    const core::Vec2 moving = end == core::EntityEnd::End ? segment.end : segment.start;
    if (!segment.isArc()) {
        const double length = core::distance(fixed, moving);
        if (!(length > 0.0)) {
            return 0.0;
        }
        const core::Vec2 direction = (moving - fixed) * (1.0 / length);
        const core::Vec2 offset = point - fixed;
        return offset.x * direction.x + offset.y * direction.y;
    }
    const core::ArcGeometry geometry =
        core::arcFromBulge(segment.start, segment.end, segment.bulge);
    const core::Vec2 radial = point - geometry.center;
    if (radial.x == 0.0 && radial.y == 0.0) {
        return std::nullopt;
    }
    const double fixedAngle = core::atan2(fixed.y - geometry.center.y, fixed.x - geometry.center.x);
    const double pointAngle = core::atan2(radial.y, radial.x);
    const double bulgeDirection = std::copysign(1.0, segment.bulge);
    const double direction = end == core::EntityEnd::End ? bulgeDirection : -bulgeDirection;
    const double sweep = direction > 0.0 ? core::normalizeAngle(pointAngle - fixedAngle)
                                         : core::normalizeAngle(fixedAngle - pointAngle);
    return sweep * geometry.radius;
}

std::optional<double> dynamicTotal(const core::Entity& entity, core::EntityEnd end,
                                   const core::Vec2& point) {
    if (const auto* line = std::get_if<core::Line>(&entity)) {
        return dynamicStation({.start = line->start, .end = line->end, .bulge = 0.0}, end, point);
    }
    if (const auto* arc = std::get_if<core::Arc>(&entity)) {
        const core::Vec2 radial = point - arc->center;
        if (radial.x == 0.0 && radial.y == 0.0) {
            return std::nullopt;
        }
        const double fixedAngle = end == core::EntityEnd::End ? arc->startAngle : arc->endAngle;
        const double pointAngle = core::atan2(radial.y, radial.x);
        const double sweep = end == core::EntityEnd::End
                                 ? core::normalizeAngle(pointAngle - fixedAngle)
                                 : core::normalizeAngle(fixedAngle - pointAngle);
        return sweep * arc->radius;
    }
    if (const auto* ellipse = std::get_if<core::Ellipse>(&entity)) {
        const core::Vec2 radial = point - ellipse->center;
        if (radial.x == 0.0 && radial.y == 0.0) {
            return std::nullopt;
        }
        const double majorLength = ellipse->majorAxis.length();
        const core::Vec2 major = ellipse->majorAxis * (1.0 / majorLength);
        const core::Vec2 minor = major.perpendicular();
        const double parameter =
            core::atan2(core::dot(radial, minor) / (majorLength * ellipse->ratio),
                        core::dot(radial, major) / majorLength);
        const double sweep = end == core::EntityEnd::End
                                 ? core::normalizeAngle(parameter - ellipse->startParameter)
                                 : core::normalizeAngle(ellipse->endParameter - parameter);
        if (!(sweep > 0.0)) {
            return 0.0;
        }
        core::Ellipse changed = *ellipse;
        if (end == core::EntityEnd::End) {
            changed.endParameter = parameter;
            if (changed.endParameter <= changed.startParameter) {
                changed.endParameter += core::kTwoPi;
            }
        } else {
            changed.startParameter = parameter;
            if (changed.startParameter >= changed.endParameter) {
                changed.startParameter -= core::kTwoPi;
            }
        }
        return core::lengthOf(changed);
    }
    if (std::holds_alternative<core::Spline>(entity)) {
        return std::nullopt;
    }
    const auto& polyline = std::get<core::Polyline>(entity);
    const std::size_t index = end == core::EntityEnd::Start ? 0 : polyline.segmentCount() - 1;
    const core::PolylineSegment segment = polyline.segment(index);
    const auto station = dynamicStation(segment, end, point);
    if (!station) {
        return std::nullopt;
    }
    return polyline.length() - segment.length() + *station;
}

}  // namespace

CommandDescription LengthenCommand::description() {
    return {.name = "LENGTHEN",
            .aliases = {"LEN"},
            .summary = "Changes the length of open objects and measures curves.",
            .selectsFirst = false,
            .prompts = {{.id = "measure-object",
                         .text = "Select an object to measure or [DElta/Percent/Total/DYnamic] "
                                 "<{default}>:",
                         .value = ValueType::Object,
                         .keywords = {{.name = "DElta", .shortcut = "DE"},
                                      {.name = "Percent", .shortcut = "P"},
                                      {.name = "Total", .shortcut = "T"},
                                      {.name = "DYnamic", .shortcut = "DY"}},
                         .acceptsEmpty = true},
                        {.id = "delta-length",
                         .text = "Enter delta length or [Angle] <{default}>:",
                         .value = ValueType::Distance,
                         .keywords = {{.name = "Angle", .shortcut = "A"}},
                         .acceptsEmpty = true},
                        {.id = "delta-angle",
                         .text = "Enter delta angle <{default}>:",
                         .value = ValueType::Real,
                         .keywords = {},
                         .acceptsEmpty = true},
                        {.id = "percentage",
                         .text = "Enter percentage length <{default}>:",
                         .value = ValueType::Real,
                         .keywords = {},
                         .acceptsEmpty = true},
                        {.id = "total-length",
                         .text = "Specify total length or [Angle] <{default}>:",
                         .value = ValueType::Distance,
                         .keywords = {{.name = "Angle", .shortcut = "A"}},
                         .acceptsEmpty = true},
                        {.id = "total-angle",
                         .text = "Specify total angle <{default}>:",
                         .value = ValueType::Real,
                         .keywords = {},
                         .acceptsEmpty = true},
                        {.id = "change-object",
                         .text = "Select an object to change or [Undo]:",
                         .value = ValueType::Object,
                         .keywords = {{.name = "Undo", .shortcut = "U"}},
                         .acceptsEmpty = true},
                        {.id = "new-end",
                         .text = "Specify new end point:",
                         .value = ValueType::Point,
                         .keywords = {}}}};
}

void LengthenCommand::start(CommandContext& context) {
    m_stage = Stage::Measure;
    m_kind = kindOf(context.defaults.lengthenMode);
    m_delta = context.defaults.lengthenDelta;
    m_deltaAngle = context.defaults.lengthenDeltaAngle;
    m_percent = context.defaults.lengthenPercent;
    m_total = context.defaults.lengthenTotal;
    m_totalAngle = context.defaults.lengthenTotalAngle;
    m_dynamicMode = context.defaults.lengthenDynamic;
    m_dynamicSource.reset();
    m_dynamicRule.reset();
    m_steps.clear();
    m_preview.clear();
    context.editor.beginTransaction("Lengthen");
}

Status LengthenCommand::handle(CommandContext& context, const Input& input) {
    if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
        if (m_stage == Stage::Measure) {
            chooseMode(context, keyword->keyword);
        } else if ((m_stage == Stage::Delta || m_stage == Stage::Total) &&
                   keyword->keyword == "Angle") {
            m_kind = m_stage == Stage::Delta ? core::LengthenKind::DeltaAngle
                                             : core::LengthenKind::TotalAngle;
            m_stage = m_stage == Stage::Delta ? Stage::DeltaAngle : Stage::TotalAngle;
        } else if (m_stage == Stage::Change && keyword->keyword == "Undo") {
            undo(context);
        }
        return Status::Continue;
    }
    if (const auto* value = std::get_if<ValueInput>(&input)) {
        acceptValue(context, value->value);
        return Status::Continue;
    }
    if (const auto* object = std::get_if<ObjectInput>(&input)) {
        if (m_stage == Stage::Measure) {
            measure(context, *object);
        } else if (m_stage == Stage::Change) {
            change(context, *object);
        }
        return Status::Continue;
    }
    if (const auto* point = std::get_if<PointInput>(&input);
        point != nullptr && m_stage == Stage::Dynamic) {
        context.lastPoint = point->point;
        dynamic(context, point->point);
        return Status::Continue;
    }
    if (std::holds_alternative<ConfirmInput>(input)) {
        if (m_stage == Stage::Measure) {
            if (m_dynamicMode) {
                m_stage = Stage::Change;
            } else {
                chooseMode(context, modeName(m_kind));
            }
        } else if (m_stage == Stage::Delta || m_stage == Stage::DeltaAngle ||
                   m_stage == Stage::Percent || m_stage == Stage::Total ||
                   m_stage == Stage::TotalAngle) {
            acceptValue(context, currentValue(context.defaults, m_kind));
        } else if (m_stage == Stage::Change) {
            context.editor.commit();
            return Status::Finished;
        }
    }
    return Status::Continue;
}

void LengthenCommand::cancel(CommandContext& context) {
    context.editor.commit();
}

void LengthenCommand::pointerMoved(const core::Vec2& point) {
    m_preview.clear();
    if (m_stage == Stage::Dynamic && m_dynamicSource && m_dynamicRule) {
        const auto total = dynamicTotal(*m_dynamicSource, m_dynamicEnd, point);
        if (!total) {
            return;
        }
        core::LengthenResult result =
            core::lengthened(*m_dynamicSource, m_dynamicEnd,
                             {.kind = core::LengthenKind::Total, .value = *total}, *m_dynamicRule);
        if (result.outcome == core::LengthenOutcome::Done && result.entity) {
            m_preview.push_back(std::move(*result.entity));
        }
    }
}

Prompt LengthenCommand::prompt() const {
    switch (m_stage) {
        case Stage::Measure:
            return {.text = "Select an object to measure or [DElta/Percent/Total/DYnamic] <" +
                            (m_dynamicMode ? "DYnamic" : modeName(m_kind)) + ">:",
                    .keywords = {{.name = "DElta", .shortcut = "DE"},
                                 {.name = "Percent", .shortcut = "P"},
                                 {.name = "Total", .shortcut = "T"},
                                 {.name = "DYnamic", .shortcut = "DY"}},
                    .kind = PromptKind::Object};
        case Stage::Delta:
            return {.text = "Enter delta length or [Angle] <" + formatLength(m_delta) + ">:",
                    .keywords = {{.name = "Angle", .shortcut = "A"}},
                    .kind = PromptKind::Distance};
        case Stage::DeltaAngle:
            return {.text = "Enter delta angle <" + formatAngle(m_deltaAngle) + ">:",
                    .keywords = {},
                    .kind = PromptKind::Number};
        case Stage::Percent:
            return {.text = "Enter percentage length <" + formatLength(m_percent) + ">:",
                    .keywords = {},
                    .kind = PromptKind::Number};
        case Stage::Total:
            return {.text = "Specify total length or [Angle] <" + formatLength(m_total) + ">:",
                    .keywords = {{.name = "Angle", .shortcut = "A"}},
                    .kind = PromptKind::Distance};
        case Stage::TotalAngle:
            return {.text = "Specify total angle <" + formatAngle(m_totalAngle) + ">:",
                    .keywords = {},
                    .kind = PromptKind::Number};
        case Stage::Change:
            return {.text = "Select an object to change or [Undo]:",
                    .keywords = {{.name = "Undo", .shortcut = "U"}},
                    .kind = PromptKind::Object};
        case Stage::Dynamic:
            return {.text = "Specify new end point:", .keywords = {}};
    }
    return {};
}

void LengthenCommand::chooseMode(CommandContext& context, std::string_view keyword) {
    if (keyword == "DElta") {
        m_dynamicMode = false;
        context.defaults.lengthenDynamic = false;
        m_kind = core::LengthenKind::Delta;
        m_stage = Stage::Delta;
    } else if (keyword == "Percent") {
        m_dynamicMode = false;
        context.defaults.lengthenDynamic = false;
        m_kind = core::LengthenKind::Percent;
        m_stage = Stage::Percent;
    } else if (keyword == "Total") {
        m_dynamicMode = false;
        context.defaults.lengthenDynamic = false;
        m_kind = core::LengthenKind::Total;
        m_stage = Stage::Total;
    } else if (keyword == "DYnamic") {
        m_dynamicMode = true;
        context.defaults.lengthenDynamic = true;
        m_stage = Stage::Change;
    }
}

void LengthenCommand::acceptValue(CommandContext& context, double value) {
    if (!std::isfinite(value)) {
        return;
    }
    if (m_stage == Stage::TotalAngle && (value <= 0.0 || value >= 360.0)) {
        context.message("Value must be greater than 0 and less than 360.");
        return;
    }
    switch (m_stage) {
        case Stage::Delta:
            context.defaults.lengthenDelta = value;
            m_delta = value;
            m_kind = core::LengthenKind::Delta;
            break;
        case Stage::DeltaAngle:
            context.defaults.lengthenDeltaAngle = core::degreesToRadians(value);
            m_deltaAngle = context.defaults.lengthenDeltaAngle;
            m_kind = core::LengthenKind::DeltaAngle;
            break;
        case Stage::Percent:
            context.defaults.lengthenPercent = value;
            m_percent = value;
            m_kind = core::LengthenKind::Percent;
            break;
        case Stage::Total:
            context.defaults.lengthenTotal = value;
            m_total = value;
            m_kind = core::LengthenKind::Total;
            break;
        case Stage::TotalAngle:
            context.defaults.lengthenTotalAngle = core::degreesToRadians(value);
            m_totalAngle = context.defaults.lengthenTotalAngle;
            m_kind = core::LengthenKind::TotalAngle;
            break;
        default:
            return;
    }
    context.defaults.lengthenMode = modeOf(m_kind);
    context.defaults.lengthenDynamic = false;
    m_dynamicMode = false;
    m_stage = Stage::Change;
}

void LengthenCommand::measure(CommandContext& context, const ObjectInput& object) {
    const auto* record = context.editor.document().find(object.id);
    if (record == nullptr) {
        return;
    }
    const auto length = core::lengthOf(record->entity);
    if (!length) {
        context.message(kCannotLengthen);
        return;
    }
    std::string message = "Current length: " + formatLength(*length);
    if (const auto angle = core::includedAngleOf(record->entity)) {
        message += ", included angle: " + formatAngle(*angle);
    }
    context.message(std::move(message));
}

void LengthenCommand::change(CommandContext& context, const ObjectInput& object) {
    const auto* record = context.editor.document().find(object.id);
    if (record == nullptr || !core::lengthOf(record->entity) ||
        std::holds_alternative<core::Circle>(record->entity) ||
        (std::holds_alternative<core::Polyline>(record->entity) &&
         std::get<core::Polyline>(record->entity).isClosed()) ||
        (std::holds_alternative<core::Ellipse>(record->entity) &&
         core::parameterSpan(std::get<core::Ellipse>(record->entity)) == core::kTwoPi) ||
        (std::holds_alternative<core::Spline>(record->entity) &&
         core::isClosed(std::get<core::Spline>(record->entity)))) {
        context.message(kCannotLengthen);
        return;
    }
    const core::EntityEnd end = nearestEnd(record->entity, object.point);
    if (m_dynamicMode) {
        if (std::holds_alternative<core::Spline>(record->entity)) {
            context.message("Cannot LENGTHEN this object by dynamic point.");
            return;
        }
        m_dynamicEntity = object.id;
        m_dynamicEnd = end;
        m_dynamicSource = record->entity;
        m_dynamicRule = core::ToleranceRule::of(context.editor.document());
        m_stage = Stage::Dynamic;
        return;
    }
    const core::LengthenChange change{.kind = m_kind,
                                      .value = currentValue(context.defaults, m_kind)};
    apply(context, object.id, end, change);
}

void LengthenCommand::dynamic(CommandContext& context, const core::Vec2& point) {
    const auto* record = context.editor.document().find(m_dynamicEntity);
    if (record == nullptr) {
        m_stage = Stage::Change;
        return;
    }
    const auto total = dynamicTotal(record->entity, m_dynamicEnd, point);
    if (total) {
        apply(context, m_dynamicEntity, m_dynamicEnd,
              {.kind = core::LengthenKind::Total, .value = *total});
    } else {
        context.message("Cannot LENGTHEN this object by dynamic point.");
    }
    m_stage = Stage::Change;
    m_preview.clear();
    m_dynamicSource.reset();
}

void LengthenCommand::apply(CommandContext& context, core::EntityId id, core::EntityEnd end,
                            const core::LengthenChange& change) {
    const auto* record = context.editor.document().find(id);
    if (record == nullptr) {
        return;
    }
    core::LengthenResult result = core::lengthened(
        record->entity, end, change, core::ToleranceRule::of(context.editor.document()));
    if (result.outcome == core::LengthenOutcome::Done && result.entity) {
        m_steps.push_back(context.editor.savepoint());
        context.editor.replace(id, std::move(*result.entity));
    } else {
        context.message(result.outcome == core::LengthenOutcome::Refused ? result.message
                                                                         : kCannotLengthen);
    }
}

void LengthenCommand::undo(CommandContext& context) {
    if (!m_steps.empty()) {
        context.editor.rollbackTo(m_steps.back());
        m_steps.pop_back();
    }
}

}  // namespace tg::cmd
