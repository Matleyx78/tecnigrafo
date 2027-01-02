// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/file_commands.hpp"

#include "../text.hpp"
#include "tg/cmd/document_host.hpp"
#include "tg/cmd/drawing_session.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/file_access.hpp"
#include "tg/io/io.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace tg::cmd {
namespace {

std::string_view extension(std::string_view name) {
    const std::size_t dot = name.find_last_of('.');
    const std::size_t slash = name.find_last_of("/\\");
    if (dot == std::string_view::npos || (slash != std::string_view::npos && dot < slash)) {
        return {};
    }
    return name.substr(dot);
}

/// True for the name of a public source (ADR 0021, point 4).
bool isSource(std::string_view name) {
    return name.starts_with("@sources/");
}

/// The DXF version the drawing was read in, which every save keeps; 2018 for a
/// new one (docs/adr/0017, point 2).
io::DxfVersion originalVersion(const core::Document& document) {
    const std::string& version = document.raw().version;
    if (version == "AC1015") {
        return io::DxfVersion::R2000;
    }
    if (version == "AC1018") {
        return io::DxfVersion::R2004;
    }
    if (version == "AC1021") {
        return io::DxfVersion::R2007;
    }
    if (version == "AC1024") {
        return io::DxfVersion::R2010;
    }
    if (version == "AC1027") {
        return io::DxfVersion::R2013;
    }
    return io::DxfVersion::R2018;
}

/// "Drawing<N>.cadx" with the first N from 1 that no open document without a
/// file is called (docs/tappe/0.7.5/P28b, point 2).
std::string untitledName(const std::vector<std::string>& taken) {
    for (int number = 1;; ++number) {
        std::string name = "Drawing" + std::to_string(number) + ".cadx";
        if (std::ranges::find(taken, name) == taken.end()) {
            return name;
        }
    }
}

/// The formats OPEN reads.
enum class OpenFormat : std::uint8_t { Cadx, Dxf, Dwg };

/// The format the extension of `name` tells, or nullopt when OPEN does not
/// read it. A public source identifier deliberately has no extension (ADR
/// 0021, point 4): it is a DXF here, and readDrawing() looks at its bytes.
std::optional<OpenFormat> openFormat(std::string_view name) {
    const std::string_view type = extension(name);
    if (isSource(name) || detail::equalsIgnoringCase(type, ".dxf")) {
        return OpenFormat::Dxf;
    }
    if (detail::equalsIgnoringCase(type, ".dwg")) {
        return OpenFormat::Dwg;
    }
    if (detail::equalsIgnoringCase(type, ".cadx")) {
        return OpenFormat::Cadx;
    }
    return std::nullopt;
}

io::Result<io::ReadResult> readDrawing(std::string_view name, OpenFormat format,
                                       std::string_view bytes) {
    if (format == OpenFormat::Cadx) {
        return io::readCadx(bytes);
    }
    if (format == OpenFormat::Dwg || (isSource(name) && io::looksLikeDwg(bytes))) {
        return io::readDwg(bytes);
    }
    return io::readDxf(bytes);
}

/// One line for the counts of a report, "3 entities not supported: HATCH 2,
/// INSERT 1", with `one` or `many` after the total; "" for no counts.
std::string countsLine(const std::map<std::string, int>& counts, std::string_view one,
                       std::string_view many) {
    int total = 0;
    std::string types;
    for (const auto& [type, count] : counts) {
        total += count;
        if (!types.empty()) {
            types += ", ";
        }
        types += type + " " + std::to_string(count);
    }
    if (total == 0) {
        return {};
    }
    return std::to_string(total) + " " + std::string{total == 1 ? one : many} + ": " + types;
}

/// The message of countsLine(), if there is one.
void reportCounts(CommandContext& context, const std::map<std::string, int>& counts,
                  std::string_view one, std::string_view many) {
    if (const std::string line = countsLine(counts, one, many); !line.empty()) {
        context.message(line);
    }
}

}  // namespace

std::optional<std::string> saveRefusal(const core::Document& document, std::string_view name) {
    if (!document.raw().dwg || !detail::equalsIgnoringCase(extension(name), ".dwg")) {
        return std::nullopt;
    }
    return "Cannot save " + std::string{name} +
           ": saving a drawing read from a DWG file is not available yet.";
}

