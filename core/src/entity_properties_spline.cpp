// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The own properties of SPLINE (docs/adr/0059, point 7;
// docs/tappe/0.8.2/PT23-proprieta.md, point 1). A changed property calls the
// operation of SPLINEDIT that makes it (splinedit.hpp); length and area are
// those of solid-space's arc_length.hpp.

#include "solid_space/geom2d/arc_length.hpp"
#include "solid_space_bridge.hpp"
#include "tg/core/entity_properties.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/core/splinedit.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace tg::core {
namespace {

namespace g = bridge::g;

constexpr std::string_view kFit = "fit";
constexpr std::string_view kCv = "cv";

constexpr std::array<std::pair<KnotMethod, std::string_view>, 3> kKnotNames{{
    {KnotMethod::Chord, "chord"},
    {KnotMethod::SquareRoot, "square-root"},
    {KnotMethod::Uniform, "uniform"},
}};

PropertyChange refused(std::string_view reason) {
    return PropertyChange{std::nullopt, std::nullopt, std::string{reason}};
}

PropertyChange invalid() {
    return refused(kInvalidPropertyValue);
}

/// The spline an operation gave, or the refusal of a value it did not take.
PropertyChange changedOr(const std::optional<Spline>& spline) {
    if (!spline) {
        return invalid();
    }
    return PropertyChange{*spline, std::nullopt, {}};
}

std::optional<double> finiteNumber(const PropertyValue& value) {
    const auto* number = std::get_if<double>(&value);
    if (number == nullptr || !std::isfinite(*number)) {
        return std::nullopt;
    }
    return *number;
}

std::optional<Vec2> finitePoint(const PropertyValue& value) {
    const auto* point = std::get_if<Vec2>(&value);
    if (point == nullptr || !std::isfinite(point->x) || !std::isfinite(point->y)) {
        return std::nullopt;
    }
    return *point;
}

std::string_view knotName(KnotMethod method) {
    for (const auto& [known, name] : kKnotNames) {
        if (known == method) {
            return name;
        }
    }
    return kKnotNames.front().second;
}

std::optional<KnotMethod> knotMethod(std::string_view name) {
    for (const auto& [method, known] : kKnotNames) {
        if (known == name) {
            return method;
        }
    }
    return std::nullopt;
}

std::vector<std::string> knotChoices() {
    std::vector<std::string> choices;
    choices.reserve(kKnotNames.size());
    for (const auto& entry : kKnotNames) {
        choices.emplace_back(entry.second);
    }
    return choices;
}

/// The name `prefix` followed by `index` + 1 ("control1").
std::string numbered(std::string_view prefix, std::size_t index) {
    return std::string{prefix} + std::to_string(index + 1);
}

/// The index of a name "<prefix><n>", n from 1 to `count`, as an index from
/// 0; std::nullopt for another name.
std::optional<std::size_t> indexOf(std::string_view name, std::string_view prefix,
                                   std::size_t count) {
    if (!name.starts_with(prefix)) {
        return std::nullopt;
    }
    const std::string_view digits = name.substr(prefix.size());
    std::size_t number = 0;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), number);
    if (error != std::errc{} || end != digits.data() + digits.size() || digits.starts_with('0') ||
        number == 0 || number > count) {
        return std::nullopt;
    }
    return number - 1;
}

double weightOf(const Spline& spline, std::size_t index) {
    return spline.weights.empty() ? 1.0 : spline.weights.at(index);
}

/// The fit data changed by the property `name`, or a refusal; std::nullopt
/// when `name` is not a property of the fit data.
std::optional<std::variant<FitInput, PropertyChange>> changedFit(const Spline& spline,
                                                                  const FitInput& fit,
                                                                  std::string_view name,
                                                                  const PropertyValue& value) {
    FitInput result = fit;
    if (name == "knots-from") {
        const auto* text = std::get_if<std::string>(&value);
        const std::optional<KnotMethod> method =
            text == nullptr ? std::nullopt : knotMethod(*text);
        if (!method) {
            return invalid();
        }
        result.knots = *method;
    } else if (name == "fit-tolerance") {
        const std::optional<double> tolerance = finiteNumber(value);
        if (!tolerance || *tolerance < 0.0) {
            return invalid();
        }
        result.tolerance = *tolerance;
    } else if (const auto index = indexOf(name, "fit", fit.points.size())) {
        const std::optional<Vec2> point = finitePoint(value);
        if (!point) {
            return invalid();
        }
        result.points.at(*index) = *point;
    } else {
        return std::nullopt;
    }
    if (result == fit) {
        return PropertyChange{spline, std::nullopt, {}};
    }
    return result;
}

}  // namespace

