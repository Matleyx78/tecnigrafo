// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/spline_command.hpp"

#include "tg/cmd/value_format.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/spline_fit.hpp"

#include <charconv>
#include <cmath>
#include <string>
#include <utility>
#include <variant>

namespace tg::cmd {

namespace {

const char* knotsName(SplineKnots knots) {
    if (knots == SplineKnots::Chord) {
        return "Chord";
    }
    if (knots == SplineKnots::SquareRoot) {
        return "Square root";
    }
    return "Uniform";
}

core::KnotMethod knotMethodOf(SplineKnots knots) {
    if (knots == SplineKnots::SquareRoot) {
        return core::KnotMethod::SquareRoot;
    }
    if (knots == SplineKnots::Uniform) {
        return core::KnotMethod::Uniform;
    }
    return core::KnotMethod::Chord;
}

}  // namespace

CommandDescription SplineCommand::description() {
    return {
        "SPLINE",
        {"SPL"},
        "Draws a spline through fit points or control vertices.",
        false,
        {{"fit-first-point",
          "Specify first point or [Method/Knots]:",
          ValueType::Point,
          {{"Method", "M"}, {"Knots", "K"}},
          false},
         {"method",
          "Enter spline creation method [Fit/CV] <{default}>:",
          ValueType::Keyword,
          {{"Fit", "F"}, {"CV", "CV"}},
          true},
         {"knots",
          "Enter knot parameterization [Chord/Square root/Uniform] <{default}>:",
          ValueType::Keyword,
          {{"Chord", "C"}, {"Square root", "S"}, {"Uniform", "U"}},
          true},
         {"cv-first-point",
          "Specify first point or [Method/Degree]:",
          ValueType::Point,
          {{"Method", "M"}, {"Degree", "D"}},
          false},
         {"degree", "Enter degree of spline <{default}>:", ValueType::Name, {}, true},
         {"second-point", "Enter next point:", ValueType::Point, {}, false},
         {"third-point", "Enter next point or [Undo]:", ValueType::Point, {{"Undo", "U"}}, true},
         {"next-point",
          "Enter next point or [Close/Undo]:",
          ValueType::Point,
          {{"Close", "C"}, {"Undo", "U"}},
          true},
         {"fit-second-point",
          "Enter next point or [start Tangency/toLerance]:",
          ValueType::Point,
          {{"start Tangency", "T"}, {"toLerance", "L"}},
          true},
         {"start-tangent", "Specify start tangent:", ValueType::Point, {}, false},
         {"fit-tolerance", "Specify fit tolerance <{default}>:", ValueType::Distance, {}, true},
         {"fit-third-point",
          "Enter next point or [end Tangency/toLerance/Undo]:",
          ValueType::Point,
          {{"end Tangency", "T"}, {"toLerance", "L"}, {"Undo", "U"}},
          true},
         {"fit-next-point",
          "Enter next point or [end Tangency/toLerance/Undo/Close]:",
          ValueType::Point,
          {{"end Tangency", "T"}, {"toLerance", "L"}, {"Undo", "U"}, {"Close", "C"}},
          true},
         {"end-tangent", "Specify end tangent:", ValueType::Point, {}, false}}};
}

void SplineCommand::start(CommandContext& context) {
    m_stage = Stage::Points;
    m_defaults = &context.defaults;
    m_points.clear();
    m_startTangent.reset();
    m_endTangent.reset();
    m_tolerance = 0.0;
    m_pointer.reset();
    m_preview.clear();
    context.editor.beginTransaction("Spline");
    settings(context);
}

Status SplineCommand::handle(CommandContext& context, const Input& input) {
    if ((m_stage == Stage::Method || m_stage == Stage::Knots) &&
        !std::holds_alternative<KeywordInput>(input)) {
        // Only an option answers; Enter keeps the value in < > (ADR 0026).
        if (std::holds_alternative<ConfirmInput>(input)) {
            m_stage = Stage::Points;
            settings(context);
        }
        return Status::Continue;
    }
    if (fitMethod() &&
        (m_stage == Stage::Tolerance || m_stage == Stage::StartTangent ||
         m_stage == Stage::EndTangent || (m_stage == Stage::Points && !m_points.empty()))) {
        return handleFit(context, input);
    }
    if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
        if (m_stage == Stage::Points && m_points.empty() && keyword->keyword == "Method") {
            m_stage = Stage::Method;
        } else if (m_stage == Stage::Points && m_points.empty() && keyword->keyword == "Degree") {
            m_stage = Stage::Degree;
        } else if (m_stage == Stage::Points && m_points.empty() && keyword->keyword == "Knots") {
            m_stage = Stage::Knots;
        } else if (m_stage == Stage::Points && keyword->keyword == "Undo" && !m_points.empty()) {
            m_points.pop_back();
            updatePreview();
        } else if (m_stage == Stage::Points && keyword->keyword == "Close" &&
                   m_points.size() >= 3) {
            return finish(context, true);
        } else if (m_stage == Stage::Method) {
            m_defaults->splineMethod =
                keyword->keyword == "CV" ? SplineMethod::ControlVertices : SplineMethod::Fit;
            m_stage = Stage::Points;
            settings(context);
        } else if (m_stage == Stage::Knots) {
            if (keyword->keyword == "Square root") {
                m_defaults->splineKnots = SplineKnots::SquareRoot;
            } else if (keyword->keyword == "Uniform") {
                m_defaults->splineKnots = SplineKnots::Uniform;
            } else {
                m_defaults->splineKnots = SplineKnots::Chord;
            }
            m_stage = Stage::Points;
            settings(context);
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Degree) {
        if (const auto* text = std::get_if<TextInput>(&input)) {
            int value = 0;
            const char* begin = text->text.data();
            const char* end = begin + text->text.size();
            const auto parsed = std::from_chars(begin, end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end || value < -32768 || value > 32767) {
                context.message("Requires an integer between -32768 and 32767, or option keyword.");
            } else if (value >= 1 && value <= 10) {
                m_defaults->splineDegree = value;
                m_stage = Stage::Points;
                settings(context);
            }
        }
        return Status::Continue;
    }
    if (std::holds_alternative<ConfirmInput>(input)) {
        return finish(context, false);
    }
    if (const auto* point = std::get_if<PointInput>(&input)) {
        m_points.push_back(point->point);
        context.lastPoint = point->point;
        updatePreview();
    }
    return Status::Continue;
}

Status SplineCommand::handleFit(CommandContext& context, const Input& input) {
    if (m_stage == Stage::Tolerance) {
        double tolerance = 0.0;
        if (const auto* value = std::get_if<ValueInput>(&input)) {
            tolerance = value->value;
        } else if (const auto* point = std::get_if<PointInput>(&input)) {
            // A point gives the distance from the base point, the last fit point.
            tolerance = core::distance(m_points.back(), point->point);
        } else {
            // Enter keeps the value in < > (ADR 0026).
            if (std::holds_alternative<ConfirmInput>(input)) {
                m_stage = Stage::Points;
                updatePreview();
            }
            return Status::Continue;
        }
        if (!(tolerance >= 0.0) || !std::isfinite(tolerance)) {
            context.message("Value must be positive.");
            return Status::Continue;
        }
        m_tolerance = tolerance;
        m_stage = Stage::Points;
        updatePreview();
        return Status::Continue;
    }
    if (m_stage == Stage::StartTangent || m_stage == Stage::EndTangent) {
        // Only a point answers: the tangent is the direction from the first
        // fit point, or from the last one, to it, as given; fittedSpline()
        // makes it a unit vector or passes a zero one to the diagnosis.
        const auto* point = std::get_if<PointInput>(&input);
        if (point == nullptr) {
            return Status::Continue;
        }
        context.lastPoint = point->point;
        if (m_stage == Stage::StartTangent) {
            m_startTangent = point->point - m_points.front();
            m_stage = Stage::Points;
            updatePreview();
            return Status::Continue;
        }
        m_endTangent = point->point - m_points.back();
        return finish(context, false);
    }
    if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
        if (keyword->keyword == "start Tangency" && m_points.size() == 1) {
            m_stage = Stage::StartTangent;
        } else if (keyword->keyword == "end Tangency" && m_points.size() >= 2) {
            m_stage = Stage::EndTangent;
        } else if (keyword->keyword == "toLerance") {
            m_stage = Stage::Tolerance;
        } else if (keyword->keyword == "Undo" && m_points.size() >= 2) {
            m_points.pop_back();
        } else if (keyword->keyword == "Close" && m_points.size() >= 3) {
            return finish(context, true);
        }
        updatePreview();
        return Status::Continue;
    }
    if (std::holds_alternative<ConfirmInput>(input)) {
        return finish(context, false);
    }
    if (const auto* point = std::get_if<PointInput>(&input)) {
        m_points.push_back(point->point);
        context.lastPoint = point->point;
        updatePreview();
    }
    return Status::Continue;
}

