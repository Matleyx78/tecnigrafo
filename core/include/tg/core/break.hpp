// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/document.hpp"
#include "tg/core/tolerance.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace tg::core {

enum class BreakOutcome : std::uint8_t {
    Done,       ///< `pieces` holds what stays, in order along the entity
    Refused,    ///< nothing changes; `message` says why, as AutoCAD
    NotHandled  ///< the type is not one of BREAK's
};

struct BreakResult {
    BreakOutcome outcome{BreakOutcome::NotHandled};
    std::vector<Entity> pieces;
    std::string message;
};

/// BREAK of a Line, Arc, Circle, Polyline, Ellipse or Spline between `first`
/// and `second`, each brought onto the entity with its defined projection. Exact equality
/// of the two supplied points is the `@` form and splits an open curve once.
[[nodiscard]] BreakResult breakEntity(const Entity& entity, const Vec2& first, const Vec2& second,
                                      const ToleranceRule& rule);

}  // namespace tg::core
