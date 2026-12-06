// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/cmd/command.hpp"
#include "tg/cmd/command_description.hpp"
#include "tg/core/spline_fit.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace tg::cmd {

class SplineCommand final : public Command {
public:
    [[nodiscard]] static CommandDescription description();
    void start(CommandContext& context) override;
    Status handle(CommandContext& context, const Input& input) override;
    void pointerMoved(const core::Vec2& point) override;
    [[nodiscard]] Prompt prompt() const override;

    [[nodiscard]] std::span<const core::Entity> preview() const override { return m_preview; }

    [[nodiscard]] std::optional<core::Vec2> basePoint() const override;

private:
    enum class Stage : std::uint8_t {
        Points,
        Method,
        Knots,
        Degree,
        Tolerance,
        StartTangent,
        EndTangent
    };
    [[nodiscard]] bool fitMethod() const;
    [[nodiscard]] core::FitInput fitInput(bool closed) const;
    Status handleFit(CommandContext& context, const Input& input);
    void settings(CommandContext& context) const;
    void updatePreview();
    Status finish(CommandContext& context, bool closed);

    Stage m_stage{Stage::Points};
    CommandDefaults* m_defaults{nullptr};
    std::vector<core::Vec2> m_points;
    std::optional<core::Vec2> m_startTangent;  ///< Fit: from the first point, as given
    std::optional<core::Vec2> m_endTangent;    ///< Fit: from the last point, as given
    double m_tolerance{0.0};                   ///< Fit: the fit tolerance
    std::optional<core::Vec2> m_pointer;
    std::vector<core::Entity> m_preview;
};

}  // namespace tg::cmd
