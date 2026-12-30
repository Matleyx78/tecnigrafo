// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/insert_command.hpp"

#include "../text.hpp"
#include "tg/cmd/value_format.hpp"
#include "tg/core/block_table.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/tolerance.hpp"
#include "tg/edit/blocks.hpp"
#include "tg/io/block_import.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

namespace tg::cmd {
namespace {

constexpr std::string_view kNonzero = "Value must be nonzero.";
constexpr std::array<std::string_view, 2> kExtensions{".dxf", ".dwg"};

/// A path of a file rather than a block name (PT21, point 2): it ends with
/// .dxf or .dwg, in any case, or names a folder.
bool isPath(std::string_view text) {
    const bool drawing = std::ranges::any_of(kExtensions, [text](std::string_view extension) {
        return text.size() >= extension.size() &&
               detail::equalsIgnoringCase(text.substr(text.size() - extension.size()), extension);
    });
    return drawing || text.find_first_of("/\\") != std::string_view::npos;
}

/// "1 object", "3 objects".
std::string objects(int count) {
    return std::to_string(count) + (count == 1 ? " object" : " objects");
}

int total(const std::map<std::string, int>& counts) {
    int sum = 0;
    for (const auto& [type, count] : counts) {
        sum += count;
    }
    return sum;
}

/// "3DSOLID 2, REGION 1": the types in alphabetical order.
std::string typeList(const std::map<std::string, int>& counts) {
    std::string text;
    for (const auto& [type, count] : counts) {
        text += (text.empty() ? "" : ", ") + type + " " + std::to_string(count);
    }
    return text;
}

/// The question about the objects of `file` that cannot be inserted
/// (docs/tappe/0.8.3/PT28-insert-dwg.md, point 3), or "" if there are none.
std::string omissionQuestion(const std::string& file, const io::BlockImport& read) {
    if (read.leftOut.empty() && read.unknownOwner.empty()) {
        return {};
    }
    std::string text;
    if (!read.leftOut.empty()) {
        text = objects(total(read.leftOut)) + " of " + file +
               " cannot be inserted: " + typeList(read.leftOut) + ". ";
    }
    if (!read.unknownOwner.empty()) {
        const int count = total(read.unknownOwner);
        // The file is named once.
        const std::string from = text.empty() ? " of " + file : std::string{};
        text += objects(count) + from + (count == 1 ? " has" : " have") +
                " an unknown owner and may belong to the block, which may be incomplete: " +
                typeList(read.unknownOwner) + ". ";
    }
    return text + "Insert the block without them? [Yes/No] <No>:";
}

/// The block a file gives: its name without folders and extension, as
/// written, as io::importBlock() names it.
std::string fileBlockName(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const auto dot = name.find_last_of('.');
    if (dot != std::string_view::npos && dot > 0) {
        name = name.substr(0, dot);
    }
    return std::string{name};
}

/// The ratio of the units of a definition to those of the drawing, as
/// io::importBlock() computes it for a file: 1 when either is 0 (no unit) or
/// outside the table of $INSUNITS, such as 25, or when they are equal.
double unitFactor(int from, int to) {
    const auto known = [](int units) {
        return units > 0 && units <= core::Document::kMaxUnits;
    };
    if (!known(from) || !known(to) || from == to) {
        return 1.0;
    }
    return core::unitInMeters(from) / core::unitInMeters(to);
}

/// Up to 4 decimals without trailing zeros: "0", "12.5".
std::string shortNumber(double value) {
    std::string text = formatLength(value);
    if (text.find('.') != std::string::npos) {
        while (text.back() == '0') {
            text.pop_back();
        }
        if (text.back() == '.') {
            text.pop_back();
        }
    }
    return text == "-0" ? "0" : text;
}

/// The shortest text that reads back as `value`, for a DXF group.
std::string groupNumber(double value) {
    std::array<char, 32> buffer{};
    const auto [end, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    return error == std::errc{} ? std::string(buffer.data(), end) : std::string{"1"};
}

core::Vec2 rotated(const core::Vec2& vector, double angle) {
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    return {(vector.x * c) - (vector.y * s), (vector.x * s) + (vector.y * c)};
}

}  // namespace

void InsertCommand::start(CommandContext& context) {
    m_last = context.defaults.insertBlock.value_or(std::string{});
    context.editor.beginTransaction("Insert");
}

Status InsertCommand::handle(CommandContext& context, const Input& input) {
    switch (m_stage) {
        case Stage::Name:
            return handleName(context, input);
        case Stage::Confirm:
            return handleConfirm(context, input);
        case Stage::Point:
        case Stage::Base:
            return handlePoint(context, input);
        case Stage::Rotation:
            return handleRotation(context, input);
        case Stage::Attribute:
        case Stage::Verify:
            return handleAttribute(context, input);
        case Stage::ScaleX:
        case Stage::Corner:
        case Stage::XyzX:
        case Stage::XyzY:
        case Stage::XyzZ:
        case Stage::ScaleY:
            return handleScale(context, input);
    }
    return Status::Continue;
}

Status InsertCommand::handleName(CommandContext& context, const Input& input) {
    std::string text;
    if (const auto* typed = std::get_if<TextInput>(&input)) {
        text = std::string(detail::trim(typed->text));
    } else if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
        text = keyword->keyword;
    } else if (std::holds_alternative<ConfirmInput>(input)) {
        text = m_last;
    }
    if (text.empty()) {
        return Status::Continue;
    }
    if (text == "?") {
        for (const core::BlockDefinition& block :
             context.editor.document().blocks().definitions()) {
            context.message(block.name);
        }
        return Status::Continue;
    }
    const core::BlockTable& blocks = context.editor.document().blocks();
    if (const auto equal = text.find('='); equal != std::string::npos) {
        // The first '=' always separates the name from the path, as AutoCAD
        // does: a second one is an invalid file name (decision of 2026-11-13).
        const std::string name{detail::trim(std::string_view{text}.substr(0, equal))};
        const std::string path{detail::trim(std::string_view{text}.substr(equal + 1))};
        if (path.empty() || path.find('=') != std::string::npos) {
            context.message("Invalid file name.");
            return Status::Continue;
        }
        if (!core::isValidTableName(name)) {
            context.message("Invalid block name.");
            return Status::Continue;
        }
        import(context, name, path, true);
        return Status::Continue;
    }
    if (isPath(text)) {
        const std::string name = fileBlockName(text);
        if (blocks.find(name) != nullptr) {
            // The definition that is there, without reading the file.
            choose(context, name);
            return Status::Continue;
        }
        if (!core::isValidTableName(name)) {
            context.message("Invalid block name.");
            return Status::Continue;
        }
        import(context, name, text, false);
        return Status::Continue;
    }
    if (blocks.find(text) == nullptr) {
        context.message("Unknown block name: \"" + text + "\".");
        return Status::Continue;
    }
    choose(context, text);
    return Status::Continue;
}

void InsertCommand::choose(CommandContext& context, const std::string& name) {
    const core::Document& document = context.editor.document();
    const core::BlockDefinition* definition = document.blocks().find(name);
    m_block = definition->name;
    m_definitionBase = definition->base;
    m_unitFactor = unitFactor(definition->units, document.units());
    m_scaleX = m_unitFactor;
    m_scaleY = m_unitFactor;
    context.defaults.insertBlock = m_block;
    m_stage = Stage::Point;
}

void InsertCommand::import(CommandContext& context, const std::string& name,
                           const std::string& path, bool redefine) {
    if (context.files == nullptr) {
        context.message("File access is not available.");
        return;
    }
    const std::filesystem::path source{std::u8string{path.begin(), path.end()}};
    io::Result<io::BlockImport> result =
        io::importBlock(source, context.editor.document(), *context.files, name);
    if (!result.ok()) {
        context.message(result.error().message);
        return;
    }
    io::BlockImport& read = result.value();
    m_confirmation = omissionQuestion(path, read);
    m_import.block = {std::move(read.definition),
                      std::move(read.nested),
                      std::move(read.layers),
                      std::move(read.linetypes),
                      std::move(read.textStyles),
                      std::move(read.dimStyles),
                      read.nextId};
    m_import.block.definition.name = name;
    m_import.unitFactor = read.unitFactor;
    m_import.redefine = redefine;
    if (m_confirmation.empty()) {
        applyImport(context);
    } else {
        m_stage = Stage::Confirm;
    }
}

void InsertCommand::applyImport(CommandContext& context) {
    PendingImport import = std::exchange(m_import, {});
    const std::string name = import.block.definition.name;
    const bool exists = context.editor.document().blocks().find(name) != nullptr;
    if (!edit::applyImport(context.editor, std::move(import.block), import.redefine)) {
        context.message("Block \"" + name + "\" references itself.");
        m_stage = Stage::Name;
        return;
    }
    choose(context, name);
    // The factor of the file, as PT19 gives it, not that of the definition.
    m_unitFactor = import.unitFactor;
    m_scaleX = m_unitFactor;
    m_scaleY = m_unitFactor;
    if (import.redefine) {
        m_keepOnCancel = true;
        context.message("Block \"" + m_block + "\" " + (exists ? "redefined" : "defined"));
    }
}

Status InsertCommand::handleConfirm(CommandContext& context, const Input& input) {
    std::string_view answer;
    if (const auto* typed = std::get_if<TextInput>(&input)) {
        answer = detail::trim(typed->text);
    } else if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
        answer = keyword->keyword;
    } else if (!std::holds_alternative<ConfirmInput>(input)) {
        return Status::Continue;
    }
    const auto is = [answer](std::string_view word, std::string_view letter) {
        return detail::equalsIgnoringCase(answer, word) ||
               detail::equalsIgnoringCase(answer, letter);
    };
    if (answer.empty() || is("No", "N")) {
        context.editor.rollback();
        return Status::Finished;
    }
    if (!is("Yes", "Y")) {
        context.message("Invalid option keyword.");
        return Status::Continue;
    }
    applyImport(context);
    return Status::Continue;
}

