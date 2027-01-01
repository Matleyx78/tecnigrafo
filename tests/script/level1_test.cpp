// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/script/level1.hpp"

#include "../cmd/view_test_command.hpp"
#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_registry.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/document.hpp"
#include "tg/edit/editor.hpp"
#include "tg/io/file_access.hpp"
#include "tg/io/io.hpp"
#include "tg/script/case_check.hpp"
#include "tg/script/compare.hpp"
#include "tg/script/number_format.hpp"
#include "tg/script/report.hpp"
#include "tg/script/script.hpp"

#include <gtest/gtest.h>

#include <clocale>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <locale>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace tg::script {
namespace {

const std::filesystem::path kData{TG_SCRIPT_TEST_DATA};

std::string readFile(const std::filesystem::path& path) {
    const std::ifstream file(path, std::ios::binary);
    EXPECT_TRUE(file.good()) << path;
    // Not std::istreambuf_iterator: GCC 13 at -O3 warns of a false null
    // dereference in it (-Wnull-dereference).
    std::ostringstream bytes;
    bytes << file.rdbuf();
    return std::move(bytes).str();
}

Script parsed(std::string_view text) {
    std::variant<Script, ParseError> result = parseScript(text);
    if (const auto* error = std::get_if<ParseError>(&result)) {
        ADD_FAILURE() << "line " << error->line << ": " << error->message;
        return {};
    }
    return std::get<Script>(std::move(result));
}

std::string reportOf(std::string_view text) {
    return runLevel1(parsed(text));
}

/// The section of `report` that starts with "[title]", up to the next one.
std::string section(const std::string& report, std::string_view title) {
    const std::string header = "[" + std::string{title} + "]\n";
    const std::size_t start = report.find(header);
    if (start == std::string::npos) {
        ADD_FAILURE() << "no section " << header << " in:\n" << report;
        return {};
    }
    const std::size_t end = report.find("\n[", start + header.size());
    return report.substr(start, end == std::string::npos ? std::string::npos : end - start);
}

void expectContains(const std::string& text, std::string_view part) {
    EXPECT_NE(text.find(part), std::string::npos) << "missing:\n" << part << "\nin:\n" << text;
}

TEST(RunLevel1, PlineScriptGivesTheReportWrittenByHand) {
    const Script script = parsed(readFile(kData / "pline.tgs"));
    const std::string expected = readFile(kData / "pline-atteso.txt");
    const std::vector<Difference> differences =
        compareReports(expected, runLevel1(script), script.tolerances);
    for (const Difference& difference : differences) {
        ADD_FAILURE() << "line " << difference.line << "\n  expected: " << difference.expected
                      << "\n  obtained: " << difference.actual;
    }
}

TEST(RunLevel1, TwoRunsGiveTheSameReport) {
    const Script script = parsed(readFile(kData / "pline.tgs"));
    EXPECT_EQ(runLevel1(script), runLevel1(script));
}

/// Switches the C and C++ locales to the first of `names` the system has,
/// and back to the previous ones when it goes out of scope.
class LocaleSwitch {
public:
    explicit LocaleSwitch(std::initializer_list<const char*> names)
        : m_previous(std::locale::global(std::locale::classic())) {
        const char* current = std::setlocale(LC_ALL, nullptr);
        m_previousC = current != nullptr ? current : "C";
        for (const char* name : names) {
            try {
                std::locale::global(std::locale(name));
            } catch (const std::runtime_error&) {
                continue;
            }
            if (std::setlocale(LC_ALL, name) != nullptr) {
                m_chosen = name;
                return;
            }
        }
        restore();
    }

    LocaleSwitch(const LocaleSwitch&) = delete;
    LocaleSwitch& operator=(const LocaleSwitch&) = delete;
    LocaleSwitch(LocaleSwitch&&) = delete;
    LocaleSwitch& operator=(LocaleSwitch&&) = delete;

    ~LocaleSwitch() { restore(); }