std::vector<OwnProperty> ownPropertiesOf(const Document& /*document*/,
                                         const EntityRecord& /*record*/, const Spline& spline) {
    const bool accepted = acceptedBySolidSpace(spline);
    const bool readOnly = !accepted;
    const std::optional<FitInput> fit = fitInputOf(spline);
    const bool byFit = (spline.flags & kSplineFitMethod) != 0 && fit.has_value();
    const bool closed = accepted ? isClosed(spline) : (spline.flags & kSplineClosed) != 0;

    std::vector<OwnProperty> properties{
        {"method",
         PropertyKind::Choice,
         std::string{byFit ? kFit : kCv},
         {std::string{kFit}, std::string{kCv}},
         true},
        {"degree", PropertyKind::Number, static_cast<double>(spline.degree), {}, true},
        {"closed", PropertyKind::Flag, closed, {}, readOnly},
    };
    if (fit) {
        properties.push_back({"knots-from", PropertyKind::Choice, std::string{knotName(fit->knots)},
                              knotChoices(), readOnly});
        properties.push_back(
            {"fit-tolerance", PropertyKind::Distance, fit->tolerance, {}, readOnly});
    }
    if (spline.startTangent) {
        properties.push_back(
            {"start-tangent", PropertyKind::Point, *spline.startTangent, {}, true});
    }
    if (spline.endTangent) {
        properties.push_back({"end-tangent", PropertyKind::Point, *spline.endTangent, {}, true});
    }
    for (std::size_t i = 0; i < spline.controlPoints.size(); ++i) {
        properties.push_back(
            {numbered("control", i), PropertyKind::Point, spline.controlPoints[i], {}, readOnly});
    }
    for (std::size_t i = 0; i < spline.controlPoints.size(); ++i) {
        properties.push_back(
            {numbered("weight", i), PropertyKind::Number, weightOf(spline, i), {}, readOnly});
    }
    if (fit) {
        for (std::size_t i = 0; i < fit->points.size(); ++i) {
            properties.push_back(
                {numbered("fit", i), PropertyKind::Point, fit->points[i], {}, readOnly});
        }
    }
    if (!accepted) {
        return properties;  // no length nor area (decision D12)
    }
    const g::Spline curve = bridge::splineOf(spline);
    if (const auto length = g::length(curve); length.hasValue()) {
        properties.push_back({"~length", PropertyKind::Distance, length.value(), {}, true});
    }
    if (closed) {
        if (const auto area = g::area(curve); area.hasValue()) {
            properties.push_back({"~area", PropertyKind::Number, area.value(), {}, true});
        }
    }
    return properties;
}

PropertyChange withOwnPropertyOf(const Document& /*document*/, const EntityRecord& /*record*/,
                                 const Spline& spline, std::string_view name,
                                 const PropertyValue& value) {
    // withOwnProperty() passes only the names of properties that can change,
    // which a spline solid-space refuses has none of (D12).
    if (name == "closed") {
        const auto* closed = std::get_if<bool>(&value);
        if (closed == nullptr) {
            return invalid();
        }
        if (*closed == isClosed(spline)) {
            return PropertyChange{spline, std::nullopt, {}};
        }
        return changedOr(*closed ? closedSpline(spline) : openedSpline(spline));
    }
    if (const auto index = indexOf(name, "control", spline.controlPoints.size())) {
        const std::optional<Vec2> point = finitePoint(value);
        if (!point) {
            return invalid();
        }
        if (*point == spline.controlPoints.at(*index)) {
            return PropertyChange{spline, std::nullopt, {}};
        }
        return changedOr(splineWithControlPoint(spline, *index, *point));
    }
    if (const auto index = indexOf(name, "weight", spline.controlPoints.size())) {
        const std::optional<double> weight = finiteNumber(value);
        if (!weight || !(*weight > 0.0)) {
            return invalid();
        }
        if (*weight == weightOf(spline, *index)) {
            return PropertyChange{spline, std::nullopt, {}};
        }
        return changedOr(splineWithWeight(spline, *index, *weight));
    }
    const std::optional<FitInput> fit = fitInputOf(spline);
    if (fit) {
        if (auto result = changedFit(spline, *fit, name, value)) {
            if (auto* change = std::get_if<PropertyChange>(&*result)) {
                return std::move(*change);
            }
            return changedOr(refittedSpline(spline, std::get<FitInput>(*result)));
        }
    }
    return refused(kUnknownProperty);  // unreachable: withOwnProperty() checks the name
}

}  // namespace tg::core
