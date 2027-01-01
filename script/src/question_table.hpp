// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/document.hpp"
#include "tg/core/entity_id.hpp"
#include "tg/io/file_access.hpp"
#include "tg/io/io.hpp"
#include "tg/script/compare.hpp"
#include "tg/script/question_extension.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace tg::io {
// Declared, not included: tg/io/block_import.hpp brings <filesystem>, whose
// std::quoted argument-dependent lookup would find beside the quoted() of
// the files that include this table.
struct BlockImport;
}  // namespace tg::io

// The catalogue of questions (docs/verifica/domande.md). Not installed, not
// public: questions.cpp reads the file, this table answers.
namespace tg::script::detail {

/// The format of a drawing file, which says who reads it: io::readDxf,
/// io::readCadx or io::readDwg.
enum class FileFormat : std::uint8_t { Dxf, Cadx, Dwg };

/// A drawing read by a definition "D = DXF ...", "C = CADX ..." or
/// "W = DWG ..." (docs/verifica/domande.md, "File").
struct FileDrawing {
    FileFormat format{FileFormat::Dxf};
    std::string bytes;  ///< the file as read
    io::ReadResult read;
};

/// The drawings read by the definitions so far, by name.
using FileDrawings = std::map<std::string, FileDrawing, std::less<>>;

/// What a definition "I = BLOCK-IMPORT ..." keeps (docs/verifica/domande.md,
/// "Importazione di un file come blocco"): the result of io::importBlock,
/// or its error, which the questions can ask about.
struct ImportedBlock {
    /// What io::importBlock returned, or nullptr if it failed with `error`.
    std::shared_ptr<const io::BlockImport> result;
    io::Error error;
    /// The target passed to io::importBlock with the layers and linetypes
    /// that enter: it gives the names of the records the entities use.
    core::Document names;
};

/// The imports of the definitions so far, by name.
using ImportedBlocks = std::map<std::string, ImportedBlock, std::less<>>;

/// The drawing the questions of a file ask about: the entities defined so
/// far, with the names the file gave them, and the drawings read from
/// files. Entity ids[n] is named names[n]: the identifiers grow in the order
/// of the definitions, but the layers and linetypes defined between them
/// take handles too (docs/adr/0023, point 1).
struct QuestionModel {
    const core::Document& document;
    const std::vector<std::string>& names;
    const std::vector<core::EntityId>& ids;  ///< as many as names
    const FileDrawings& files;
    /// The tolerances in force at the question (roundtrip compares with them).
    const Tolerances& tolerances;
    /// Where the definitions and questions about files read them; nullptr
    /// if they cannot (answerQuestions() without files).
    io::FileAccess* access;
    /// The imports of the definitions "BLOCK-IMPORT" above.
    const ImportedBlocks& imports;

    /// The entity named `name`, or std::nullopt.
    [[nodiscard]] std::optional<core::EntityId> find(std::string_view name) const;

    /// The name the file gave entity `id`.
    [[nodiscard]] std::string_view nameOf(core::EntityId id) const;
};

/// A question whose arguments are wrong: the file is malformed.
struct ArgumentError {
    std::string message;
    /// True if the catalogue (docs/verifica/domande.md) describes what the
    /// argument asks for but the program does not have it yet (a snap mode,
    /// a named argument): the case fails like any case not passed instead
    /// of being invalid.
    bool notImplemented{false};
};

/// An answer in the form of docs/verifica/domande.md, invalid arguments,
/// or a valid question awaiting implementation (NotYet, shared with the
/// extensions: question_extension.hpp).
using QuestionResult = std::variant<std::string, ArgumentError, NotYet>;

using QuestionFunction = QuestionResult (*)(const QuestionModel& model,
                                            std::span<const std::string_view> arguments);

/// How an answer is compared with the expected one.
enum class AnswerShape : std::uint8_t {
    Single,  ///< one value: numbers within the tolerances, the rest equal
    Names,   ///< names separated by blanks, or "none", in any order
    Snaps,   ///< "Kind x,y" items separated by ';', or "none", in any order
    Items,   ///< any items separated by ';', or "none", in any order
};

struct QuestionRow {
    std::string_view name;
    AnswerShape shape{AnswerShape::Single};
    /// nullptr for a question of the catalogue that the program does not
    /// answer yet: it gets "error: question not implemented yet".
    QuestionFunction function{nullptr};
};

/// The row of question `name`, or nullptr if the catalogue has none.
[[nodiscard]] const QuestionRow* findQuestion(std::string_view name);

/// Why a definition of a drawing read from a file failed.
struct FileDefinitionError {
    std::string message;
    bool notImplemented{false};  ///< io does not read this format yet
};

/// Reads the drawing of a definition "DXF source=<name>" or "DXF
/// file=<name>", or the same with CADX or DWG (the text after "D =").
/// std::nullopt if `text` is not one, so that it is read as an entity.
/// Defined in file_questions.cpp.
[[nodiscard]] std::optional<std::variant<FileDrawing, FileDefinitionError>> readFileDefinition(
    std::string_view text, io::FileAccess* access);

/// Reads a definition "BLOCK-IMPORT source=<name> [target-units=N]" or
/// "BLOCK-IMPORT file=<name> [target-units=N]" (the text after "I ="):
/// io::importBlock of the file into a copy of `target`, whose INSUNITS is N
/// if given. std::nullopt if `text` is not one. A file that cannot be read
/// (missing, invalid name) is an error of the definition, as for "DXF";
/// any other error of io::importBlock is kept in the ImportedBlock.
/// Defined in file_questions.cpp.
[[nodiscard]] std::optional<std::variant<ImportedBlock, FileDefinitionError>> readImportDefinition(
    std::string_view text, io::FileAccess* access, const core::Document& target);

/// An entity of a drawing read from a file that io keeps unhandled: a
/// question about it is not passed, not invalid (docs/verifica/casi.md),
/// because a later package may handle its type.
struct UnhandledFileEntity {
    std::string type;  ///< the DXF type, "LINE"
};

/// The handled entity named "<drawing>:<handle>" ("D:2F"): std::nullopt if
/// `name` does not start with the name of a drawing of `files` and ':',
/// UnhandledFileEntity if the entity with that handle is unhandled, an error
/// message if the drawing has no entity with that handle.
/// Defined in file_questions.cpp.
[[nodiscard]] std::optional<std::variant<const core::Entity*, UnhandledFileEntity, std::string>>
fileEntity(const FileDrawings& files, std::string_view name);

/// The DXF version of $ACADVER `acadver` ("AC1032"), or std::nullopt if
/// io::writeDxf does not write it. Defined in file_questions.cpp.
[[nodiscard]] std::optional<io::DxfVersion> versionOf(std::string_view acadver);

}  // namespace tg::script::detail
