// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/document.hpp"

#include <string>
#include <string_view>
#include <vector>

// What the questions about DWG files ask of the report
// (docs/verifica/domande.md, "I DWG"; docs/tappe/0.8.3/PT4-domande-dwg.md,
// point 5). Not installed, not public.
namespace tg::script::detail {

/// One line of the lists that the report writes for a drawing, as the
/// question `versions` matches it.
struct DrawingRow {
    std::string_view section;  ///< the title of the list without ':' ("text styles")
    std::string block;         ///< the quoted name of the block an entity is in, or ""
    std::string key;           ///< the quoted name of a record, the handle of an entity
    /// The line, without the identifier of an entity. Every text of the
    /// drawing is between quotes, also the dimension variables that are texts,
    /// which the report writes without them; a dimension style has all its
    /// variables, not only those that differ from ISO-25.
    std::string text;
    /// The record of a handled entity, valid as long as the document is, or
    /// nullptr (a table record, an ATTRIB, an unhandled entity).
    const core::EntityRecord* record{nullptr};
};

/// The lines of "layers:", "linetypes:", "text styles:", "dimension styles:",
/// "blocks:" and "entities:" of any document, even those that a report leaves
/// out because they are the ones of a new session; and the unhandled entities,
/// in the drawing and in the blocks, as "unhandled <TYPE>". Defined in
/// report.cpp, which writes the lines.
[[nodiscard]] std::vector<DrawingRow> drawingRows(const core::Document& document);

}  // namespace tg::script::detail