Status InsertCommand::handlePoint(CommandContext& context, const Input& input) {
    const auto* point = std::get_if<PointInput>(&input);
    if (m_stage == Stage::Base) {
        if (point != nullptr) {
            m_base = point->point;
            m_stage = Stage::Point;
        } else if (std::holds_alternative<ConfirmInput>(input)) {
            m_stage = Stage::Point;
        }
        updatePreview();
        return Status::Continue;
    }
    if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
        if (keyword->keyword == "Basepoint") {
            m_stage = Stage::Base;
        } else if (keyword->keyword == "Scale") {
            m_stage = Stage::ScaleX;
        } else if (keyword->keyword == "Rotate") {
            m_stage = Stage::Rotation;
        }
        updatePreview();
        return Status::Continue;
    }
    if (point == nullptr) {
        return Status::Continue;
    }
    m_point = point->point;
    context.lastPoint = point->point;
    if (m_corner && !cornerScales(context, point->point, *m_corner)) {
        // The diagonal starts from the insertion point: another one is asked.
        m_point.reset();
        return Status::Continue;
    }
    return advance(context);
}

bool InsertCommand::cornerScales(CommandContext& context, const core::Vec2& point,
                                 const core::Vec2& corner) {
    const core::Vec2 diagonal = corner - point;
    const double x = diagonal.x * m_unitFactor;
    const double y = diagonal.y * m_unitFactor;
    if (x == 0.0 || y == 0.0 || !std::isfinite(x) || !std::isfinite(y)) {
        context.message(std::string{kNonzero});
        return false;
    }
    m_scaleX = x;
    m_scaleY = y;
    return true;
}

