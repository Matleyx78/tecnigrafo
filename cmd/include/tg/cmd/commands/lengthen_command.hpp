// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/cmd/command.hpp"
#include "tg/cmd/command_description.hpp"
#include "tg/core/lengthen.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace tg::cmd {

class LengthenCommand final : public Command {
public:
    [[nodiscard]] static CommandDescription description();

    void start(CommandContext& context) override;
    Status handle(CommandContext& context, const Input& input) override;
    void cancel(CommandContext& context) override;
    void pointerMoved(const core::Vec2& point) override;
    [[nodiscard]] Prompt prompt() const override;

    [[nodiscard]] std::span<const core::Entity> preview() const override { return m_preview; }

private:
    enum class Stage : std::uint8_t {
        Measure,
        Delta,
        DeltaAngle,
        Percent,
        Total,
        TotalAngle,
        Change,
        Dynamic
    };

    void chooseMode(CommandContext& context, std::string_view keyword);
    void acceptValue(CommandContext& context, double value);
    static void measure(CommandContext& context, const ObjectInput& object);
    void change(CommandContext& context, const ObjectInput& object);
    void dynamic(CommandContext& context, const core::Vec2& point);
    void apply(CommandContext& context, core::EntityId id, core::EntityEnd end,
               const core::LengthenChange& change);
    void undo(CommandContext& context);

    Stage m_stage{Stage::Measure};
    core::LengthenKind m_kind{core::LengthenKind::Total};
    core::EntityId m_dynamicEntity{};
    core::EntityEnd m_dynamicEnd{core::EntityEnd::End};
    bool m_dynamicMode{false};
    std::optional<core::Entity> m_dynamicSource;
    std::optional<core::ToleranceRule> m_dynamicRule;
    double m_delta{0.0};
    double m_deltaAngle{0.0};
    double m_percent{100.0};
    double m_total{1.0};
    double m_totalAngle{core::degreesToRadians(57.0)};
    std::vector<edit::Editor::Savepoint> m_steps;
    std::vector<core::Entity> m_preview;
};

}  // namespace tg::cmd
