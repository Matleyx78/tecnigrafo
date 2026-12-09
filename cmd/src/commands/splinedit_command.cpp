// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/splinedit_command.hpp"

#include "tg/cmd/value_format.hpp"
#include "tg/core/join.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/splinedit.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace tg::cmd {
namespace {

double squaredDistance(const core::Vec2& a, const core::Vec2& b) {
    const double dx = a.x - b.x;
    const double dy = a.y - b.y;
    return dx * dx + dy * dy;
}

std::vector<Keyword> menuKeywords(bool fit, bool closed) {
    std::vector<Keyword> result;
    if (fit) {
        result.push_back({"Fit data", "F"});
    }
    result.push_back({closed ? "Open" : "Close", closed ? "O" : "C"});
    if (!closed) {
        result.push_back({"Join", "J"});
    }
    result.insert(result.end(), {{.name = "Move vertex", .shortcut = "M"},
                                 {.name = "Refine", .shortcut = "R"},
                                 {.name = "rEverse", .shortcut = "E"},
                                 {.name = "convert to Polyline", .shortcut = "P"},
                                 {.name = "Undo", .shortcut = "U"},
                                 {.name = "eXit", .shortcut = "X"}});
    return result;
}

std::vector<Keyword> fitKeywords(bool closed) {
    std::vector<Keyword> result;
    result.reserve(9);
    result.push_back({.name = "Add", .shortcut = "A"});
    result.push_back({.name = closed ? "Open" : "Close", .shortcut = closed ? "O" : "C"});
    result.push_back({.name = "Delete", .shortcut = "D"});
    result.push_back({.name = "Kink", .shortcut = "K"});
    result.push_back({.name = "Move", .shortcut = "M"});
    result.push_back({.name = "Purge", .shortcut = "P"});
    result.push_back({.name = "Tangents", .shortcut = "T"});
    result.push_back({.name = "toLerance", .shortcut = "L"});
    result.push_back({.name = "eXit", .shortcut = "X"});
    return result;
}

}  // namespace

CommandDescription SplineditCommand::description() {
    return {.name = "SPLINEDIT",
            .aliases = {"SPE"},
            .summary = "Edits a spline.",
            .selectsFirst = false,
            .prompts = {{.id = "spline",
                         .text = "Select spline:",
                         .value = ValueType::Object,
                         .keywords = {},
                         .acceptsEmpty = true},
                        {.id = "join",
                         .text = "Select any open curves to join to source:",
                         .value = ValueType::Selection,
                         .keywords = {},
                         .acceptsEmpty = true},
                        {.id = "precision",
                         .text = "Specify a precision <{default}>:",
                         .value = ValueType::Integer,
                         .keywords = {},
                         .acceptsEmpty = true}}};
}

void SplineditCommand::start(CommandContext& context) {
    m_stage = Stage::Select;
    m_id = {};
    m_vertex = 0;
    m_precision = context.defaults.splineditPrecision;
    m_options.clear();
    m_beforeClose.reset();
    m_preview.clear();
    context.editor.beginTransaction("Splinedit");
}

void SplineditCommand::cancel(CommandContext& context) {
    context.editor.commit();
}

const core::Spline* SplineditCommand::spline(const CommandContext& context) const {
    const auto* record = context.editor.document().find(m_id);
    return record == nullptr ? nullptr : std::get_if<core::Spline>(&record->entity);
}

Status SplineditCommand::finish(CommandContext& context) {
    context.editor.commit();
    return Status::Finished;
}

void SplineditCommand::menu(const CommandContext& context) {
    m_stage = Stage::Menu;
    if (const auto* value = spline(context)) {
        if (m_vertex >= value->controlPoints.size()) {
            m_vertex = 0;
        }
    }
}

void SplineditCommand::remember(CommandContext& context) {
    m_options.push_back({context.editor.savepoint()});
}

bool SplineditCommand::replace(CommandContext& context, std::optional<core::Spline> replacement) {
    if (!replacement) {
        context.message("Cannot edit this spline.");
        return false;
    }
    context.editor.replace(m_id, std::move(*replacement));
    return true;
}