Status InsertCommand::handleScale(CommandContext& context, const Input& input) {
    std::optional<double> factor;
    if (const auto* value = std::get_if<ValueInput>(&input)) {
        factor = value->value;
    }
    const bool confirmed = std::holds_alternative<ConfirmInput>(input);
    const auto* point = std::get_if<PointInput>(&input);
    // Every factor, typed or proposed, times the unit factor (decision of
    // 2026-11-19); Enter at a Y or Z scale takes the X scale, already converted.
    const auto scaled = [&](double proposed) -> std::optional<double> {
        const double scale = factor.value_or(proposed) * m_unitFactor;
        if (scale == 0.0 || !std::isfinite(scale)) {
            context.message(std::string{kNonzero});
            return std::nullopt;
        }
        return scale;
    };

    if ((m_stage == Stage::ScaleX || m_stage == Stage::Corner) && point != nullptr) {
        if (!m_point) {
            // Before the insertion point: the diagonal will start from it.
            m_corner = point->point;
            m_scaleGiven = true;
            return advance(context);
        }
        if (!cornerScales(context, *m_point, point->point)) {
            return Status::Continue;
        }
        m_scaleGiven = true;
        return advance(context);
    }
    if (m_stage == Stage::Corner) {
        return Status::Continue;
    }
    if (m_stage == Stage::ScaleX) {
        if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
            m_stage = keyword->keyword == "Corner" ? Stage::Corner : Stage::XyzX;
            return Status::Continue;
        }
    }
    if (!factor && !confirmed) {
        return Status::Continue;
    }
    switch (m_stage) {
        case Stage::ScaleX:
        case Stage::XyzX: {
            const auto scale = scaled(1.0);
            if (!scale) {
                return Status::Continue;
            }
            m_scaleX = *scale;
            if (m_stage == Stage::XyzX) {
                m_stage = Stage::XyzY;
                return Status::Continue;
            }
            if (m_point) {
                m_stage = Stage::ScaleY;
                updatePreview();
                return Status::Continue;
            }
            // Scale before the point: one factor for both axes, as the
            // reference cases of RT21 ask it.
            m_scaleY = m_scaleX;
            m_scaleGiven = true;
            return advance(context);
        }
        case Stage::XyzY:
        case Stage::ScaleY: {
            if (factor) {
                const auto scale = scaled(1.0);
                if (!scale) {
                    return Status::Continue;
                }
                m_scaleY = *scale;
            } else {
                m_scaleY = m_scaleX;
            }
            if (m_stage == Stage::XyzY) {
                m_stage = Stage::XyzZ;
                return Status::Continue;
            }
            m_scaleGiven = true;
            return advance(context);
        }
        case Stage::XyzZ: {
            if (factor) {
                const auto scale = scaled(1.0);
                if (!scale) {
                    return Status::Continue;
                }
                m_scaleZ = scale;
            } else {
                m_scaleZ = m_scaleX;
            }
            m_scaleGiven = true;
            return advance(context);
        }
        default:
            return Status::Continue;
    }
}

