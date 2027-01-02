// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// A command that uses the view, for the tests of cmd::ViewHost at level 1 and
// at level 2 (docs/tappe/0.8.6/PT4-vista-comandi.md): no command of the
// program changes the view yet.

#include "tg/cmd/command.hpp"
#include "tg/cmd/command_registry.hpp"
#include "tg/cmd/view_host.hpp"

#include <cmath>
#include <memory>
#include <span>
#include <string>
#include <variant>

namespace tg::cmd {

/// TESTVIEW: a point shows it in the middle of the view, at 10 units per
/// pixel; Previous restores the previous view, or says there is none; Size
/// writes the size of the view in pixels.
class ViewTestCommand final : public Command {
public:
    static constexpr double kUnitsPerPixel = 10.0;

    void start(CommandContext& /*context*/) override {}

    Status handle(CommandContext& context, const Input& input) override {
        if (context.view == nullptr) {
            context.message("No view.");
        } else if (const auto* point = std::get_if<PointInput>(&input)) {
            context.view->setView(point->point, kUnitsPerPixel);
        } else if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
            if (keyword->keyword == "Size") {
                const ViewArea area = context.view->view();
                context.message("Size: " + std::to_string(std::lround(area.widthPixels)) + "x" +
                                std::to_string(std::lround(area.heightPixels)));
            } else if (!context.view->restorePreviousView()) {
                context.message("No previous view.");
            }
        }
        return Status::Finished;
    }

    void pointerMoved(const core::Vec2& /*point*/) override {}

    [[nodiscard]] Prompt prompt() const override {
        return {"Specify center or [Previous/Size]:", {{"Previous", "P"}, {"Size", "S"}}};
    }

    [[nodiscard]] std::span<const core::Entity> preview() const override { return {}; }
};

inline void registerViewTestCommand(CommandRegistry& registry) {
    registry.add({"TESTVIEW",
                  {},
                  "Changes the view.",
                  false,
                  {{"center",
                    "Specify center or [Previous/Size]:",
                    ValueType::Point,
                    {{"Previous", "P"}, {"Size", "S"}},
                    true}}},
                 [] { return std::make_unique<ViewTestCommand>(); });
}

}  // namespace tg::cmd
