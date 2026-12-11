// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/cmd/command.hpp"
#include "tg/cmd/command_description.hpp"
#include "tg/core/spline_fit.hpp"

#include <string_view>

namespace tg::cmd {

class SplineditCommand final : public Command {
public:
    [[nodiscard]] static CommandDescription description();
    void start(CommandContext& context) override;
    Status handle(CommandContext& context, const Input& input) override;
    void cancel(CommandContext& context) override;

    void pointerMoved(const core::Vec2& /*point*/) override {}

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
        FitAddSide,
        FitAddPoint,
        FitDelete,
        FitMove,
        FitKink,
        FitStartTangent,
        FitEndTangent,
        FitTolerance
    };

    [[nodiscard]] const core::Spline& spline(const CommandContext& context) const;
    [[nodiscard]] static Status finish(CommandContext& context);
    void refresh(const CommandContext& context);
    void updatePreview(const CommandContext& context);
    bool replace(CommandContext& context, std::optional<core::Spline> replacement);
    bool changeClosure(CommandContext& context, bool closed);
    void undo(CommandContext& context);
    void select(CommandContext& context, const Input& input, std::string_view option);
    void mainOption(CommandContext& context, std::string_view option);
    void join(CommandContext& context, const SelectionInput& selection);
    void refineOption(CommandContext& context, std::string_view option);
    void refineInput(CommandContext& context, const Input& input, bool confirmed);
    void vertexInput(CommandContext& context, const Input& input, std::string_view option,
                     bool confirmed);
    Status convert(CommandContext& context, const Input& input, bool confirmed);
    void fitOption(CommandContext& context, std::string_view option);
    void fitInput(CommandContext& context, const Input& input, std::string_view option,
                  bool confirmed);
    void fitAdd(CommandContext& context, const PointInput* point, std::string_view option,
                bool confirmed);

    Stage m_stage{Stage::Select};
    core::EntityId m_id{};
    std::size_t m_vertex{0};
    std::size_t m_fitIndex{0};
    std::size_t m_fitInsert{0};
    int m_order{0};
    int m_precision{10};
    double m_weight{1.0};
    bool m_closed{false};
    bool m_selectingVertex{false};
    bool m_moveFromRefine{false};
    core::FitInput m_fit;
    std::optional<core::Vec2> m_pendingTangent;
    std::optional<core::Spline> m_beforeClose;
    std::vector<edit::Editor::Savepoint> m_options;
    std::vector<core::Entity> m_preview;
};

}  // namespace tg::cmd
