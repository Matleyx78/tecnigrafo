// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The questions about drawings read from DWG files: twin, versions, recode,
// raw and rebuild (docs/verifica/domande.md, "I DWG").

#include "dwg_questions.hpp"

#include "dxf_compare.hpp"
#include "question_table.hpp"
#include "text.hpp"
#include "tg/core/spline.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/script/report.hpp"
#include "tg/script/text_format.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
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

constexpr std::string_view kTwinForm = "twin <DWG drawing> <DXF drawing> [types=<TYPE>,<TYPE>...]";
constexpr std::string_view kVersionsForm = "versions <DWG drawing> <DWG drawing>";
constexpr std::string_view kRecodeForm = "recode <DWG drawing> [types=<TYPE>,<TYPE>...]";
constexpr std::string_view kRawForm = "raw <DWG drawing> [types=<TYPE>,<TYPE>...]";
constexpr std::string_view kRebuildForm = "rebuild <DWG drawing> [types=<TYPE>,<TYPE>...]";

ArgumentError wrongArguments(std::string_view form) {
    return ArgumentError{"wrong arguments, expected: " + std::string{form}};
}

/// `items` separated by "; ", or `empty` when there are none.
std::string joined(const std::vector<std::string>& items, std::string_view empty) {
    std::string text;
    for (const std::string& item : items) {
        text += (text.empty() ? "" : "; ") + item;
    }
    return text.empty() ? std::string{empty} : text;
}

std::string failureText(const io::Error& error) {
    return "error: " + error.message;
}

/// The drawing named `name`, which a definition of `format` must have read:
/// anything else is an error of the question file.
std::variant<const FileDrawing*, ArgumentError> drawingArgument(const QuestionModel& model,
                                                                std::string_view name,
                                                                FileFormat format) {
    const std::string quoted = "'" + std::string{name} + "'";
    const auto found = model.files.find(name);
    if (found == model.files.end()) {
        return ArgumentError{"no drawing named " + quoted + " is read above"};
    }
    if (found->second.format != format) {
        return ArgumentError{"the drawing " + quoted + " is not a " +
                             (format == FileFormat::Dwg ? "DWG" : "DXF")};
    }
    return &found->second;
}

/// The arguments of a question about DWG files.
struct DwgArguments {
    std::vector<const FileDrawing*> drawings;
    std::vector<std::string> types;  ///< empty without types=
};

/// "types=LINE,LAYER": one name at least, none empty.
std::optional<std::vector<std::string>> parseTypes(std::string_view argument) {
    constexpr std::string_view kKey = "types=";
    if (!argument.starts_with(kKey)) {
        return std::nullopt;
    }
    std::string_view rest = argument.substr(kKey.size());
    std::vector<std::string> types;
    while (true) {
        const std::size_t comma = rest.find(',');
        const std::string_view type = rest.substr(0, comma);
        if (type.empty()) {
            return std::nullopt;
        }
        types.emplace_back(type);
        if (comma == std::string_view::npos) {
            return types;
        }
        rest.remove_prefix(comma + 1);
    }
}

/// One drawing for each of `formats`, then types=, if `withTypes`.
std::variant<DwgArguments, ArgumentError> parseArguments(const QuestionModel& model,
                                                         Arguments arguments, std::string_view form,
                                                         std::span<const FileFormat> formats,
                                                         bool withTypes) {
    if (arguments.size() < formats.size() ||
        arguments.size() > formats.size() + (withTypes ? 1 : 0)) {
        return wrongArguments(form);
    }
    DwgArguments parsed;
    if (arguments.size() > formats.size()) {
        std::optional<std::vector<std::string>> types = parseTypes(arguments.back());
        if (!types) {
            return wrongArguments(form);
        }
        parsed.types = *std::move(types);
    }
    for (std::size_t i = 0; i < formats.size(); ++i) {
        const auto drawing = drawingArgument(model, arguments[i], formats[i]);
        if (const auto* error = std::get_if<ArgumentError>(&drawing)) {
            return *error;
        }
        parsed.drawings.push_back(std::get<const FileDrawing*>(drawing));
    }
    return parsed;
}

// ---------------------------------------------------------------------------
// versions

