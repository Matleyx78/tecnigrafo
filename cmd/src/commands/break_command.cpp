// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/break_command.hpp"

#include "tg/core/break.hpp"

#include <utility>
#include <variant>

namespace tg::cmd {

CommandDescription BreakCommand::description() {
    return {
        "BREAK",
        {"BR"},
        "Breaks an object between two points.",
        false,
        {{"object", "Select object:", ValueType::Object, {}, false},
         {"second-point",
          "Specify second break point or [First point]:",
          ValueType::Point,
          {{"First point", "F"}},
          false},
         {"first-point", "Specify first break point:", ValueType::Point, {}, false},
         {"second-point-after-first", "Specify second break point:", ValueType::Point, {}, false}}};
}

void BreakCommand::start(CommandContext& context) {
    m_stage = Stage::Object;
    context.editor.beginTransaction("Break");
}

Status BreakCommand::handle(CommandContext& context, const Input& input) {
    if (const auto* object = std::get_if<ObjectInput>(&input);
        m_stage == Stage::Object && object != nullptr) {
        const core::EntityRecord* source = context.editor.document().find(object->id);
        if (source == nullptr ||
            core::breakEntity(source->entity, object->point, object->point,
                              core::ToleranceRule::of(context.editor.document()))
                    .outcome == core::BreakOutcome::NotHandled) {
            context.message("Object can't be broken");
            return Status::Continue;
        }
        m_id = object->id;
        m_first = object->point;
        m_stage = Stage::Second;
    } else if (const auto* keyword = std::get_if<KeywordInput>(&input);
               m_stage == Stage::Second && keyword != nullptr &&
               keyword->keyword == "First point") {
        m_stage = Stage::First;
    } else if (const auto* point = std::get_if<PointInput>(&input); point) {
        context.lastPoint = point->point;
        if (m_stage == Stage::First) {
            m_first = point->point;
            m_stage = Stage::SecondAfterFirst;
        } else if (m_stage == Stage::Second || m_stage == Stage::SecondAfterFirst) {
            return apply(context, point->point);
        }
    } else if (std::holds_alternative<ConfirmInput>(input)) {
        context.editor.commit();
        return Status::Finished;
    }
    return Status::Continue;
}

Prompt BreakCommand::prompt() const {
    switch (m_stage) {
        case Stage::Object:
            return {"Select object:", {}, PromptKind::Object};
        case Stage::Second:
            return {"Specify second break point or [First point]:", {{"First point", "F"}}};
        case Stage::First:
            return {"Specify first break point:", {}};
        case Stage::SecondAfterFirst:
            return {"Specify second break point:", {}};
    }
    return {};
}

std::optional<core::Vec2> BreakCommand::basePoint() const {
    return m_stage == Stage::SecondAfterFirst ? std::optional{m_first} : std::nullopt;
}

std::optional<core::Vec2> BreakCommand::pointFromText(std::string_view text) const {
    if (text == "@" && (m_stage == Stage::Second || m_stage == Stage::SecondAfterFirst)) {
        return m_first;
    }
    return std::nullopt;
}

Status BreakCommand::apply(CommandContext& context, const core::Vec2& second) {
    edit::Editor& editor = context.editor;
    const core::EntityRecord* source = editor.document().find(m_id);
    if (source == nullptr) {
        context.message("Object can't be broken");
        m_stage = Stage::Object;
        return Status::Continue;
    }
    auto result = core::breakEntity(source->entity, m_first, second,
                                    core::ToleranceRule::of(editor.document()));
    if (result.outcome == core::BreakOutcome::Refused) {
        context.message(result.message);
        editor.commit();
        return Status::Finished;
    }
    if (result.outcome == core::BreakOutcome::NotHandled) {
        context.message("Object can't be broken");
        m_stage = Stage::Object;
        return Status::Continue;
    }
    if (result.pieces.empty()) {
        editor.remove(m_id);
    } else {
        std::optional<core::Entity> secondPiece;
        if (result.pieces.size() > 1) {
            secondPiece = std::move(result.pieces[1]);
        }
        editor.replace(m_id, std::move(result.pieces.front()));
        if (secondPiece) {
            editor.addCopy(m_id, std::move(*secondPiece));
        }
    }
    editor.commit();
    return Status::Finished;
}

}  // namespace tg::cmd
