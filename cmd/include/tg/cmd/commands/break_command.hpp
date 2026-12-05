// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/cmd/command.hpp"
#include "tg/cmd/command_description.hpp"

namespace tg::cmd {

class BreakCommand final : public Command {
public:
    [[nodiscard]] static CommandDescription description();

    void start(CommandContext& context) override;
    Status handle(CommandContext& context, const Input& input) override;

    void pointerMoved(const core::Vec2& /*point*/) override {}

    [[nodiscard]] Prompt prompt() const override;
    [[nodiscard]] std::optional<core::Vec2> basePoint() const override;
    [[nodiscard]] std::optional<core::Vec2> pointFromText(std::string_view text) const override;

    [[nodiscard]] std::span<const core::Entity> preview() const override { return {}; }

private:
    enum class Stage : std::uint8_t { Object, Second, First, SecondAfterFirst };

    Status apply(CommandContext& context, const core::Vec2& second);

    Stage m_stage{Stage::Object};
    core::EntityId m_id;
    core::Vec2 m_first;
};

}  // namespace tg::cmd
