// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The questions on curves answered by the facade of core over solid-space
// (docs/verifica/domande.md, "Intersezioni, lato e tolleranze" and "Curva
// parallela", "Raccordi e tangenze"): where curves meet, on which side a
// point lies, the tolerance rule of a drawing, the parallel curve, fillets
// and tangents.

#include "question_table.hpp"
#include "tg/core/chamfer.hpp"
#include "tg/core/document.hpp"
#include "tg/core/fillet.hpp"
#include "tg/core/intersections.hpp"
#include "tg/core/join.hpp"
#include "tg/core/math.hpp"
#include "tg/core/offset.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/proximity.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/tolerance.hpp"
#include "tg/script/number_format.hpp"
#include "tg/script/report.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::script::detail {
namespace {

using Arguments = std::span<const std::string_view>;

template <typename T>
using Parsed = std::variant<T, ArgumentError>;

/// INSUNITS of a question without `units=`: millimetres
/// (docs/verifica/domande.md).
constexpr int kDefaultUnits = 4;

/// Largest coordinate solid-space accepts, 2^50 (solid_space/robust/point.hpp,
/// kMaxCoordinate): the tolerance rule has it as a precondition.
constexpr double kMaxCoordinate = 0x1p50;

std::string quoted(std::string_view text) {
    return "'" + std::string{text} + "'";
}

/// The entity named `name`. An entity of a drawing read from a file
/// ("D:2F") is already defined under that name: questions.cpp copies it.
Parsed<const core::Entity*> entityNamed(const QuestionModel& model, std::string_view name) {
    const std::optional<core::EntityId> id = model.find(name);
    if (!id) {
        return ArgumentError{"no entity named " + quoted(name) + " is defined above"};
    }
    return &model.document.find(*id)->entity;
}

Parsed<core::Vec2> pointNamed(std::string_view text) {
    const std::optional<core::Vec2> point = parsePoint(text);
    if (!point) {
        return ArgumentError{"expected a point x,y, found " + quoted(text)};
    }
    return *point;
}

/// A whole number in [low, high], as "units=" and "segment=" take it.
std::optional<int> wholeNumber(std::string_view text, int low, int high) {
    const std::optional<double> value = parseNumber(text);
    if (!value || *value != std::floor(*value) || *value < low || *value > high) {
        return std::nullopt;
    }
    return static_cast<int>(*value);
}

/// The value of "units=<n>", INSUNITS from 0 to 24.
Parsed<core::ToleranceRule> unitsArgument(std::string_view text) {
    const std::optional<int> units = wholeNumber(text, 0, core::Document::kMaxUnits);
    if (!units) {
        return ArgumentError{"units needs a whole number from 0 to 24, found " + quoted(text)};
    }
    return core::ToleranceRule{*units};
}

/// The optional arguments "key=value" after the positional ones: each key of
/// `allowed` at most once, in any order.
template <std::size_t Size = 2>
Parsed<std::array<std::optional<std::string_view>, Size>> keyed(
    Arguments arguments, std::array<std::string_view, Size> allowed) {
    std::array<std::optional<std::string_view>, Size> values;
    for (const std::string_view argument : arguments) {
        const std::size_t equals = argument.find('=');
        bool known = false;
        for (std::size_t k = 0; k < allowed.size(); ++k) {
            if (equals != std::string_view::npos && argument.substr(0, equals) == allowed.at(k) &&
                !values.at(k)) {
                values.at(k) = argument.substr(equals + 1);
                known = true;
            }
        }
        if (!known) {
            return ArgumentError{"unexpected argument " + quoted(argument)};
        }
    }
    return values;
}

bool withinDomain(const core::Vec2& point) {
    return std::abs(point.x) <= kMaxCoordinate && std::abs(point.y) <= kMaxCoordinate;
}

// ---------------------------------------------------------------------------
// Answers

std::string_view whereName(core::Location location) {
    switch (location) {
        case core::Location::BeforeStart:
            return "before";
        case core::Location::AtStart:
            return "start";
        case core::Location::Inside:
            return "inside";
        case core::Location::AtEnd:
            return "end";
        case core::Location::AfterEnd:
            return "after";
    }
    return "inside";
}

std::string_view contactName(core::Contact contact) {
    switch (contact) {
        case core::Contact::Crossing:
            return "crossing";
        case core::Contact::Touching:
            return "touching";
        case core::Contact::SameCurve:
            return "same-curve";
    }
    return "crossing";
}

std::string positionText(const core::CurvePosition& position) {
    return std::to_string(position.segment) + ":" + std::string{whereName(position.location)};
}

/// "x,y <contact> <on A> <on B>" and "overlap x1,y1 x2,y2", separated by
/// "; ", or "none".
std::string intersectionsText(const core::Intersections& found) {
    std::string text;
    const auto add = [&text](const std::string& item) {
        if (!text.empty()) {
            text += "; ";
        }
        text += item;
    };
    for (const core::Crossing& crossing : found.crossings) {
        add(formatPoint(crossing.point) + " " + std::string{contactName(crossing.contact)} + " " +
            positionText(crossing.onA) + " " + positionText(crossing.onB));
    }
    for (const core::SharedStretch& stretch : found.shared) {
        add("overlap " + formatPoint(stretch.from) + " " + formatPoint(stretch.to));
    }
    return text.empty() ? std::string{"none"} : text;
}

std::string yesNo(bool value) {
    return value ? "yes" : "no";
}

// ---------------------------------------------------------------------------
// Fillets and tangents (docs/verifica/domande.md, "Raccordi e tangenze")

/// The answer of a fillet or a tangent circle that builds nothing.
std::string_view cornerOutcomeName(core::CornerOutcome outcome) {
    switch (outcome) {
        case core::CornerOutcome::Done:
            return "done";
        case core::CornerOutcome::None:
            return "none";
        case core::CornerOutcome::InfinitelyMany:
            return "infinite";
        case core::CornerOutcome::AmbiguousPick:
            return "ambiguous";
        case core::CornerOutcome::RadiusTooLarge:
            return "radius-too-large";
        case core::CornerOutcome::DistanceTooLarge:
            return "distance-too-large";
        case core::CornerOutcome::NotAllowed:
            return "not-allowed";
        case core::CornerOutcome::OutOfDomain:
            return "out-of-domain";
        case core::CornerOutcome::TwoEllipses:
            return "two-ellipses";
    }
    return "none";
}

/// The value of "radius=<r>": a finite number not below 0.
Parsed<double> radiusArgument(std::string_view text) {
    const std::optional<double> radius = parseNumber(text);
    if (!radius || !std::isfinite(*radius) || *radius < 0.0) {
        return ArgumentError{"radius needs a number not below 0, found " + quoted(text)};
    }
    return *radius;
}

/// Appends "; " and then `item`, or only `item` to an empty text.
void addItem(std::string& text, const std::string& item) {
    if (!text.empty()) {
        text += "; ";
    }
    text += item;
}

std::string namedEntity(std::string_view name, const core::Entity& entity) {
    std::string text = std::string{name} + " ";
    writeEntity(entity, text);
    return text;
}

std::string newEntity(const core::Entity& entity) {
    std::string text = "new ";
    writeEntity(entity, text);
    return text;
}

/// The options of fillet: radius= (required), trim=no and units=.
struct FilletOptions {
    double radius{0.0};
    bool trim{true};
    core::ToleranceRule rule{kDefaultUnits};
};

Parsed<FilletOptions> filletOptions(Arguments arguments, std::string_view form) {
    std::optional<std::string_view> radius;
    std::vector<std::string_view> others;
    for (const std::string_view argument : arguments) {
        if (argument.starts_with("radius=") && !radius) {
            radius = argument.substr(std::string_view{"radius="}.size());
        } else {
            others.push_back(argument);
        }
    }
    if (!radius) {
        return ArgumentError{"wrong arguments, expected: " + std::string{form}};
    }
    const auto options = keyed(others, {"trim", "units"});
    if (const auto* error = std::get_if<ArgumentError>(&options)) {
        return *error;
    }
    const auto& [trim, units] = std::get<0>(options);
    if (trim && *trim != "no") {
        return ArgumentError{"trim only accepts no"};
    }
    const auto value = radiusArgument(*radius);
    if (const auto* error = std::get_if<ArgumentError>(&value)) {
        return *error;
    }
    const auto rule = units ? unitsArgument(*units)
                            : Parsed<core::ToleranceRule>{core::ToleranceRule{kDefaultUnits}};
    if (const auto* error = std::get_if<ArgumentError>(&rule)) {
        return *error;
    }
    return FilletOptions{std::get<double>(value), !trim, std::get<core::ToleranceRule>(rule)};
}

QuestionResult filletEntities(const QuestionModel& model, Arguments names,
                              const FilletOptions& options) {
    const auto first = entityNamed(model, names[0]);
    if (const auto* error = std::get_if<ArgumentError>(&first)) {
        return *error;
    }
    const auto pickFirst = pointNamed(names[1]);
    if (const auto* error = std::get_if<ArgumentError>(&pickFirst)) {
        return *error;
    }
    const auto second = entityNamed(model, names[2]);
    if (const auto* error = std::get_if<ArgumentError>(&second)) {
        return *error;
    }
    const auto pickSecond = pointNamed(names[3]);
    if (const auto* error = std::get_if<ArgumentError>(&pickSecond)) {
        return *error;
    }
    if (std::get<const core::Entity*>(first) == std::get<const core::Entity*>(second)) {
        return ArgumentError{"fillet needs two different entities"};
    }
    const core::CornerResult result =
        core::fillet(*std::get<const core::Entity*>(first), std::get<core::Vec2>(pickFirst),
                     *std::get<const core::Entity*>(second), std::get<core::Vec2>(pickSecond),
                     options.radius, options.trim, options.rule);
    if (result.outcome != core::CornerOutcome::Done) {
        return std::string{cornerOutcomeName(result.outcome)};
    }
    std::string answer;
    if (result.first) {
        addItem(answer, namedEntity(names[0], *result.first));
    }
    if (result.second) {
        addItem(answer, namedEntity(names[2], *result.second));
    }
    if (result.added) {
        addItem(answer, newEntity(*result.added));
    }
    return answer;
}

QuestionResult filletOfSegments(const QuestionModel& model, Arguments names,
                                const FilletOptions& options) {
    const auto entity = entityNamed(model, names[0]);
    if (const auto* error = std::get_if<ArgumentError>(&entity)) {
        return *error;
    }
    const auto pickFirst = pointNamed(names[1]);
    if (const auto* error = std::get_if<ArgumentError>(&pickFirst)) {
        return *error;
    }
    const auto pickSecond = pointNamed(names[2]);
    if (const auto* error = std::get_if<ArgumentError>(&pickSecond)) {
        return *error;
    }
    const auto* polyline = std::get_if<core::Polyline>(std::get<const core::Entity*>(entity));
    if (polyline == nullptr) {
        return std::string{cornerOutcomeName(core::CornerOutcome::NotAllowed)};
    }
    const core::CornerResult result = core::filletSegments(
        *polyline, std::get<core::Vec2>(pickFirst), std::get<core::Vec2>(pickSecond),
        options.radius, options.trim, options.rule);
    if (result.outcome != core::CornerOutcome::Done || !result.first) {
        return std::string{cornerOutcomeName(result.outcome)};
    }
    std::string answer = namedEntity(names[0], *result.first);
    if (result.added) {
        addItem(answer, newEntity(*result.added));
    }
    return answer;
}

QuestionResult filletWholePolyline(const QuestionModel& model, std::string_view name,
                                   const FilletOptions& options) {
    const auto entity = entityNamed(model, name);
    if (const auto* error = std::get_if<ArgumentError>(&entity)) {
        return *error;
    }
    const auto* polyline = std::get_if<core::Polyline>(std::get<const core::Entity*>(entity));
    if (polyline == nullptr) {
        return std::string{cornerOutcomeName(core::CornerOutcome::NotAllowed)};
    }
    const core::PolylineCorners corners =
        core::filletPolyline(*polyline, options.radius, options.trim, options.rule);
    std::string answer;
    writeEntity(core::Entity{corners.polyline}, answer);
    for (const core::Entity& added : corners.added) {
        addItem(answer, newEntity(added));
    }
    answer +=
        " done=" + std::to_string(corners.done) + " short=" + std::to_string(corners.tooShort);
    return answer;
}

}  // namespace

