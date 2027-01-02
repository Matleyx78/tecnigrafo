// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/commands/file_commands.hpp"

#include "../io/dwg_build.hpp"
#include "dwg/dwg_blocks.hpp"
#include "dwg/dwg_common.hpp"
#include "dwg/dwg_entities_simple.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_inserts.hpp"
#include "dwg/dwg_objects.hpp"
#include "dwg/dwg_tables.hpp"
#include "dwg/dwg_texts.hpp"
#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/cmd/document_host.hpp"
#include "tg/cmd/drawing_session.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/file_access.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::cmd {
namespace {

class MemoryFiles final : public io::FileAccess {
public:
    io::Result<std::string> read(std::string_view name) override {
        ++reads;
        const auto found = contents.find(std::string{name});
        if (found == contents.end()) {
            return io::Error{io::Error::Kind::File, 0, "File not found."};
        }
        return found->second;
    }

    std::optional<io::Error> write(std::string_view name, std::string_view bytes) override {
        if (failWrites) {
            return io::Error{io::Error::Kind::File, 0, "Permission denied."};
        }
        contents[std::string{name}] = bytes;
        ++writes;
        return {};
    }

    [[nodiscard]] bool exists(std::string_view name) const override {
        return contents.contains(std::string{name});
    }

    std::map<std::string, std::string> contents;
    int writes{0};
    int reads{0};
    bool failWrites{false};
};

class FileCommandsTest : public ::testing::Test {
public:
    FileCommandsTest() : editor(document), runner(registry, editor) {
        registerBuiltinCommands(registry);
        runner.setFileAccess(&files);
        runner.setDocumentFile(&file);
        runner.setMessageSink(
            [this](std::string message) { messages.push_back(std::move(message)); });
    }

    void inputs(std::initializer_list<const char*> lines) {
        for (const char* line : lines) {
            runner.submitText(line);
        }
    }

    void changeUnits() { inputs({"INSUNITS", "6"}); }