Status InsertCommand::handleRotation(CommandContext& context, const Input& input) {
    if (const auto* value = std::get_if<ValueInput>(&input)) {
        m_rotation = value->value;
    } else if (std::holds_alternative<ConfirmInput>(input)) {
        m_rotation = 0.0;
    } else if (const auto* point = std::get_if<PointInput>(&input); point != nullptr && m_point) {
        const core::Vec2 direction = point->point - *m_point;
        if (direction.x == 0.0 && direction.y == 0.0) {
            return Status::Continue;
        }
        m_rotation = std::atan2(direction.y, direction.x);
    } else {
        return Status::Continue;
    }
    m_rotationGiven = true;
    return advance(context);
}

Status InsertCommand::advance(CommandContext& context) {
    if (!m_point) {
        m_stage = Stage::Point;
    } else if (!m_scaleGiven) {
        m_stage = Stage::ScaleX;
    } else if (!m_rotationGiven) {
        m_stage = Stage::Rotation;
    } else {
        return askAttributes(context);
    }
    updatePreview();
    return Status::Continue;
}

Status InsertCommand::finish(CommandContext& context, const core::Vec2& point) {
    core::RawGroups specific;
    if (m_scaleZ) {
        specific = {{100, "AcDbBlockReference"}, {43, groupNumber(*m_scaleZ)}};
    }
    const core::EntityId id = edit::addInsert(context.editor, insertAt(point), std::move(specific));
    if (!m_attributes.empty()) {
        const core::EntityRecord* record = context.editor.document().find(id);
        core::Insert insert = std::get<core::Insert>(record->entity);
        for (std::size_t index = 0; index < m_attributes.size(); ++index) {
            insert.attributes[index].text.value = m_attributes[index].text.value;
        }
        context.editor.replace(id, std::move(insert));
    }
    context.editor.commit();
    m_preview.clear();
    return Status::Finished;
}