QuestionResult askIntersections(const QuestionModel& model, Arguments arguments) {
    constexpr std::string_view kForm = "intersections <A> <B> [extend=a|b|both]";
    if (arguments.size() != 2 && arguments.size() != 3) {
        return ArgumentError{"wrong arguments, expected: " + std::string{kForm}};
    }
    core::Extension extendA = core::Extension::None;
    core::Extension extendB = core::Extension::None;
    if (arguments.size() == 3) {
        const std::string_view extend = arguments[2];
        if (extend == "extend=a" || extend == "extend=both") {
            extendA = core::Extension::Extended;
        }
        if (extend == "extend=b" || extend == "extend=both") {
            extendB = core::Extension::Extended;
        }
        if (extendA == core::Extension::None && extendB == core::Extension::None) {
            return ArgumentError{"wrong arguments, expected: " + std::string{kForm}};
        }
    }
    const auto a = entityNamed(model, arguments[0]);
    if (const auto* error = std::get_if<ArgumentError>(&a)) {
        return *error;
    }
    const auto b = entityNamed(model, arguments[1]);
    if (const auto* error = std::get_if<ArgumentError>(&b)) {
        return *error;
    }
    return intersectionsText(core::intersect(*std::get<const core::Entity*>(a), extendA,
                                             *std::get<const core::Entity*>(b), extendB));
}