void SplineCommand::pointerMoved(const core::Vec2& point) {
    m_pointer = point;
    updatePreview();
}

Prompt SplineCommand::prompt() const {
    if (m_stage == Stage::Method) {
        const char* current = m_defaults->splineMethod == SplineMethod::Fit ? "Fit" : "CV";
        return {std::string{"Enter spline creation method [Fit/CV] <"} + current + ">:",
                {{"Fit", "F"}, {"CV", "CV"}}};
    }
    if (m_stage == Stage::Knots) {
        return {std::string{"Enter knot parameterization [Chord/Square root/Uniform] <"} +
                    knotsName(m_defaults->splineKnots) + ">:",
                {{"Chord", "C"}, {"Square root", "S"}, {"Uniform", "U"}}};
    }
    if (m_stage == Stage::Degree) {
        return {"Enter degree of spline <" + std::to_string(m_defaults->splineDegree) + ">:",
                {},
                PromptKind::Name};
    }
    if (m_stage == Stage::Tolerance) {
        return {
            "Specify fit tolerance <" + formatLength(m_tolerance) + ">:", {}, PromptKind::Distance};
    }
    if (m_stage == Stage::StartTangent) {
        return {"Specify start tangent:", {}};
    }
    if (m_stage == Stage::EndTangent) {
        return {"Specify end tangent:", {}};
    }
    if (m_points.empty()) {
        if (m_defaults->splineMethod == SplineMethod::Fit) {
            return {"Specify first point or [Method/Knots]:", {{"Method", "M"}, {"Knots", "K"}}};
        }
        return {"Specify first point or [Method/Degree]:", {{"Method", "M"}, {"Degree", "D"}}};
    }
    if (fitMethod()) {
        if (m_points.size() == 1) {
            return {"Enter next point or [start Tangency/toLerance]:",
                    {{"start Tangency", "T"}, {"toLerance", "L"}}};
        }
        if (m_points.size() == 2) {
            return {"Enter next point or [end Tangency/toLerance/Undo]:",
                    {{"end Tangency", "T"}, {"toLerance", "L"}, {"Undo", "U"}}};
        }
        return {"Enter next point or [end Tangency/toLerance/Undo/Close]:",
                {{"end Tangency", "T"}, {"toLerance", "L"}, {"Undo", "U"}, {"Close", "C"}}};
    }
    if (m_points.size() == 1) {
        return {"Enter next point:", {}};
    }
    if (m_points.size() == 2) {
        return {"Enter next point or [Undo]:", {{"Undo", "U"}}};
    }
    return {"Enter next point or [Close/Undo]:", {{"Close", "C"}, {"Undo", "U"}}};
}