Status InsertCommand::askAttributes(CommandContext& context) {
    const core::Vec2 point = m_point.value_or(core::Vec2{});
    m_attributes = core::defaultAttributes(context.editor.document(), insertAt(point));
    if (!context.defaults.attributeRequest || m_attributes.empty()) {
        return finish(context, point);
    }
    const core::BlockDefinition* block = context.editor.document().blocks().find(m_block);
    std::size_t attribute = 0;
    for (const core::EntityRecord& record : block->entities) {
        const auto* definition = std::get_if<core::AttributeDefinition>(&record.entity);
        if (definition == nullptr || definition->flags.constant || !core::supported(*definition)) {
            continue;
        }
        if (!definition->flags.preset) {
            m_questions.push_back(
                {attribute, definition->prompt.empty() ? definition->tag : definition->prompt,
                 definition->flags.verify});
        }
        ++attribute;
    }
    if (m_questions.empty()) {
        return finish(context, point);
    }
    context.message("Enter attribute values");
    m_stage = Stage::Attribute;
    m_question = 0;
    m_preview.clear();
    return Status::Continue;
}

Status InsertCommand::handleAttribute(CommandContext& context, const Input& input) {
    const AttributeQuestion& question = m_questions[m_question];
    if (const auto* text = std::get_if<TextInput>(&input)) {
        m_attributes[question.index].text.value = text->text;
    } else if (!std::holds_alternative<ConfirmInput>(input)) {
        return Status::Continue;
    }
    ++m_question;
    if (m_stage == Stage::Attribute && m_question == m_questions.size()) {
        const auto firstVerify = std::ranges::find_if(
            m_questions, [](const AttributeQuestion& item) { return item.verify; });
        if (firstVerify == m_questions.end()) {
            return finish(context, m_point.value_or(core::Vec2{}));
        }
        context.message("Verify attribute values");
        m_stage = Stage::Verify;
        m_question = static_cast<std::size_t>(firstVerify - m_questions.begin());
        return Status::Continue;
    }
    if (m_stage == Stage::Verify) {
        while (m_question < m_questions.size() && !m_questions[m_question].verify) {
            ++m_question;
        }
        if (m_question == m_questions.size()) {
            return finish(context, m_point.value_or(core::Vec2{}));
        }
    }
    return Status::Continue;
}

void InsertCommand::cancel(CommandContext& context) {
    if (context.editor.inTransaction()) {
        // With name=path the definition and the tables read stay, as AutoCAD
        // redefines a block without inserting it (decision of 2026-11-13).
        if (m_keepOnCancel) {
            context.editor.commit();
        } else {
            context.editor.rollback();
        }
    }
    m_preview.clear();
}