QuestionResult askSelfIntersections(const QuestionModel& model, Arguments arguments) {
    if (arguments.size() != 1) {
        return ArgumentError{"wrong arguments, expected: self-intersections <P>"};
    }
    const auto entity = entityNamed(model, arguments[0]);
    if (const auto* error = std::get_if<ArgumentError>(&entity)) {
        return *error;
    }
    const auto* polyline = std::get_if<core::Polyline>(std::get<const core::Entity*>(entity));
    if (polyline == nullptr) {
        return ArgumentError{"self-intersections needs a LWPOLYLINE, " + quoted(arguments[0]) +
                             " is not one"};
    }
    return intersectionsText(core::selfIntersections(*polyline));
}

QuestionResult askSide(const QuestionModel& model, Arguments arguments) {
    if (arguments.size() != 2) {
        return ArgumentError{"wrong arguments, expected: side <E> x,y"};
    }
    const auto entity = entityNamed(model, arguments[0]);
    if (const auto* error = std::get_if<ArgumentError>(&entity)) {
        return *error;
    }
    const auto point = pointNamed(arguments[1]);
    if (const auto* error = std::get_if<ArgumentError>(&point)) {
        return *error;
    }
    const std::optional<core::Side> side =
        core::sideOf(*std::get<const core::Entity*>(entity), std::get<core::Vec2>(point));
    if (!side) {
        return std::string{"none"};
    }
    switch (*side) {
        case core::Side::Left:
            return std::string{"left"};
        case core::Side::On:
            return std::string{"on"};
        case core::Side::Right:
            return std::string{"right"};
    }
    return std::string{"none"};
}

