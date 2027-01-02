// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/cmd/command_runner.hpp"
#include "tg/cmd/view_host.hpp"
#include "tg/core/document.hpp"
#include "tg/core/snap_points.hpp"
#include "tg/core/vec2.hpp"
#include "tg/edit/document_file.hpp"
#include "tg/edit/editor.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// The report of the control mode (docs/adr/0011, point 4;
/// docs/verifica/rapporto.md). The same text at level 1 and level 2.
namespace tg::script {

/// First line of every report: the version of its format.
inline constexpr std::string_view kReportHeader = "tecnigrafo-report 1";

/// Title of the last section, always written at the end of a script.
inline constexpr std::string_view kFinalSection = "final";

/// One open document, for the field "documents:" (docs/verifica/rapporto.md).
struct ReportDocument {
    /// The name of its file, as DocumentFile::name() ("Drawing2.cadx" when
    /// the document has no file).
    std::string_view name;
    bool active{false};
};

/// What one section of the report shows. Every field but `documents`
/// describes the active document.
struct ReportInput {
    /// "report <n>" for the n-th !report, kFinalSection at the end.
    std::string_view title;
    const edit::Editor& editor;
    const cmd::CommandRunner& runner;
    /// The file of the active document, for "drawing:".
    const edit::DocumentFile& file;
    /// The lines written in the history of the command line since the
    /// previous section (docs/verifica/rapporto.md, "messages").
    std::span<const std::string> messages;
    /// The last point the pointer was moved to, in drawing coordinates;
    /// std::nullopt before the first movement.
    std::optional<core::Vec2> pointer;
    /// Every open document, in the order they were opened, with the active
    /// one marked; "documents:" is written only with more than one. Given by
    /// whoever keeps the documents, never deduced from names or editors.
    std::span<const ReportDocument> documents;
    /// The view of the active document, for "view:", written only when given:
    /// by whoever keeps the view, when a command has changed it since the
    /// start or the last !view.
    std::optional<cmd::ViewArea> view = std::nullopt;
};

/// Writes one section of the report: the state of `editor` and `runner`
/// plus the messages written so far. Shared with level 2 (P3).
void writeState(const ReportInput& input, std::string& out);

/// The DXF name of the entity's type ("LWPOLYLINE").
[[nodiscard]] std::string_view dxfType(const core::Entity& entity);

/// Appends the entity in the format of docs/verifica/rapporto.md, on one
/// line and without its end: the type, then its properties
/// ("LWPOLYLINE closed=no vertex=0,0 vertex=10,0"). The same text is read
/// back by readEntity() (entity_reader.hpp) without losses.
void writeEntity(const core::Entity& entity, std::string& out);

/// The same line for an entity of a document, followed by the quota,
/// thickness and extrusion its extras keep as read, before the derived
/// properties (docs/verifica/rapporto.md, stage 0.5). readEntity() reads
/// them but builds an entity without extras, as a command does.
void writeEntity(const core::EntityRecord& record, std::string& out);

/// The same line followed, before the derived properties, by the
/// properties of stage 0.6 that differ from their default (layer, color,
/// linetype, ltscale, lineweight), with the names of the records of
/// `document`. A layer or linetype that `document` does not have (a file
/// read without tables) is written as the default. readEntityDefinition()
/// reads them back.
void writeEntity(const core::EntityRecord& record, const core::Document& document,
                 std::string& out);

/// The lines of the field "layers:" of the report, without indentation:
/// every layer, in table order: the quoted name, color, linetype and
/// lineweight, then the states off, frozen, locked, noplot that are on.
[[nodiscard]] std::vector<std::string> layerLines(const core::Document& document);

/// The lines of the field "linetypes:": every linetype but ByBlock, ByLayer
/// and Continuous, in table order: the quoted name, pattern and description.
[[nodiscard]] std::vector<std::string> linetypeLines(const core::Document& document);

/// The name of a snap kind in reports and answers ("Endpoint").
[[nodiscard]] std::string_view snapKindName(core::SnapKind kind);

/// The name of a snap mode in reports and questions ("endpoint") and the
/// member of core::SnapModes that enables it.
struct SnapModeName {
    std::string_view name;
    bool core::SnapModes::*member;
};

/// The modes of core::SnapModes up to stage 0.7, in the order of its
/// members: those of stage 0.8.1 have no name in reports and questions.
[[nodiscard]] std::span<const SnapModeName> snapModeNames();

}  // namespace tg::script