core::Insert InsertCommand::insertAt(const core::Vec2& point) const {
    core::Insert insert{m_block, point, m_scaleX, m_scaleY, m_rotation, {}};
    if (m_base) {
        // The chosen base point lands on `point`: the base point of the
        // definition goes where the scaled and rotated offset takes it.
        const core::Vec2 offset = m_definitionBase - *m_base;
        insert.insertion = point + rotated({offset.x * m_scaleX, offset.y * m_scaleY}, m_rotation);
    }
    return insert;
}

void InsertCommand::pointerMoved(const core::Vec2& point) {
    m_pointer = point;
    updatePreview();
}

void InsertCommand::updatePreview() {
    m_preview.clear();
    if (m_block.empty() || m_stage == Stage::Name) {
        return;
    }
    if (!m_point) {
        if (m_pointer && m_stage == Stage::Point) {
            m_preview.emplace_back(insertAt(*m_pointer));
        }
        return;
    }
    core::Insert insert = insertAt(*m_point);
    if (m_pointer) {
        const core::Vec2 diagonal = *m_pointer - *m_point;
        if ((m_stage == Stage::ScaleX || m_stage == Stage::Corner) && diagonal.x != 0.0 &&
            diagonal.y != 0.0) {
            insert.scaleX = diagonal.x * m_unitFactor;
            insert.scaleY = diagonal.y * m_unitFactor;
        } else if (m_stage == Stage::Rotation && (diagonal.x != 0.0 || diagonal.y != 0.0)) {
            insert.rotation = std::atan2(diagonal.y, diagonal.x);
        }
    }
    if (core::supported(insert)) {
        m_preview.emplace_back(std::move(insert));
    }
}

Prompt InsertCommand::prompt() const {
    switch (m_stage) {
        case Stage::Name:
            return {m_last.empty() ? "Enter block name or [?]:"
                                   : "Enter block name or [?] <" + m_last + ">:",
                    {{"?", "?"}},
                    PromptKind::Text};
        case Stage::Confirm:
            return {m_confirmation, {{"Yes", "Y"}, {"No", "N"}}, PromptKind::Text};
        case Stage::Point:
            return {"Specify insertion point or [Basepoint/Scale/Rotate]:",
                    {{"Basepoint", "B"}, {"Scale", "S"}, {"Rotate", "R"}},
                    PromptKind::Point};
        case Stage::Base: {
            const core::Vec2 base = m_base.value_or(m_definitionBase);
            return {"Specify base point <" + shortNumber(base.x) + "," + shortNumber(base.y) + ">:",
                    {},
                    PromptKind::Point};
        }
        case Stage::ScaleX:
            return {"Enter X scale factor, specify opposite corner, or [Corner/XYZ] <1>:",
                    {{"Corner", "C"}, {"XYZ", "XYZ"}},
                    PromptKind::Number};
        case Stage::Corner:
            return {"Specify opposite corner:", {}, PromptKind::Point};
        case Stage::XyzX:
            return {"Enter X scale factor <1>:", {}, PromptKind::Number};
        case Stage::XyzY:
        case Stage::ScaleY:
            return {"Enter Y scale factor <use X scale factor>:", {}, PromptKind::Number};
        case Stage::XyzZ:
            return {"Enter Z scale factor <use X scale factor>:", {}, PromptKind::Number};
        case Stage::Rotation:
            return {"Specify rotation angle <0>:", {}, PromptKind::Angle};
        case Stage::Attribute:
        case Stage::Verify: {
            const AttributeQuestion& question = m_questions[m_question];
            return {question.prompt + " <" + m_attributes[question.index].text.value + ">:",
                    {},
                    PromptKind::Text};
        }
    }
    return {};
}

std::optional<core::Vec2> InsertCommand::basePoint() const {
    const bool fromPoint =
        m_stage == Stage::ScaleX || m_stage == Stage::Corner || m_stage == Stage::Rotation;
    return fromPoint ? m_point : std::nullopt;
}

