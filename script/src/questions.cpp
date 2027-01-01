// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/script/questions.hpp"

#include "question_table.hpp"
#include "text.hpp"
#include "tg/core/dimension.hpp"
#include "tg/core/document.hpp"
#include "tg/core/start_handles.hpp"
#include "tg/edit/editor.hpp"
#include "tg/script/entity_reader.hpp"
#include "tg/script/number_format.hpp"
#include "tg/script/question_extension.hpp"
#include "tg/script/text_format.hpp"

#include <algorithm>
#include <any>
#include <cassert>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::script {
namespace detail {

[[nodiscard]] Answer announcedQuestionAnswer(int line, std::string expected, bool pending);

}  // namespace detail

namespace {

using detail::AnswerShape;

constexpr std::string_view kArrow = "->";
constexpr std::string_view kNone = "none";

std::string quoted(std::string_view text) {
    return "'" + std::string{text} + "'";
}

std::string join(std::span<const std::string_view> words) {
    std::string text;
    for (const std::string_view word : words) {
        if (!text.empty()) {
            text += ' ';
        }
        text += word;
    }
    return text;
}

/// A name of a definition: a letter or '_', then letters, digits and '_'.
/// "none" is not a name: answers use it for "no entity".
bool isName(std::string_view text) {
    const auto letter = [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    };
    return !text.empty() && letter(text.front()) && text != kNone &&
           std::ranges::all_of(text, [&](char c) { return letter(c) || (c >= '0' && c <= '9'); });
}

/// The items of a list answer: "none" is the empty list.
std::vector<std::string> listItems(std::string_view answer, AnswerShape shape) {
    std::vector<std::string> items;
    if (detail::trim(answer) == kNone) {
        return items;
    }
    if (shape == AnswerShape::Names) {
        for (const std::string_view word : detail::splitWords(answer)) {
            items.emplace_back(word);
        }
        return items;
    }
    while (true) {
        const std::size_t semicolon = answer.find(';');
        items.emplace_back(detail::trim(answer.substr(0, semicolon)));
        if (semicolon == std::string_view::npos) {
            return items;
        }
        answer.remove_prefix(semicolon + 1);
    }
}

/// Lists compare as multisets: every expected item matches one obtained
/// item, in any order.
bool listsMatch(std::string_view expected, std::string_view actual, AnswerShape shape,
                const Tolerances& tolerances) {
    const std::vector<std::string> wanted = listItems(expected, shape);
    const std::vector<std::string> got = listItems(actual, shape);
    if (wanted.size() != got.size()) {
        return false;
    }
    std::vector<bool> used(got.size(), false);
    for (const std::string& item : wanted) {
        bool found = false;
        for (std::size_t i = 0; i < got.size() && !found; ++i) {
            if (!used[i] && linesMatch(item, got[i], tolerances)) {
                used[i] = true;
                found = true;
            }
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

bool answerMatches(AnswerShape shape, std::string_view expected, std::string_view actual,
                   const Tolerances& tolerances) {
    if (shape == AnswerShape::Single) {
        return linesMatch(expected, actual, tolerances);
    }
    return listsMatch(expected, actual, shape, tolerances);
}

/// Whether script knows the type of the entity definition `definition`, even
/// if the rest is wrong or the type is not implemented yet: the definition is
/// then never one of an extension. Only the type is read, because the
/// properties of an extension may look like wrong ones of an entity.
bool isEntityDefinition(std::string_view definition) {
    const std::optional<std::vector<std::string_view>> tokens = detail::splitTokens(definition);
    if (!tokens || tokens->empty()) {
        return true;  // malformed for everyone
    }
    const std::string_view type = tokens->front();
    const std::variant<EntityDefinition, EntityError> read = readEntityDefinition(type);
    const auto* failure = std::get_if<EntityError>(&read);
    return failure == nullptr || failure->message != "unknown entity type " + quoted(type);
}

/// A question of script or of an extension.
struct FoundQuestion {
    AnswerShape shape{AnswerShape::Single};
    /// Who answers: one of the two, or neither for a question announced only.
    detail::QuestionFunction function{nullptr};
    const QuestionExtension* extension{nullptr};
};

/// Reads a whole .tgq file, line by line.
class QuestionFile {
public:
    /// `extensions` must outlive this object.
    QuestionFile(io::FileAccess* access, const QuestionExtensions& extensions, bool pending = false)
        : m_editor(m_document), m_access(access), m_extensions(extensions), m_pending(pending) {}

    QuestionFile(const QuestionFile&) = delete;
    QuestionFile& operator=(const QuestionFile&) = delete;
    QuestionFile(QuestionFile&&) = delete;
    QuestionFile& operator=(QuestionFile&&) = delete;
    ~QuestionFile() = default;

    /// Handles one line; std::nullopt if it is fine.
    std::optional<ParseError> read(int line, std::string_view text) {
        m_line = line;
        text = detail::trim(text);
        if (text.empty() || text.starts_with(';')) {
            return std::nullopt;
        }
        if (text.starts_with('!')) {
            return readDirective(text.substr(1));
        }
        if (text.starts_with('?')) {
            return readQuestion(text.substr(1));
        }
        if (text.find('=') != std::string_view::npos) {
            return readDefinition(text);
        }
        return error("expected a definition (A = ...), a question (? ...) or !tolerance");
    }

    [[nodiscard]] std::vector<Answer> takeAnswers() { return std::move(m_answers); }

    /// The end of the file, after line `lastLine`: std::nullopt if it is fine.
    /// A file that ends inside a block is malformed (docs/verifica/domande.md).
    [[nodiscard]] std::optional<ParseError> finish(int lastLine) const {
        if (m_block) {
            return ParseError{lastLine, "the file ends inside the block " + quoted(m_block->name) +
                                            ": close it with !endblock"};
        }
        return std::nullopt;
    }

private:
    [[nodiscard]] ParseError error(std::string message, bool notImplemented = false) const {
        return ParseError{m_line, std::move(message), notImplemented};
    }

    std::optional<ParseError> readDirective(std::string_view text) {
        const std::vector<std::string_view> words = detail::splitWords(text);
        if (!words.empty() && words.front() == "current" && !text.starts_with(' ')) {
            return readCurrent(text.substr(words.front().size()));
        }
        if (!words.empty() && words.front() == "block" && !text.starts_with(' ')) {
            return readBlock(text.substr(words.front().size()));
        }
        if (!words.empty() && words.front() == "endblock" && !text.starts_with(' ')) {
            return readEndBlock(words);
        }
        if (words.empty() || words.front() != "tolerance" || text.starts_with(' ')) {
            return error(
                "the directives of a question file are !tolerance, !current, !block and "
                "!endblock");
        }
        const std::vector<std::string_view> arguments(words.begin() + 1, words.end());
        std::variant<ToleranceDirective, std::string> tolerance = parseTolerance(arguments);
        if (auto* message = std::get_if<std::string>(&tolerance)) {
            return error(std::move(*message));
        }
        applyTolerance(std::get<ToleranceDirective>(tolerance), m_tolerances);
        return std::nullopt;
    }

    /// "!current <properties>": changes the current values of the
    /// document of the definitions (docs/verifica/domande.md).
    std::optional<ParseError> readCurrent(std::string_view text) {
        if (detail::trim(text).empty()) {
            return error(
                "!current needs at least one property: layer, color, linetype, "
                "ltscale, lineweight");
        }
        std::variant<WrittenProperties, EntityError> written = readProperties(text);
        if (auto* failure = std::get_if<EntityError>(&written)) {
            return error("!current: " + failure->message);
        }
        std::variant<core::EntityProperties, EntityError> current =
            applyProperties(std::get<WrittenProperties>(written), m_document.current(), m_document);
        if (auto* failure = std::get_if<EntityError>(&current)) {
            return error("!current: " + failure->message);
        }
        // The definitions build a model to ask questions about, not a
        // drawing to undo: the tables and the current values change on the
        // document itself, since edit::Editor has no operation for them yet
        // (package 0.6-P6).
        m_document.setCurrent(std::get<core::EntityProperties>(current));
        return std::nullopt;
    }

    /// "!block "NAME" base=x,y": opens a block definition; the entities
    /// defined until !endblock go into it (docs/verifica/domande.md, "Blocchi
    /// e geometria generata").
    std::optional<ParseError> readBlock(std::string_view text) {
        constexpr std::string_view kUsage = "expected !block \"NAME\" base=x,y";
        if (m_block) {
            return error("a !block inside the block " + quoted(m_block->name) +
                         ": close it first with !endblock");
        }
        const std::optional<std::vector<std::string_view>> tokens = detail::splitTokens(text);
        if (!tokens || tokens->size() != 2 || !(*tokens)[1].starts_with("base=")) {
            return error(std::string{kUsage});
        }
        const std::optional<std::string> name = unquoteText((*tokens)[0]);
        const std::optional<core::Vec2> base =
            parsePoint((*tokens)[1].substr(std::string_view{"base="}.size()));
        if (!name || !base) {
            return error(std::string{kUsage});
        }
        if (!core::isValidTableName(*name)) {
            return error("invalid block name " + quoted(*name) +
                         ": a table name (docs/adr/0023, point 1)");
        }
        if (m_document.blocks().find(*name) != nullptr) {
            return error("the block " + quoted(*name) + " is already defined");
        }
        m_block = core::BlockDefinition{*name};
        m_block->base = *base;
        return std::nullopt;
    }

    /// "!endblock": puts the open block in the document, through the editor.
    std::optional<ParseError> readEndBlock(std::span<const std::string_view> words) {
        if (words.size() != 1) {
            return error("!endblock takes no argument");
        }
        if (!m_block) {
            return error("!endblock without a !block");
        }
        core::BlockDefinition block = std::move(*m_block);
        m_block.reset();
        const std::string name = block.name;
        m_editor.beginTransaction("Definition");
        [[maybe_unused]] const bool put = m_editor.tables().replaceBlock(name, std::move(block));
        m_editor.commit();
        assert(put && "a new block always changes the table");
        return std::nullopt;
    }

    /// "L = LAYER name=…": a new layer, or the layer 0 changed once.
    std::optional<ParseError> readLayer(std::string_view definition) {
        std::variant<LayerDefinition, EntityError> read = readLayerDefinition(definition);
        if (auto* failure = std::get_if<EntityError>(&read)) {
            return error(std::move(failure->message));
        }
        const LayerDefinition& written = std::get<LayerDefinition>(read);
        const core::Linetype* linetype = m_document.findLinetype(written.linetype);
        if (linetype == nullptr) {
            return error("unknown linetype " + quoted(written.linetype) +
                         ": define it above with LTYPE");
        }
        core::Layer layer;
        layer.name = written.name;
        layer.color = written.color;
        layer.linetype = linetype->id;
        layer.lineweight = written.lineweight;
        layer.on = !written.off;
        layer.frozen = written.frozen;
        layer.locked = written.locked;
        layer.plot = !written.noplot;
        if (const core::Layer* existing = m_document.findLayer(written.name)) {
            // The layer 0 exists in every drawing: it is defined again once,
            // to change its values (docs/verifica/domande.md).
            if (existing->id != m_document.layerZero() || m_layerZeroDefined) {
                return error("the layer " + quoted(written.name) + " is already defined");
            }
            m_layerZeroDefined = true;
            layer.id = existing->id;
            layer.name = existing->name;  // the layer 0 is never renamed
            m_document.replaceLayer(layer);
            return std::nullopt;
        }
        m_document.addLayer(std::move(layer));
        return std::nullopt;
    }

    /// "T = LTYPE name=… pattern=…".
    std::optional<ParseError> readLinetype(std::string_view definition) {
        std::variant<core::LinetypeDefinition, EntityError> read =
            readLinetypeDefinition(definition);
        if (auto* failure = std::get_if<EntityError>(&read)) {
            return error(std::move(failure->message));
        }
        auto& written = std::get<core::LinetypeDefinition>(read);
        if (m_document.findLinetype(written.name) != nullptr) {
            return error("the linetype " + quoted(written.name) + " is already defined");
        }
        core::Linetype linetype;
        linetype.name = std::move(written.name);
        linetype.description = std::move(written.description);
        linetype.pattern = std::move(written.pattern);
        m_document.addLinetype(std::move(linetype));
        return std::nullopt;
    }

    std::optional<ParseError> readDefinition(std::string_view text) {
        const std::size_t equals = text.find('=');
        const std::string_view name = detail::trim(text.substr(0, equals));
        if (!isName(name)) {
            return error("invalid name " + quoted(name) +
                         ": a letter or _, then letters, digits and _; not 'none'");
        }
        if (std::ranges::find(m_names, name) != m_names.end() || m_files.contains(name) ||
            m_imports.contains(name) || m_objects.contains(name) ||
            std::ranges::find(m_tableNames, name) != m_tableNames.end() ||
            std::ranges::find(m_blockNames, name) != m_blockNames.end()) {
            return error("the name " + quoted(name) + " is already defined");
        }
        const std::string_view definition = detail::trim(text.substr(equals + 1));
        const std::vector<std::string_view> words = detail::splitWords(definition);
        const bool table = !words.empty() && (words.front() == "LAYER" || words.front() == "LTYPE");
        const bool drawing =
            !words.empty() && (words.front() == "DXF" || words.front() == "CADX" ||
                               words.front() == "DWG" || words.front() == "BLOCK-IMPORT");
        if (m_block && (table || drawing)) {
            return error("only entities are defined inside the block " + quoted(m_block->name));
        }
        if (table) {
            std::optional<ParseError> failure =
                words.front() == "LAYER" ? readLayer(definition) : readLinetype(definition);
            if (!failure) {
                m_tableNames.emplace_back(name);
            }
            return failure;
        }
        // The import sees the document of the definitions as it is before
        // this line, and does not change it (docs/verifica/domande.md).
        if (auto imported = detail::readImportDefinition(definition, m_access, m_document)) {
            if (auto* failure = std::get_if<detail::FileDefinitionError>(&*imported)) {
                return error(std::move(failure->message), failure->notImplemented);
            }
            m_imports.emplace(name, std::get<detail::ImportedBlock>(std::move(*imported)));
            return std::nullopt;
        }
        if (auto file = detail::readFileDefinition(definition, m_access)) {
            if (auto* failure = std::get_if<detail::FileDefinitionError>(&*file)) {
                return error(std::move(failure->message), failure->notImplemented);
            }
            m_files.emplace(name, std::get<detail::FileDrawing>(std::move(*file)));
            return std::nullopt;
        }
        if (!m_extensions.empty() && !isEntityDefinition(definition)) {
            const ExtensionContext context = extensionContext();
            for (const auto& extension : m_extensions) {
                auto made = extension->define(definition, context);
                if (!made) {
                    continue;
                }
                if (m_block) {
                    return error("only entities are defined inside the block " +
                                 quoted(m_block->name));
                }
                if (auto* failure = std::get_if<ExtensionError>(&*made)) {
                    return error(std::move(failure->message));
                }
                m_objects.emplace(
                    name, ExtensionObject{extension.get(), std::get<std::any>(std::move(*made))});
                return std::nullopt;
            }
        }
        std::variant<EntityDefinition, EntityError> read = readEntityDefinition(definition);
        if (auto* failure = std::get_if<EntityError>(&read)) {
            return error(std::move(failure->message), failure->notImplemented);
        }
        auto& entity = std::get<EntityDefinition>(read);
        // A layer or linetype not defined above is an error of the file.
        std::variant<core::EntityProperties, EntityError> properties =
            resolveProperties(entity.properties, m_document);
        if (auto* failure = std::get_if<EntityError>(&properties)) {
            return error(std::move(failure->message));
        }
        if (const auto* insert = std::get_if<core::Insert>(&entity.entity);
            insert != nullptr && m_document.blocks().find(insert->block) == nullptr) {
            return error("unknown block " + quoted(insert->block) +
                         ": define it above with !block");
        }
        if (auto* dimension = std::get_if<core::Dimension>(&entity.entity)) {
            // Regenerated with the document of the definitions, as a command
            // makes it (docs/tappe/0.8/PT23, point 9).
            std::optional<core::Dimension> made =
                core::regenerated(m_document, std::move(*dimension));
            if (!made) {
                return error(std::string{core::kDimensionNotRegenerable});
            }
            entity.entity = std::move(*made);
        }
        if (m_block) {
            // An entity of a block has a handle of the drawing's space, in
            // the order of the file, and no question asks about it by name.
            const core::EntityId id{m_document.nextId()};
            m_document.reserveHandle(id);
            m_block->entities.push_back(
                core::EntityRecord{id,
                                   std::move(entity.entity),
                                   {},
                                   m_block->entities.size() + 1,
                                   std::get<core::EntityProperties>(properties)});
            m_blockNames.emplace_back(name);
            return std::nullopt;
        }
        // The entities form a document numbered in the order they appear
        // (docs/adr/0011, point 3). Like every change of a document, they
        // go through the editor (docs/adr/0005).
        m_editor.beginTransaction("Definition");
        const core::EntityId id = m_editor.add(std::move(entity.entity));
        m_editor.commit();
        // The properties are those written, not the current values the
        // editor gives a new entity; see readCurrent() for why they are set
        // on the document.
        m_document.setProperties(id, std::get<core::EntityProperties>(properties));
        m_names.emplace_back(name);
        m_ids.push_back(id);
        return std::nullopt;
    }

    /// What the extensions see at the line being read.
    [[nodiscard]] ExtensionContext extensionContext() const {
        return ExtensionContext{m_document,
                                [this](std::string_view name) -> const core::Document* {
                                    const auto found = m_files.find(name);
                                    return found == m_files.end() ? nullptr
                                                                  : &found->second.read.document;
                                },
                                [this](std::string_view name) -> std::optional<core::EntityId> {
                                    const auto found = std::ranges::find(m_names, name);
                                    if (found == m_names.end()) {
                                        return std::nullopt;
                                    }
                                    return m_ids[static_cast<std::size_t>(found - m_names.begin())];
                                },
                                [this](core::EntityId id) -> std::string {
                                    const auto found = std::ranges::find(m_ids, id);
                                    if (found == m_ids.end()) {
                                        return {};
                                    }
                                    return m_names[static_cast<std::size_t>(found - m_ids.begin())];
                                }};
    }

    /// The question `name`: of script, or of the first extension that has it.
    [[nodiscard]] std::optional<FoundQuestion> findQuestion(std::string_view name) const {
        if (const detail::QuestionRow* row = detail::findQuestion(name)) {
            return FoundQuestion{row->shape, row->function, nullptr};
        }
        for (const auto& extension : m_extensions) {
            if (const std::optional<ExtensionQuestion> question = extension->question(name)) {
                return FoundQuestion{
                    question->order == AnswerOrder::Any ? AnswerShape::Items : AnswerShape::Single,
                    nullptr, question->implemented ? extension.get() : nullptr};
            }
        }
        return std::nullopt;
    }

    /// The answer of `extension`, in the form of those of script.
    [[nodiscard]] detail::QuestionResult askExtension(
        const QuestionExtension& extension, std::string_view name,
        std::span<const std::string_view> arguments) const {
        const auto object = [this, &extension](std::string_view wanted) -> const std::any* {
            const auto found = m_objects.find(wanted);
            return found == m_objects.end() || found->second.extension != &extension
                       ? nullptr
                       : &found->second.value;
        };
        auto answered = extension.answer(name, arguments, object, extensionContext());
        if (auto* failure = std::get_if<ExtensionError>(&answered)) {
            return detail::ArgumentError{std::move(failure->message)};
        }
        if (auto* text = std::get_if<std::string>(&answered)) {
            return std::move(*text);
        }
        return NotYet{};
    }

    /// Keeps the answer of the question `name`, whoever gave it; an error if
    /// its arguments are wrong.
    std::optional<ParseError> record(std::string_view name, AnswerShape shape, Answer answer,
                                     detail::QuestionResult result) {
        if (std::holds_alternative<NotYet>(result)) {
            m_answers.push_back(
                detail::announcedQuestionAnswer(m_line, std::move(answer.expected), m_pending));
            return std::nullopt;
        }
        if (auto* failure = std::get_if<detail::ArgumentError>(&result)) {
            if (!m_pending || !failure->notImplemented) {
                return error(std::string{name} + ": " + failure->message, failure->notImplemented);
            }
            answer.skipped = true;
            answer.actual = "error: " + failure->message;
            m_answers.push_back(std::move(answer));
            return std::nullopt;
        }
        answer.actual = std::get<std::string>(std::move(result));
        answer.matches = answerMatches(shape, answer.expected, answer.actual, m_tolerances);
        m_answers.push_back(std::move(answer));
        return std::nullopt;
    }

    std::optional<ParseError> readQuestion(std::string_view text) {
        const std::optional<std::vector<std::string_view>> tokens = detail::splitTokens(text);
        if (!tokens) {
            return error("a quoted text is not closed");
        }
        const auto arrow = std::ranges::find(*tokens, kArrow);
        if (tokens->empty() || arrow == tokens->begin()) {
            return error("a question starts with its name: ? <question> ... -> <answer>");
        }
        if (arrow == tokens->end() || arrow + 1 == tokens->end()) {
            return error("a question ends with -> and the expected answer");
        }
        const std::string_view name = tokens->front();
        const std::optional<FoundQuestion> question = findQuestion(name);
        if (!question) {
            return error("unknown question " + quoted(name));
        }
        Answer answer{m_line, join(std::span{arrow + 1, tokens->end()}), {}, false};
        const std::vector<std::string_view> arguments(tokens->begin() + 1, arrow);
        if (question->extension != nullptr) {
            return record(name, question->shape, std::move(answer),
                          askExtension(*question->extension, name, arguments));
        }
        if (question->function == nullptr) {
            return record(name, question->shape, std::move(answer), NotYet{});
        }
        // "D:2F" names an entity of a drawing read from a file. A question
        // about it asks about a copy of that entity alone: the questions
        // that take a name are questions about one object.
        // An empty document, without the tables of a new drawing, whose
        // entities are numbered from the first handle of a new drawing, as
        // those of the definitions; QuestionModel finds them by name.
        core::Document fileDocument;
        fileDocument.setNextId(core::start_handles::kFirstEntity);
        edit::Editor fileEditor(fileDocument);
        std::vector<std::string> fileNames;
        std::vector<core::EntityId> fileIds;
        for (const std::string_view argument : arguments) {
            auto entity = detail::fileEntity(m_files, argument);
            if (!entity) {
                continue;
            }
            if (auto* message = std::get_if<std::string>(&*entity)) {
                return error(std::string{name} + ": " + *message);
            }
            if (const auto* unhandled = std::get_if<detail::UnhandledFileEntity>(&*entity)) {
                // Not passed rather than invalid: a later package may handle
                // the type (docs/verifica/casi.md, exit codes).
                answer.skipped = m_pending;
                answer.actual = "error: " + std::string{argument} + " is an unhandled " +
                                unhandled->type + " entity";
                m_answers.push_back(std::move(answer));
                return std::nullopt;
            }
            fileEditor.beginTransaction("Definition");
            fileIds.push_back(fileEditor.add(*std::get<const core::Entity*>(*entity)));
            fileEditor.commit();
            fileNames.emplace_back(argument);
        }
        const bool aboutFiles = !fileNames.empty();
        const detail::QuestionModel model{aboutFiles ? fileDocument : m_document,
                                          aboutFiles ? fileNames : m_names,
                                          aboutFiles ? fileIds : m_ids,
                                          m_files,
                                          m_tolerances,
                                          m_access,
                                          m_imports};
        return record(name, question->shape, std::move(answer),
                      question->function(model, arguments));
    }

    /// What a definition of an extension made.
    struct ExtensionObject {
        const QuestionExtension* extension{nullptr};  ///< whose definition it is
        std::any value;
    };

    core::Document m_document{core::Document::newDrawing()};
    edit::Editor m_editor;
    io::FileAccess* m_access;
    const QuestionExtensions& m_extensions;
    detail::FileDrawings m_files;                  ///< drawings read from files, by name
    detail::ImportedBlocks m_imports;              ///< imports of BLOCK-IMPORT, by name
    std::vector<std::string> m_names;              ///< m_names[n] names entity m_ids[n]
    std::vector<core::EntityId> m_ids;             ///< the defined entities, in order
    std::vector<std::string> m_tableNames;         ///< names of the LAYER and LTYPE definitions
    std::vector<std::string> m_blockNames;         ///< names of the entities of the blocks
    std::optional<core::BlockDefinition> m_block;  ///< the block between !block and !endblock
    bool m_layerZeroDefined{false};                ///< the layer 0 is defined again at most once
    Tolerances m_tolerances;                       ///< as changed by the lines read so far
    /// The objects of the extensions, by name; destroyed before the documents
    /// above, which they may point to.
    std::map<std::string, ExtensionObject, std::less<>> m_objects;
    std::vector<Answer> m_answers;
    int m_line{0};
    bool m_pending{false};
};

}  // namespace

std::variant<std::vector<Answer>, ParseError> answerQuestions(
    std::string_view text, io::FileAccess* files, const QuestionExtensions& extensions) {
    QuestionFile file{files, extensions};
    const std::vector<std::string_view> lines = splitLines(text);
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (std::optional<ParseError> failure = file.read(static_cast<int>(i) + 1, lines[i])) {
            return std::move(*failure);
        }
    }
    if (std::optional<ParseError> failure = file.finish(static_cast<int>(lines.size()))) {
        return std::move(*failure);
    }
    return file.takeAnswers();
}

std::variant<QuestionPrefix, ParseError> answerQuestionsUntilFrontier(
    std::string_view text, io::FileAccess* files, const QuestionExtensions& extensions) {
    QuestionFile file{files, extensions, true};
    const std::vector<std::string_view> lines = splitLines(text);
    std::optional<Frontier> frontier;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const int line = static_cast<int>(i) + 1;
        if (const std::optional<int> issue = changesWith(lines[i])) {
            frontier = Frontier{line, "changes with #" + std::to_string(*issue)};
            break;
        }
        if (std::optional<ParseError> failure = file.read(line, lines[i])) {
            if (!failure->notImplemented) {
                return std::move(*failure);
            }
            frontier = Frontier{line, std::move(failure->message)};
            break;
        }
    }
    if (!frontier) {
        if (std::optional<ParseError> failure = file.finish(static_cast<int>(lines.size()))) {
            return std::move(*failure);
        }
    }
    return QuestionPrefix{file.takeAnswers(), std::move(frontier)};
}

std::variant<std::vector<Difference>, ParseError> checkQuestions(std::string_view text) {
    std::variant<std::vector<Answer>, ParseError> answers = answerQuestions(text);
    if (auto* failure = std::get_if<ParseError>(&answers)) {
        return std::move(*failure);
    }
    std::vector<Difference> differences;
    for (Answer& answer : std::get<std::vector<Answer>>(answers)) {
        if (!answer.matches) {
            differences.push_back(
                {answer.line, std::move(answer.expected), std::move(answer.actual)});
        }
    }
    return differences;
}

std::string withActualAnswers(std::string_view text, const std::vector<Answer>& answers) {
    const std::vector<std::string_view> lines = splitLines(text);
    std::string out;
    auto answer = answers.begin();
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const int line = static_cast<int>(i) + 1;
        std::string_view content = lines[i];
        if (answer != answers.end() && answer->line == line) {
            // The arrow of a question is its first "->" outside quotes.
            const std::optional<std::vector<std::string_view>> tokens =
                detail::splitTokens(content);
            const auto arrow = tokens ? std::ranges::find(*tokens, kArrow)
                                      : std::vector<std::string_view>::const_iterator{};
            if (tokens && arrow != tokens->end()) {
                const auto offset = static_cast<std::size_t>(arrow->data() - content.data());
                content = content.substr(0, offset + kArrow.size());
            }
            out += content;
            out += ' ';
            out += answer->actual;
            ++answer;
        } else {
            out += content;
        }
        out += '\n';
    }
    return out;
}

}  // namespace tg::script
