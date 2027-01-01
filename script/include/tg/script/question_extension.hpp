// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/document.hpp"
#include "tg/core/entity_id.hpp"

#include <any>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

/// Definitions and questions registered from outside (docs/adr/0066, point
/// 12): a module that script does not know adds its own to the .tgq files.
namespace tg::script {

/// The arguments are valid, but the catalogue's answer is not implemented yet.
struct NotYet {};

/// What an extension sees of a question file, at the line being read. The
/// documents live as long as the objects of the definitions; `definitions`
/// grows with the lines below, the drawings never change. The context itself
/// is only valid during the call.
struct ExtensionContext {
    /// The document of the definitions above the line.
    const core::Document& definitions;
    /// The drawing of a definition "D = DXF ...", CADX or DWG; nullptr if
    /// no definition above has that name.
    std::function<const core::Document*(std::string_view name)> drawing;
    /// The entity of `definitions` a definition above the line made ("V1 =
    /// INSERT ..."), and the way back; std::nullopt and "" without one. An
    /// entity defined inside a !block is not one of them.
    std::function<std::optional<core::EntityId>(std::string_view name)> entity;
    std::function<std::string(core::EntityId id)> entityName;
};

/// Wrong text or arguments: the file is malformed.
struct ExtensionError {
    std::string message;
};

/// How the answers of a question compare: as one line, or as items
/// separated by ';' in any order.
enum class AnswerOrder : std::uint8_t { Fixed, Any };

struct ExtensionQuestion {
    AnswerOrder order{AnswerOrder::Fixed};
    /// False for a question of the catalogue that the program does not
    /// answer yet: answer() is not called, as if it returned NotYet.
    bool implemented{true};
};

/// A family of definitions and questions that script does not know
/// (docs/adr/0066, point 12). Stateless: the objects belong to the file.
///
/// What script knows comes first: an extension is never asked about a
/// definition whose type, or a question whose name, script has.
class QuestionExtension {
public:
    virtual ~QuestionExtension() = default;
    /// The object of "N = <text>"; std::nullopt when the text is not one
    /// of this family. Inside a !block only entities are defined: an object
    /// or an error there is refused.
    [[nodiscard]] virtual std::optional<std::variant<std::any, ExtensionError>> define(
        std::string_view text, const ExtensionContext& context) const = 0;
    /// The question `name`, or std::nullopt.
    [[nodiscard]] virtual std::optional<ExtensionQuestion> question(
        std::string_view name) const = 0;
    /// The answer. `object` gives the object of a definition of this
    /// family by name, or nullptr. NotYet: the catalogue describes it, the
    /// program does not have it yet.
    [[nodiscard]] virtual std::variant<std::string, ExtensionError, NotYet> answer(
        std::string_view name, std::span<const std::string_view> arguments,
        const std::function<const std::any*(std::string_view)>& object,
        const ExtensionContext& context) const = 0;
};

/// Asked in this order. None is null.
using QuestionExtensions = std::vector<std::shared_ptr<const QuestionExtension>>;

}  // namespace tg::script