std::vector<std::string> lossMessages(const io::SaveLosses& losses) {
    std::vector<std::string> messages;
    const std::string omitted = countsLine(losses.omitted, "object cannot be saved in this format",
                                           "objects cannot be saved in this format");
    if (!omitted.empty()) {
        messages.push_back(omitted + ".");
    }
    const std::vector<std::string>& styles = losses.basicTableStyles;
    if (!styles.empty()) {
        std::string message =
            std::to_string(styles.size()) +
            (styles.size() == 1 ? " table style will be saved in its basic form: "
                                : " table styles will be saved in their basic form: ") +
            styles.front();
        for (std::size_t i = 1; i < styles.size(); ++i) {
            message += ", " + styles[i];
        }
        messages.push_back(message + ".");
    }
    return messages;
}

void SaveCommand::start(CommandContext& context) {
    m_defaultName = context.file.name();
    m_stage = Stage::Name;
    if (context.files == nullptr) {
        context.message("File access is not available.");
        m_stage = Stage::Done;
    } else if (m_mode == Mode::Qsave && context.file.hasFile()) {
        chooseName(context, m_defaultName);
    }
}

Status SaveCommand::handle(CommandContext& context, const Input& input) {
    const bool confirm = std::holds_alternative<ConfirmInput>(input);
    if (m_stage == Stage::Replace) {
        if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
            if (keyword->keyword == "Yes") {
                return checkLosses(context);
            }
            if (keyword->keyword == "No") {
                m_stage = Stage::Name;
            }
        } else if (confirm) {
            m_stage = Stage::Name;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Losses) {
        const auto* keyword = std::get_if<KeywordInput>(&input);
        if (keyword != nullptr && keyword->keyword == "Save") {
            return save(context);
        }
        if (confirm || (keyword != nullptr && keyword->keyword == "Cancel")) {
            context.message("*Cancel*");
            m_stage = Stage::Done;
            return Status::Finished;
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Done) {
        return Status::Finished;
    }
    if (const auto* text = std::get_if<TextInput>(&input)) {
        return chooseName(context, text->text);
    }
    return confirm ? chooseName(context, m_defaultName) : Status::Continue;
}

Status SaveCommand::chooseName(CommandContext& context, std::string name) {
    m_name = std::move(name);
    if (extension(m_name).empty()) {
        m_name += ".cadx";
    }
    if (const auto refusal = saveRefusal(context.editor.document(), m_name)) {
        context.message(*refusal);
        m_stage = Stage::Done;
        return Status::Finished;
    }
    m_dxf = detail::equalsIgnoringCase(extension(m_name), ".dxf");
    if (!m_dxf && !detail::equalsIgnoringCase(extension(m_name), ".cadx")) {
        return fail(context, "only .cadx and .dxf files are supported.");
    }
    // A file is open in one document only (decision B3 of docs/DECISIONI.md,
    // 2026-11-07): the name is compared as findOpen() does, as written.
    if (context.host != nullptr) {
        const DrawingSession* open = context.host->findOpen(m_name);
        if (open != nullptr && &open->file() != &context.file) {
            return fail(context, "it is open in another document.");
        }
    }
    const bool quickCurrent =
        m_mode == Mode::Qsave && context.file.hasFile() && m_name == context.file.name();
    if (!quickCurrent && context.files->exists(m_name)) {
        m_stage = Stage::Replace;
        return Status::Continue;
    }
    return checkLosses(context);
}

Status SaveCommand::checkLosses(CommandContext& context) {
    const io::Result<io::SaveLosses> losses = io::saveLosses(
        context.editor.document(), m_dxf ? io::SaveFormat::Dxf : io::SaveFormat::Cadx);
    if (!losses.ok()) {
        return fail(context, losses.error().message);
    }
    m_losses = lossMessages(losses.value());
    if (m_losses.empty() || context.file.acceptsLosses(m_name, m_losses)) {
        return save(context);
    }
    for (const std::string& message : m_losses) {
        context.message(message);
    }
    m_stage = Stage::Losses;
    return Status::Continue;
}

Status SaveCommand::save(CommandContext& context) {
    const core::Document& document = context.editor.document();
    // Text in a code page that is not supported stays in the file it was read
    // from (docs/adr/0017, point 2); writeCadx() refuses it by itself.
    const bool sameFile =
        m_mode != Mode::Saveas && context.file.hasFile() && m_name == context.file.name();
    if (m_dxf && !sameFile) {
        if (const auto error = io::unsupportedCodePage(document)) {
            return fail(context, error->message);
        }
    }
    const auto write = [this](const core::Document& drawing) {
        return m_dxf ? io::writeDxf(drawing, originalVersion(drawing)) : io::writeCadx(drawing);
    };
    // Even with no losses: the dictionaries may still name the objects of the
    // DWG that the drawing has erased.
    const auto writeWithoutOmitted = [&]() -> io::Result<std::string> {
        const io::Result<core::Document> kept = io::withoutOmitted(document);
        return kept.ok() ? write(kept.value()) : io::Result<std::string>{kept.error()};
    };
    const io::Result<std::string> bytes =
        document.raw().dwg ? writeWithoutOmitted() : write(document);
    if (!bytes.ok()) {
        return fail(context, bytes.error().message);
    }
    if (const auto error = context.files->write(m_name, bytes.value())) {
        return fail(context, error->message);
    }
    // Saving a copy must not move the undo stack's saved position.
    if (m_mode != Mode::Save || m_name == context.file.name()) {
        context.editor.markSaved();
        context.file.setSaved(m_name);
    }
    context.file.acceptLosses(m_name, m_losses);  // none forgets those of before
    m_stage = Stage::Done;
    return Status::Finished;
}

Status SaveCommand::fail(CommandContext& context, const std::string& reason) {
    context.message("Cannot save " + m_name + ": " + reason);
    m_stage = Stage::Done;
    return Status::Finished;
}

Prompt SaveCommand::prompt() const {
    switch (m_stage) {
        case Stage::Name:
            return {
                "Save drawing as <" + m_defaultName + ">:", {}, PromptKind::Text, FilePrompt::Save};
        case Stage::Replace:
            return {
                "A drawing with this name already exists. Do you want to replace it? "
                "[Yes/No] <No>:",
                {{"Yes", "Y"}, {"No", "N"}}};
        case Stage::Losses:
            // Not Yes and No, which the MCP channel and the window answer by
            // themselves: only who reads the losses accepts them.
            return {"Save anyway? [Save/Cancel] <Cancel>:", {{"Save", "S"}, {"Cancel", "C"}}};
        case Stage::Done:
            return {};
    }
    return {};
}

void NewCommand::start(CommandContext& context) {
    m_currentName = context.file.name();
    // With a host the document stays open, so there is nothing to save
    // (docs/DECISIONI.md, 2026-11-07, "NEW e OPEN con i documenti in schede").
    if (context.host == nullptr && context.editor.isModified()) {
        m_stage = Stage::Changes;
    } else {
        proceed(context);
    }
}

Status NewCommand::proceed(CommandContext& context) {
    if (m_open) {
        if (context.files == nullptr) {
            context.message("File access is not available.");
            m_stage = Stage::Done;
            return Status::Finished;
        }
        m_stage = Stage::Name;
        return Status::Continue;
    }
    m_stage = Stage::Done;
    if (context.host != nullptr) {
        edit::DocumentFile file;
        file.reset(untitledName(context.host->openNames()));
        // The host keeps this runner alive: nothing of `context` is used after.
        DrawingSession& session =
            context.host->addDocument(core::Document::newDrawing(), std::move(file));
        session.runner().setDefaults(context.defaults);
        return Status::Finished;
    }
    context.file.reset("Drawing1.cadx");
    context.editor.replaceDocument(core::Document::newDrawing());
    context.documentReplaced = true;
    return Status::Finished;
}

Status NewCommand::afterSave(CommandContext& context) {
    // A failed QSAVE leaves the modified drawing in place.
    if (context.editor.isModified()) {
        m_stage = Stage::Done;
        return Status::Finished;
    }
    return proceed(context);
}

Status NewCommand::handle(CommandContext& context, const Input& input) {
    if (m_stage == Stage::Saving) {
        return m_save.handle(context, input) == Status::Finished ? afterSave(context)
                                                                 : Status::Continue;
    }
    if (m_stage == Stage::Name) {
        if (const auto* text = std::get_if<TextInput>(&input);
            text != nullptr && !text->text.empty()) {
            return open(context, text->text);
        }
        return Status::Continue;
    }
    if (m_stage == Stage::Done) {
        return Status::Finished;
    }
    const auto* keyword = std::get_if<KeywordInput>(&input);
    if (keyword != nullptr && keyword->keyword == "Cancel") {
        context.message("*Cancel*");
        m_stage = Stage::Done;
        return Status::Finished;
    }
    if (keyword != nullptr && keyword->keyword == "No") {
        return proceed(context);
    }
    if (std::holds_alternative<ConfirmInput>(input) ||
        (keyword != nullptr && keyword->keyword == "Yes")) {
        m_stage = Stage::Saving;
        m_save.start(context);
        if (m_save.prompt().text.empty()) {
            return afterSave(context);
        }
    }
    return Status::Continue;
}

Status NewCommand::open(CommandContext& context, const std::string& name) {
    m_stage = Stage::Done;
    const auto fail = [&](const io::Error& error) {
        context.message("Cannot open " + name + ": " + error.message);
        return Status::Finished;
    };
    const std::optional<OpenFormat> format = openFormat(name);
    if (!format) {
        return fail(
            {io::Error::Kind::Unsupported, 0, "only .cadx, .dwg and .dxf files are supported."});
    }
    if (context.host != nullptr) {
        if (DrawingSession* open = context.host->findOpen(name)) {
            // The messages go first: they belong to the history of the
            // document the command runs in, before another one is shown.
            context.message(name + " is already open.");
            context.host->activate(*open);
            return Status::Finished;
        }
    }
    const auto bytes = context.files->read(name);
    if (!bytes.ok()) {
        return fail(bytes.error());
    }
    auto result = readDrawing(name, *format, bytes.value());
    if (!result.ok()) {
        return fail(result.error());
    }
    const auto& report = result.value().report;
    reportCounts(context, report.unhandled, "entity not supported", "entities not supported");
    reportCounts(context, report.raw, "object kept as DWG data", "objects kept as DWG data");
    for (const auto& warning : report.warnings) {
        context.message(warning);
    }
    if (context.host != nullptr) {
        // A new document, even next to a drawing never touched (as AutoCAD
        // LT does: docs/DECISIONI.md, 2026-11-07). The messages are already
        // written, and nothing of `context` is used after.
        edit::DocumentFile file;
        file.setSaved(name);
        DrawingSession& session =
            context.host->addDocument(std::move(result.value().document), std::move(file));
        session.runner().setDefaults(context.defaults);
        return Status::Finished;
    }
    context.file.reset(name);  // another drawing, even from the same file
    context.file.setSaved(name);
    context.editor.replaceDocument(std::move(result.value().document));
    context.documentReplaced = true;
    return Status::Finished;
}

Prompt NewCommand::prompt() const {
    switch (m_stage) {
        case Stage::Changes:
            return {"Save changes to " + m_currentName + "? [Yes/No/Cancel] <Yes>:",
                    {{"Yes", "Y"}, {"No", "N"}, {"Cancel", "C"}}};
        case Stage::Saving:
            return m_save.prompt();
        case Stage::Name:
            return {"Enter name of drawing to open:", {}, PromptKind::Text, FilePrompt::Open};
        case Stage::Done:
            return {};
    }
    return {};
}

void InsunitsCommand::start(CommandContext& context) {
    m_units = context.editor.document().units();
}

Status InsunitsCommand::handle(CommandContext& context, const Input& input) {
    int units = m_units;
    if (const auto* text = std::get_if<TextInput>(&input)) {
        std::string_view value = detail::trim(text->text);
        // from_chars accepts a minus sign but not an explicit plus sign.
        if (value.starts_with('+')) {
            value.remove_prefix(1);
        }
        const auto result = std::from_chars(value.data(), value.data() + value.size(), units);
        constexpr int kMinUnits = 0;
        constexpr int kMaxUnits = 24;
        if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
            units < kMinUnits || units > kMaxUnits) {
            context.message("Requires an integer between 0 and 24.");
            return Status::Continue;
        }
    } else if (!std::holds_alternative<ConfirmInput>(input)) {
        return Status::Continue;
    }
    context.editor.beginTransaction("INSUNITS");
    context.editor.tables().setUnits(units);
    context.editor.commit();
    return Status::Finished;
}

Prompt InsunitsCommand::prompt() const {
    return {
        "Enter new value for INSUNITS <" + std::to_string(m_units) + ">:", {}, PromptKind::Text};
}

}  // namespace tg::cmd