/// The length of the quoted text that `line` starts with (quoteText()).
std::size_t quotedLength(std::string_view line) {
    std::size_t end = 1;
    while (end < line.size() && line[end] != '"') {
        if (line[end] == '\\') {
            ++end;  // the escaped character, whatever it is
        }
        ++end;
    }
    return std::min(end + 1, line.size());
}

/// linesMatch() outside the quotes, the same characters inside: a quoted text
/// is a name or a text of the drawing, and its digits are not a number.
bool rowTextsMatch(std::string_view a, std::string_view b, const Tolerances& tolerances) {
    while (true) {
        const std::size_t quoteA = a.find('"');
        const std::size_t quoteB = b.find('"');
        if (!linesMatch(a.substr(0, quoteA), b.substr(0, quoteB), tolerances)) {
            return false;
        }
        if (quoteA == std::string_view::npos || quoteB == std::string_view::npos) {
            return quoteA == quoteB;
        }
        a.remove_prefix(quoteA);
        b.remove_prefix(quoteB);
        const std::string_view textA = a.substr(0, quotedLength(a));
        const std::string_view textB = b.substr(0, quotedLength(b));
        if (textA != textB) {
            return false;
        }
        a.remove_prefix(textA.size());
        b.remove_prefix(textB.size());
    }
}

/// The numbers that a row writes only when different from their default
/// (docs/verifica/rapporto.md), with that default.
constexpr std::array<std::string_view, 20> kOmittedDefaults{"width=0",
                                                            "bulge=0",
                                                            "start-width=0",
                                                            "end-width=0",
                                                            "elevation=0",
                                                            "start-z=0",
                                                            "end-z=0",
                                                            "z=0",
                                                            "alignment-z=0",
                                                            "thickness=0",
                                                            "extrusion=0,0,1",
                                                            "ltscale=1",
                                                            "start=0",
                                                            "end=360",
                                                            "knot-tolerance=1e-9",
                                                            "origin=0,0",
                                                            "line-spacing=1",
                                                            "control-tolerance=1e-10",
                                                            "text-rotation=0",
                                                            "fit-tolerance=1e-10"};

/// The name in `name=value`, or in the `NAME:value` of a dimension style.
std::string_view propertyName(std::string_view token) {
    return token.substr(0, token.find_first_of("=:"));
}

/// True when `token` is a number that the other row may have left out: it is
/// its default, within the tolerances in force.
bool isOmittedDefault(std::string_view token, const Tolerances& tolerances) {
    return std::ranges::any_of(kOmittedDefaults, [&](std::string_view omitted) {
        return propertyName(omitted) == propertyName(token) &&
               linesMatch(omitted, token, tolerances);
    });
}

/// rowTextsMatch() property by property: one that only a row writes is
/// compared with its default, so that 0 and 1e-12 are the same number also
/// where the report does not write the 0.
bool rowsMatch(std::string_view a, std::string_view b, const Tolerances& tolerances) {
    if (a == b) {
        return true;
    }
    const std::optional<std::vector<std::string_view>> tokensA = splitTokens(a);
    const std::optional<std::vector<std::string_view>> tokensB = splitTokens(b);
    if (!tokensA || !tokensB) {
        return rowTextsMatch(a, b, tolerances);
    }
    auto first = tokensA->begin();
    auto second = tokensB->begin();
    while (first != tokensA->end() || second != tokensB->end()) {
        if (first != tokensA->end() && second != tokensB->end() &&
            propertyName(*first) == propertyName(*second)) {
            if (!rowTextsMatch(*first, *second, tolerances)) {
                return false;
            }
            ++first;
            ++second;
        } else if (first != tokensA->end() && isOmittedDefault(*first, tolerances)) {
            ++first;
        } else if (second != tokensB->end() && isOmittedDefault(*second, tolerances)) {
            ++second;
        } else {
            return false;
        }
    }
    return true;
}