    /// The locale chosen, empty if the system has none of them.
    [[nodiscard]] const std::string& chosen() const { return m_chosen; }

private:
    void restore() {
        std::locale::global(m_previous);
        static_cast<void>(std::setlocale(LC_ALL, m_previousC.c_str()));
    }

    std::locale m_previous;
    std::string m_previousC;
    std::string m_chosen;
};

std::vector<std::string> formatted(const std::vector<double>& values) {
    std::vector<std::string> texts;
    texts.reserve(values.size());
    for (const double value : values) {
        texts.push_back(formatNumber(value));
    }
    return texts;
}

TEST(RunLevel1, ReportIsTheSameWithALocaleThatWritesADecimalComma) {
    // Besides the PLINE script, numbers whose shortest text has 16 or 17
    // digits: with a decimal comma they would not read back, and the text
    // would change.
    const Script pline = parsed(readFile(kData / "pline.tgs"));
    const Script digits = parsed("PLINE\n0.3333333333333333,2.5\n@0.1,0.2\n123.456,-1e-7\n");
    const std::vector<double> values{0.1, 1.0 / 3.0, 2.5, 123.456, 0.1 + 0.2, 1e-7, 1e300};
    const std::string classicPline = runLevel1(pline);
    const std::string classicDigits = runLevel1(digits);
    const std::vector<std::string> classicValues = formatted(values);

    const LocaleSwitch locale{"de_DE.UTF-8", "de_DE.utf8",  "it_IT.UTF-8",
                              "it_IT.utf8",  "fr_FR.UTF-8", "fr_FR.utf8",
                              "de-DE",       "it-IT",       "German_Germany.1252"};
    if (locale.chosen().empty()) {
        GTEST_SKIP() << "no locale with a decimal comma on this system";
    }
    EXPECT_EQ(runLevel1(pline), classicPline) << "locale " << locale.chosen();
    EXPECT_EQ(runLevel1(digits), classicDigits) << "locale " << locale.chosen();
    EXPECT_EQ(formatted(values), classicValues) << "locale " << locale.chosen();
}

TEST(RunLevel1, EmptyScriptGivesTheFinalStateOnly) {
    EXPECT_EQ(reportOf(""),
              "tecnigrafo-report 1\n"
              "\n"
              "[final]\n"
              "entities:\n"
              "messages:\n"
              "prompt: Command:\n"
              "preview:\n"
              "selection: none\n"
              "rectangle: none\n"
              "undo:\n"
              "redo:\n"
              "snap: on\n"
              "ortho: off\n"
              "pointer: none\n"
              "active snap: none\n"
              "statistics:\n");
}

TEST(RunLevel1, SectionsAreNumberedAndMessagesAreNotRepeated) {
    const std::string report = reportOf("XYZ\n!report\n!report\nU\n");
    expectContains(section(report, "report 1"),
                   "messages:\n  Command: XYZ\n  Unknown command: XYZ.\nprompt:");
    expectContains(section(report, "report 2"), "messages:\nprompt:");
    expectContains(section(report, "final"),
                   "messages:\n  Command: U\n  Nothing to undo.\nprompt:");
}

TEST(RunLevel1, EnterRepeatsTheLastCommandAndEchoesThePromptAlone) {
    const std::string report = reportOf("PLINE\n0,0\n10,0\n\n\n");
    expectContains(section(report, "final"),
                   "messages:\n"
                   "  Command: PLINE\n"
                   "  Specify start point: 0,0\n"
                   "  Specify next point or [Arc/Undo]: 10,0\n"
                   "  Specify next point or [Arc/Undo]:\n"
                   "  Command:\n"
                   "prompt: Specify start point:\n");
}

TEST(RunLevel1, EscKeepsCompletedPolylineAndEndsTheCommand) {
    const std::string report = reportOf("PLINE\n0,0\n10,0\n!esc\n");
    const std::string final = section(report, "final");
    expectContains(final, "entities:\n  257 LWPOLYLINE closed=no vertex=0,0 vertex=10,0\n");
    expectContains(final, "  *Cancel*\nprompt: Command:\n");
    expectContains(final, "undo:\n  Polyline\nredo:\n");
}

TEST(RunLevel1, RightClickConfirms) {
    const std::string report = reportOf("PLINE\n0,0\n10,0\n!rightclick\n");
    expectContains(section(report, "final"),
                   "entities:\n  257 LWPOLYLINE closed=no vertex=0,0 vertex=10,0\n");
}

TEST(RunLevel1, ClicksBuildAWindowSelection) {
    const std::string report = reportOf(
        "PLINE\n0,0\n10,0\n\n"
        "PLINE\n0,20\n10,20\n\n"
        "PLINE\n100,0\n110,0\n\n"
        "!click -5,-5\n"
        "!move 50,30\n"
        "!report\n"
        "!click 50,30\n"
        "!report\n"
        "!click 5,20 remove\n");
    const std::string first = section(report, "report 1");
    expectContains(first, "selection: none\nrectangle: window -5,-5 50,30\n");
    expectContains(first, "prompt: Specify opposite corner:\n");
    expectContains(section(report, "report 2"), "selection: 257 258\nrectangle: none\n");
    expectContains(section(report, "final"), "selection: 257\n");
}

TEST(RunLevel1, ClickToTheLeftTracesACrossing) {
    const std::string report = reportOf("PLINE\n0,0\n10,0\n\n!click 5,5\n!move 3,-5\n");
    expectContains(section(report, "final"), "rectangle: crossing 5,5 3,-5\n");
}

TEST(RunLevel1, ViewSetsThePickBox) {
    // The pick box is 3 pixels: 3 units at scale 1, 30 at scale 10.
    const std::string drawn = "PLINE\n0,0\n100,0\n\n";
    expectContains(reportOf(drawn + "!click 50,20\n"), "selection: none\n");
    expectContains(reportOf(drawn + "!view 0,0 10 800x600\n!click 50,20\n"), "selection: 257\n");
}

TEST(RunLevel1, SnapDirectiveTurnsTheActiveSnapOff) {
    const std::string drawn = "PLINE\n0,0\n100,0\n\nPLINE\n!move 99,1\n";
    expectContains(reportOf(drawn), "pointer: 99,1\nactive snap: Endpoint 100,0\n");
    expectContains(reportOf(drawn + "!snap off\n"),
                   "snap: off\northo: off\npointer: 99,1\nactive snap: none\n");
}

TEST(RunLevel1, ScriptSequencesDirectiveSwitchesBothWaysWithoutMessages) {
    const std::string report = reportOf(
        "!scr on\nTEXT\n0,0\n\n\nOne\n!report\n"
        "!scr off\nTEXT\n0,10\n\n\nTwo\nThree\n!report\n\n");
    expectContains(section(report, "report 1"), "prompt: Command:\n");
    expectContains(section(report, "report 2"), "prompt: Enter text:\n");
    expectContains(section(report, "final"), "prompt: Command:\n");
    expectContains(report, "value=\"One\"");
    expectContains(report, "value=\"Two\"");
    expectContains(report, "value=\"Three\"");
    EXPECT_EQ(report.find("!scr"), std::string::npos);
}

TEST(RunLevel1, ScriptSequencesDirectiveRejectsMalformedArguments) {
    for (const char* line : {"!scr", "!scr yes", "!scr ON", "!scr on off"}) {
        const auto result = parseScript(std::string{"; comment\n"} + line + "\n");
        ASSERT_TRUE(std::holds_alternative<ParseError>(result)) << line;
        const auto& error = std::get<ParseError>(result);
        EXPECT_EQ(error.line, 2);
        EXPECT_EQ(error.message, "wrong arguments for !scr, expected: !scr on|off");
        EXPECT_FALSE(error.notImplemented);
    }
}

TEST(RunLevel1, RunFileSelectsScriptSequencesByExtension) {
    const std::filesystem::path folder =
        std::filesystem::path{TG_SCRIPT_TEST_OUTPUT} / "sequence-extensions";
    std::filesystem::create_directories(folder);
    for (const char* extension : {".scr", ".SCR", ".ScR", ".tgs"}) {
        const auto file = folder / (std::string{"text"} + extension);
        {
            std::ofstream out(file, std::ios::binary);
            out << "TEXT\n0,0\n\n\nOne\n";
            ASSERT_TRUE(out.good());
        }
        std::ostringstream report;
        std::ostringstream error;
        EXPECT_EQ(runScriptFile(file, std::nullopt, report, error), kExitPassed);
        EXPECT_TRUE(error.str().empty()) << error.str();
        const std::string_view prompt =
            std::string_view{extension} == ".tgs" ? "prompt: Enter text:\n" : "prompt: Command:\n";
        expectContains(report.str(), prompt);
        std::filesystem::remove(file);
    }
}

TEST(RunLevel1, ScrExtensionDefaultCanBeOverriddenWithoutChangingErrorLines) {
    const auto result = parseScript("!scr off\nTEXT\n0,0\n\n\nOne\nTwo\n", "text.SCR");
    ASSERT_TRUE(std::holds_alternative<Script>(result));
    const std::string report = runLevel1(std::get<Script>(result));
    expectContains(report, "value=\"Two\"");
    expectContains(report, "prompt: Enter text:\n");
    const auto error = parseScript("; comment\n!scr bad\n", "text.scr");
    ASSERT_TRUE(std::holds_alternative<ParseError>(error));
    EXPECT_EQ(std::get<ParseError>(error).line, 2);
}

TEST(RunLevel1, OrthoDirective) {
    const std::string report = reportOf("!snap off\n!ortho on\nPLINE\n0,0\n!move 10,3\n");
    expectContains(section(report, "final"),
                   "preview:\n  LWPOLYLINE closed=no vertex=0,0 vertex=10,0\n");
    expectContains(section(report, "final"), "snap: off\northo: on\n");
}

// Object snap tracking (docs/adr/0049, points 7 and 8): !otrack switches it
// without a message, !hover acquires and releases, !move never acquires, and
// the report lists the state, the points and the guide only when they differ
// from a new session.
TEST(RunLevel1, HoverAcquiresAndTheReportShowsTheTracking) {
    const std::string drawn = "!osnap end\nLINE\n-100,0\n0,0\n\nLINE\n";
    std::string report = reportOf(drawn + "!hover 0,0\n!move 8,8\n");
    expectContains(report, "pointer: 8,8\nactive snap: none\nstatistics:\n");
    EXPECT_EQ(report.find("tracking"), std::string::npos);

    report = reportOf("!otrack on\n" + drawn + "!move 0,0\n!move 8,8\n");
    expectContains(report, "pointer: 8,8\nactive snap: none\ntracking: on\nstatistics:\n");
    EXPECT_EQ(report.find('<'), std::string::npos);  // no message in the history

    report = reportOf("!otrack on\n" + drawn + "!hover 0,0\n!move 8,8\n");
    expectContains(report,
                   "pointer: 8,8\nactive snap: none\ntracking: on\nacquired:\n  0,0\n"
                   "active tracking: Horizontal 8,0 from 0,0\nstatistics:\n");
    expectContains(reportOf("!otrack on\n" + drawn + "!hover 0,0\n!move 7,8\n"),
                   "active tracking: Vertical 0,8 from 0,0\n");
    expectContains(reportOf("!otrack on\n" + drawn + "!hover 0,0\n!hover 0,0\n!move 8,8\n"),
                   "active snap: none\ntracking: on\nstatistics:\n");
    expectContains(reportOf("!otrack on\n" + drawn + "!hover 0,0\n!otrack off\n!move 8,8\n"),
                   "pointer: 8,8\nactive snap: none\nstatistics:\n");
}

TEST(RunLevel1, TheReportShowsACrossingAndAPolarCrossing) {
    const std::string drawn = "!otrack on\n!osnap end\nLINE\n0,0\n18,18\n\n";
    expectContains(reportOf(drawn + "LINE\n!hover 0,0\n!hover 18,18\n!move 9,9\n"),
                   "acquired:\n  0,0\n  18,18\nactive tracking: Crossing 0,18\n");
    expectContains(reportOf(drawn + "!polar on\nLINE\n-20,4\n!hover 18,18\n!move 16,6\n"),
                   "acquired:\n  18,18\nactive tracking: Polar crossing 18,4\n");
}

TEST(RunLevel1, UndoAndRedoNamesInOrder) {
    const std::string report =
        reportOf("PLINE\n0,0\n10,0\n\nPLINE\n0,5\n10,5\n\n!click 5,0\nERASE\nU\n");
    const std::string final = section(report, "final");
    expectContains(final, "undo:\n  Polyline\n  Polyline\nredo:\n  Erase\n");
}

TEST(RunLevel1, EntitiesAreListedByIdentifier) {
    // Undo and redo of the first polyline move it to the end of the
    // document; the report still lists it first.
    const std::string report =
        reportOf("PLINE\n0,0\n10,0\n\nPLINE\n0,5\n10,5\n\n!click 5,0\nERASE\nU\n");
    expectContains(section(report, "final"),
                   "entities:\n"
                   "  257 LWPOLYLINE closed=no vertex=0,0 vertex=10,0\n"
                   "  258 LWPOLYLINE closed=no vertex=0,5 vertex=10,5\n"
                   "messages:");
}

TEST(RunLevel1, TwoDocumentsWriteDocumentsWithTheActiveMarked) {
    const std::string report = reportOf("LINE\n0,0\n10,0\n\n!report\nNEW\n");
    // One document: no field.
    EXPECT_EQ(section(report, "report 1").find("documents:"), std::string::npos);
    const std::string final = section(report, "final");
    expectContains(final, "documents: Drawing1.cadx, Drawing2.cadx (active)\n");
    // Every other field is the active document's, the new empty drawing;
    // the history of the command line is one for both.
    expectContains(final, "entities:\nmessages:\n  Command: NEW\nprompt: Command:\n");
    expectContains(final, "undo:\nredo:\n");
}

TEST(RunLevel1, ANewDocumentKeepsViewDrawingAidsAndScriptSequences) {
    // The pick box of !view, 30 units, and the switches stay as the window
    // keeps them at level 2.
    const std::string report = reportOf(
        "!view 0,0 10 800x600\n!snap off\n!scr on\nNEW\nPLINE\n0,0\n100,0\n\n"
        "!click 50,20\n!report\nTEXT\n0,0\n\n\nOne\n");
    expectContains(section(report, "report 1"), "selection: 257\n");
    expectContains(section(report, "report 1"), "snap: off\n");
    expectContains(section(report, "final"), "prompt: Command:\n");
}

/// Files in memory, for the file commands of a run.
class MemoryFiles final : public io::FileAccess {
public:
    io::Result<std::string> read(std::string_view name) override {
        const auto found = m_contents.find(std::string{name});
        if (found == m_contents.end()) {
            return io::Error{io::Error::Kind::File, 0, "File not found."};
        }
        return found->second;
    }