void SplineditCommand::fitReplace(CommandContext& context) {
    remember(context);
    if (replace(context, core::refittedSpline(*spline(context), m_fit))) {
        menu(context);
    }
}

std::size_t SplineditCommand::nearestControl(const core::Spline& splineValue,
                                             const core::Vec2& point) {
    std::size_t best = 0;
    double distance = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < splineValue.controlPoints.size(); ++i) {
        const double candidate = squaredDistance(splineValue.controlPoints.at(i), point);
        if (candidate < distance) {
            distance = candidate;
            best = i;
        }
    }
    return best;
}

std::size_t SplineditCommand::nearestFit(const core::FitInput& fit, const core::Vec2& point) {
    std::size_t best = 0;
    double distance = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < fit.points.size(); ++i) {
        const double candidate = squaredDistance(fit.points.at(i), point);
        if (candidate < distance) {
            distance = candidate;
            best = i;
        }
    }
    return best;
}

void SplineditCommand::pointerMoved(const core::Vec2& point) {
    if (m_stage == Stage::Move || m_stage == Stage::FitMovePoint) {
        (void)point;
    }
}

Prompt SplineditCommand::prompt() const {
    switch (m_stage) {
        case Stage::Select:
            return {.text = "Select spline:", .keywords = {}, .kind = PromptKind::Object};
        case Stage::Menu: {
            const bool fit = !m_fit.points.empty();
            const bool closed = m_fit.closed;
            std::string text = "Enter an option [";
            if (fit) {
                text += "Fit data/";
            }
            text += closed
                        ? "Open/Move vertex/Refine/rEverse/convert to Polyline/Undo/eXit] <eXit>:"
                        : "Close/Join/Move vertex/Refine/rEverse/convert to Polyline/Undo/eXit] "
                          "<eXit>:";
            return {.text = std::move(text),
                    .keywords = menuKeywords(fit, closed),
                    .kind = PromptKind::Text};
        }
        case Stage::Join:
            return {.text = "Select any open curves to join to source:",
                    .keywords = {},
                    .kind = PromptKind::Selection};
        case Stage::Move:
            return {.text = "Specify new location or [Next/Previous/Select point/eXit] <N>:",
                    .keywords = {{.name = "Next", .shortcut = "N"},
                                 {.name = "Previous", .shortcut = "P"},
                                 {.name = "Select point", .shortcut = "S"},
                                 {.name = "eXit", .shortcut = "X"}},
                    .kind = PromptKind::Point};
        case Stage::Refine:
            return {.text =
                        "Enter a vertex editing option [Add/Delete/Elevate order/Move/Weight/eXit] "
                        "<eXit>:",
                    .keywords = {{.name = "Add", .shortcut = "A"},
                                 {.name = "Delete", .shortcut = "D"},
                                 {.name = "Elevate order", .shortcut = "E"},
                                 {.name = "Move", .shortcut = "M"},
                                 {.name = "Weight", .shortcut = "W"},
                                 {.name = "eXit", .shortcut = "X"}},
                    .kind = PromptKind::Text};
        case Stage::AddKnot:
            return {.text = "Specify a point on the spline <exit>:",
                    .keywords = {},
                    .kind = PromptKind::Point};
        case Stage::DeleteVertex:
            return {.text = "Specify control vertex to delete:",
                    .keywords = {},
                    .kind = PromptKind::Point};
        case Stage::Order:
            return {.text = "Enter new order:", .keywords = {}, .kind = PromptKind::Number};
        case Stage::Weight:
            return {.text = "Enter new weight:", .keywords = {}, .kind = PromptKind::Number};
        case Stage::Precision:
            return {.text = "Specify a precision <" + std::to_string(m_precision) + ">:",
                    .keywords = {},
                    .kind = PromptKind::Number};
        case Stage::FitMenu:
            return {.text =
                        "Enter a fit data option "
                        "[Add/Close/Delete/Kink/Move/Purge/Tangents/toLerance/eXit] <eXit>:",
                    .keywords = fitKeywords(m_fit.closed),
                    .kind = PromptKind::Text};
        case Stage::FitAddExisting:
            return {.text = "Specify existing fit point on spline <exit>:",
                    .keywords = {},
                    .kind = PromptKind::Point};
        case Stage::FitAddPoint:
            return {
                .text = "Specify next point <exit>:", .keywords = {}, .kind = PromptKind::Point};
        case Stage::FitDelete:
            return {
                .text = "Specify fit point to delete:", .keywords = {}, .kind = PromptKind::Point};
        case Stage::FitMovePick:
            return {
                .text = "Specify fit point to move:", .keywords = {}, .kind = PromptKind::Point};
        case Stage::FitMovePoint:
            return {.text = "Specify new location:", .keywords = {}, .kind = PromptKind::Point};
        case Stage::FitKink:
            return {.text = "Specify a point on the spline <exit>:",
                    .keywords = {},
                    .kind = PromptKind::Point};
        case Stage::FitStartTangent:
            return {.text = "Specify start tangent or [System default]:",
                    .keywords = {{.name = "System default", .shortcut = "S"}},
                    .kind = PromptKind::Point};
        case Stage::FitEndTangent:
            return {.text = "Specify end tangent or [System default]:",
                    .keywords = {{.name = "System default", .shortcut = "S"}},
                    .kind = PromptKind::Point};
        case Stage::FitTolerance:
            return {.text = "Enter fit tolerance <" + formatLength(m_fit.tolerance) + ">:",
                    .keywords = {},
                    .kind = PromptKind::Distance};
    }
    return {};
}