/// `spline` with the control points and knots of `other` where they are
/// within the band of rule N1: a spline that differs only there becomes equal
/// to the other. std::nullopt when one is farther.
std::optional<core::Spline> withinBand(const core::Spline& spline, const core::Spline& other) {
    if (spline.controlPoints.size() != other.controlPoints.size() ||
        spline.knots.size() != other.knots.size()) {
        return std::nullopt;
    }
    const double points = kSplineBand * splineMagnitude(spline);
    const double knots = spline.knots.empty() ? 0.0 : kSplineBand * std::abs(spline.knots.back());
    // The Z is a coordinate of every control point (group 30).
    const bool near = std::abs(spline.z - other.z) <= points &&
                      std::ranges::equal(spline.controlPoints, other.controlPoints,
                                         [points](const core::Vec2& a, const core::Vec2& b) {
                                             return std::abs(a.x - b.x) <= points &&
                                                    std::abs(a.y - b.y) <= points;
                                         }) &&
                      std::ranges::equal(spline.knots, other.knots, [knots](double a, double b) {
                          return std::abs(a - b) <= knots;
                      });
    if (!near) {
        return std::nullopt;
    }
    core::Spline moved = spline;
    moved.controlPoints = other.controlPoints;
    moved.knots = other.knots;
    if (moved.fitPoints.empty()) {
        moved.z = other.z;  // else it is also of the fit points, which have no band
    }
    return moved;
}

/// True when the two rows say the same: numbers within the tolerances in
/// force, the control points and knots of a spline within its band.
bool sameRow(const DrawingRow& a, const DrawingRow& b, const core::Document& document,
             const Tolerances& tolerances) {
    const auto* first =
        a.record != nullptr ? std::get_if<core::Spline>(&a.record->entity) : nullptr;
    const auto* second =
        b.record != nullptr ? std::get_if<core::Spline>(&b.record->entity) : nullptr;
    if (first == nullptr || second == nullptr) {
        return rowsMatch(a.text, b.text, tolerances);
    }
    std::optional<core::Spline> moved = withinBand(*first, *second);
    if (!moved) {
        return false;
    }
    core::EntityRecord record = *a.record;
    record.entity = *std::move(moved);
    std::string text;
    writeEntity(record, document, text);
    return rowsMatch(text, b.text, tolerances);
}

/// What a row is matched by: a record by its list and its name, an entity by
/// its handle alone, in the drawing or in whatever block.
using RowKey = std::pair<std::string_view, std::string_view>;

RowKey keyOf(const DrawingRow& row) {
    return {row.block.empty() ? row.section : std::string_view{"entities"}, row.key};
}

/// What the two documents differ in, row by row.
std::vector<std::string> versionDifferences(const core::Document& first,
                                            const core::Document& second,
                                            const Tolerances& tolerances) {
    const std::vector<DrawingRow> a = drawingRows(first);
    const std::vector<DrawingRow> b = drawingRows(second);
    // The rows of `b` by key, the first one last: a key repeated (the style
    // records of the shape files have no name) matches in table order.
    std::map<RowKey, std::vector<std::size_t>> byKey;
    for (std::size_t i = b.size(); i-- > 0;) {
        byKey[keyOf(b[i])].push_back(i);
    }
    std::vector<std::string> items;
    const auto report = [&items](std::string_view what, const DrawingRow& row) {
        items.push_back(std::string{what} + " " + std::string{row.section} + " " + row.key);
    };
    // The entities of a block that only one drawing has go with the block,
    // unless the other drawing has them elsewhere.
    const auto inLonelyBlock = [](const DrawingRow& row, const core::Document& other) {
        return !row.block.empty() &&
               std::ranges::none_of(other.blocks().definitions(),
                                    [&row](const core::BlockDefinition& block) {
                                        return quoteText(block.name) == row.block;
                                    });
    };
    std::vector<bool> used(b.size(), false);
    for (const DrawingRow& row : a) {
        const auto found = byKey.find(keyOf(row));
        if (found == byKey.end() || found->second.empty()) {
            if (!inLonelyBlock(row, second)) {
                report("only-a", row);
            }
            continue;
        }
        const std::size_t index = found->second.back();
        found->second.pop_back();
        used[index] = true;
        const DrawingRow& match = b[index];
        if (row.section != match.section || row.block != match.block ||
            !sameRow(row, match, first, tolerances)) {
            report("different", row);
        }
    }
    for (std::size_t i = 0; i < b.size(); ++i) {
        if (!used[i] && !inLonelyBlock(b[i], first)) {
            report("only-b", b[i]);
        }
    }
    return items;
}

}  // namespace