    std::optional<io::Error> write(std::string_view name, std::string_view bytes) override {
        m_contents[std::string{name}] = bytes;
        return {};
    }

    [[nodiscard]] bool exists(std::string_view name) const override {
        return m_contents.contains(std::string{name});
    }

private:
    std::map<std::string, std::string> m_contents;
};

TEST(RunLevel1, OpenOfAFileNamedAsTheUntitledDrawingReadsIt) {
    MemoryFiles files;
    const auto bytes = io::writeCadx(core::Document::newDrawing());
    ASSERT_TRUE(bytes.ok());
    ASSERT_FALSE(files.write("Drawing1.cadx", bytes.value()).has_value());
    // The drawing of a new session is Drawing1.cadx without a file: the file
    // of that name is not open, so OPEN reads it into a second document.
    const std::string report = runLevel1(parsed("OPEN\nDrawing1.cadx\n"), {.files = &files});
    const std::string final = section(report, "final");
    expectContains(final,
                   "drawing: Drawing1.cadx\ndocuments: Drawing1.cadx, Drawing1.cadx (active)\n");
    EXPECT_EQ(final.find("is already open"), std::string::npos);
}

// ---- the view for the commands (docs/tappe/0.8.6/PT4-vista-comandi.md) ------

/// The report of `text` with TESTVIEW among the commands.
std::string reportWithView(std::string_view text, io::FileAccess* files = nullptr) {
    cmd::CommandRegistry commands;
    cmd::registerBuiltinCommands(commands);
    cmd::registerViewTestCommand(commands);
    return runLevel1(parsed(text), {.files = files, .commands = &commands});
}

TEST(RunLevel1View, ACommandChangesTheViewAndTheReportShowsIt) {
    const std::string report =
        reportWithView("!report\nTESTVIEW\n5.5,-3\n!report\n!view 1,2 0.25 320x200\n!report\n"
                       "TESTVIEW\n7,8\n");
    // The view of the start, or of !view, writes no field.
    EXPECT_EQ(section(report, "report 1").find("view:"), std::string::npos);
    expectContains(section(report, "report 2"), "ortho: off\nview: 5.5,-3 10 800x600\npointer:");
    EXPECT_EQ(section(report, "report 3").find("view:"), std::string::npos);
    expectContains(section(report, "final"), "view: 7,8 10 320x200\n");
    // Nothing to undo: the view is not part of the drawing.
    expectContains(section(report, "final"), "undo:\nredo:\n");
}

TEST(RunLevel1View, TheNewPixelSizeChangesWhatAClickPicks) {
    // The pick box is 3 pixels: 3 units at first, 30 at 10 units per pixel.
    const std::string drawn = "PLINE\n0,0\n100,0\n\n";
    expectContains(reportWithView(drawn + "!click 50,20\n"), "selection: none\n");
    expectContains(reportWithView(drawn + "TESTVIEW\n0,0\n!click 50,20\n"), "selection: 257\n");
}

TEST(RunLevel1View, TenPreviousViewsThenNone) {
    std::string text = "!view 0,0 1 800x600\n";
    for (int change = 1; change <= 11; ++change) {
        text += "TESTVIEW\n" + std::to_string(change) + ",0\n";
    }
    std::string back;
    for (int step = 1; step <= 10; ++step) {
        back += "TESTVIEW\nP\n!report\n";
    }
    const std::string report = reportWithView(text + back + "TESTVIEW\nP\n");
    for (int step = 1; step <= 10; ++step) {
        // The view of the start was the oldest of eleven: dropped.
        const std::string shown = section(report, "report " + std::to_string(step));
        expectContains(shown, "view: " + std::to_string(11 - step) + ",0 10 800x600\n");
        EXPECT_EQ(shown.find("No previous view."), std::string::npos);
    }
    const std::string final = section(report, "final");
    expectContains(final, "  No previous view.\n");
    expectContains(final, "view: 1,0 10 800x600\n");
}

TEST(RunLevel1View, AViewDirectiveIsNotAPreviousView) {
    const std::string report =
        reportWithView("!view 1,1 2 800x600\nTESTVIEW\nP\n!report\nTESTVIEW\n5,5\n"
                       "!view 3,3 4 800x600\nTESTVIEW\nP\n");
    const std::string first = section(report, "report 1");
    expectContains(first, "  No previous view.\n");
    // Nothing was restored: the view did not change.
    EXPECT_EQ(first.find("view:"), std::string::npos);
    expectContains(section(report, "final"), "view: 1,1 2 800x600\n");
}

TEST(RunLevel1View, EachDocumentHasItsView) {
    MemoryFiles files;
    const auto bytes = io::writeCadx(core::Document::newDrawing());
    ASSERT_TRUE(bytes.ok());
    ASSERT_FALSE(files.write("plan.cadx", bytes.value()).has_value());
    const std::string report = reportWithView(
        "OPEN\nplan.cadx\nTESTVIEW\n5,5\nNEW\n!report\nTESTVIEW\nP\nTESTVIEW\n9,9\n!report\n"
        "OPEN\nplan.cadx\n!report\nTESTVIEW\nP\n",
        &files);
    // A new document takes the view of the one left, not its previous views.
    expectContains(section(report, "report 1"), "view: 5,5 10 800x600\n");
    expectContains(section(report, "report 2"), "  No previous view.\n");
    expectContains(section(report, "report 2"), "view: 9,9 10 800x600\n");
    // The document already open comes back with its own.
    expectContains(section(report, "report 3"), "plan.cadx (active)");
    expectContains(section(report, "report 3"), "view: 5,5 10 800x600\n");
    expectContains(section(report, "final"), "view: 0,0 1 800x600\n");
}

TEST(WriteState, SnapModesOffAreListed) {
    core::Document document;
    edit::Editor editor(document);
    cmd::CommandRegistry registry;
    cmd::registerBuiltinCommands(registry);
    cmd::CommandRunner runner(registry, editor);
    cmd::DrawingAids aids;
    aids.snapModes.midpoint = false;
    aids.snapModes.center = false;
    runner.setDrawingAids(aids);
    std::string out;
    writeState({"final", editor, runner, runner.documentFile(), {}, std::nullopt, {}}, out);
    // Perpendicular, tangent and quadrant start off (docs/adr/0033, point 6).
    expectContains(out, "snap: on, modes off: midpoint center perpendicular tangent quadrant\n");
}

TEST(WriteState, AllSnapModesOnAreSilentAtTheDefaultAndNamedWhenNoneIsOff) {
    core::Document document;
    edit::Editor editor(document);
    cmd::CommandRegistry registry;
    cmd::registerBuiltinCommands(registry);
    cmd::CommandRunner runner(registry, editor);
    std::string defaults;
    writeState({"final", editor, runner, runner.documentFile(), {}, std::nullopt, {}}, defaults);
    expectContains(defaults, "snap: on\n");
    EXPECT_EQ(defaults.find("modes off"), std::string::npos);

    cmd::DrawingAids aids;
    aids.snapModes = core::SnapModes{true, true, true, true, true, true, true, true};
    runner.setDrawingAids(aids);
    std::string all;
    writeState({"final", editor, runner, runner.documentFile(), {}, std::nullopt, {}}, all);
    expectContains(all, "snap: on, modes off: none\n");
}

TEST(SnapModeNames, EveryModeOnce) {
    std::vector<std::string_view> names;
    for (const SnapModeName& mode : snapModeNames()) {
        names.push_back(mode.name);
    }
    EXPECT_EQ(names, (std::vector<std::string_view>{"endpoint", "midpoint", "center", "insertion",
                                                    "intersection", "perpendicular", "tangent",
                                                    "quadrant"}));
}

TEST(RunLevel1, OsnapDirectiveSetsExactlyTheListedModes) {
    // Only the quadrant is on; the snap itself (!snap) stays on.
    const std::string report = reportOf("!osnap qua\n");
    expectContains(section(report, "final"),
                   "snap: on, modes off: endpoint midpoint center insertion intersection "
                   "perpendicular tangent\n");
    // Several modes, with the abbreviations of the catalogue.
    const std::string several = reportOf("!osnap end,mid,cen,ins,int,per,tan,qua\n");
    expectContains(section(several, "final"), "snap: on, modes off: none\n");
    // None switches every mode off, and the next directive replaces the set.
    const std::string none = reportOf("!osnap none\n");
    expectContains(section(none, "final"),
                   "snap: on, modes off: endpoint midpoint center insertion intersection "
                   "perpendicular tangent quadrant\n");
    const std::string replaced = reportOf("!osnap none\n!osnap end\n");
    expectContains(section(replaced, "final"),
                   "snap: on, modes off: midpoint center insertion intersection perpendicular "
                   "tangent quadrant\n");
}

TEST(RunLevel1, OsnapDirectiveGivesNoMessageAndLeavesSnapAlone) {
    const std::string report = reportOf("!osnap none\n!report\n");
    expectContains(section(report, "final"), "messages:");
    EXPECT_EQ(report.find("osnap"), std::string::npos);
    // !snap off stays off after !osnap, and !osnap does not switch it back on.
    const std::string off = reportOf("!snap off\n!osnap qua\n");
    expectContains(section(off, "final"),
                   "snap: off, modes off: endpoint midpoint center insertion intersection "
                   "perpendicular tangent\n");
    const std::string on = reportOf("!osnap qua\n!snap off\n!snap on\n");
    expectContains(section(on, "final"), "snap: on, modes off: endpoint");
}

TEST(RunLevel1, OsnapQuadrantFindsTheQuadrantOfACircle) {
    const std::string drawn = "CIRCLE\n0,0\n10\nLINE\n";
    // The quadrant mode starts off: the circle gives its centre at most.
    EXPECT_EQ(reportOf(drawn + "!move 10.1,0\n").find("active snap: Quadrant"), std::string::npos);
    expectContains(section(reportOf(drawn + "!osnap qua\n!move 10.1,0\n"), "final"),
                   "active snap: Quadrant 10,0\n");
    // Switched off again: no quadrant.
    EXPECT_EQ(
        reportOf(drawn + "!osnap qua\n!osnap none\n!move 10.1,0\n").find("active snap: Quadrant"),
        std::string::npos);
}

// docs/adr/0037, point 4.2: the run stops before the first line typed at
// "Command:" that the runner would answer with "Unknown command".
TEST(RunLevel1UntilUnknownCommand, UnknownCommandAtCommandIsTheFrontier) {
    const PrefixRun run =
        runLevel1UntilUnknownCommand(parsed("; c\nPL\n0,0\n10,0\n\n xyz \n0,0\n"));
    EXPECT_EQ(run.frontier, (std::optional<Frontier>{Frontier{6, "unknown command xyz"}}));
    // The report as if the script ended there; PL is an alias of PLINE.
    EXPECT_EQ(run.report, reportOf("PL\n0,0\n10,0\n\n"));
}

TEST(RunLevel1UntilUnknownCommand, OtherLinesAreNoFrontier) {
    // An answer to a question of a running command, U, REDO, an empty line
    // that repeats the last command, the runner's own UNDO.
    constexpr std::string_view kText =
        "PLINE\nXYZ\n0,0\n10,0\n\nu\n REDO \nUNDO\nredo\n\nLINE\nXYZ\n!esc\n";
    const Script script = parsed(kText);
    const PrefixRun run = runLevel1UntilUnknownCommand(script);
    EXPECT_EQ(run.frontier, std::nullopt);
    EXPECT_EQ(run.report, runLevel1(script));
    // Without a command running, the same line is the frontier.
    const PrefixRun idle = runLevel1UntilUnknownCommand(parsed("XYZ\n"));
    EXPECT_EQ(idle.frontier, (std::optional<Frontier>{Frontier{1, "unknown command XYZ"}}));
    EXPECT_EQ(idle.report, reportOf(""));
}

TEST(RunLevel1UntilUnknownCommand, WithoutUnknownCommandTheSameReport) {
    constexpr std::string_view kText = "PLINE\n0,0\n10,0\n\n!report\nLINE\n0,0\n5,5\n\n";
    const Script script = parsed(kText);
    const PrefixRun run = runLevel1UntilUnknownCommand(script);
    EXPECT_EQ(run.frontier, std::nullopt);
    EXPECT_EQ(run.report, runLevel1(script));
}

}  // namespace
}  // namespace tg::script