Status SplineditCommand::handle(CommandContext& context, const Input& input) {
    const auto* keyword = std::get_if<KeywordInput>(&input);
    const auto* point = std::get_if<PointInput>(&input);
    const auto* value = std::get_if<ValueInput>(&input);
    const bool confirmed = std::holds_alternative<ConfirmInput>(input);

    if (m_stage == Stage::Select) {
        if (confirmed) {
            return finish(context);
        }
        if (const auto* object = std::get_if<ObjectInput>(&input)) {
            const auto* record = context.editor.document().find(object->id);
            const auto* selected =
                record == nullptr ? nullptr : std::get_if<core::Spline>(&record->entity);
            if (selected == nullptr) {
                context.message("Object selected is not a spline.");
            } else if (!core::acceptedBySolidSpace(*selected)) {
                context.message("Cannot edit this spline.");
            } else {
                m_id = object->id;
                m_fit = core::fitInputOf(*selected).value_or(core::FitInput{});
                m_fit.closed = core::isClosed(*selected);
                menu(context);
            }
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Menu) {
        if (confirmed || ((keyword != nullptr) && keyword->keyword == "eXit")) {
            return finish(context);
        }
        if (keyword == nullptr) {
            return Status::Continue;
        }
        const auto* current = spline(context);
        if (keyword->keyword == "Undo") {
            if (m_options.empty()) {
                context.message("Nothing to undo.");
            } else {
                context.editor.rollbackTo(m_options.back().mark);
                m_options.pop_back();
                m_fit = core::fitInputOf(*spline(context)).value_or(core::FitInput{});
                m_fit.closed = core::isClosed(*spline(context));
            }
        } else if (keyword->keyword == "Fit data") {
            m_fit = *core::fitInputOf(*current);
            m_stage = Stage::FitMenu;
        } else if (keyword->keyword == "Join") {
            m_stage = Stage::Join;
        } else if (keyword->keyword == "Move vertex") {
            m_stage = Stage::Move;
        } else if (keyword->keyword == "Refine") {
            m_stage = Stage::Refine;
        } else if (keyword->keyword == "convert to Polyline") {
            m_stage = Stage::Precision;
        } else {
            remember(context);
            if (keyword->keyword == "rEverse") {
                replace(context, core::reversedSpline(*current));
            } else if (keyword->keyword == "Close") {
                m_beforeClose = *current;
                replace(context, core::closedSpline(*current));
            } else if (keyword->keyword == "Open") {
                auto opened = m_beforeClose ? m_beforeClose : core::openedSpline(*current);
                replace(context, std::move(opened));
                m_beforeClose.reset();
            }
            m_fit = core::fitInputOf(*spline(context)).value_or(core::FitInput{});
            m_fit.closed = core::isClosed(*spline(context));
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Join) {
        if (const auto* selection = std::get_if<SelectionInput>(&input)) {
            remember(context);
            std::vector<core::Entity> entities{*spline(context)};
            std::vector<core::EntityId> ids;
            for (const auto id : selection->ids) {
                if (id != m_id) {
                    if (const auto* record = context.editor.document().find(id)) {
                        entities.push_back(record->entity);
                        ids.push_back(id);
                    }
                }
            }
            if (auto joined = core::joinIntoSpline(
                    entities, core::ToleranceRule::of(context.editor.document()))) {
                if (joined->source) {
                    context.editor.replace(m_id, std::move(*joined->source));
                }
                for (const auto index : joined->consumed) {
                    context.editor.remove(ids.at(index - 1));
                }
                context.message(std::to_string(joined->consumed.size()) +
                                " object joined to source");
            }
            menu(context);
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Move) {
        const auto* current = spline(context);
        if (current == nullptr) {
            return finish(context);
        }
        const std::size_t count = current->controlPoints.size();
        if (confirmed || ((keyword != nullptr) && keyword->keyword == "Next")) {
            m_vertex = (m_vertex + 1) % count;
        } else if ((keyword != nullptr) && keyword->keyword == "Previous") {
            m_vertex = (m_vertex + count - 1) % count;
        } else if ((keyword != nullptr) && keyword->keyword == "eXit") {
            menu(context);
        } else if (point != nullptr) {
            remember(context);
            replace(context,
                    core::splineWithControlPoint(*spline(context), m_vertex, point->point));
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Refine) {
        if (confirmed || ((keyword != nullptr) && keyword->keyword == "eXit")) {
            menu(context);
        } else if (keyword != nullptr) {
            if (keyword->keyword == "Add") {
                m_stage = Stage::AddKnot;
            } else if (keyword->keyword == "Delete") {
                m_stage = Stage::DeleteVertex;
            } else if (keyword->keyword == "Elevate order") {
                m_stage = Stage::Order;
            } else if (keyword->keyword == "Move") {
                m_stage = Stage::Move;
            } else if (keyword->keyword == "Weight") {
                m_stage = Stage::Weight;
            }
        }
        return Status::Continue;
    }
    if (m_stage == Stage::AddKnot) {
        if (confirmed) {
            m_stage = Stage::Refine;
        } else if (point != nullptr) {
            remember(context);
            replace(context, core::splineWithKnotAt(*spline(context), point->point));
        }
        return Status::Continue;
    }
    if (m_stage == Stage::DeleteVertex) {
        if (confirmed) {
            m_stage = Stage::Refine;
        } else if (point != nullptr) {
            const auto* current = spline(context);
            if (current == nullptr) {
                return finish(context);
            }
            remember(context);
            replace(context, core::splineWithoutControlPoint(
                                 *current, nearestControl(*current, point->point)));
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Order) {
        if (value != nullptr) {
            remember(context);
            replace(context,
                    core::splineWithOrder(*spline(context), static_cast<int>(value->value)));
            m_stage = Stage::Refine;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Weight) {
        if (value != nullptr) {
            remember(context);
            replace(context, core::splineWithWeight(*spline(context), m_vertex, value->value));
            m_stage = Stage::Refine;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Precision) {
        if (confirmed || (value != nullptr)) {
            const int precision = (value != nullptr) ? static_cast<int>(value->value) : m_precision;
            if (auto converted = core::polylineOf(*spline(context), precision)) {
                context.defaults.splineditPrecision = precision;
                context.editor.addCopy(m_id, std::move(converted->polyline));
                context.editor.remove(m_id);
                return finish(context);
            }
            context.message("Cannot edit this spline.");
            menu(context);
        }
        return Status::Continue;
    }
    if (m_stage == Stage::FitMenu) {
        if (confirmed || ((keyword != nullptr) && keyword->keyword == "eXit")) {
            menu(context);
            return Status::Continue;
        }
        if (keyword == nullptr) {
            return Status::Continue;
        }
        if (keyword->keyword == "Add") {
            m_stage = Stage::FitAddExisting;
        } else if (keyword->keyword == "Delete") {
            m_stage = Stage::FitDelete;
        } else if (keyword->keyword == "Kink") {
            m_stage = Stage::FitKink;
        } else if (keyword->keyword == "Move") {
            m_stage = Stage::FitMovePick;
        } else if (keyword->keyword == "Tangents") {
            m_stage = Stage::FitStartTangent;
        } else if (keyword->keyword == "toLerance") {
            m_stage = Stage::FitTolerance;
        } else if (keyword->keyword == "Purge") {
            remember(context);
            replace(context, core::purgedSpline(*spline(context)));
            menu(context);
        } else if (keyword->keyword == "Close" || keyword->keyword == "Open") {
            remember(context);
            m_fit.closed = keyword->keyword == "Close";
            replace(context, m_fit.closed ? core::closedSpline(*spline(context))
                                          : core::openedSpline(*spline(context)));
            m_stage = Stage::FitMenu;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::FitAddExisting) {
        if (confirmed) {
            m_stage = Stage::FitMenu;
        } else if (point != nullptr) {
            m_fitIndex = nearestFit(m_fit, point->point);
            m_stage = Stage::FitAddPoint;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::FitAddPoint) {
        if (confirmed) {
            m_stage = Stage::FitMenu;
        } else if (point != nullptr) {
            m_fit.points.insert(m_fit.points.begin() + static_cast<std::ptrdiff_t>(++m_fitIndex),
                                point->point);
            fitReplace(context);
            m_stage = Stage::FitAddPoint;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::FitDelete) {
        if (confirmed) {
            m_stage = Stage::FitMenu;
        } else if ((point != nullptr) && m_fit.points.size() > 2) {
            m_fit.points.erase(m_fit.points.begin() +
                               static_cast<std::ptrdiff_t>(nearestFit(m_fit, point->point)));
            fitReplace(context);
            m_stage = Stage::FitDelete;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::FitMovePick) {
        if (point != nullptr) {
            m_fitIndex = nearestFit(m_fit, point->point);
            m_stage = Stage::FitMovePoint;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::FitMovePoint) {
        if (point != nullptr) {
            m_fit.points.at(m_fitIndex) = point->point;
            fitReplace(context);
        }
        return Status::Continue;
    }
    if (m_stage == Stage::FitKink) {
        if (confirmed) {
            m_stage = Stage::FitMenu;
        } else if (point != nullptr) {
            remember(context);
            replace(context, core::kinkedSpline(*spline(context), nearestFit(m_fit, point->point)));
            menu(context);
        }
        return Status::Continue;
    }
    if (m_stage == Stage::FitStartTangent) {
        if (keyword != nullptr) {
            m_fit.startTangent.reset();
            m_stage = Stage::FitEndTangent;
        } else if (point != nullptr) {
            m_fit.startTangent = point->point - m_fit.points.front();
            m_stage = Stage::FitEndTangent;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::FitEndTangent) {
        if (keyword != nullptr) {
            m_fit.endTangent.reset();
        } else if (point != nullptr) {
            m_fit.endTangent = point->point - m_fit.points.back();
        } else {
            return Status::Continue;
        }
        fitReplace(context);
        return Status::Continue;
    }
    if (m_stage == Stage::FitTolerance) {
        if (confirmed || (value != nullptr)) {
            if (value != nullptr) {
                m_fit.tolerance = value->value;
            }
            fitReplace(context);
        }
        return Status::Continue;
    }
    return Status::Continue;
}

}  // namespace tg::cmd