QuestionResult askCoincident(const QuestionModel& /*model*/, Arguments arguments) {
    if (arguments.size() != 2 && arguments.size() != 3) {
        return ArgumentError{"wrong arguments, expected: coincident x1,y1 x2,y2 [units=<n>]"};
    }
    const auto first = pointNamed(arguments[0]);
    if (const auto* error = std::get_if<ArgumentError>(&first)) {
        return *error;
    }
    const auto second = pointNamed(arguments[1]);
    if (const auto* error = std::get_if<ArgumentError>(&second)) {
        return *error;
    }
    const auto options = keyed(arguments.subspan(2), {"units", ""});
    if (const auto* error = std::get_if<ArgumentError>(&options)) {
        return *error;
    }
    const auto& units = std::get<0>(options)[0];
    const auto rule = units ? unitsArgument(*units)
                            : Parsed<core::ToleranceRule>{core::ToleranceRule{kDefaultUnits}};
    if (const auto* error = std::get_if<ArgumentError>(&rule)) {
        return *error;
    }
    const core::Vec2 a = std::get<core::Vec2>(first);
    const core::Vec2 b = std::get<core::Vec2>(second);
    if (!withinDomain(a) || !withinDomain(b)) {
        return ArgumentError{"coincident needs coordinates of magnitude at most 2^50"};
    }
    return yesNo(std::get<core::ToleranceRule>(rule).coincident(a, b));
}