QuestionResult askTwin(const QuestionModel& model, Arguments arguments) {
    constexpr std::array kFormats{FileFormat::Dwg, FileFormat::Dxf};
    const auto parsed = parseArguments(model, arguments, kTwinForm, kFormats, true);
    if (const auto* error = std::get_if<ArgumentError>(&parsed)) {
        return *error;
    }
    const auto& [drawings, types] = std::get<DwgArguments>(parsed);
    const core::Document& document = drawings[0]->read.document;
    const io::Result<std::string> written =
        io::writeDxf(document, versionOf(document.raw().version).value_or(io::DxfVersion::R2018));
    if (!written.ok()) {
        return failureText(written.error());
    }
    const io::Result<io::GroupFile> ours = io::readGroups(written.value());
    const io::Result<io::GroupFile> twin = io::readGroups(drawings[1]->bytes);
    if (!ours.ok() || !twin.ok()) {
        return failureText(ours.ok() ? twin.error() : ours.error());
    }
    return joined(compareWithTwin({ours.value(), twin.value(), document, types, model.tolerances}),
                  "same");
}

QuestionResult askVersions(const QuestionModel& model, Arguments arguments) {
    constexpr std::array kFormats{FileFormat::Dwg, FileFormat::Dwg};
    const auto parsed = parseArguments(model, arguments, kVersionsForm, kFormats, false);
    if (const auto* error = std::get_if<ArgumentError>(&parsed)) {
        return *error;
    }
    const std::vector<const FileDrawing*>& drawings = std::get<DwgArguments>(parsed).drawings;
    return joined(versionDifferences(drawings[0]->read.document, drawings[1]->read.document,
                                     model.tolerances),
                  "same");
}

QuestionResult askRecode(const QuestionModel& model, Arguments arguments) {
    constexpr std::array kFormats{FileFormat::Dwg};
    const auto parsed = parseArguments(model, arguments, kRecodeForm, kFormats, true);
    if (const auto* error = std::get_if<ArgumentError>(&parsed)) {
        return *error;
    }
    const auto& [drawings, types] = std::get<DwgArguments>(parsed);
    const io::Result<std::vector<io::RecodeDifference>> differences =
        io::recodeDwg(drawings[0]->bytes, types);
    if (!differences.ok()) {
        return failureText(differences.error());
    }
    std::vector<std::string> items;
    items.reserve(differences.value().size());
    for (const io::RecodeDifference& difference : differences.value()) {
        items.push_back("different " + hexHandle(difference.handle) + " " + difference.dxfName +
                        " " + difference.stream + " " + std::to_string(difference.bit));
    }
    return joined(items, "same");
}

QuestionResult askRaw(const QuestionModel& model, Arguments arguments) {
    constexpr std::array kFormats{FileFormat::Dwg};
    const auto parsed = parseArguments(model, arguments, kRawForm, kFormats, true);
    if (const auto* error = std::get_if<ArgumentError>(&parsed)) {
        return *error;
    }
    const auto& [drawings, types] = std::get<DwgArguments>(parsed);
    std::vector<std::string> items;
    for (const auto& [type, count] : drawings[0]->read.report.raw) {
        if (types.empty() || std::ranges::find(types, type) != types.end()) {
            items.push_back(type + " " + std::to_string(count));
        }
    }
    return joined(items, "none");
}

QuestionResult askRebuild(const QuestionModel& model, Arguments arguments) {
    constexpr std::array kFormats{FileFormat::Dwg};
    const auto parsed = parseArguments(model, arguments, kRebuildForm, kFormats, true);
    if (const auto* error = std::get_if<ArgumentError>(&parsed)) {
        return *error;
    }
    const auto& [drawings, types] = std::get<DwgArguments>(parsed);
    const io::Result<io::RebuildReport> rebuilt = io::rebuildDwg(drawings[0]->bytes, types);
    if (!rebuilt.ok()) {
        return failureText(rebuilt.error());
    }
    const io::RebuildReport& report = rebuilt.value();
    std::vector<std::string> items;
    for (const io::RebuildDifference& difference : report.differences) {
        if (difference.dxfName.starts_with('$')) {
            items.push_back("HEADER " + difference.dxfName);
        } else {
            items.push_back(difference.dxfName + " " + hexHandle(difference.handle) + " " +
                            std::to_string(difference.code));
        }
    }
    for (const auto& [type, count] : report.missing) {
        items.push_back("missing " + type + " " + std::to_string(count));
    }
    for (const std::string& type : types) {
        if (!report.compared.contains(type) && !report.missing.contains(type)) {
            items.push_back("none " + type);
        }
    }
    return joined(items, "same");
}

}  // namespace tg::script::detail
