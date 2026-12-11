// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/splinedit_command.hpp"

#include "tg/cmd/value_format.hpp"
#include "tg/core/effective_properties.hpp"
#include "tg/core/join.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/splinedit.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string_view>
#include <utility>

namespace tg::cmd {
namespace {

PromptDescription mainMenu(bool fit, bool closed) {
    std::vector<Keyword> keywords;
    if (fit) {
        keywords.push_back({"Fit data", "F"});
    }
    keywords.push_back(closed ? Keyword{"Open", "O"} : Keyword{"Close", "C"});
    if (!closed) {
        keywords.push_back({"Join", "J"});
    }
    keywords.push_back({"Move vertex", "M"});
    keywords.push_back({"Refine", "R"});
    keywords.push_back({"rEverse", "E"});
    keywords.push_back({"convert to Polyline", "P"});
    keywords.push_back({"Undo", "U"});
    keywords.push_back({"eXit", "X"});
    if (closed) {
        return {fit ? "closed-fit-menu" : "closed-menu",
                fit ? "Enter an option [Fit data/Open/Move vertex/Refine/rEverse/convert to "
                      "Polyline/Undo/eXit] <eXit>:"
                    : "Enter an option [Open/Move vertex/Refine/rEverse/convert to "
                      "Polyline/Undo/eXit] <eXit>:",
                ValueType::Keyword, std::move(keywords), true};
    }
    return {fit ? "open-fit-menu" : "open-menu",
            fit ? "Enter an option [Fit data/Close/Join/Move vertex/Refine/rEverse/convert to "
                  "Polyline/Undo/eXit] <eXit>:"
                : "Enter an option [Close/Join/Move vertex/Refine/rEverse/convert to "
                  "Polyline/Undo/eXit] <eXit>:",
            ValueType::Keyword, std::move(keywords), true};
}

PromptDescription fitMenu(bool closed) {
    return {closed ? "fit-menu-closed" : "fit-menu-open",
            closed ? "Enter a fit data option [Add/Open/Delete/Kink/Move/Purge/Tangents/"
                     "toLerance/eXit] <eXit>:"
                   : "Enter a fit data option [Add/Close/Delete/Kink/Move/Purge/Tangents/"
                     "toLerance/eXit] <eXit>:",
            ValueType::Keyword,
            {
                {"Add", "A"},
                closed ? Keyword{"Open", "O"} : Keyword{"Close", "C"},
                {"Delete", "D"},
                {"Kink", "K"},
                {"Move", "M"},
                {"Purge", "P"},
                {"Tangents", "T"},
                {"toLerance", "L"},
                {"eXit", "X"},
            },
            true};
}

std::vector<Keyword> vertexOptions() {
    return {{"Next", "N"}, {"Previous", "P"}, {"Select point", "S"}, {"eXit", "X"}};
}

enum class Question : std::uint8_t {
    Select,
    Join,
    Move,
    SelectPoint,
    Refine,
    AddKnot,
    DeleteVertex,
    Order,
    Weight,
    Precision,
    ExistingFit,
    FitAddSide,
    NewFit,
    StartTangent,
    EndTangent,
    Tolerance
};

const PromptDescription& question(Question kind) {
    constexpr auto kMove = "Specify new location or [Next/Previous/Select point/eXit] <N>:";
    constexpr auto kRefine =
        "Enter a vertex editing option [Add/Delete/Elevate order/Move/Weight/eXit] <eXit>:";
    constexpr auto kWeight =
        "Enter new weight (current = {default}) or [Next/Previous/Select point/eXit] <N>:";
    constexpr auto kFitPoint = "Specify existing fit point on spline <exit>:";
    constexpr auto kFitSide = "Specify new point or [After/Before] <exit>:";
    constexpr auto kStartTangent = "Specify start tangent or [System default]:";
    constexpr auto kEndTangent = "Specify end tangent or [System default]:";
    static const std::array<PromptDescription, 16> kQuestions{{
        {"spline", "Select spline:", ValueType::Object, {{"Last", "L"}}, true},
        {"join", "Select any open curves to join to source:", ValueType::Selection, {}, true},
        {"move", kMove, ValueType::Point, vertexOptions(), true},
        {"select-point", "Specify point:", ValueType::Point, {}, true},
        {"refine",
         kRefine,
         ValueType::Keyword,
         {
             {"Add", "A"},
             {"Delete", "D"},
             {"Elevate order", "E"},
             {"Move", "M"},
             {"Weight", "W"},
             {"eXit", "X"},
         },
         true},
        {"add-knot", "Specify a point on the spline <exit>:", ValueType::Point, {}, true},
        {"delete-vertex", "Specify control vertex to delete:", ValueType::Point, {}, true},
        {"order", "Enter new order <{default}>:", ValueType::Real, {}, true},
        {"weight", kWeight, ValueType::Real, vertexOptions(), true},
        {"precision", "Specify a precision <{default}>:", ValueType::Real, {}, true},
        {"existing-fit", kFitPoint, ValueType::Point, {}, true},
        {"fit-add-side", kFitSide, ValueType::Point, {{"After", "A"}, {"Before", "B"}}, true},
        {"new-fit", "Specify new fit point to add <exit>:", ValueType::Point, {}, true},
        {"start-tangent", kStartTangent, ValueType::Point, {{"System default", "S"}}, false},
        {"end-tangent", kEndTangent, ValueType::Point, {{"System default", "S"}}, false},
        {"tolerance", "Enter fit tolerance <{default}>:", ValueType::Distance, {}, true},
    }};
    return kQuestions.at(static_cast<std::size_t>(kind));
}

Prompt shown(const PromptDescription& description, PromptKind kind, const std::string& value = {}) {
    std::string text = description.text;
    constexpr std::string_view kDefault = "{default}";
    if (const auto position = text.find(kDefault); position != std::string::npos) {
        text.replace(position, kDefault.size(), value);
    }
    return {.text = std::move(text), .keywords = description.keywords, .kind = kind};
}

Prompt shown(Question which, PromptKind kind = PromptKind::Point, const std::string& value = {}) {
    return shown(question(which), kind, value);
}

std::size_t nearest(std::span<const core::Vec2> points, core::Vec2 point) {
    std::size_t best = 0;
    double distance = std::numeric_limits<double>::infinity();
    std::size_t index = 0;
    for (const auto& candidate : points) {
        const double squared = (candidate - point).lengthSquared();
        if (squared < distance) {
            distance = squared;
            best = index;
        }
        ++index;
    }
    return best;
}

std::optional<int> integer(double value, int minimum, int maximum) {
    if (!std::isfinite(value) || value != std::trunc(value) || value < minimum || value > maximum) {
        return std::nullopt;
    }
    return static_cast<int>(value);
}

std::string elevationText(double elevation) {
    std::array<char, 32> buffer{};
    const auto [end, error] =
        std::to_chars(buffer.data(), buffer.data() + buffer.size(), elevation);
    assert(error == std::errc{});
    return error == std::errc{} ? std::string(buffer.data(), end) : std::string{};
}

}  // namespace

CommandDescription SplineditCommand::description() {
    std::vector<PromptDescription> prompts{
        question(Question::Select),
        mainMenu(true, false),
        mainMenu(true, true),
        mainMenu(false, false),
        mainMenu(false, true),
        fitMenu(false),
        fitMenu(true),
        question(Question::ExistingFit),
        question(Question::FitAddSide),
        question(Question::NewFit),
        question(Question::StartTangent),
        question(Question::EndTangent),
        question(Question::Tolerance),
        question(Question::Join),
        question(Question::Move),
        question(Question::SelectPoint),
        question(Question::Refine),
        question(Question::AddKnot),
        question(Question::DeleteVertex),
        question(Question::Order),
        question(Question::Weight),
        question(Question::Precision),
    };
    return {"SPLINEDIT", {"SPE"}, "Edits a spline.", false, std::move(prompts)};
}

void SplineditCommand::start(CommandContext& context) {
    m_stage = Stage::Select;
    m_id = {};
    m_vertex = 0;
    m_fitIndex = 0;
    m_order = 0;
    m_weight = 1.0;
    m_precision = context.defaults.splineditPrecision;
    m_selectingVertex = false;
    m_moveFromRefine = false;
    m_options.clear();
    m_beforeClose.reset();
    m_fit = {};
    m_pendingTangent.reset();
    m_preview.clear();
    context.editor.beginTransaction("Splinedit");
}

void SplineditCommand::cancel(CommandContext& context) {
    context.editor.commit();
}

const core::Spline& SplineditCommand::spline(const CommandContext& context) const {
    const auto* record = context.editor.document().find(m_id);
    if (record == nullptr || !std::holds_alternative<core::Spline>(record->entity)) {
        std::abort();  // A selected spline stays in place until the command ends.
    }
    return std::get<core::Spline>(record->entity);
}

void SplineditCommand::refresh(const CommandContext& context) {
    const auto& current = spline(context);
    m_fit = core::fitInputOf(current).value_or(core::FitInput{});
    m_closed = core::isClosed(current);
    m_order = current.degree + 1;
    if (m_vertex >= current.controlPoints.size()) {
        m_vertex = 0;
    }
    m_weight = current.weights.empty() ? 1.0 : current.weights.at(m_vertex);
    if (m_fitIndex >= m_fit.points.size()) {
        m_fitIndex = 0;
    }
    updatePreview(context);
}

void SplineditCommand::updatePreview(const CommandContext& context) {
    m_preview.clear();
    // The marker follows the vertex being edited, not the mouse pointer.
    constexpr double kVertexMarkerRadius = 1.0;
    if (m_stage == Stage::Move || m_stage == Stage::Weight) {
        m_preview.emplace_back(
            core::Circle{spline(context).controlPoints.at(m_vertex), kVertexMarkerRadius});
    } else if (m_stage == Stage::FitMove) {
        m_preview.emplace_back(core::Circle{m_fit.points.at(m_fitIndex), kVertexMarkerRadius});
    }
}

bool SplineditCommand::replace(CommandContext& context, std::optional<core::Spline> replacement) {
    if (!replacement) {
        context.message("Cannot edit this spline.");
        return false;
    }
    const auto mark = context.editor.savepoint();
    if (context.editor.replace(m_id, std::move(*replacement))) {
        m_options.push_back(mark);
        m_beforeClose.reset();
    }
    refresh(context);
    return true;
}

bool SplineditCommand::changeClosure(CommandContext& context, bool closed) {
    if (closed) {
        const auto previous = spline(context);
        if (!replace(context, core::closedSpline(previous))) {
            return false;
        }
        m_beforeClose = previous;
        return true;
    }
    return replace(context, m_beforeClose ? m_beforeClose : core::openedSpline(spline(context)));
}

void SplineditCommand::undo(CommandContext& context) {
    if (m_options.empty()) {
        context.message("Nothing to undo.");
        return;
    }
    context.editor.rollbackTo(m_options.back());
    m_options.pop_back();
    m_beforeClose.reset();
    refresh(context);
}

Prompt SplineditCommand::prompt() const {
    if (m_selectingVertex) {
        return shown(Question::SelectPoint);
    }
    switch (m_stage) {
        case Stage::Select:
            return shown(Question::Select, PromptKind::Object);
        case Stage::Menu:
            return shown(mainMenu(!m_fit.points.empty(), m_closed), PromptKind::Number);
        case Stage::Join:
            return shown(Question::Join, PromptKind::Selection);
        case Stage::Move:
        case Stage::FitMove:
            return shown(Question::Move);
        case Stage::Refine:
            return shown(Question::Refine, PromptKind::Number);
        case Stage::AddKnot:
        case Stage::FitKink:
            return shown(Question::AddKnot);
        case Stage::DeleteVertex:
            return shown(Question::DeleteVertex);
        case Stage::Order:
            return shown(Question::Order, PromptKind::Number, std::to_string(m_order));
        case Stage::Weight:
            return shown(Question::Weight, PromptKind::Number, formatLength(m_weight));
        case Stage::Precision:
            return shown(Question::Precision, PromptKind::Number, std::to_string(m_precision));
        case Stage::FitMenu:
            return shown(fitMenu(m_closed), PromptKind::Number);
        case Stage::FitAddExisting:
        case Stage::FitDelete:
            return shown(Question::ExistingFit);
        case Stage::FitAddSide:
            return shown(Question::FitAddSide);
        case Stage::FitAddPoint:
            return shown(Question::NewFit);
        case Stage::FitStartTangent:
            return shown(Question::StartTangent);
        case Stage::FitEndTangent:
            return shown(Question::EndTangent);
        case Stage::FitTolerance:
            return shown(Question::Tolerance, PromptKind::Distance, formatLength(m_fit.tolerance));
    }
    return {};
}

Status SplineditCommand::handle(CommandContext& context, const Input& input) {
    const auto* keyword = std::get_if<KeywordInput>(&input);
    const auto option =
        keyword == nullptr ? std::string_view{} : std::string_view{keyword->keyword};
    const bool confirmed = std::holds_alternative<ConfirmInput>(input);
    switch (m_stage) {
        case Stage::Select:
            if (confirmed) {
                return finish(context);
            }
            select(context, input, option);
            break;
        case Stage::Menu:
            if (confirmed || option == "eXit") {
                return finish(context);
            }
            mainOption(context, option);
            break;
        case Stage::Join:
            if (const auto* selection = std::get_if<SelectionInput>(&input)) {
                join(context, *selection);
            } else if (confirmed) {
                m_stage = Stage::Menu;
            }
            break;
        case Stage::Refine:
            refineOption(context, confirmed ? "eXit" : option);
            break;
        case Stage::Move:
        case Stage::Weight:
        case Stage::FitMove:
            vertexInput(context, input, option, confirmed);
            break;
        case Stage::Precision:
            return convert(context, input, confirmed);
        case Stage::AddKnot:
        case Stage::DeleteVertex:
        case Stage::Order:
            refineInput(context, input, confirmed);
            break;
        default:
            fitInput(context, input, option, confirmed);
            break;
    }
    return Status::Continue;
}

Status SplineditCommand::finish(CommandContext& context) {
    context.editor.commit();
    return Status::Finished;
}

void SplineditCommand::select(CommandContext& context, const Input& input,
                              std::string_view option) {
    const auto& document = context.editor.document();
    const core::EntityRecord* record = nullptr;
    if (const auto* object = std::get_if<ObjectInput>(&input)) {
        record = document.find(object->id);
    } else if (option == "Last") {
        for (const auto& candidate : document.entities()) {
            if (core::isVisible(document, candidate) &&
                (record == nullptr || candidate.id.value > record->id.value)) {
                record = &candidate;
            }
        }
        if (record != nullptr) {
            const auto* layer = document.layer(record->properties.layer);
            if (layer != nullptr && layer->locked) {
                context.message("1 was on a locked layer.");
                return;
            }
        }
    }
    if (record == nullptr) {
        return;
    }
    const auto* selected = std::get_if<core::Spline>(&record->entity);
    if (selected == nullptr) {
        context.message("Object selected is not a spline.");
    } else if (!core::acceptedBySolidSpace(*selected)) {
        context.message("Cannot edit this spline.");
    } else {
        m_id = record->id;
        m_stage = Stage::Menu;
        refresh(context);
    }
}

void SplineditCommand::mainOption(CommandContext& context, std::string_view option) {
    if (option == "Undo") {
        undo(context);
    } else if (option == "Fit data" && !m_fit.points.empty()) {
        m_stage = Stage::FitMenu;
    } else if (option == "Join" && !m_closed) {
        m_stage = Stage::Join;
    } else if (option == "Move vertex") {
        m_vertex = 0;
        m_moveFromRefine = false;
        m_stage = Stage::Move;
        refresh(context);
    } else if (option == "Refine") {
        m_stage = Stage::Refine;
    } else if (option == "convert to Polyline") {
        m_stage = Stage::Precision;
    } else if (option == "rEverse") {
        if (replace(context, core::reversedSpline(spline(context)))) {
            context.message("Spline has been reversed.");
        }
    } else if (option == "Close" && !m_closed) {
        changeClosure(context, true);
    } else if (option == "Open" && m_closed) {
        changeClosure(context, false);
    }
}

void SplineditCommand::join(CommandContext& context, const SelectionInput& selection) {
    std::vector<core::Entity> entities{spline(context)};
    std::vector<core::EntityId> ids{m_id};
    for (const auto id : selection.ids) {
        if (id != m_id) {
            if (const auto* record = context.editor.document().find(id)) {
                entities.push_back(record->entity);
                ids.push_back(id);
            }
        }
    }
    const auto rule = core::ToleranceRule::of(context.editor.document());
    auto joined = core::joinIntoSpline(entities, rule).value_or(core::JoinResult{});
    if (joined.source) {
        const auto mark = context.editor.savepoint();
        context.editor.replace(m_id, std::move(*joined.source));
        for (const auto index : joined.consumed) {
            context.editor.remove(ids.at(index));
        }
        m_options.push_back(mark);
        m_beforeClose.reset();
        const auto count = joined.consumed.size();
        context.message(std::to_string(count) +
                        (count == 1 ? " object joined to source" : " objects joined to source"));
    } else {
        context.message("Cannot edit this spline.");
    }
    m_stage = Stage::Menu;
    refresh(context);
}

void SplineditCommand::refineOption(CommandContext& context, std::string_view option) {
    if (option == "eXit") {
        m_stage = Stage::Menu;
    } else if (option == "Add") {
        m_stage = Stage::AddKnot;
    } else if (option == "Delete") {
        m_stage = Stage::DeleteVertex;
    } else if (option == "Elevate order") {
        m_stage = Stage::Order;
    } else if (option == "Move" || option == "Weight") {
        m_vertex = 0;
        m_moveFromRefine = true;
        m_stage = option == "Move" ? Stage::Move : Stage::Weight;
        if (m_stage == Stage::Weight && spline(context).weights.empty()) {
            context.message("Spline is not rational. Will make it so.");
        }
        refresh(context);
    }
}

void SplineditCommand::refineInput(CommandContext& context, const Input& input, bool confirmed) {
    if (confirmed) {
        m_stage = Stage::Refine;
        return;
    }
    const auto& current = spline(context);
    if (m_stage == Stage::Order) {
        if (const auto* value = std::get_if<ValueInput>(&input)) {
            const auto order = integer(value->value, m_order, core::kMaxSplineOrder);
            replace(context, order ? core::splineWithOrder(current, *order) : std::nullopt);
            m_stage = Stage::Refine;
        }
    } else if (const auto* point = std::get_if<PointInput>(&input)) {
        replace(context, m_stage == Stage::AddKnot
                             ? core::splineWithKnotAt(current, point->point)
                             : core::splineWithoutControlPoint(
                                   current, nearest(current.controlPoints, point->point)));
    }
}

void SplineditCommand::vertexInput(CommandContext& context, const Input& input,
                                   std::string_view option, bool confirmed) {
    const auto& current = spline(context);
    const bool fit = m_stage == Stage::FitMove;
    const auto& points = fit ? m_fit.points : current.controlPoints;
    auto& vertex = fit ? m_fitIndex : m_vertex;
    const auto* point = std::get_if<PointInput>(&input);

    if (m_selectingVertex) {
        if (point != nullptr) {
            vertex = nearest(points, point->point);
        } else if (!confirmed) {
            return;
        }
        m_selectingVertex = false;
    } else if (confirmed || option == "Next") {
        vertex = (vertex + 1) % points.size();
    } else if (option == "Previous") {
        vertex = (vertex + points.size() - 1) % points.size();
    } else if (option == "Select point") {
        m_selectingVertex = true;
    } else if (option == "eXit") {
        m_stage = m_moveFromRefine ? Stage::Refine : Stage::Menu;
        if (fit) {
            m_stage = Stage::FitMenu;
        }
    } else if (m_stage == Stage::Weight) {
        if (const auto* value = std::get_if<ValueInput>(&input)) {
            replace(context, core::splineWithWeight(current, vertex, value->value));
        }
    } else if (point != nullptr) {
        if (fit) {
            auto updated = m_fit;
            updated.points.at(vertex) = point->point;
            replace(context, core::refittedSpline(current, updated));
        } else {
            replace(context, core::splineWithControlPoint(current, vertex, point->point));
        }
    }
    refresh(context);
}

Status SplineditCommand::convert(CommandContext& context, const Input& input, bool confirmed) {
    const auto* value = std::get_if<ValueInput>(&input);
    if (!confirmed && value == nullptr) {
        return Status::Continue;
    }
    // Precision bounds are part of the polylineOf contract.
    constexpr int kMaxPrecision = 99;
    auto precision = std::optional{m_precision};
    if (value != nullptr) {
        precision = integer(value->value, 0, kMaxPrecision);
    }
    if (precision) {
        if (auto converted = core::polylineOf(spline(context), *precision)) {
            auto extras = context.editor.document().find(m_id)->extras;
            if (converted->elevation != 0.0) {
                extras.placement.push_back({38, elevationText(converted->elevation)});
                if (!extras.placementAnchors.empty()) {
                    extras.placementAnchors.push_back({});
                }
            }
            auto polyline = std::move(converted->polyline);
            if (context.editor.convertSplineToPolyline(m_id, std::move(polyline),
                                                       std::move(extras))) {
                context.defaults.splineditPrecision = *precision;
                return finish(context);
            }
        }
    }
    context.message("Cannot edit this spline.");
    m_stage = Stage::Menu;
    return Status::Continue;
}

void SplineditCommand::fitOption(CommandContext& context, std::string_view option) {
    if (option == "eXit") {
        m_stage = Stage::Menu;
    } else if (option == "Add") {
        m_stage = Stage::FitAddExisting;
    } else if (option == "Delete") {
        m_stage = Stage::FitDelete;
    } else if (option == "Kink") {
        m_stage = Stage::FitKink;
    } else if (option == "Move") {
        m_fitIndex = 0;
        m_stage = Stage::FitMove;
        updatePreview(context);
    } else if (option == "Tangents") {
        m_pendingTangent.reset();
        m_stage = Stage::FitStartTangent;
    } else if (option == "toLerance") {
        m_stage = Stage::FitTolerance;
    } else if (option == "Purge") {
        if (replace(context, core::purgedSpline(spline(context)))) {
            m_stage = Stage::Menu;
        }
    } else if (option == "Close" || option == "Open") {
        changeClosure(context, option == "Close");
    }
}

void SplineditCommand::fitInput(CommandContext& context, const Input& input,
                                std::string_view option, bool confirmed) {
    const auto* point = std::get_if<PointInput>(&input);
    const auto* value = std::get_if<ValueInput>(&input);
    switch (m_stage) {
        case Stage::FitMenu:
            fitOption(context, confirmed ? "eXit" : option);
            break;
        case Stage::FitAddExisting:
        case Stage::FitAddSide:
        case Stage::FitAddPoint:
            fitAdd(context, point, option, confirmed);
            break;
        case Stage::FitDelete:
            if (confirmed) {
                m_stage = Stage::FitMenu;
            } else if (point != nullptr) {
                auto updated = m_fit;
                const auto index = nearest(updated.points, point->point);
                updated.points.erase(updated.points.begin() + static_cast<std::ptrdiff_t>(index));
                replace(context, core::refittedSpline(spline(context), updated));
            }
            break;
        case Stage::FitKink:
            if (confirmed) {
                m_stage = Stage::FitMenu;
            } else if (point != nullptr) {
                const auto index = nearest(m_fit.points, point->point);
                if (replace(context, core::kinkedSpline(spline(context), index))) {
                    m_stage = Stage::Menu;
                }
            }
            break;
        case Stage::FitStartTangent:
            if (option == "System default" || point != nullptr) {
                // For this edit AutoCAD takes the start direction toward the first fit point.
                m_pendingTangent.reset();
                if (point != nullptr) {
                    m_pendingTangent = m_fit.points.front() - point->point;
                }
                m_stage = Stage::FitEndTangent;
            }
            break;
        case Stage::FitEndTangent:
            if (option == "System default" || point != nullptr) {
                auto updated = m_fit;
                updated.startTangent = m_pendingTangent;
                updated.endTangent.reset();
                if (point != nullptr) {
                    updated.endTangent = point->point - updated.points.back();
                }
                replace(context, core::refittedSpline(spline(context), updated));
                m_stage = Stage::FitMenu;
            }
            break;
        case Stage::FitTolerance:
            if (confirmed || value != nullptr) {
                auto updated = m_fit;
                if (value != nullptr) {
                    updated.tolerance = value->value;
                }
                replace(context, core::refittedSpline(spline(context), updated));
                m_stage = Stage::FitMenu;
            }
            break;
        default:
            break;
    }
}

void SplineditCommand::fitAdd(CommandContext& context, const PointInput* point,
                              std::string_view option, bool confirmed) {
    if (m_stage == Stage::FitAddExisting) {
        if (confirmed) {
            m_stage = Stage::FitMenu;
        } else if (point != nullptr) {
            const auto vertex = nearest(m_fit.points, point->point);
            m_fitInsert = vertex + 1;
            m_stage = vertex == 0 ? Stage::FitAddSide : Stage::FitAddPoint;
        }
        return;
    }
    if (confirmed) {
        m_stage = Stage::FitAddExisting;
    } else if (option == "Before" || option == "After") {
        m_fitInsert = option == "Before" ? 0 : 1;
        m_stage = Stage::FitAddPoint;
    } else if (point != nullptr) {
        auto updated = m_fit;
        updated.points.insert(updated.points.begin() + static_cast<std::ptrdiff_t>(m_fitInsert),
                              point->point);
        if (replace(context, core::refittedSpline(spline(context), updated))) {
            ++m_fitInsert;
        }
        m_stage = Stage::FitAddPoint;
    }
}

}  // namespace tg::cmd