QuestionResult askDegenerate(const QuestionModel& model, Arguments arguments) {
    constexpr std::string_view kForm = "degenerate <E> [segment=<i>] [units=<n>]";
    if (arguments.empty() || arguments.size() > 3) {
        return ArgumentError{"wrong arguments, expected: " + std::string{kForm}};
    }
    const auto entity = entityNamed(model, arguments[0]);
    if (const auto* error = std::get_if<ArgumentError>(&entity)) {
        return *error;
    }
    const auto options = keyed(arguments.subspan(1), {"segment", "units"});
    if (const auto* error = std::get_if<ArgumentError>(&options)) {
        return *error;
    }
    const auto& [segment, units] = std::get<0>(options);
    const auto rule = units ? unitsArgument(*units)
                            : Parsed<core::ToleranceRule>{core::ToleranceRule{kDefaultUnits}};
    if (const auto* error = std::get_if<ArgumentError>(&rule)) {
        return *error;
    }
    const auto& tolerance = std::get<core::ToleranceRule>(rule);
    const auto& chosen = *std::get<const core::Entity*>(entity);
    if (!segment) {
        return yesNo(core::isDegenerate(chosen, tolerance));
    }
    const auto* polyline = std::get_if<core::Polyline>(&chosen);
    if (polyline == nullptr) {
        return ArgumentError{"segment= needs a LWPOLYLINE, " + quoted(arguments[0]) +
                             " is not one"};
    }
    const int count = static_cast<int>(polyline->segmentCount());
    const std::optional<int> index = wholeNumber(*segment, 0, count - 1);
    if (!index) {
        return ArgumentError{"segment needs a segment index of " + quoted(arguments[0]) +
                             ", found " + quoted(*segment)};
    }
    return yesNo(
        core::isDegenerate(polyline->segment(static_cast<std::size_t>(*index)), tolerance));
}

QuestionResult askJoin(const QuestionModel& model, Arguments arguments) {
    constexpr std::string_view kForm = "join <A> <B> … [circle=no] [units=<n>]";
    std::size_t count = 0;
    while (count < arguments.size() && arguments[count].find('=') == std::string_view::npos) {
        ++count;
    }
    if (count < 2) {
        return ArgumentError{"wrong arguments, expected: " + std::string{kForm}};
    }
    const auto options = keyed(arguments.subspan(count), {"circle", "units"});
    if (const auto* error = std::get_if<ArgumentError>(&options)) {
        return *error;
    }
    const auto& [circle, units] = std::get<0>(options);
    if (circle && *circle != "no") {
        return ArgumentError{"circle only accepts no"};
    }
    const auto rule = units ? unitsArgument(*units)
                            : Parsed<core::ToleranceRule>{core::ToleranceRule{kDefaultUnits}};
    if (const auto* error = std::get_if<ArgumentError>(&rule)) {
        return *error;
    }
    std::vector<core::Entity> entities;
    entities.reserve(count);
    for (const auto name : arguments.first(count)) {
        const auto entity = entityNamed(model, name);
        if (const auto* error = std::get_if<ArgumentError>(&entity)) {
            return *error;
        }
        entities.push_back(*std::get<const core::Entity*>(entity));
    }
    const auto result = core::join(entities, std::get<core::ToleranceRule>(rule));
    if (!result || (result->formsCircle && circle)) {
        return std::string{"none"};
    }
    if (result->source) {
        std::string answer = std::string{arguments.front()} + " ";
        writeEntity(*result->source, answer);
        return answer;
    }
    if (result->created) {
        std::string answer = "new ";
        writeEntity(*result->created, answer);
        return answer;
    }
    return std::string{"none"};
}

/// The data of an offset question: `<E> <d> x,y`, then `extra` more points,
/// then `[units=<n>]` (docs/verifica/domande.md, "Curva parallela").
struct OffsetQuestion {
    const core::Entity* entity{nullptr};
    double distance{0.0};
    core::Vec2 sidePoint;
    std::vector<core::Vec2> points;
    core::ToleranceRule rule{kDefaultUnits};
};