    core::Document document;
    edit::Editor editor;
    edit::DocumentFile file;
    CommandRegistry registry;
    CommandRunner runner;
    MemoryFiles files;
    std::vector<std::string> messages;
};

TEST_F(FileCommandsTest, QsaveAsksOnceAndThenSavesImmediately) {
    runner.setDocumentFile(nullptr);
    changeUnits();
    runner.submitText("QSAVE");
    EXPECT_TRUE(runner.acceptsText());
    EXPECT_EQ(runner.promptText(), "Save drawing as <Drawing1.cadx>:");
    runner.submitText("");
    EXPECT_FALSE(runner.isActive());
    EXPECT_TRUE(files.exists("Drawing1.cadx"));
    EXPECT_TRUE(runner.documentFile().hasFile());
    EXPECT_FALSE(file.hasFile());
    EXPECT_FALSE(editor.isModified());
    inputs({"INSUNITS", "24", "QSAVE"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(files.writes, 2);
    const auto saved = io::readCadx(files.contents.at("Drawing1.cadx"));
    ASSERT_TRUE(saved.ok());
    EXPECT_EQ(saved.value().document.units(), 24);
    EXPECT_TRUE(messages.empty());
}

TEST_F(FileCommandsTest, SaveasAndQsaveUseTheBorrowedDocumentFile) {
    inputs({"SAVEAS", "plan.cadx"});
    EXPECT_EQ(&runner.documentFile(), &file);
    EXPECT_TRUE(file.hasFile());
    EXPECT_EQ(file.name(), "plan.cadx");
    ASSERT_TRUE(files.exists("plan.cadx"));

    inputs({"INSUNITS", "6", "QSAVE"});
    EXPECT_EQ(files.writes, 2);
    const auto saved = io::readCadx(files.contents.at("plan.cadx"));
    ASSERT_TRUE(saved.ok());
    EXPECT_EQ(saved.value().document.units(), 6);
    EXPECT_FALSE(editor.isModified());
}

TEST_F(FileCommandsTest, OpenAndNewUpdateTheFileBeforeNotifying) {
    auto drawing = core::Document::newDrawing();
    drawing.setUnits(6);
    const auto saved = io::writeDxf(drawing, io::DxfVersion::R2018);
    ASSERT_TRUE(saved.ok());
    files.contents["plan.dxf"] = saved.value();
    files.contents["invalid.cadx"] = "invalid drawing";
    ASSERT_EQ(file.name(), "Drawing1.cadx");
    ASSERT_FALSE(file.hasFile());
    int notifications = 0;
    editor.setChangeListener([&] {
        ++notifications;
        EXPECT_FALSE(editor.isModified());
        if (notifications == 1) {
            EXPECT_EQ(file.name(), "plan.dxf");
            EXPECT_TRUE(file.hasFile());
        } else {
            EXPECT_EQ(file.name(), "Drawing1.cadx");
            EXPECT_FALSE(file.hasFile());
        }
    });

    inputs({"OPEN", "plan.dxf"});
    EXPECT_EQ(notifications, 1);
    for (const char* name : {"missing.dxf", "invalid.cadx"}) {
        inputs({"OPEN", name});
        ASSERT_FALSE(messages.empty());
        EXPECT_TRUE(messages.back().starts_with(std::string{"Cannot open "} + name + ":"));
        EXPECT_EQ(notifications, 1);
        EXPECT_EQ(file.name(), "plan.dxf");
        EXPECT_TRUE(file.hasFile());
        EXPECT_EQ(document.units(), 6);
        EXPECT_FALSE(editor.isModified());
    }
    inputs({"NEW"});
    EXPECT_EQ(notifications, 2);
}

TEST_F(FileCommandsTest, SaveCopyPreservesAssociationAndSavedUndoPosition) {
    changeUnits();
    inputs({"SAVE", "copy.cadx"});
    EXPECT_FALSE(file.hasFile());
    EXPECT_TRUE(editor.isModified());
    inputs({"SAVEAS", "current.cadx", "INSUNITS", "0", "SAVE", "other.cadx"});
    EXPECT_EQ(file.name(), "current.cadx");
    EXPECT_TRUE(editor.isModified());
    inputs({"SAVE", ""});
    EXPECT_TRUE(runner.isActive());
    runner.submitText("Yes");
    EXPECT_FALSE(editor.isModified());
    runner.submitText("U");
    EXPECT_TRUE(editor.isModified());
    runner.submitText("REDO");
    EXPECT_FALSE(editor.isModified());
}

TEST_F(FileCommandsTest, FormatsExtensionsAndQuotedNamesWithSpaces) {
    inputs({"SAVEAS", "\"a plan.CADX\""});
    EXPECT_EQ(file.name(), "a plan.CADX");
    ASSERT_TRUE(io::readCadx(files.contents.at("a plan.CADX")).ok());
    inputs({"SAVEAS", "drawing.DXF"});
    ASSERT_TRUE(io::readDxf(files.contents.at("drawing.DXF")).ok());
    inputs({"SAVEAS", "folder.with.dot/plan"});
    EXPECT_EQ(file.name(), "folder.with.dot/plan.cadx");
    inputs({"SAVEAS", "plan.dwg"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(file.name(), "folder.with.dot/plan.cadx");
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages.back(), "Cannot save plan.dwg: only .cadx and .dxf files are supported.");
    EXPECT_EQ(files.writes, 3);
}

TEST_F(FileCommandsTest, EverySaveKeepsTheVersionRead) {
    const auto versionOf = [this](const std::string& name) {
        const auto saved = name.ends_with(".cadx") ? io::readCadx(files.contents[name])
                                                   : io::readDxf(files.contents[name]);
        EXPECT_TRUE(saved.ok()) << name;
        return saved.ok() ? saved.value().document.raw().version : std::string{};
    };
    for (const char* version : {"AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"}) {
        SCOPED_TRACE(version);
        files.contents.clear();
        files.contents["old.dxf"] = std::string{"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n"} +
                                    version + "\n9\n$DWGCODEPAGE\n3\nANSI_1252\n0\nENDSEC\n" +
                                    "0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\nEOF\n";
        inputs({"OPEN", "old.dxf", "INSUNITS", "6", "QSAVE"});
        EXPECT_EQ(versionOf("old.dxf"), version);
        inputs({"SAVE", "", "Y"});
        EXPECT_EQ(versionOf("old.dxf"), version);
        inputs({"SAVE", "copy.dxf", "SAVE", "copy.cadx"});
        EXPECT_EQ(versionOf("copy.dxf"), version);
        EXPECT_EQ(versionOf("copy.cadx"), version);
        inputs({"SAVEAS", "new.dxf"});
        EXPECT_EQ(versionOf("new.dxf"), version);
        // Through a .cadx, and back to a DXF.
        inputs({"SAVEAS", "new.cadx", "OPEN", "new.cadx", "INSUNITS", "4", "QSAVE"});
        EXPECT_EQ(file.name(), "new.cadx");
        EXPECT_EQ(versionOf("new.cadx"), version);
        inputs({"SAVE", "back.dxf", "SAVEAS", "again.dxf"});
        EXPECT_EQ(versionOf("back.dxf"), version);
        EXPECT_EQ(versionOf("again.dxf"), version);
        EXPECT_FALSE(editor.isModified());
    }
    EXPECT_TRUE(messages.empty()) << ::testing::PrintToString(messages);
}

/// A DXF with one TEXT of these bytes, in this code page.
std::string textDxf(const std::string& version, const std::string& codePage,
                    const std::string& bytes) {
    return "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n" + version + "\n9\n$DWGCODEPAGE\n3\n" +
           codePage +
           "\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nTEXT\n5\n100\n100\nAcDbEntity\n8\n0\n"
           "100\nAcDbText\n10\n0.0\n20\n0.0\n40\n1.0\n1\n" +
           bytes + "\n0\nENDSEC\n0\nEOF\n";
}

TEST_F(FileCommandsTest, ACodePageWithoutATableIsSavedOnlyOnItsFile) {
    const auto refused = [this](std::initializer_list<const char*> lines, const std::string& name) {
        inputs(lines);
        EXPECT_FALSE(runner.isActive());
        ASSERT_EQ(messages.size(), 1U) << name;
        EXPECT_EQ(messages[0],
                  "Cannot save " + name + ": cannot safely convert code page ANSI_932");
        messages.clear();
    };
    for (const char* version : {"AC1015", "AC1018"}) {
        SCOPED_TRACE(version);
        const std::string original = textDxf(version, "ANSI_932", "\x95\\ caf\\U+00E9");
        files.contents = {{"old.dxf", original}};
        files.writes = 0;
        inputs({"OPEN", "old.dxf", "INSUNITS", "6"});
        messages.clear();  // the warning on the code page
        refused({"SAVEAS", "new.dxf"}, "new.dxf");
        refused({"SAVEAS", "new.cadx"}, "new.cadx");
        refused({"SAVE", "copy.dxf"}, "copy.dxf");
        refused({"SAVE", "copy.cadx"}, "copy.cadx");
        refused({"SAVEAS", "old.dxf", "Y"}, "old.dxf");
        EXPECT_EQ(files.writes, 0);
        EXPECT_EQ(files.contents.size(), 1U);
        EXPECT_EQ(files.contents["old.dxf"], original);
        EXPECT_EQ(file.name(), "old.dxf");
        EXPECT_TRUE(editor.isModified());

        // On its file the text is read and written as ANSI_1252.
        inputs({"QSAVE"});
        EXPECT_EQ(files.writes, 1);
        EXPECT_FALSE(editor.isModified());
        EXPECT_NE(files.contents["old.dxf"].find("\r\n\x95\\ caf\xE9\r\n"), std::string::npos);
        inputs({"INSUNITS", "4", "SAVE", "", "Y"});
        EXPECT_EQ(files.writes, 2);
        EXPECT_FALSE(editor.isModified());
        EXPECT_TRUE(messages.empty()) << ::testing::PrintToString(messages);
    }
}

TEST_F(FileCommandsTest, EverySaveKeepsTheBytesOfTheCodePage) {
    for (const char* codePage : {"ANSI_1250", "ansi_1250", "ANSI_1251", "ANSI_1252"}) {
        SCOPED_TRACE(codePage);
        // 0xE8 is a letter in each of them; U+4E2D is in none.
        files.contents = {{"old.dxf", textDxf("AC1015", codePage, "\xE8 \\U+4E2D")}};
        inputs({"OPEN", "old.dxf", "SAVE", "copy.dxf", "SAVEAS", "new.dxf", "SAVEAS", "new.cadx",
                "OPEN", "new.cadx", "SAVEAS", "back.dxf"});
        EXPECT_TRUE(messages.empty()) << ::testing::PrintToString(messages);
        for (const char* name : {"copy.dxf", "new.dxf", "back.dxf"}) {
            EXPECT_NE(files.contents[name].find("\r\n\xE8 \\U+4E2D\r\n"), std::string::npos)
                << name;
        }
    }
}

TEST_F(FileCommandsTest, ANewDrawingIsSavedAs2018AlsoAfterAnOldOne) {
    files.contents["old.dxf"] =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\nEOF\n";
    inputs({"OPEN", "old.dxf", "NEW", "SAVE", "blank.dxf", "SAVEAS", "blank.cadx"});
    const auto dxf = io::readDxf(files.contents["blank.dxf"]);
    ASSERT_TRUE(dxf.ok());
    EXPECT_EQ(dxf.value().document.raw().version, "AC1032");
    const auto cadx = io::readCadx(files.contents["blank.cadx"]);
    ASSERT_TRUE(cadx.ok());
    EXPECT_EQ(cadx.value().document.raw().version, "AC1032");
}

TEST_F(FileCommandsTest, ReplaceDefaultsToNoAndEscapeNeverWrites) {
    files.contents["existing.cadx"] = "original";
    changeUnits();
    runner.submitText("SAVEAS");
    runner.submit(CancelInput{});
    EXPECT_FALSE(file.hasFile());
    for (const char* answer : {"", "N", "No"}) {
        inputs({"SAVEAS", "existing.cadx"});
        EXPECT_FALSE(runner.acceptsText());
        EXPECT_EQ(runner.promptText(),
                  "A drawing with this name already exists. Do you want to replace it? "
                  "[Yes/No] <No>:");
        runner.submitText(answer);
        EXPECT_EQ(runner.promptText(), "Save drawing as <Drawing1.cadx>:");
        runner.submit(CancelInput{});
    }
    inputs({"SAVEAS", "existing.cadx"});
    runner.submit(CancelInput{});
    EXPECT_EQ(files.writes, 0);
    EXPECT_EQ(files.contents.at("existing.cadx"), "original");
    EXPECT_TRUE(editor.isModified());
    inputs({"SAVEAS", "existing.cadx", "Y"});
    EXPECT_EQ(files.writes, 1);
    EXPECT_FALSE(editor.isModified());
}

TEST_F(FileCommandsTest, WriteErrorKeepsFileDrawingAndUndoHistory) {
    inputs({"SAVEAS", "original.cadx"});
    const std::string previous = files.contents.at("original.cadx");
    changeUnits();
    const auto history = editor.undoNames();
    files.failWrites = true;
    inputs({"SAVEAS", "other.cadx"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(file.name(), "original.cadx");
    EXPECT_TRUE(editor.isModified());
    EXPECT_EQ(document.units(), 6);
    EXPECT_EQ(editor.undoNames(), history);
    EXPECT_EQ(files.contents.at("original.cadx"), previous);
    EXPECT_FALSE(files.exists("other.cadx"));
    EXPECT_EQ(messages.back(), "Cannot save other.cadx: Permission denied.");
    runner.submitText("QSAVE");
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(files.contents.at("original.cadx"), previous);
}

TEST_F(FileCommandsTest, UnitsValidateIntegersAndSupportUndoRedoAndEscape) {
    runner.submitText("INSUNITS");
    for (const char* value : {"25", "-1", "abc", "4.0", "99999999999999999"}) {
        runner.submitText(value);
        EXPECT_EQ(document.units(), 4);
        EXPECT_TRUE(runner.isActive());
        EXPECT_EQ(messages.back(), "Requires an integer between 0 and 24.");
    }
    runner.submitText("");
    EXPECT_FALSE(editor.canUndo());
    inputs({"INSUNITS", "0", "INSUNITS", "24"});
    EXPECT_EQ(document.units(), 24);
    EXPECT_EQ(editor.undoName(), "INSUNITS");
    inputs({"U"});
    EXPECT_EQ(document.units(), 0);
    inputs({"U"});
    EXPECT_EQ(document.units(), 4);
    inputs({"REDO", "REDO"});
    EXPECT_EQ(document.units(), 24);
    runner.submitText("INSUNITS");
    EXPECT_EQ(runner.promptText(), "Enter new value for INSUNITS <24>:");
    runner.submit(CancelInput{});
    EXPECT_EQ(document.units(), 24);
    EXPECT_FALSE(editor.inTransaction());
}

TEST_F(FileCommandsTest, MissingFileAccessEndsSaveCommandsAndPreservesDrawing) {
    runner.setFileAccess(nullptr);
    changeUnits();
    for (const char* command : {"QSAVE", "SAVE", "SAVEAS"}) {
        runner.submitText(command);
        EXPECT_FALSE(runner.isActive());
        EXPECT_EQ(messages.back(), "File access is not available.");
        EXPECT_TRUE(editor.isModified());
        EXPECT_FALSE(file.hasFile());
    }
}

TEST_F(FileCommandsTest, FileNamePromptHasSaveDialogHint) {
    CommandContext context{{[](const std::string&) {
                           }},
                           editor,
                           file,
                           {}};
    context.files = &files;
    SaveCommand command;
    command.start(context);
    EXPECT_EQ(command.prompt().kind, PromptKind::Text);
    EXPECT_EQ(command.prompt().file, FilePrompt::Save);
}

TEST_F(FileCommandsTest, NewResetsDocumentAndHistoryWithoutAskingWhenClean) {
    inputs({"NEW"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_TRUE(messages.empty());
    changeUnits();
    inputs({"QSAVE", "old.cadx", "NEW"});
    EXPECT_FALSE(file.hasFile());
    EXPECT_EQ(file.name(), "Drawing1.cadx");
    EXPECT_EQ(document.units(), 4);
    EXPECT_FALSE(editor.isModified());
    EXPECT_FALSE(editor.canUndo());
    EXPECT_FALSE(editor.canRedo());
}

TEST_F(FileCommandsTest, NewStartsANewDrawingWhoseFirstEntityIs257) {
    const auto addSegment = [this] {
        core::Polyline segment;
        segment.addVertex({0.0, 0.0});
        segment.addVertex({10.0, 0.0});
        editor.beginTransaction("Segment");
        const core::EntityId id = editor.add(core::Entity{segment});
        editor.commit();
        return id;
    };
    addSegment();
    addSegment();
    inputs({"QSAVE", "old.cadx", "NEW"});
    EXPECT_TRUE(document.isEmpty());
    EXPECT_EQ(document.layers().size(), 1U);
    EXPECT_EQ(document.linetypes().size(), 3U);
    EXPECT_EQ(document.layerZero().value, 253U);
    EXPECT_EQ(document.nextId(), 257U);
    EXPECT_EQ(addSegment().value, 257U);
    EXPECT_EQ(addSegment().value, 258U);
}

TEST_F(FileCommandsTest, CancelAndEscapePreserveUnsavedDrawingForBothCommands) {
    for (const char* command : {"NEW", "OPEN"}) {
        changeUnits();
        for (const char* answer : {"C", "Cancel"}) {
            inputs({command, answer});
            EXPECT_FALSE(runner.isActive());
            EXPECT_EQ(document.units(), 6);
            EXPECT_TRUE(editor.isModified());
            EXPECT_EQ(messages.back(), "*Cancel*");
        }
        runner.submitText(command);
        runner.submit(CancelInput{});
        EXPECT_TRUE(editor.isModified());
        EXPECT_EQ(document.units(), 6);
    }
}

TEST_F(FileCommandsTest, SavingBeforeReplacementUsesQsaveWithAndWithoutCurrentFile) {
    for (const char* command : {"NEW", "OPEN"}) {
        for (const char* answer : {"Y", "Yes", ""}) {
            file.reset("Drawing1.cadx");
            editor.replaceDocument(core::Document{});
            files.contents.clear();
            changeUnits();
            inputs({command, answer});
            EXPECT_EQ(runner.promptText(), "Save drawing as <Drawing1.cadx>:");
            runner.submitText("saved.cadx");
            ASSERT_TRUE(files.exists("saved.cadx"));
            const auto saved = io::readCadx(files.contents.at("saved.cadx"));
            ASSERT_TRUE(saved.ok());
            EXPECT_EQ(saved.value().document.units(), 6);
            if (runner.isActive()) {
                runner.submit(CancelInput{});
            }
            file.setSaved("saved.cadx");
            editor.replaceDocument(core::Document{});
            changeUnits();
            const int writes = files.writes;
            inputs({command, answer});
            EXPECT_EQ(files.writes, writes + 1);
            EXPECT_FALSE(editor.isModified());
            if (runner.isActive()) {
                EXPECT_EQ(runner.promptText(), "Enter name of drawing to open:");
                runner.submit(CancelInput{});
            }
        }
    }
}

TEST_F(FileCommandsTest, FailedOrCancelledSaveStopsReplacement) {
    for (const char* command : {"NEW", "OPEN"}) {
        file.reset("Drawing1.cadx");
        editor.replaceDocument(core::Document{});
        changeUnits();
        inputs({command, "Y"});
        runner.submit(CancelInput{});
        EXPECT_EQ(document.units(), 6);
        EXPECT_TRUE(editor.isModified());
        files.failWrites = true;
        inputs({command, "Y", "failed.cadx"});
        EXPECT_FALSE(runner.isActive());
        EXPECT_EQ(document.units(), 6);
        EXPECT_TRUE(editor.isModified());
        EXPECT_TRUE(editor.canUndo());
        EXPECT_EQ(messages.back(), "Cannot save failed.cadx: Permission denied.");
        file.setSaved("current.cadx");
        editor.markSaved();
        inputs({"INSUNITS", "0", command, "Y"});
        EXPECT_FALSE(runner.isActive());
        EXPECT_TRUE(editor.isModified());
        EXPECT_EQ(document.units(), 0);
        files.failWrites = false;
    }
}

TEST_F(FileCommandsTest, OpenReadsBothFormatsAndQsaveWritesOpenedFile) {
    core::Document other;
    other.setUnits(1);
    auto cadx = io::writeCadx(other);
    auto old = io::readDxf(
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n9\n$DWGCODEPAGE\n3\nANSI_1252\n9\n$"
        "INSUNITS\n70\n1\n"
        "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\nEOF\n");
    ASSERT_TRUE(old.ok());
    auto dxf = io::writeDxf(old.value().document, io::DxfVersion::R2000);
    ASSERT_TRUE(cadx.ok());
    ASSERT_TRUE(dxf.ok());
    files.contents["plan.CADX"] = cadx.value();
    files.contents["plan.DXF"] = dxf.value();
    files.contents["@sources/public-dxf"] = dxf.value();
    for (const char* name : {"plan.CADX", "plan.DXF", "@sources/public-dxf"}) {
        inputs({"OPEN", ""});
        EXPECT_EQ(runner.promptText(), "Enter name of drawing to open:");
        runner.submitText(name);
        EXPECT_FALSE(runner.isActive());
        EXPECT_EQ(file.name(), name);
        EXPECT_EQ(document.units(), 1);
        EXPECT_FALSE(editor.isModified());
        EXPECT_FALSE(editor.canUndo());
        EXPECT_FALSE(editor.canRedo());
    }
    inputs({"OPEN", "plan.DXF", "INSUNITS", "6", "QSAVE"});
    EXPECT_FALSE(editor.isModified());
    auto saved = io::readDxf(files.contents.at("plan.DXF"));
    ASSERT_TRUE(saved.ok());
    EXPECT_EQ(saved.value().document.raw().version, "AC1015");
    EXPECT_EQ(saved.value().document.units(), 6);
    EXPECT_TRUE(messages.empty());
}

TEST_F(FileCommandsTest, OpenFailuresPreserveDocumentAndHistory) {
    changeUnits();
    files.contents["bad.dxf"] = "abc\nSECTION\n";
    files.contents["bad.cadx"] = "not a ZIP";
    for (const char* name : {"bad.dwg", "no-extension", "missing.dxf", "bad.dxf", "bad.cadx"}) {
        const auto history = editor.undoNames();
        inputs({"OPEN", "N", name});
        EXPECT_FALSE(runner.isActive());
        EXPECT_EQ(document.units(), 6);
        EXPECT_TRUE(editor.isModified());
        EXPECT_EQ(editor.undoNames(), history);
        EXPECT_TRUE(messages.back().starts_with(std::string{"Cannot open "} + name + ": "));
    }
    EXPECT_EQ(messages[messages.size() - 2],
              "Cannot open bad.dxf: line 1: expected a group code (an integer from -5 to 1071), "
              "found \"abc\"");
}

TEST_F(FileCommandsTest, ReplacementClearsSelectionRectangleAndLastPoint) {
    for (const char* command : {"NEW", "OPEN"}) {
        files.contents.clear();
        inputs({"LINE", "0,0", "10,0", "", "QSAVE", "current.cadx"});
        runner.click({5, 0}, PickAction::Add);
        EXPECT_FALSE(runner.selection().isEmpty());
        runner.submitText(command);
        if (runner.isActive()) {
            runner.submitText("current.cadx");
        }
        EXPECT_TRUE(runner.selection().isEmpty());
        EXPECT_FALSE(runner.selectionRectangle().has_value());
        EXPECT_FALSE(editor.canUndo());
        EXPECT_FALSE(editor.canRedo());
        runner.submitText("LINE");
        runner.submitText("@");
        EXPECT_EQ(runner.promptText(), "Specify first point:");
        runner.submit(CancelInput{});
    }
}

TEST_F(FileCommandsTest, OpenReportsUnhandledTypesAlphabeticallyAndReadWarnings) {
    const std::string header = "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1032\n0\nENDSEC\n";
    const std::string tail = "0\nENDSEC\n0\nEOF\n";
    files.contents["single.dxf"] = header + "0\nSECTION\n2\nENTITIES\n0\nINSERT\n5\nA\n" + tail;
    files.contents["many.dxf"] = header +
                                 "0\nSECTION\n2\nENTITIES\n0\nINSERT\n5\nA\n"
                                 "0\nHATCH\n5\nB\n0\nHATCH\n5\nC\n" +
                                 tail;
    for (const char* name : {"single.dxf", "many.dxf"}) {
        const auto read = io::readDxf(files.contents.at(name));
        ASSERT_TRUE(read.ok());
        messages.clear();
        inputs({"OPEN", name});
        ASSERT_EQ(messages.size(), 1U + read.value().report.warnings.size());
        EXPECT_EQ(messages.front(), std::string{name} == "single.dxf"
                                        ? "1 entity not supported: INSERT 1"
                                        : "3 entities not supported: HATCH 2, INSERT 1");
        for (std::size_t i = 0; i < read.value().report.warnings.size(); ++i) {
            EXPECT_EQ(messages[i + 1], read.value().report.warnings[i]);
        }
    }
}

/// A DWG built in memory, 2018 unless told otherwise, with the handles of the
/// model of docs/tappe/0.8.3/PT10-read-dwg.md. It has no header variables.
class DwgDrawing {
public:
    static constexpr std::uint64_t kModel = 0x70;
    static constexpr std::uint64_t kPin = 0x40;
    static constexpr std::uint64_t kLayerZero = 0x10;

    explicit DwgDrawing(io::dwg::Version version = io::dwg::Version::AC1032,
                        const std::string& name = "AC1032")
        : m_version(version) {
        m_file.version = name;
        io::dwg::TableControl<FixedType::BlockControl> table;
        table.common.handle = {0, 0x1};
        table.common.owner = {4, 0};
        table.recordCount = 1;
        table.records = {{2, kPin}};
        table.fixedRecords = {io::dwg::Handle{3, kModel}, io::dwg::Handle{3, kPaper}};
        add(0x1, FixedType::BlockControl, table);
        io::dwg::LtypeRecord linetype;
        linetype.common = record(0x5D, 0x5, "Continuous");
        add(0x5D, FixedType::Ltype, linetype);
        io::dwg::LayerRecord layer;
        layer.common = record(kLayerZero, 0x2, "0");
        layer.color.rgb = 0xC3000007;  // index 7
        layer.linetype = {5, 0x5D};
        add(kLayerZero, FixedType::Layer, layer);
        io::dwg::StyleRecord style;
        style.common = record(kTextStyle, 0x3, "Standard");
        style.font = "txt";
        add(kTextStyle, FixedType::Style, style);
    }

    void addLine(std::uint64_t handle, std::uint64_t owner, std::uint64_t layer = kLayerZero) {
        io::dwg::LineEntity line;
        line.common = common(handle, owner, layer);
        line.end = {10.0, 0.0, 0.0};
        add(handle, FixedType::Line, line);
        (owner == kPin ? m_pin : m_model).push_back({3, handle});
    }

    /// The LAYER 12, cut before its name.
    void addBrokenLayer() {
        io::dwg::CommonObject layer;
        layer.handle = {0, 0x12};
        layer.owner = {4, 0x2};
        add(0x12, FixedType::Layer, layer);
    }

    /// The CIRCLE 30 of PIN, which has only the common data and so stays as
    /// bits, with its extension dictionary 31.
    void addRawCircleWithADictionary() {
        constexpr std::uint64_t kCircle = 0x30;
        constexpr std::uint64_t kDictionary = 0x31;
        io::dwg::CommonEntity circle = common(kCircle, kPin);
        circle.object.noXdictionary = false;
        circle.object.xdictionary = {3, kDictionary};
        add(kCircle, FixedType::Circle, circle);
        io::dwg::DictionaryObject dictionary;
        dictionary.common.handle = {0, kDictionary};
        dictionary.common.owner = {4, kCircle};
        add(kDictionary, FixedType::Dictionary, dictionary);
        m_pin.push_back({3, kCircle});
    }

    /// The INSERT DF of PIN, whose second ATTRIB E2 has only the common data.
    void addInsertWithABrokenAttribute() {
        constexpr std::uint64_t kInsert = 0xDF;
        io::dwg::InsertEntity insert;
        insert.common = common(kInsert, kModel);
        insert.hasAttributes = true;
        insert.block = {5, kPin};
        insert.attributes = {2, {{3, 0xE1}, {3, 0xE2}}, {3, 0xE3}};
        add(kInsert, FixedType::Insert, insert);
        io::dwg::AttribEntity attribute;
        attribute.common = common(0xE1, kInsert);
        attribute.attribute.text.style = {5, kTextStyle};
        attribute.attribute.tag = "A";
        add(0xE1, FixedType::Attrib, attribute);
        add(0xE2, FixedType::Attrib, common(0xE2, kInsert));
        add(0xE3, FixedType::Seqend, io::dwg::SeqendEntity{common(0xE3, kInsert)});
        m_model.push_back({3, kInsert});
    }

    /// The bytes of the file, with the two spaces and the block PIN.
    [[nodiscard]] std::string build() {
        addBlock(kModel, "*Model_Space", m_model);
        addBlock(kPaper, "*Paper_Space", {});
        addBlock(kPin, "PIN", m_pin);
        return m_file.build();
    }

private:
    using FixedType = io::dwg::FixedType;

    static constexpr std::uint64_t kPaper = 0x6C;
    static constexpr std::uint64_t kTextStyle = 0x55;

    template <class T>
    void add(std::uint64_t handle, FixedType type, T object) {
        m_file.objects.push_back(io::dwg::testing::objectOf(
            handle, static_cast<std::uint16_t>(type), std::move(object), m_version));
    }

    static io::dwg::CommonTableRecord record(std::uint64_t handle, std::uint64_t owner,
                                             std::string name) {
        io::dwg::CommonTableRecord common;
        common.object.handle = {0, handle};
        common.object.owner = {4, owner};
        common.name = std::move(name);
        common.xref = {5, 0};
        return common;
    }

    static io::dwg::CommonEntity common(std::uint64_t handle, std::uint64_t owner,
                                        std::uint64_t layer = kLayerZero) {
        io::dwg::CommonEntity common;
        common.object.handle = {0, handle};
        if (owner == kModel) {
            common.mode = io::dwg::CommonEntity::kModelSpace;
        } else if (owner == kPaper) {
            common.mode = io::dwg::CommonEntity::kPaperSpace;
        } else {
            common.object.owner = {4, owner};
            common.mode = io::dwg::CommonEntity::kOwned;
        }
        common.layer = {5, layer};
        return common;
    }

    void addBlock(std::uint64_t handle, const std::string& name,
                  const std::vector<io::dwg::Handle>& entities) {
        io::dwg::BlockRecord block;
        block.common = record(handle, 0x1, name);
        block.entityCount = static_cast<std::int32_t>(entities.size());
        block.entities = entities;
        add(handle, FixedType::BlockHeader, block);
        add(handle + 1, FixedType::Block, io::dwg::BlockBegin{common(handle + 1, handle), name});
        add(handle + 2, FixedType::Endblk, io::dwg::BlockEnd{common(handle + 2, handle)});
    }

    io::dwg::Version m_version;
    io::dwg::testing::DwgBuild m_file;
    std::vector<io::dwg::Handle> m_model;
    std::vector<io::dwg::Handle> m_pin;
};

/// The last warning of every DwgDrawing.
constexpr std::string_view kNoHeader =
    "header variables kept as DWG data: the header section is damaged";

std::string wholeDwg() {
    DwgDrawing drawing;
    drawing.addLine(0x1F, DwgDrawing::kModel);
    return drawing.build();
}

TEST_F(FileCommandsTest, OpenReadsADwgByExtensionAndASourceByItsBytes) {
    const std::string bytes = wholeDwg();
    for (const char* name : {"plan.dwg", "plan.DWG", "@sources/public-dwg"}) {
        SCOPED_TRACE(name);
        files.contents[name] = bytes;
        messages.clear();
        inputs({"OPEN", name});
        EXPECT_FALSE(runner.isActive());
        EXPECT_EQ(file.name(), name);
        EXPECT_TRUE(document.raw().dwg.has_value());
        EXPECT_EQ(document.entityCount(), 1U);
        EXPECT_FALSE(editor.isModified());
        // Nothing is unhandled or kept as bits: no line for the counts.
        EXPECT_EQ(messages, (std::vector<std::string>{std::string{kNoHeader}}));
    }
    // The extension decides for the other names.
    files.contents["plan.dxf"] = bytes;
    inputs({"OPEN", "plan.dxf"});
    EXPECT_TRUE(messages.back().starts_with("Cannot open plan.dxf: ")) << messages.back();
    EXPECT_EQ(file.name(), "@sources/public-dwg");
}

TEST_F(FileCommandsTest, OpenTellsWhyADwgCannotBeRead) {
    files.contents["cut.dwg"] = "AC1032";
    files.contents["old.dwg"] = "AC1021" + std::string(256, '\0');
    files.contents["@sources/old"] = "AC1018" + std::string(256, '\0');
    changeUnits();
    const std::vector<std::pair<const char*, std::string>> cases{
        {"cut.dwg", "damaged DWG file: the file header is incomplete"},
        {"old.dwg",
         "DWG version AC1021 is not supported: save the drawing as DWG 2010 or later, or as DXF"},
        {"@sources/old",
         "DWG version AC1018 is not supported: save the drawing as DWG 2010 or later, or as DXF"},
        {"missing.dwg", "File not found."},
        {"plan", "only .cadx, .dwg and .dxf files are supported."},
        {"plan.txt", "only .cadx, .dwg and .dxf files are supported."}};
    for (const auto& [name, reason] : cases) {
        inputs({"OPEN", "N", name});
        EXPECT_FALSE(runner.isActive());
        EXPECT_EQ(messages.back(), std::string{"Cannot open "} + name + ": " + reason);
        EXPECT_EQ(document.units(), 6);
        EXPECT_TRUE(editor.isModified());
        EXPECT_FALSE(file.hasFile());
    }
}

TEST_F(FileCommandsTest, OpenReportsTheObjectsKeptAsDwgDataAfterTheUnhandledEntities) {
    DwgDrawing drawing;
    drawing.addBrokenLayer();
    drawing.addLine(0x1F, DwgDrawing::kModel);
    drawing.addLine(0x20, DwgDrawing::kModel, 0x12);
    files.contents["model.dwg"] = drawing.build();
    inputs({"OPEN", "model.dwg"});
    ASSERT_EQ(messages.size(), 5U);
    EXPECT_EQ(messages[0], "1 entity not supported: LINE 1");
    EXPECT_EQ(messages[1], "2 objects kept as DWG data: LAYER 1, LINE 1");
    EXPECT_TRUE(messages[2].starts_with("object 12 (LAYER) kept as DWG data: ")) << messages[2];
    EXPECT_EQ(messages[3], "object 20 (LINE) kept as DWG data: LAYER 12 cannot be read");
    EXPECT_EQ(messages[4], kNoHeader);
    EXPECT_EQ(document.entityCount(), 1U);
}

TEST_F(FileCommandsTest, OpenCountsTheDwgDataOfABlockOnlyAmongTheObjects) {
    DwgDrawing drawing;
    drawing.addBrokenLayer();
    drawing.addLine(0x20, DwgDrawing::kPin, 0x12);
    files.contents["block.dwg"] = drawing.build();
    inputs({"OPEN", "block.dwg"});
    ASSERT_EQ(messages.size(), 4U);
    EXPECT_EQ(messages[0], "2 objects kept as DWG data: LAYER 1, LINE 1");
    EXPECT_EQ(messages[2], "object 20 (LINE) kept as DWG data: LAYER 12 cannot be read");
}

TEST_F(FileCommandsTest, OpenReportsOneObjectKeptAsDwgDataInTheSingular) {
    DwgDrawing drawing;
    drawing.addBrokenLayer();
    files.contents["one.dwg"] = drawing.build();
    inputs({"OPEN", "one.dwg"});
    ASSERT_EQ(messages.size(), 3U);
    EXPECT_EQ(messages[0], "1 object kept as DWG data: LAYER 1");
}

TEST_F(FileCommandsTest, OpenCountsAnInsertAndItsAttributesAsOneUnhandledEntity) {
    DwgDrawing drawing;
    drawing.addInsertWithABrokenAttribute();
    files.contents["insert.dwg"] = drawing.build();
    inputs({"OPEN", "insert.dwg"});
    ASSERT_EQ(messages.size(), 4U) << ::testing::PrintToString(messages);
    EXPECT_EQ(messages[0], "1 entity not supported: INSERT 1");
    EXPECT_EQ(messages[1], "4 objects kept as DWG data: ATTRIB 2, INSERT 1, SEQEND 1");
    EXPECT_TRUE(messages[2].starts_with("object E2 (ATTRIB) kept as DWG data: ")) << messages[2];
}

TEST_F(FileCommandsTest, SaveRefusalIsOnlyForADwgNameOfADrawingReadFromADwg) {
    EXPECT_EQ(saveRefusal(document, "plan.dwg"), std::nullopt);
    files.contents["plan.dwg"] = wholeDwg();
    inputs({"OPEN", "plan.dwg"});
    EXPECT_EQ(saveRefusal(document, "copy.DWG"),
              "Cannot save copy.DWG: saving a drawing read from a DWG file is not available yet.");
    EXPECT_EQ(saveRefusal(document, "copy.cadx"), std::nullopt);
    EXPECT_EQ(saveRefusal(document, "copy.dxf"), std::nullopt);
    inputs({"NEW"});
    EXPECT_EQ(saveRefusal(document, "plan.dwg"), std::nullopt);
}

TEST_F(FileCommandsTest, ADrawingReadFromADwgIsNotSavedAsDwg) {
    files.contents["plan.dwg"] = wholeDwg();
    inputs({"OPEN", "plan.dwg"});
    changeUnits();
    // SAVE and SAVEAS ask the name; NEW and OPEN stop after Yes.
    const std::vector<std::vector<const char*>> attempts{
        {"QSAVE"},    {"SAVE", ""}, {"SAVEAS", ""}, {"SAVEAS", "plan.dwg"},
        {"NEW", "Y"}, {"NEW", ""},  {"OPEN", "Yes"}};
    for (const auto& lines : attempts) {
        SCOPED_TRACE(lines.front());
        messages.clear();
        for (const char* line : lines) {
            runner.submitText(line);
        }
        EXPECT_FALSE(runner.isActive());
        EXPECT_EQ(messages,
                  (std::vector<std::string>{"Cannot save plan.dwg: saving a drawing read from a "
                                            "DWG file is not available yet."}));
        EXPECT_TRUE(editor.isModified());
        EXPECT_EQ(document.units(), 6);
        EXPECT_EQ(file.name(), "plan.dwg");
        EXPECT_TRUE(document.raw().dwg.has_value());
    }
    EXPECT_EQ(files.writes, 0);
    // The answer No still leaves the drawing.
    inputs({"NEW", "N"});
    EXPECT_FALSE(document.raw().dwg.has_value());
}

TEST_F(FileCommandsTest, ADwgWithNothingKeptAsBitsIsSavedWithoutAsking) {
    files.contents["plan.dwg"] = wholeDwg();
    inputs({"OPEN", "plan.dwg"});
    messages.clear();
    inputs({"SAVEAS", "plan.cadx"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_TRUE(messages.empty());
    EXPECT_EQ(file.name(), "plan.cadx");
    EXPECT_TRUE(files.exists("plan.cadx"));
}

constexpr const char* kLossPrompt = "Save anyway? [Save/Cancel] <Cancel>:";
constexpr const char* kTwoLost = "2 objects cannot be saved in this format: LAYER 1, LINE 1.";

/// A DWG with a line, and with a layer and a line kept only as bits.
std::string dwgWithLosses() {
    DwgDrawing drawing;
    drawing.addBrokenLayer();
    drawing.addLine(0x1F, DwgDrawing::kModel);
    drawing.addLine(0x20, DwgDrawing::kModel, 0x12);
    return drawing.build();
}

/// The drawing of dwgWithLosses(), open as plan.dwg and modified.
class SaveLossesTest : public FileCommandsTest {
public:
    SaveLossesTest() {
        files.contents["plan.dwg"] = dwgWithLosses();
        inputs({"OPEN", "plan.dwg"});
        changeUnits();
        messages.clear();
    }

    using Messages = std::vector<std::string>;
};

TEST_F(SaveLossesTest, SaveAcceptsTheLosses) {
    inputs({"SAVEAS", "plan.dxf"});
    EXPECT_EQ(messages, Messages{kTwoLost});
    EXPECT_EQ(runner.promptText(), kLossPrompt);
    // The MCP channel and the window answer Yes and No by themselves.
    EXPECT_EQ(runner.prompt().keywords, (std::vector<Keyword>{{"Save", "S"}, {"Cancel", "C"}}));
    EXPECT_EQ(files.writes, 0);
    inputs({"Save"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(messages, Messages{kTwoLost});
    EXPECT_EQ(file.name(), "plan.dxf");
    EXPECT_FALSE(editor.isModified());
    const auto saved = io::readDxf(files.contents.at("plan.dxf"));
    ASSERT_TRUE(saved.ok()) << saved.error().message;
    EXPECT_EQ(saved.value().document.entityCount(), 1U);
    EXPECT_TRUE(saved.value().document.rawEntities().empty());
}

TEST_F(SaveLossesTest, CancelEnterAndEscapeLeaveTheFileAndTheDrawing) {
    files.contents["old.dxf"] = "old";
    for (const char* answer : {"Cancel", "c", "", "<Esc>"}) {
        SCOPED_TRACE(answer);
        messages.clear();
        inputs({"SAVEAS", "old.dxf", "Yes"});
        ASSERT_EQ(runner.promptText(), kLossPrompt);
        if (std::string_view{answer} == "<Esc>") {
            runner.submit(CancelInput{});
        } else {
            inputs({answer});
        }
        EXPECT_FALSE(runner.isActive());
        EXPECT_EQ(messages, (Messages{kTwoLost, "*Cancel*"}));
        EXPECT_EQ(files.contents.at("old.dxf"), "old");
        EXPECT_EQ(file.name(), "plan.dwg");
        EXPECT_TRUE(editor.isModified());
        EXPECT_EQ(document.units(), 6);
    }
    EXPECT_EQ(files.writes, 0);
}

TEST_F(SaveLossesTest, AnotherAnswerAsksAgain) {
    inputs({"SAVEAS", "plan.dxf", "Yes"});
    EXPECT_EQ(runner.promptText(), kLossPrompt);
    EXPECT_EQ(files.writes, 0);
}

TEST_F(SaveLossesTest, ReplacingTheFileComesBeforeTheLosses) {
    files.contents["old.cadx"] = "old";
    inputs({"SAVEAS", "old.cadx"});
    EXPECT_TRUE(messages.empty());
    EXPECT_TRUE(runner.promptText().starts_with("A drawing with this name already exists."));
    inputs({"Y"});
    EXPECT_EQ(messages, Messages{kTwoLost});
    inputs({"S"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_TRUE(io::readCadx(files.contents.at("old.cadx")).ok());
}

TEST_F(SaveLossesTest, TheLossesAcceptedForAFileAreNotAskedAgain) {
    inputs({"SAVEAS", "plan.dxf", "Save"});
    messages.clear();
    changeUnits();
    inputs({"QSAVE"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_TRUE(messages.empty());
    EXPECT_EQ(files.writes, 2);
    // A copy is another file: its losses are its own.
    inputs({"SAVE", "copy.dxf"});
    EXPECT_EQ(runner.promptText(), kLossPrompt);
    inputs({"Save", "SAVE", "copy.dxf", "Yes"});
    EXPECT_FALSE(runner.isActive());
    inputs({"QSAVE"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(files.writes, 5);
    // Another name forgets those of the one before.
    inputs({"SAVEAS", "plan.cadx", "Save", "SAVEAS", "plan.dxf", "Yes"});
    EXPECT_EQ(runner.promptText(), kLossPrompt);
}

TEST_F(SaveLossesTest, QsaveAsksAgainWhenTheLossesChange) {
    inputs({"SAVEAS", "plan.dxf", "Save"});
    messages.clear();
    ASSERT_TRUE(document.removeRaw(core::EntityId{0x20}).has_value());
    inputs({"QSAVE"});
    EXPECT_EQ(messages, Messages{"1 object cannot be saved in this format: LAYER 1."});
    EXPECT_EQ(runner.promptText(), kLossPrompt);
    inputs({"Save", "QSAVE"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(files.writes, 3);
}

TEST_F(SaveLossesTest, AFailedWriteAcceptsNothing) {
    files.failWrites = true;
    inputs({"SAVEAS", "plan.dxf", "Save"});
    EXPECT_EQ(messages.back(), "Cannot save plan.dxf: Permission denied.");
    files.failWrites = false;
    inputs({"SAVEAS", "plan.dxf"});
    EXPECT_EQ(runner.promptText(), kLossPrompt);
}

TEST_F(SaveLossesTest, CancelStopsNewAndOpenToo) {
    inputs({"SAVEAS", "plan.dxf", "Save"});
    // The losses change, so that the QSAVE of NEW and OPEN asks.
    ASSERT_TRUE(document.removeRaw(core::EntityId{0x20}).has_value());
    inputs({"INSUNITS", "24"});
    for (const char* command : {"NEW", "OPEN"}) {
        SCOPED_TRACE(command);
        messages.clear();
        inputs({command, "Yes"});
        EXPECT_EQ(runner.promptText(), kLossPrompt);
        inputs({"Cancel"});
        EXPECT_FALSE(runner.isActive());
        EXPECT_EQ(messages.back(), "*Cancel*");
        EXPECT_EQ(file.name(), "plan.dxf");
        EXPECT_TRUE(editor.isModified());
        EXPECT_TRUE(document.raw().dwg.has_value());
    }
    EXPECT_EQ(files.writes, 1);
    inputs({"NEW", "Yes", "Save"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(files.writes, 2);
    EXPECT_FALSE(document.raw().dwg.has_value());
}

/// A DWG whose only object kept as bits is in the block PIN, open as plan.dwg.
class BlockLossesTest : public FileCommandsTest {
public:
    BlockLossesTest() {
        DwgDrawing drawing;
        drawing.addLine(0x1F, DwgDrawing::kModel);
        drawing.addRawCircleWithADictionary();
        files.contents["plan.dwg"] = drawing.build();
        inputs({"OPEN", "plan.dwg"});
        messages.clear();
    }

    /// Makes PIN of the line, without the circle.
    void redefinePin() {
        inputs({"-BLOCK", "PIN", "Yes", "0,0", "5,0", ""});
        ASSERT_FALSE(runner.isActive());
        ASSERT_EQ(editor.undoName(), "Block");
        messages.clear();
    }

    void undoRedefinition() {
        inputs({"U"});
        ASSERT_EQ(messages, Messages{"Undone: Block."});
        messages.clear();
    }

    /// True when the file has the dictionary of the circle, or names it.
    [[nodiscard]] bool hasTheDictionary(const std::string& name) const {
        const std::string& bytes = files.contents.at(name);
        const auto groups = io::readGroups(bytes);
        EXPECT_TRUE(groups.ok());
        return groups.ok() && std::ranges::any_of(groups.value().groups, [](const auto& group) {
                   return (group.code == 5 && group.value == "31") ||
                          (group.code == 330 && group.value == "30");
               });
    }

    static constexpr const char* kLost = "1 object cannot be saved in this format: CIRCLE 1.";
    using Messages = std::vector<std::string>;
};

TEST_F(BlockLossesTest, TheDictionaryOfAnObjectNoLongerInTheDrawingIsNotSaved) {
    const auto whole = io::writeDxf(document, io::DxfVersion::R2018);
    ASSERT_TRUE(whole.ok());
    files.contents["whole.dxf"] = whole.value();
    ASSERT_TRUE(hasTheDictionary("whole.dxf"));
    redefinePin();
    // Nothing is lost, so nothing is asked.
    inputs({"SAVEAS", "plan.dxf"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(messages, Messages{});
    EXPECT_FALSE(hasTheDictionary("plan.dxf"));
    // The drawing open still has the circle, for an undo.
    undoRedefinition();
    inputs({"QSAVE"});
    EXPECT_EQ(messages, Messages{kLost});
}

TEST_F(BlockLossesTest, ASaveWithoutLossesForgetsThoseAccepted) {
    inputs({"SAVEAS", "plan.dxf"});
    EXPECT_EQ(messages, Messages{kLost});
    inputs({"Save"});
    EXPECT_EQ(files.writes, 1);
    redefinePin();
    inputs({"QSAVE"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(messages, Messages{});
    EXPECT_EQ(files.writes, 2);
    // The loss is back with the old block: it is asked again.
    undoRedefinition();
    inputs({"QSAVE"});
    EXPECT_EQ(messages, Messages{kLost});
    EXPECT_EQ(runner.promptText(), kLossPrompt);
    EXPECT_EQ(files.writes, 2);
    inputs({"Save"});
    EXPECT_FALSE(hasTheDictionary("plan.dxf"));
    EXPECT_EQ(files.writes, 3);
}

TEST(LossMessages, OneLineForEachKindOfLoss) {
    using Messages = std::vector<std::string>;
    EXPECT_EQ(lossMessages({}), Messages{});
    EXPECT_EQ(lossMessages({{{"3DSOLID", 1}}, {}}),
              Messages{"1 object cannot be saved in this format: 3DSOLID 1."});
    EXPECT_EQ(lossMessages({{{"ACAD_TABLE", 2}, {"3DSOLID", 1}}, {"Standard"}}),
              (Messages{"3 objects cannot be saved in this format: 3DSOLID 1, ACAD_TABLE 2.",
                        "1 table style will be saved in its basic form: Standard."}));
    EXPECT_EQ(lossMessages({{}, {"A", "B"}}),
              Messages{"2 table styles will be saved in their basic form: A, B."});
}

TEST(DwgToCadx, ADrawingReadFromADwgKeepsItsVersion) {
    using io::dwg::Version;
    const std::vector<std::pair<std::string, Version>> versions{
        {"AC1024", Version::AC1024}, {"AC1027", Version::AC1027}, {"AC1032", Version::AC1032}};
    for (const auto& [name, version] : versions) {
        SCOPED_TRACE(name);
        DwgDrawing drawing{version, name};
        drawing.addLine(0x1F, DwgDrawing::kModel);
        const auto read = io::readDwg(drawing.build());
        ASSERT_TRUE(read.ok()) << read.error().message;
        ASSERT_EQ(read.value().document.entityCount(), 1U);
        const auto written = io::writeCadx(read.value().document);
        ASSERT_TRUE(written.ok()) << written.error().message;
        const auto native = io::readCadx(written.value());
        ASSERT_TRUE(native.ok()) << native.error().message;
        EXPECT_EQ(native.value().document.raw().version, name);
        EXPECT_EQ(native.value().document.entityCount(), 1U);
    }
}

TEST_F(FileCommandsTest, FutureCadxVersionPreservesDrawingAndReportsReaderError) {
    const auto path = std::filesystem::path{TG_IO_TEST_DATA} /
                      "../../verifica/casi/apertura/open-errori-e-limiti/versione-3.cadx";
    const std::ifstream input(path, std::ios::binary);
    ASSERT_TRUE(input.is_open());
    // Not std::istreambuf_iterator: GCC 13 at -O3 warns of a false null
    // dereference in it (-Wnull-dereference).
    std::ostringstream bytes;
    bytes << input.rdbuf();
    files.contents["future.cadx"] = std::move(bytes).str();
    changeUnits();
    inputs({"OPEN", "N", "future.cadx"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_TRUE(editor.isModified());
    EXPECT_TRUE(editor.canUndo());
    EXPECT_EQ(document.units(), 6);
    EXPECT_EQ(messages.back(),
              "Cannot open future.cadx: written by a newer version of Tecnigrafo "
              "(format 3; this version reads up to 1)");
}

TEST_F(FileCommandsTest, OpenEmitsEveryReaderWarningAfterUnsupportedSummary) {
    files.contents["warning.dxf"] = "0\nSECTION\n2\nENTITIES\n0\nINSERT\n0\nENDSEC\n0\nEOF\n";
    const auto read = io::readDxf(files.contents.at("warning.dxf"));
    ASSERT_TRUE(read.ok());
    ASSERT_FALSE(read.value().report.warnings.empty());
    inputs({"OPEN", "warning.dxf"});
    ASSERT_EQ(messages.size(), 1U + read.value().report.warnings.size());
    EXPECT_EQ(messages.front(), "1 entity not supported: INSERT 1");
    for (std::size_t i = 0; i < read.value().report.warnings.size(); ++i) {
        EXPECT_EQ(messages[i + 1], read.value().report.warnings[i]);
    }
}

TEST_F(FileCommandsTest, OpenPromptHasDialogHintAndMissingAccessEndsCommand) {
    CommandContext context{{[](const std::string&) {
                           }},
                           editor,
                           file,
                           {}};
    context.files = &files;
    OpenCommand command;
    command.start(context);
    EXPECT_EQ(command.prompt().kind, PromptKind::Text);
    EXPECT_EQ(command.prompt().file, FilePrompt::Open);
    runner.setFileAccess(nullptr);
    runner.submitText("OPEN");
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(messages.back(), "File access is not available.");
}

TEST_F(FileCommandsTest, WithoutHostNewOfAModifiedDrawingAsksAndReplaces) {
    changeUnits();
    inputs({"NEW"});
    EXPECT_EQ(runner.promptText(), "Save changes to Drawing1.cadx? [Yes/No/Cancel] <Yes>:");
    inputs({"N"});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(document.units(), 4);
    EXPECT_FALSE(editor.canUndo());
}

TEST_F(FileCommandsTest, WithoutHostSaveasOfAnExistingFileAsksToReplace) {
    inputs({"SAVEAS", "a.cadx"});
    changeUnits();
    inputs({"NEW", "N", "SAVEAS", "a.cadx"});
    EXPECT_EQ(runner.promptText(),
              "A drawing with this name already exists. Do you want to replace it? [Yes/No] <No>:");
}

/// The host of NEW and OPEN for the tests: the sessions in a list, in the
/// order they were opened, one of them active, all writing to one history.
class TestHost final : public DocumentHost {
public:
    TestHost(const CommandRegistry& registry, io::FileAccess& files,
             std::vector<std::string>& messages)
        : m_registry(registry), m_files(files), m_messages(messages) {
        m_active = &add(core::Document::newDrawing(), edit::DocumentFile{});
    }

    DrawingSession& addDocument(core::Document document, edit::DocumentFile file) override {
        DrawingSession& session = add(std::move(document), std::move(file));
        activate(session);
        return session;
    }

    [[nodiscard]] DrawingSession* findOpen(std::string_view name) override {
        for (const auto& session : m_sessions) {
            if (session->file().hasFile() && session->file().name() == name) {
                return session.get();
            }
        }
        return nullptr;
    }

    void activate(DrawingSession& session) override { m_active = &session; }

    [[nodiscard]] std::vector<std::string> openNames() const override {
        std::vector<std::string> names;
        for (const auto& session : m_sessions) {
            if (!session->file().hasFile()) {
                names.push_back(session->file().name());
            }
        }
        return names;
    }

    [[nodiscard]] DrawingSession& active() const { return *m_active; }

    [[nodiscard]] DrawingSession& session(std::size_t index) const { return *m_sessions.at(index); }

    [[nodiscard]] std::size_t size() const { return m_sessions.size(); }

private:
    DrawingSession& add(core::Document document, edit::DocumentFile file) {
        DrawingSession& session = *m_sessions.emplace_back(
            std::make_unique<DrawingSession>(m_registry, &m_files, std::move(document)));
        session.file() = std::move(file);
        session.runner().setDocumentHost(this);
        session.runner().setMessageSink(
            [this](std::string message) { m_messages.push_back(std::move(message)); });
        return session;
    }

    const CommandRegistry& m_registry;
    io::FileAccess& m_files;
    std::vector<std::string>& m_messages;
    std::vector<std::unique_ptr<DrawingSession>> m_sessions;
    DrawingSession* m_active{nullptr};
};

class HostedFileCommandsTest : public ::testing::Test {
public:
    HostedFileCommandsTest() {
        registerBuiltinCommands(registry);
        const auto plan = io::writeCadx(core::Document::newDrawing());
        EXPECT_TRUE(plan.ok());
        files.contents["plan.cadx"] = plan.value();
    }

    /// Each line goes to the runner of the document active at that moment.
    void inputs(std::initializer_list<const char*> lines) const {
        for (const char* line : lines) {
            host.active().runner().submitText(line);
        }
    }

    void line() const { inputs({"LINE", "0,0", "10,0", ""}); }

    [[nodiscard]] DrawingSession& session(std::size_t index) const { return host.session(index); }

    CommandRegistry registry;
    MemoryFiles files;
    std::vector<std::string> messages;
    TestHost host{registry, files, messages};
};

TEST_F(HostedFileCommandsTest, NewWithAModifiedDocumentAddsDrawing2WithoutAsking) {
    line();
    inputs({"NEW"});
    ASSERT_EQ(host.size(), 2U);
    EXPECT_EQ(&host.active(), &session(1));
    EXPECT_EQ(session(1).file().name(), "Drawing2.cadx");
    EXPECT_FALSE(session(1).file().hasFile());
    EXPECT_TRUE(session(1).document().isEmpty());
    // The first one stays, as it was, with its history and no question.
    EXPECT_FALSE(session(0).runner().isActive());
    EXPECT_TRUE(session(0).editor().isModified());
    EXPECT_EQ(session(0).document().entityCount(), 1U);
    EXPECT_EQ(session(0).editor().undoName(), "Line");
    EXPECT_TRUE(messages.empty());
}

TEST_F(HostedFileCommandsTest, NewTakesTheFirstUntitledNameNotOpen) {
    inputs({"SAVEAS", "a.cadx", "NEW", "NEW"});
    ASSERT_EQ(host.size(), 3U);
    // Drawing1.cadx is now a.cadx: its name is free again.
    EXPECT_EQ(session(1).file().name(), "Drawing1.cadx");
    EXPECT_EQ(session(2).file().name(), "Drawing2.cadx");
}

TEST_F(HostedFileCommandsTest, OpenNextToANewDrawingAddsADocumentAndKeepsTheDrawing) {
    inputs({"OPEN", "plan.cadx"});
    ASSERT_EQ(host.size(), 2U);
    EXPECT_EQ(&host.active(), &session(1));
    EXPECT_TRUE(session(1).file().hasFile());
    EXPECT_EQ(session(1).file().name(), "plan.cadx");
    EXPECT_FALSE(session(1).editor().isModified());
    EXPECT_FALSE(session(0).file().hasFile());
    EXPECT_EQ(session(0).file().name(), "Drawing1.cadx");
    EXPECT_FALSE(session(0).runner().isActive());
}

TEST_F(HostedFileCommandsTest, OpenWithAModifiedDocumentAddsADocumentWithoutAsking) {
    line();
    inputs({"OPEN"});
    EXPECT_EQ(host.active().runner().promptText(), "Enter name of drawing to open:");
    inputs({"plan.cadx"});
    ASSERT_EQ(host.size(), 2U);
    EXPECT_EQ(&host.active(), &session(1));
    EXPECT_TRUE(session(0).editor().isModified());
    EXPECT_EQ(session(0).document().entityCount(), 1U);
}

TEST_F(HostedFileCommandsTest, OpenOfAFileAlreadyOpenActivatesItWithoutReading) {
    inputs({"OPEN", "plan.cadx"});
    line();
    host.activate(session(0));
    const int reads = files.reads;
    inputs({"OPEN", "plan.cadx"});
    ASSERT_EQ(host.size(), 2U);
    EXPECT_EQ(&host.active(), &session(1));
    EXPECT_EQ(files.reads, reads);
    ASSERT_FALSE(messages.empty());
    EXPECT_EQ(messages.back(), "plan.cadx is already open.");
    // Its changes and its history stay.
    EXPECT_TRUE(session(1).editor().isModified());
    EXPECT_EQ(session(1).document().entityCount(), 1U);
    EXPECT_FALSE(session(0).runner().isActive());
}

TEST_F(HostedFileCommandsTest, OpenFailuresLeaveTheDocumentsAsTheyAre) {
    line();
    inputs({"OPEN", "missing.cadx"});
    EXPECT_EQ(host.size(), 1U);
    EXPECT_EQ(&host.active(), &session(0));
    EXPECT_EQ(messages.back(), "Cannot open missing.cadx: File not found.");
    EXPECT_TRUE(session(0).editor().isModified());
}

TEST_F(HostedFileCommandsTest, SavingOnAFileOpenInAnotherDocumentIsRefused) {
    line();
    inputs({"SAVEAS", "a.cadx", "NEW"});
    line();
    inputs({"SAVEAS", "b.cadx"});
    DrawingSession& b = session(1);
    ASSERT_EQ(&host.active(), &b);
    line();
    const int writes = files.writes;
    const std::vector<std::string> undo = b.editor().undoNames();
    for (const char* command : {"SAVEAS", "SAVE"}) {
        SCOPED_TRACE(command);
        inputs({command, "a.cadx"});
        // Refused before the question to replace, and nothing is written.
        EXPECT_FALSE(b.runner().isActive());
        EXPECT_EQ(messages.back(), "Cannot save a.cadx: it is open in another document.");
        EXPECT_EQ(files.writes, writes);
        EXPECT_EQ(b.file().name(), "b.cadx");
        EXPECT_TRUE(b.editor().isModified());
        EXPECT_EQ(b.editor().undoNames(), undo);
    }
    // The document of a.cadx saves on its own file, as it always did.
    host.activate(session(0));
    inputs({"SAVEAS", "a.cadx"});
    EXPECT_EQ(session(0).runner().promptText(),
              "A drawing with this name already exists. Do you want to replace it? [Yes/No] <No>:");
    inputs({"Y"});
    EXPECT_FALSE(session(0).runner().isActive());
    EXPECT_EQ(files.writes, writes + 1);
    EXPECT_EQ(session(0).file().name(), "a.cadx");
}

TEST_F(HostedFileCommandsTest, QsaveOfAnUntitledDocumentOnAnOpenFileIsRefused) {
    inputs({"SAVEAS", "a.cadx", "NEW"});
    line();
    inputs({"QSAVE", "a"});
    EXPECT_FALSE(host.active().runner().isActive());
    EXPECT_EQ(messages.back(), "Cannot save a.cadx: it is open in another document.");
    EXPECT_FALSE(host.active().file().hasFile());
}

TEST_F(HostedFileCommandsTest, OpenOfAFileNamedAsAnUntitledDocumentReadsIt) {
    // The untitled Drawing1.cadx has no file: a file of that name is not open.
    files.contents["Drawing1.cadx"] = files.contents.at("plan.cadx");
    inputs({"OPEN", "Drawing1.cadx"});
    ASSERT_EQ(host.size(), 2U);
    EXPECT_EQ(&host.active(), &session(1));
    EXPECT_TRUE(session(1).file().hasFile());
    EXPECT_EQ(session(1).file().name(), "Drawing1.cadx");
    EXPECT_FALSE(session(0).file().hasFile());
    EXPECT_TRUE(messages.empty());
}

TEST_F(HostedFileCommandsTest, SavingOnTheNameOfAnUntitledDocumentIsNotRefused) {
    inputs({"NEW"});
    line();
    inputs({"SAVEAS", "Drawing1.cadx"});
    // The first document is still Drawing1.cadx, without a file.
    EXPECT_FALSE(session(0).file().hasFile());
    EXPECT_EQ(session(0).file().name(), "Drawing1.cadx");
    EXPECT_FALSE(session(1).runner().isActive());
    EXPECT_TRUE(session(1).file().hasFile());
    EXPECT_EQ(session(1).file().name(), "Drawing1.cadx");
    EXPECT_TRUE(files.exists("Drawing1.cadx"));
    EXPECT_TRUE(messages.empty());
}

}  // namespace
}  // namespace tg::cmd
