// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/curve_parts.hpp"
#include "tg/core/document.hpp"
#include "tg/core/tolerance.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace tg::core {

/// The length LENGTHEN measures: a Line, an Arc, a Circle, a Polyline, an Ellipse or a Spline,
/// open or closed (all its segments); std::nullopt for every other entity.
[[nodiscard]] std::optional<double> lengthOf(const Entity& entity);

/// The included angle of an Arc, in radians; std::nullopt otherwise.
[[nodiscard]] std::optional<double> includedAngleOf(const Entity& entity);

enum class LengthenKind : std::uint8_t { Delta, DeltaAngle, Percent, Total, TotalAngle };

struct LengthenChange {
    LengthenKind kind{LengthenKind::Delta};
    double value{0.0};  ///< length, radians, or percent, as the user wrote it
};

enum class LengthenOutcome : std::uint8_t { Done, Refused, NotHandled };

struct LengthenResult {
    LengthenOutcome outcome{LengthenOutcome::NotHandled};
    std::optional<Entity> entity;  ///< with Done
    std::string message;           ///< with Refused, as AutoCAD writes it
};

/// `entity` with its end `end` moved by `change` (docs/adr/0060, point 6):
/// along its line for a Line and a straight last (or first) polyline segment,
/// along its circle for an Arc and a curved one, and along its carrying curve
/// for an elliptical arc or an open Spline.
[[nodiscard]] LengthenResult lengthened(const Entity& entity, EntityEnd end,
                                        const LengthenChange& change, const ToleranceRule& rule);

}  // namespace tg::core