/// Reads an offset question into `question`; the error, if the arguments are
/// wrong. An out parameter rather than Parsed<OffsetQuestion>: the static
/// analyzer of clang-tidy does not follow a struct through std::variant.
std::optional<ArgumentError> offsetQuestion(const QuestionModel& model, Arguments arguments,
                                            std::string_view name, std::string_view form,
                                            std::size_t extra, OffsetQuestion& question) {
    if (arguments.size() != 3 + extra && arguments.size() != 4 + extra) {
        return ArgumentError{"wrong arguments, expected: " + std::string{form}};
    }
    const auto entity = entityNamed(model, arguments[0]);
    if (const auto* error = std::get_if<ArgumentError>(&entity)) {
        return *error;
    }
    question.entity = std::get<const core::Entity*>(entity);
    if (std::holds_alternative<core::Text>(*question.entity)) {
        return ArgumentError{std::string{name} + " needs a curve, " + quoted(arguments[0]) +
                             " is a TEXT"};
    }
    const std::optional<double> distance = parseNumber(arguments[1]);
    if (!distance || !std::isfinite(*distance) || !(*distance > 0.0)) {
        return ArgumentError{std::string{name} + " needs a distance greater than 0, found " +
                             quoted(arguments[1])};
    }
    question.distance = *distance;
    for (std::size_t i = 2; i < 3 + extra; ++i) {
        const auto point = pointNamed(arguments[i]);
        if (const auto* error = std::get_if<ArgumentError>(&point)) {
            return *error;
        }
        if (i == 2) {
            question.sidePoint = std::get<core::Vec2>(point);
        } else {
            question.points.push_back(std::get<core::Vec2>(point));
        }
    }
    const auto options = keyed(arguments.subspan(3 + extra), {"units", ""});
    if (const auto* error = std::get_if<ArgumentError>(&options)) {
        return *error;
    }
    const auto& units = std::get<0>(options)[0];
    const auto rule = units ? unitsArgument(*units)
                            : Parsed<core::ToleranceRule>{core::ToleranceRule{kDefaultUnits}};
    if (const auto* error = std::get_if<ArgumentError>(&rule)) {
        return *error;
    }
    question.rule = std::get<core::ToleranceRule>(rule);
    return std::nullopt;
}

core::OffsetResult offsetOf(const OffsetQuestion& question) {
    return core::offsetEntity(*question.entity, question.distance, question.sidePoint,
                              question.rule);
}

/// The answer of an offset without a copy: `vanished`, `failed` or `no-side`.
std::string offsetOutcomeName(core::OffsetOutcome outcome) {
    switch (outcome) {
        case core::OffsetOutcome::Vanished:
            return "vanished";
        case core::OffsetOutcome::NoSide:
            return "no-side";
        case core::OffsetOutcome::Done:
        case core::OffsetOutcome::Failed:
            break;
    }
    return "failed";
}

QuestionResult askOffset(const QuestionModel& model, Arguments arguments) {
    OffsetQuestion question;
    if (auto error = offsetQuestion(model, arguments, "offset", "offset <E> <d> x,y [units=<n>]", 0,
                                    question)) {
        return *std::move(error);
    }
    const core::OffsetResult result = offsetOf(question);
    // Done always carries the copy (tg/core/offset.hpp).
    if (result.outcome != core::OffsetOutcome::Done || !result.entity) {
        return offsetOutcomeName(result.outcome);
    }
    // Every piece, `entity` and then `more`, separated by "; " as the answers
    // of fillet (docs/tappe/0.8.2/PT19-offset.md, point 4).
    std::string answer;
    writeEntity(*result.entity, answer);
    for (const core::Entity& piece : result.more) {
        answer += "; ";
        writeEntity(piece, answer);
    }
    return answer;
}

QuestionResult askOffsetPieces(const QuestionModel& model, Arguments arguments) {
    OffsetQuestion question;
    if (auto error = offsetQuestion(model, arguments, "offset-pieces",
                                    "offset-pieces <E> <d> x,y [units=<n>]", 0, question)) {
        return *std::move(error);
    }
    const core::OffsetResult result = offsetOf(question);
    if (result.outcome != core::OffsetOutcome::Done || !result.entity) {
        return offsetOutcomeName(result.outcome);
    }
    // In the order of OffsetResult: `entity`, then `more`. The ends of a
    // clamped piece are its first and last control points, which pointAt()
    // gives bit for bit at the ends of the domain.
    std::string answer;
    const auto add = [&answer](const core::Entity& piece) {
        const auto* spline = std::get_if<core::Spline>(&piece);
        if (spline == nullptr) {
            return false;
        }
        const std::array<double, 2> range = core::domain(*spline);
        addItem(answer, "SPLINE degree=" + std::to_string(spline->degree) +
                            " closed=" + yesNo((spline->flags & core::kSplineClosed) != 0U) +
                            " start=" + formatPoint(core::pointAt(*spline, range[0])) +
                            " end=" + formatPoint(core::pointAt(*spline, range[1])));
        return true;
    };
    if (!add(*result.entity)) {
        return std::string{"none"};  // a line, an arc, a circle or a polyline
    }
    for (const core::Entity& piece : result.more) {
        add(piece);
    }
    return answer;
}

