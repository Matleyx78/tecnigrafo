// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/cmd/command.hpp"
#include "tg/cmd/command_description.hpp"
#include "tg/core/spline_fit.hpp"

namespace tg::cmd {

class SplineditCommand final : public Command {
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
        Select,
        Menu,
        Join,
        Move,
        Refine,
        AddKnot,
        DeleteVertex,
        Order,
        Weight,
        Precision,
        FitMenu,
        FitAddExisting,
        FitAddPoint,
        FitDelete,
        FitMovePick,
        FitMovePoint,
        FitKink,
        FitStartTangent,
        FitEndTangent,
        FitTolerance
    };

    struct Option {
        edit::Editor::Savepoint mark;
    };

    [[nodiscard]] const core::Spline* spline(const CommandContext& context) const;
    [[nodiscard]] static Status finish(CommandContext& context);
    void menu(const CommandContext& context);
    void remember(CommandContext& context);
    bool replace(CommandContext& context, std::optional<core::Spline> replacement);
    void fitReplace(CommandContext& context);
    [[nodiscard]] static std::size_t nearestControl(const core::Spline& spline,
                                                    const core::Vec2& point);
    [[nodiscard]] static std::size_t nearestFit(const core::FitInput& fit, const core::Vec2& point);

    Stage m_stage{Stage::Select};
    core::EntityId m_id{};
    std::size_t m_vertex{0};
    std::size_t m_fitIndex{0};
    int m_precision{10};
    core::FitInput m_fit;
    std::optional<core::Spline> m_beforeClose;
    std::vector<Option> m_options;
    std::vector<core::Entity> m_preview;
};

}  // namespace tg::cmd