std::optional<core::Vec2> SplineCommand::basePoint() const {
    if (m_points.empty()) {
        return std::nullopt;
    }
    // The start tangent is drawn from the first fit point, everything else
    // from the last one.
    return m_stage == Stage::StartTangent ? m_points.front() : m_points.back();
}

bool SplineCommand::fitMethod() const {
    return m_defaults != nullptr && m_defaults->splineMethod == SplineMethod::Fit;
}

core::FitInput SplineCommand::fitInput(bool closed) const {
    core::FitInput fit;
    fit.points = m_points;
    fit.knots = knotMethodOf(m_defaults->splineKnots);
    fit.startTangent = m_startTangent;
    fit.endTangent = m_endTangent;
    fit.closed = closed;
    fit.tolerance = m_tolerance;
    return fit;
}

void SplineCommand::settings(CommandContext& context) const {
    if (m_defaults->splineMethod == SplineMethod::Fit) {
        context.message(std::string{"Current settings: Method=Fit   Knots="} +
                        knotsName(m_defaults->splineKnots));
    } else {
        context.message("Current settings: Method=CV   Degree=" +
                        std::to_string(m_defaults->splineDegree));
    }
}

void SplineCommand::updatePreview() {
    m_preview.clear();
    if (fitMethod()) {
        // The spline of the fit points given and the pointer: as the next
        // point, or as the tangent being asked; the polyline of the points
        // when solid-space refuses them.
        core::FitInput fit = fitInput(false);
        if (m_pointer && m_stage == Stage::StartTangent && !m_points.empty()) {
            fit.startTangent = *m_pointer - m_points.front();
        } else if (m_pointer && m_stage == Stage::EndTangent && !m_points.empty()) {
            fit.endTangent = *m_pointer - m_points.back();
        } else if (m_pointer && m_stage == Stage::Points) {
            fit.points.push_back(*m_pointer);
        }
        if (fit.points.size() < 2) {
            return;
        }
        if (std::optional<core::Spline> spline = core::fittedSpline(fit)) {
            m_preview.emplace_back(std::move(*spline));
            return;
        }
        core::Polyline polyline;
        for (const core::Vec2& point : fit.points) {
            polyline.addVertex(point);
        }
        m_preview.emplace_back(std::move(polyline));
        return;
    }
    std::vector<core::Vec2> points = m_points;
    if (m_pointer) {
        points.push_back(*m_pointer);
    }
    if (m_defaults != nullptr && m_defaults->splineMethod == SplineMethod::ControlVertices &&
        points.size() >= 2) {
        m_preview.emplace_back(core::controlSpline(points, m_defaults->splineDegree, false));
    }
}

Status SplineCommand::finish(CommandContext& context, bool closed) {
    if (fitMethod()) {
        // Fewer than two points create nothing, without a message; data that
        // solid-space refuses are an operation that failed (docs/adr/0035,
        // point 23).
        std::optional<core::Spline> spline;
        if (m_points.size() >= 2) {
            spline = core::fittedSpline(fitInput(closed));
            if (!spline) {
                context.message("Operation failed.");
            }
        }
        if (spline) {
            context.editor.add(std::move(*spline));
            context.editor.commit();
        } else {
            context.editor.rollback();
        }
        m_preview.clear();
        return Status::Finished;
    }
    if (m_defaults->splineMethod == SplineMethod::ControlVertices && m_points.size() >= 2) {
        context.editor.add(core::controlSpline(m_points, m_defaults->splineDegree, closed));
        context.editor.commit();
    } else {
        context.editor.rollback();
    }
    m_preview.clear();
    return Status::Finished;
}

}  // namespace tg::cmd