QuestionResult askOffsetDistance(const QuestionModel& model, Arguments arguments) {
    OffsetQuestion asked;
    if (auto error = offsetQuestion(model, arguments, "offset-distance",
                                    "offset-distance <E> <d> x,y x1,y1 [units=<n>]", 1, asked)) {
        return *std::move(error);
    }
    const core::OffsetResult result = offsetOf(asked);
    if (result.outcome != core::OffsetOutcome::Done || !result.entity) {
        return offsetOutcomeName(result.outcome);
    }
    // The nearest piece, among `entity` and `more`.
    const core::Vec2& point = asked.points.front();
    double nearest = core::distance(*result.entity, point);
    for (const core::Entity& piece : result.more) {
        nearest = std::min(nearest, core::distance(piece, point));
    }
    return formatNumber(nearest);
}

QuestionResult askChamfer(const QuestionModel& model, Arguments arguments) {
    constexpr std::string_view kForm =
        "chamfer <A> x1,y1 <B> x2,y2 | <P> x1,y1 x2,y2 | <P> polyline, "
        "with distances=<d1>,<d2> or angle=<length>,<degrees> [trim=no]";
    std::size_t count = 0;
    while (count < arguments.size() && arguments[count].find('=') == std::string_view::npos) {
        ++count;
    }
    if (count < 2 || count > 4 || (count == 2 && arguments[1] != "polyline")) {
        return ArgumentError{"wrong arguments, expected: " + std::string{kForm}};
    }
    const auto options = keyed<3>(arguments.subspan(count), {"distances", "angle", "trim"});
    if (const auto* error = std::get_if<ArgumentError>(&options)) {
        return *error;
    }
    const auto& [distances, angle, trim] = std::get<0>(options);
    if (distances.has_value() == angle.has_value()) {
        return ArgumentError{"chamfer needs either distances= or angle="};
    }
    if (trim && *trim != "no") {
        return ArgumentError{"trim only accepts no"};
    }
    const auto values = parsePoint(distances.value_or(angle.value_or(std::string_view{})));
    if (!values || !std::isfinite(values->x) || !std::isfinite(values->y) || values->x < 0.0 ||
        values->y < 0.0) {
        return ArgumentError{"chamfer needs two finite nonnegative numbers"};
    }
    const core::ChamferDistances lengths{values->x, values->y};
    const core::ChamferAngle rotation{values->x, values->y * (core::kPi / 180.0)};
    const auto spec = distances ? core::ChamferSpec{lengths} : core::ChamferSpec{rotation};
    const core::ToleranceRule rule{kDefaultUnits};
    const auto entity = entityNamed(model, arguments[0]);
    if (const auto* error = std::get_if<ArgumentError>(&entity)) {
        return *error;
    }
    const core::Entity& first = *std::get<const core::Entity*>(entity);
    const auto* polyline = std::get_if<core::Polyline>(&first);
    if (count < 4 && polyline == nullptr) {
        return std::string{cornerOutcomeName(core::CornerOutcome::NotAllowed)};
    }
    if (count == 2 && polyline != nullptr) {
        const auto corners = core::chamferPolyline(*polyline, spec, !trim, rule);
        std::string answer;
        writeEntity(core::Entity{corners.polyline}, answer);
        for (const auto& added : corners.added) {
            addItem(answer, newEntity(added));
        }
        answer +=
            " done=" + std::to_string(corners.done) + " short=" + std::to_string(corners.tooShort);
        return answer;
    }

    const auto pickFirst = pointNamed(arguments[1]);
    const auto pickSecond = pointNamed(arguments[count - 1]);
    if (const auto* error = std::get_if<ArgumentError>(&pickFirst)) {
        return *error;
    }
    if (const auto* error = std::get_if<ArgumentError>(&pickSecond)) {
        return *error;
    }
    const auto& pointA = std::get<core::Vec2>(pickFirst);
    const auto& pointB = std::get<core::Vec2>(pickSecond);
    core::CornerResult result;
    if (count == 3 && polyline != nullptr) {
        result = core::chamferSegments(*polyline, pointA, pointB, spec, !trim, rule);
    } else {
        const auto other = entityNamed(model, arguments[2]);
        if (const auto* error = std::get_if<ArgumentError>(&other)) {
            return *error;
        }
        const auto* second = std::get<const core::Entity*>(other);
        if (&first == second) {
            return ArgumentError{"chamfer needs two different entities"};
        }
        result = core::chamfer(first, pointA, *second, pointB, spec, !trim, rule);
    }
    if (result.outcome != core::CornerOutcome::Done) {
        return std::string{cornerOutcomeName(result.outcome)};
    }
    std::string answer;
    if (result.first) {
        addItem(answer, namedEntity(arguments[0], *result.first));
    }
    if (result.second) {
        addItem(answer, namedEntity(arguments[2], *result.second));
    }
    if (result.added) {
        addItem(answer, newEntity(*result.added));
    }
    return answer;
}

