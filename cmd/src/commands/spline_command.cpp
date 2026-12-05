// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/spline_command.hpp"

#include "tg/core/spline.hpp"

#include <charconv>
#include <string>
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
          true}}};
}

void SplineCommand::start(CommandContext& context) {
    m_stage = Stage::Points;
    m_defaults = &context.defaults;
    m_points.clear();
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
        if (m_defaults->splineMethod == SplineMethod::Fit) {
            context.message("The Fit method is not available yet.");
            context.editor.rollback();
            return Status::Finished;
        }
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
    if (m_points.empty()) {
        if (m_defaults->splineMethod == SplineMethod::Fit) {
            return {"Specify first point or [Method/Knots]:", {{"Method", "M"}, {"Knots", "K"}}};
        }
        return {"Specify first point or [Method/Degree]:", {{"Method", "M"}, {"Degree", "D"}}};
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
    return m_points.empty() ? std::nullopt : std::optional<core::Vec2>{m_points.back()};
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