CommandDescription InsertCommand::description() {
    return {"-INSERT",
            {"INSERT", "I"},
            "Inserts a block of the drawing, or a DXF or DWG file as a block.",
            false,
            {{"block-name", "Enter block name or [?]:", ValueType::Name, {{"?", "?"}}},
             {"block-name-default",
              "Enter block name or [?] <{default}>:",
              ValueType::Name,
              {{"?", "?"}},
              true},
             // With both parts of the question, the last value of "left-out"
             // holds the second one too.
             {"left-out",
              "{default} of {default} cannot be inserted: {default}. Insert the block without "
              "them? [Yes/No] <No>:",
              ValueType::Keyword,
              {{"Yes", "Y"}, {"No", "N"}},
              true},
             {"unknown-owner",
              "{default} of {default} have an unknown owner and may belong to the block, which may "
              "be incomplete: {default}. Insert the block without them? [Yes/No] <No>:",
              ValueType::Keyword,
              {{"Yes", "Y"}, {"No", "N"}},
              true},
             {"unknown-owner-single",
              "1 object of {default} has an unknown owner and may belong to the block, which may "
              "be incomplete: {default}. Insert the block without them? [Yes/No] <No>:",
              ValueType::Keyword,
              {{"Yes", "Y"}, {"No", "N"}},
              true},
             {"insertion-point",
              "Specify insertion point or [Basepoint/Scale/Rotate]:",
              ValueType::Point,
              {{"Basepoint", "B"}, {"Scale", "S"}, {"Rotate", "R"}},
              false},
             {"base-point", "Specify base point <{default}>:", ValueType::Point, {}, true},
             {"x-scale",
              "Enter X scale factor, specify opposite corner, or [Corner/XYZ] <{default}>:",
              ValueType::Real,
              {{"Corner", "C"}, {"XYZ", "XYZ"}},
              true},
             {"opposite-corner", "Specify opposite corner:", ValueType::Point, {}, false},
             {"xyz-x-scale", "Enter X scale factor <{default}>:", ValueType::Real, {}, true},
             {"y-scale", "Enter Y scale factor <{default}>:", ValueType::Real, {}, true},
             {"z-scale", "Enter Z scale factor <{default}>:", ValueType::Real, {}, true},
             {"rotation", "Specify rotation angle <{default}>:", ValueType::Angle, {}, true},
             {"attribute-value", "{default} <{default}>:", ValueType::Text, {}, true},
             {"attribute-value-empty", "{default} <>:", ValueType::Text, {}, true}}};
}

CommandDescription AttreqCommand::description() {
    return {"ATTREQ",
            {},
            "Sets whether -INSERT asks for attribute values.",
            false,
            {{"value", "Enter new value for ATTREQ <{default}>:", ValueType::Integer, {}, true}}};
}

void AttreqCommand::start(CommandContext& context) {
    m_value = context.defaults.attributeRequest;
}

Status AttreqCommand::handle(CommandContext& context, const Input& input) {
    if (const auto* text = std::get_if<TextInput>(&input)) {
        std::string_view value = detail::trim(text->text);
        if (value.starts_with('+')) {
            value.remove_prefix(1);
        }
        int number = 0;
        const auto parsed = std::from_chars(value.data(), value.data() + value.size(), number);
        if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || number < 0 ||
            number > 1) {
            context.message("Requires an integer between 0 and 1.");
            return Status::Continue;
        }
        context.defaults.attributeRequest = number == 1;
        return Status::Finished;
    }
    return std::holds_alternative<ConfirmInput>(input) ? Status::Finished : Status::Continue;
}

Prompt AttreqCommand::prompt() const {
    return {"Enter new value for ATTREQ <" + std::string{m_value ? "1" : "0"} + ">:",
            {},
            PromptKind::Text};
}

}  // namespace tg::cmd