QuestionResult askFillet(const QuestionModel& model, Arguments arguments) {
    constexpr std::string_view kForm =
        "fillet <A> x1,y1 <B> x2,y2 radius=<r> [trim=no] [units=<n>], "
        "fillet <P> x1,y1 x2,y2 radius=<r> [trim=no] [units=<n>] or "
        "fillet <P> polyline radius=<r> [trim=no] [units=<n>]";
    std::size_t count = 0;
    while (count < arguments.size() && arguments[count].find('=') == std::string_view::npos) {
        ++count;
    }
    const auto options = filletOptions(arguments.subspan(count), kForm);
    if (const auto* error = std::get_if<ArgumentError>(&options)) {
        return *error;
    }
    const auto& chosen = std::get<FilletOptions>(options);
    const Arguments names = arguments.first(count);
    if (count == 2 && names[1] == "polyline") {
        return filletWholePolyline(model, names[0], chosen);
    }
    if (count == 3) {
        return filletOfSegments(model, names, chosen);
    }
    if (count == 4) {
        return filletEntities(model, names, chosen);
    }
    return ArgumentError{"wrong arguments, expected: " + std::string{kForm}};
}

QuestionResult askTangents(const QuestionModel& model, Arguments arguments) {
    if (arguments.size() != 2) {
        return ArgumentError{"wrong arguments, expected: tangents x,y <E>"};
    }
    const auto point = pointNamed(arguments[0]);
    if (const auto* error = std::get_if<ArgumentError>(&point)) {
        return *error;
    }
    const auto entity = entityNamed(model, arguments[1]);
    if (const auto* error = std::get_if<ArgumentError>(&entity)) {
        return *error;
    }
    std::string answer;
    for (const core::Vec2& tangent :
         core::tangentPoints(std::get<core::Vec2>(point), *std::get<const core::Entity*>(entity))) {
        addItem(answer, formatPoint(tangent));
    }
    return answer.empty() ? std::string{"none"} : answer;
}

QuestionResult askCircleTtr(const QuestionModel& model, Arguments arguments) {
    constexpr std::string_view kForm = "circle-ttr <A> x1,y1 <B> x2,y2 radius=<r>";
    if (arguments.size() != 5 || !arguments[4].starts_with("radius=")) {
        return ArgumentError{"wrong arguments, expected: " + std::string{kForm}};
    }
    const auto first = entityNamed(model, arguments[0]);
    if (const auto* error = std::get_if<ArgumentError>(&first)) {
        return *error;
    }
    const auto pickFirst = pointNamed(arguments[1]);
    if (const auto* error = std::get_if<ArgumentError>(&pickFirst)) {
        return *error;
    }
    const auto second = entityNamed(model, arguments[2]);
    if (const auto* error = std::get_if<ArgumentError>(&second)) {
        return *error;
    }
    const auto pickSecond = pointNamed(arguments[3]);
    if (const auto* error = std::get_if<ArgumentError>(&pickSecond)) {
        return *error;
    }
    const auto radius = radiusArgument(arguments[4].substr(std::string_view{"radius="}.size()));
    if (const auto* error = std::get_if<ArgumentError>(&radius)) {
        return *error;
    }
    const core::TangentCircleResult result = core::circleTangentTangentRadius(
        *std::get<const core::Entity*>(first), std::get<core::Vec2>(pickFirst),
        *std::get<const core::Entity*>(second), std::get<core::Vec2>(pickSecond),
        std::get<double>(radius));
    if (result.outcome != core::CornerOutcome::Done || !result.circle) {
        return std::string{cornerOutcomeName(result.outcome)};
    }
    std::string answer;
    writeEntity(core::Entity{*result.circle}, answer);
    return answer;
}

}  // namespace tg::script::detail
