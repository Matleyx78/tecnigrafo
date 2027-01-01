// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// A command that uses the view, for the tests of cmd::ViewHost at level 1 and
// at level 2 (docs/tappe/0.8.6/PT4-vista-comandi.md): no command of the
// program changes the view yet.

#include "tg/cmd/command.hpp"
#include "tg/cmd/command_registry.hpp"
#include "tg/cmd/view_host.hpp"

#include <memory>
#include <span>
#include <variant>

namespace tg::cmd {

/// TESTVIEW: a point shows it in the middle of the view, at 10 units per
/// pixel; Previous restores the previous view, or says there is none.
class ViewTestCommand final : public Command {
public:
    static constexpr double kUnitsPerPixel = 10.0;

    void start(CommandContext& /*context*/) override {}

    Status handle(CommandContext& context, const Input& input) override {
        if (context.view == nullptr) {
            context.message("No view.");
        } else if (const auto* point = std::get_if<PointInput>(&input)) {
            context.view->setView(point->point, kUnitsPerPixel);
        } else if (std::holds_alternative<KeywordInput>(input) &&
                   !context.view->restorePreviousView()) {
            context.message("No previous view.");
        }
        return Status::Finished;
    }

    void pointerMoved(const core::Vec2& /*point*/) override {}

    [[nodiscard]] Prompt prompt() const override {
        return {"Specify center or [Previous]:", {{"Previous", "P"}}};
    }

    [[nodiscard]] std::span<const core::Entity> preview() const override { return {}; }
};

inline void registerViewTestCommand(CommandRegistry& registry) {
    registry.add({"TESTVIEW",
                  {},
                  "Changes the view.",
                  false,
                  {{"center",
                    "Specify center or [Previous]:",
                    ValueType::Point,
                    {{"Previous", "P"}},
                    true}}},
                 [] { return std::make_unique<ViewTestCommand>(); });
}

}  // namespace tg::cmd
