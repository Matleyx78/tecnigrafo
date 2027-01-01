// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/script/case_check.hpp"

#include "../io/dwg_build.hpp"
#include "nlohmann_json/json.hpp"
#include "tg/mcp/session.hpp"
#include "tg/mcp/tool.hpp"
#include "tg/script/question_extension.hpp"
#include "tg/script/questions.hpp"
#include "tg/script/script.hpp"

#include <gtest/gtest.h>

#include <any>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::script {
namespace {

namespace fs = std::filesystem;

const fs::path kOutput{TG_SCRIPT_TEST_OUTPUT};

// A PLINE of one segment and its report, written by hand.
constexpr std::string_view kScript = "PLINE\n0,0\n10,0\n\n";
constexpr std::string_view kReport =
    "tecnigrafo-report 1\n"
    "\n"
    "[final]\n"
    "entities:\n"
    "  257 LWPOLYLINE closed=no vertex=0,0 vertex=10,0\n"
    "messages:\n"
    "  Command: PLINE\n"
    "  Specify start point: 0,0\n"
    "  Specify next point or [Arc/Undo]: 10,0\n"
    "  Specify next point or [Arc/Undo]:\n"
    "prompt: Command:\n"
    "preview:\n"
    "selection: none\n"
    "rectangle: none\n"
    "undo:\n"
    "  Polyline\n"
    "redo:\n"
    "snap: on\n"
    "ortho: off\n"
    "pointer: none\n"
    "active snap: none\n"
    "statistics:\n"
    "  LWPOLYLINE 1\n";

std::string readFile(const fs::path& path) {
    const std::ifstream file(path, std::ios::binary);
    // Not std::istreambuf_iterator: GCC 13 at -O3 warns of a false null
    // dereference in it (-Wnull-dereference).
    std::ostringstream bytes;
    bytes << file.rdbuf();
    return std::move(bytes).str();
}

void writeFile(const fs::path& path, std::string_view text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

/// A case folder with these files, empty of anything else.
fs::path makeCase(const std::string& name, const std::map<std::string, std::string>& files) {
    const fs::path folder = kOutput / "cases" / name;
    fs::remove_all(folder);
    fs::create_directories(folder);
    for (const auto& [file, text] : files) {
        writeFile(folder / file, text);
    }
    return folder;
}

struct Result {
    int code{0};
    std::string output;
};

Result check(const fs::path& folder, bool pending = false, bool earlyChecks = true,
             const QuestionExtensions& extensions = {}) {
    std::ostringstream out;
    const fs::path output = kOutput / "obtained" / folder.filename();
    fs::remove_all(output);
    const int code = checkCase(folder,
                               {.pending = pending,
                                .earlyChecks = earlyChecks,
                                .output = output,
                                .extensions = extensions},
                               out);
    return {code, out.str()};
}

void expectContains(const std::string& text, std::string_view part) {
    EXPECT_NE(text.find(part), std::string::npos) << "missing: " << part << "\nin:\n" << text;
}

std::string replaced(std::string_view text, std::string_view from, std::string_view to) {
    std::string result{text};
    const std::size_t at = result.find(from);
    EXPECT_NE(at, std::string::npos) << from;
    if (at != std::string::npos) {
        result.replace(at, from.size(), to);
    }
    return result;
}

/// `report` as a reference would write it after one more line, "FUTURE",
/// typed at "Command:": a command the program does not have yet, which
/// draws an entity.
std::string withFuture(std::string_view report) {
    std::string result =
        replaced(report, "prompt: Command:\n", "  Command: FUTURE\nprompt: Command:\n");
    const std::size_t messages = result.find("messages:\n");
    result.insert(messages, "  258 FUTURE center=5,5\n");
    return result;
}

TEST(CheckCase, ScriptThatPasses) {
    const fs::path folder = makeCase(
        "passes", {{"script.tgs", std::string{kScript}}, {"atteso.txt", std::string{kReport}}});
    const Result result = check(folder);
    EXPECT_EQ(result.code, kExitPassed);
    expectContains(result.output, "passed: ");
    EXPECT_EQ(readFile(kOutput / "obtained" / "passes" / kObtainedReport), kReport);
}

TEST(CheckCase, ReadsScriptAcrossMultipleBlocks) {
    const std::string padding = ";" + std::string(20000, 'x') + "\n";
    std::map<std::string, std::string> files;
    files.emplace("script.tgs", padding + std::string{kScript});
    files.emplace("atteso.txt", std::string{kReport});
    const fs::path folder = makeCase("large-input", files);
    const Result result = check(folder, false, false);
    EXPECT_EQ(result.code, kExitPassed) << result.output;
}

TEST(CheckCase, ScriptThatDoesNotPass) {
    std::string expected{kReport};
    expected.replace(expected.find("vertex=10,0"), 11, "vertex=11,0");
    const fs::path folder =
        makeCase("fails", {{"script.tgs", std::string{kScript}}, {"atteso.txt", expected}});
    const Result result = check(folder);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output, "FAILED: ");
    expectContains(result.output, "1 differences");
    expectContains(result.output,
                   "  line 5\n"
                   "    expected:   257 LWPOLYLINE closed=no vertex=0,0 vertex=11,0\n"
                   "    obtained:   257 LWPOLYLINE closed=no vertex=0,0 vertex=10,0\n");
    // The obtained report is written also when the case fails.
    EXPECT_EQ(readFile(kOutput / "obtained" / "fails" / kObtainedReport), kReport);
}

TEST(CheckCase, PendingInvertsTheResult) {
    // Not passed only after the frontier: a command the program does not
    // have yet (docs/adr/0037, point 4.2).
    const fs::path failing = makeCase(
        "pending-fails",
        {{"script.tgs", std::string{kScript} + "FUTURE\n"}, {"atteso.txt", withFuture(kReport)}});
    Result result = check(failing, true);
    EXPECT_EQ(result.code, kExitPassed);
    expectContains(result.output, "pending: ");
    expectContains(result.output, "warning: not passed yet");

    const fs::path passing = makeCase("pending-passes", {{"script.tgs", std::string{kScript}},
                                                         {"atteso.txt", std::string{kReport}}});
    result = check(passing, true);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output,
                   "remove its line from the file of its block in tests/verifica/in-attesa/ "
                   "(delete the file when it lists no more case)\n");
}

// docs/adr/0037, points 4-6: a pending script is compared up to its
// frontier, and a difference before it fails even when pending.
TEST(CheckCase, PendingDifferenceOnlyAfterTheFrontierWaits) {
    const fs::path folder = makeCase(
        "frontier-after",
        {{"script.tgs", std::string{kScript} + "FUTURE\n"}, {"atteso.txt", withFuture(kReport)}});
    const Result result = check(folder, true);
    EXPECT_EQ(result.code, kExitPassed);
    expectContains(result.output, "pending: " + folder.generic_string() + ": ");
    expectContains(result.output,
                   "warning: not passed yet, as expected while it is listed in "
                   "tests/verifica/in-attesa/; as expected up to script.tgs, line 5: unknown "
                   "command FUTURE\n");
    // The report up to the frontier, next to the whole one.
    EXPECT_EQ(readFile(kOutput / "obtained" / "frontier-after" / kObtainedFrontierReport), kReport);
    EXPECT_TRUE(fs::exists(kOutput / "obtained" / "frontier-after" / kObtainedReport));
    // Not pending, the whole report is compared, as before.
    EXPECT_EQ(check(folder).code, kExitFailed);
}

TEST(CheckCase, PendingDifferenceBeforeTheFrontierFails) {
    // #301: a question of LINE written wrong, before a command the program
    // does not have yet.
    const std::string script = "LINE\n0,0\n10,0\n\nFUTURE\n";
    const std::string expected = withFuture(
        "tecnigrafo-report 1\n"
        "\n"
        "[final]\n"
        "entities:\n"
        "  257 LINE start=0,0 end=10,0\n"
        "messages:\n"
        "  Command: LINE\n"
        "  Specify start point: 0,0\n"
        "  Specify next point or [Undo]: 10,0\n"
        "  Specify next point or [Undo]:\n"
        "prompt: Command:\n");
    const fs::path folder =
        makeCase("frontier-before", {{"script.tgs", script}, {"atteso.txt", expected}});
    const Result result = check(folder, true);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output,
                   "FAILED: " + folder.generic_string() +
                       ": differs before the point the program cannot do yet (script.tgs, line 5: "
                       "unknown command FUTURE)\n"
                       "  line 9\n"
                       "    expected:   Specify start point: 0,0\n"
                       "    obtained:   Specify first point: 0,0\n");
    EXPECT_EQ(result.output.find("warning:"), std::string::npos) << result.output;
}

TEST(CheckCase, PendingWithoutFrontierThatFailsIsWrong) {
    std::string wrong{kReport};
    wrong.replace(wrong.find("vertex=10,0"), 11, "vertex=11,0");
    const fs::path folder =
        makeCase("no-frontier", {{"script.tgs", std::string{kScript}}, {"atteso.txt", wrong}});
    Result result = check(folder, true);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output,
                   "FAILED: " + folder.generic_string() +
                       ": fails, but uses nothing the program does not have yet: fix the "
                       "reference, or write \"; cambia con #<issue>\" before the line where the "
                       "behaviour changes (docs/adr/0037)\n"
                       "  line 5\n");
    // Exempt: as before, pending and not passed.
    result = check(folder, true, false);
    EXPECT_EQ(result.code, kExitPassed);
    expectContains(result.output,
                   "warning: not passed yet, as expected while it is listed in "
                   "tests/verifica/in-attesa/\n");
}

TEST(CheckCase, ChangesWithStopsTheComparisonOfAPendingCaseOnly) {
    // The reference says the second polyline changes with #346: its
    // expected echo is not what the program writes today.
    const std::string script = std::string{kScript} + "; cambia con #346\nPLINE\n5,5\n\n";
    const std::string expected = replaced(kReport, "  Specify next point or [Arc/Undo]:\n",
                                          "  Specify next point or [Arc/Undo]:\n"
                                          "  Command: PLINE\n"
                                          "  Specify start point or [Future]: 5,5\n"
                                          "  Specify next point or [Arc/Undo]:\n");
    const fs::path folder =
        makeCase("changes-with", {{"script.tgs", script}, {"atteso.txt", expected}});
    Result result = check(folder, true);
    EXPECT_EQ(result.code, kExitPassed);
    expectContains(result.output, "as expected up to script.tgs, line 5: changes with #346\n");
    // Not pending, the comment changes nothing.
    result = check(folder);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output, "FAILED: " + folder.generic_string() + ": ");
    // Before the comment, a difference still fails.
    const fs::path wrong = makeCase("changes-with-wrong",
                                    {{"script.tgs", script},
                                     {"atteso.txt", replaced(expected, "  Specify start point: 0,0",
                                                             "  Specify first point: 0,0")}});
    result = check(wrong, true);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output,
                   ": differs before the point the program cannot do yet "
                   "(script.tgs, line 5: changes with #346)\n");
}

// A directive the catalogue describes and the program does not have yet is
// the frontier (docs/adr/0037, point 4.1); a malformed line below it still
// makes the case invalid. Skipped once the program has every directive.
TEST(CheckCase, AnnouncedDirectiveIsTheFrontier) {
    std::string announced;
    for (const std::string_view text :
         {"!polar on", "!osnap none", "!scr on", "!hover 0,0", "!otrack on"}) {
        const std::variant<Script, ParseError> parsed = parseScript(text);
        if (const auto* error = std::get_if<ParseError>(&parsed);
            error != nullptr && error->notImplemented) {
            announced = text;
            break;
        }
    }
    if (announced.empty()) {
        GTEST_SKIP() << "the program has every directive of the catalogue";
    }
    const std::string script = std::string{kScript} + announced + "\n";
    const fs::path waiting = makeCase(
        "frontier-directive", {{"script.tgs", script}, {"atteso.txt", std::string{kReport}}});
    Result result = check(waiting, true);
    EXPECT_EQ(result.code, kExitPassed);
    expectContains(result.output, "; as expected up to script.tgs, line 5: ");
    expectContains(result.output, "not implemented yet\n");

    const fs::path wrong = makeCase(
        "frontier-directive-wrong",
        {{"script.tgs", script},
         {"atteso.txt", replaced(kReport, "  Command: PLINE", "  Command: PLINE\n  Extra")}});
    result = check(wrong, true);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output,
                   ": differs before the point the program cannot do yet "
                   "(script.tgs, line 5: ");

    const fs::path malformed =
        makeCase("frontier-malformed",
                 {{"script.tgs", script + "!snap maybe\n"}, {"atteso.txt", std::string{kReport}}});
    result = check(malformed, true);
    EXPECT_EQ(result.code, kExitInvalid);
    expectContains(result.output, "script.tgs, line 6: wrong arguments for !snap");
}

TEST(CheckCase, AnnouncedOsnapModesAreTheFrontier) {
    for (const std::string_view mode : {"nea", "ext", "par"}) {
        const std::string script = std::string{kScript} + "!osnap end," + std::string{mode} + "\n";
        if (std::holds_alternative<Script>(parseScript(script))) {
            continue;
        }
        const fs::path folder = makeCase(
            "frontier-osnap", {{"script.tgs", script}, {"atteso.txt", std::string{kReport}}});
        const Result pending = check(folder, true);
        EXPECT_EQ(pending.code, kExitPassed) << mode;
        expectContains(pending.output, "; as expected up to script.tgs, line 5: ");
        expectContains(pending.output, "the snap mode '" + std::string{mode} +
                                           "' in !osnap is not implemented yet");
    }
}

TEST(CheckCase, LevelTwoCaseIsSkipped) {
    const fs::path folder = makeCase(
        "level2", {{"script.tgs", "!level 2\nPLINE\n!key F8\n"}, {"atteso.txt", "anything"}});
    EXPECT_EQ(check(folder).code, kExitNeedsLevel2);
    EXPECT_EQ(check(folder, true).code, kExitNeedsLevel2);
    EXPECT_FALSE(fs::exists(kOutput / "obtained" / "level2" / kObtainedReport));
}

TEST(CheckCase, InvalidCasesFailEvenWhenPending) {
    const fs::path malformed = makeCase(
        "malformed",
        {{"script.tgs", "PLINE\n!foo\n"}, {"atteso.txt", "messages:\n  Command: PLINE\n"}});
    const fs::path empty = makeCase("empty", {});
    const fs::path both =
        makeCase("both", {{"script.tgs", ""}, {"atteso.txt", ""}, {"domande.tgq", ""}});
    const fs::path noExpected = makeCase("no-expected", {{"script.tgs", "PLINE\n"}});
    const fs::path badQuestions = makeCase("bad-questions", {{"domande.tgq", "? volume A -> 1\n"}});
    for (const fs::path& folder :
         {malformed, empty, both, noExpected, badQuestions, kOutput / "cases" / "does-not-exist"}) {
        for (const bool pending : {false, true}) {
            const Result result = check(folder, pending);
            EXPECT_EQ(result.code, kExitInvalid) << folder;
            expectContains(result.output, "INVALID: ");
        }
    }
    expectContains(check(malformed).output, "script.tgs, line 2: unknown directive '!foo'");
}

// The early checks (docs/adr/0037, points 2, 3 and 9): a case with the wrong
// form is invalid before it runs, also when pending; a pending case marked
// "esente" runs without them, as before. That --no-early-checks needs
// --pending is checked on tecnigrafo-script itself (tests/CMakeLists.txt).
TEST(CheckCase, WrongFormIsInvalidEvenWhenPending) {
    // An empty line after the finished PLINE, without its echo.
    const std::string script = std::string{kScript} + "\n";
    std::string wrong{kReport};
    wrong.replace(wrong.find("vertex=10,0"), 11, "vertex=11,0");
    const fs::path noEcho =
        makeCase("form-no-echo", {{"script.tgs", script}, {"atteso.txt", wrong}});
    const fs::path crlf = makeCase("form-crlf", {{"script.tgs", "PLINE\r\n0,0\r\n10,0\r\n\r\n"},
                                                 {"atteso.txt", std::string{kReport}}});
    const fs::path questions =
        makeCase("form-questions",
                 {{"domande.tgq", "A = LWPOLYLINE vertex=0,0 vertex=10,0\n? length A -> 12\n\n"}});
    for (const bool pending : {false, true}) {
        Result result = check(noEcho, pending);
        EXPECT_EQ(result.code, kExitInvalid);
        expectContains(result.output,
                       "INVALID: " + noEcho.generic_string() +
                           ": script.tgs, line 5: no echo of this line in the messages of "
                           "atteso.txt (an empty line is Enter: at Command: it repeats the last "
                           "command)\n");
        // Nothing ran: no obtained report.
        EXPECT_FALSE(fs::exists(kOutput / "obtained" / "form-no-echo" / kObtainedReport));

        result = check(crlf, pending);
        EXPECT_EQ(result.code, kExitInvalid);
        expectContains(result.output,
                       ": script.tgs, line 1: carriage return: lines end with LF only\n");

        result = check(questions, pending);
        EXPECT_EQ(result.code, kExitInvalid);
        expectContains(result.output, ": domande.tgq, line 3: empty line at the end of the file\n");
    }

    // Exempt: the pending case runs as before, and is not passed.
    Result result = check(noEcho, true, false);
    EXPECT_EQ(result.code, kExitPassed);
    expectContains(result.output, "pending: ");
    expectContains(result.output, "warning: not passed yet");
    result = check(questions, true, false);
    EXPECT_EQ(result.code, kExitPassed);
    expectContains(result.output, "  line 2\n    expected: 12\n    obtained: 10\n");
    // With the form of a case right, exempt or not gives the same result.
    const fs::path passing = makeCase(
        "form-right", {{"script.tgs", std::string{kScript}}, {"atteso.txt", std::string{kReport}}});
    EXPECT_EQ(check(passing, true, false).code, kExitFailed);
    EXPECT_EQ(check(passing, true).code, kExitFailed);
}

// What the specifications describe and the program does not have yet is a
// case not passed, not an invalid one: pending, it waits for its package
// without stopping the CI; not pending, it fails (docs/verifica/casi.md).
//
// A form that the program already has is left out, the way file_test.cpp
// leaves out a DXF drawing that io does not read yet: so the package that
// realizes it does not have to touch this test. It counts as realized only if
// the file is read; any other error is checked here, as an invalid case would
// fail the exit codes. If the program has all of them, the test is skipped.
TEST(CheckCase, SyntaxOfTheCatalogueNotRealizedYetIsNotPassed) {
    struct Form {
        std::string name;
        std::string file;
        std::string text;
    };

    const std::string drawing = "A = LWPOLYLINE vertex=0,0 vertex=10,0\n";
    const std::vector<Form> forms{
        {"announced-directive", "script.tgs", "PLINE\n!scr on\n"},
        {"announced-mode", "domande.tgq", drawing + "? snaps A modes=quadrant -> none\n"},
        {"announced-argument", "domande.tgq", drawing + "? snap 5,0 aperture=1 from=1,1 -> none\n"},
        {"announced-nearest", "domande.tgq", "? snap 0,0 aperture=1 modes=nea -> none\n"},
        {"announced-text-face", "domande.tgq", "? text-width \"A\" face=bold -> 1\n"},
        {"announced-metrics-face", "domande.tgq",
         "? font-metrics face=italic -> ascent=1 descent=0\n"},
    };
    int checked = 0;
    for (const Form& form : forms) {
        const bool isScript = form.file == "script.tgs";
        const bool realized =
            isScript ? std::holds_alternative<Script>(parseScript(form.text))
                     : std::holds_alternative<std::vector<Answer>>(answerQuestions(form.text));
        if (realized) {
            continue;
        }
        ++checked;
        std::map<std::string, std::string> files{{form.file, form.text}};
        if (isScript) {
            // The echo of the first line, so that the early checks pass.
            files.emplace("atteso.txt", "messages:\n  Command: PLINE\n");
        }
        const fs::path folder = makeCase(form.name, files);

        const Result failing = check(folder);
        EXPECT_EQ(failing.code, kExitFailed) << form.name;
        expectContains(failing.output, "FAILED: ");
        expectContains(failing.output, ": not implemented yet: ");
        expectContains(failing.output, "is not implemented yet");

        const Result pending = check(folder, true);
        EXPECT_EQ(pending.code, kExitPassed) << form.name;
        expectContains(pending.output, "pending: ");
        expectContains(pending.output, ": not implemented yet: ");
        expectContains(pending.output, "warning: not passed yet");
    }
    if (checked == 0) {
        GTEST_SKIP() << "the program already has all the syntax that the catalogue announced";
    }
}

TEST(CheckCase, StageEightOneAnnouncedQuestionsArePending) {
    constexpr std::string_view kDxf =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\nEOF\n";
    const std::string definitions =
        "D = DXF file=drawing.dxf\n"
        "A = LINE start=0,0 end=10,0\n"
        "H = HATCH pattern=\"SOLID\" solid=yes loop=external+polyline vertex=0,0 vertex=1,0 "
        "vertex=1,1 vertex=0,1\n";
    constexpr std::array<std::string_view, 5> kForms{
        "grid D", "attdisp D", "properties A", "set-property A width=1", "pattern-lines H",
    };
    for (const std::string_view form : kForms) {
        SCOPED_TRACE(form);
        const std::string questions = definitions + "? " + std::string{form} + " -> none\n";
        const std::map<std::string, std::string> files{
            {"domande.tgq", questions},
            {"drawing.dxf", std::string{kDxf}},
        };
        const fs::path folder = makeCase("announced-0.8.1-question", files);
        const Result ordinary = check(folder);
        ASSERT_NE(ordinary.code, kExitInvalid) << ordinary.output;
        if (ordinary.output.find("error: question not implemented yet") == std::string::npos) {
            continue;  // The package implementing this question has merged.
        }
        EXPECT_EQ(ordinary.code, kExitFailed);
        const Result pending = check(folder, true);
        EXPECT_EQ(pending.code, kExitPassed);
        expectContains(pending.output, "pending: ");
    }
}

TEST(CheckCase, AnnouncedQuestionsCanWaitButUnknownQuestionsStayInvalid) {
    const std::string drawing =
        "A = LINE start=0,0 end=10,0\n"
        "P = LWPOLYLINE vertex=0,0 vertex=0,10\n";
    // Stage 0.7 questions, those announced for package PT32 of stage 0.8
    // (docs/tappe/fuori-tappa/F9-domande-pedit.md), whose sources must be
    // polylines once realized, and those announced for package PT43
    // (docs/tappe/fuori-tappa/F12-annuncio-domande-contorni.md).
    const std::vector<std::string> forms{
        "transform A move 1,2", "grips A",         "grip A 0,0 1,2",
        "to-polyline A",        "reverse P",       "pedit-join P A fuzz=1",
        "hatch-boundary 5,5",   "hatch-contours A"};
    int checked = 0;
    for (const std::string& form : forms) {
        std::string text = drawing;
        text += "? ";
        text += form;
        text += " -> none\n";
        const auto answers = answerQuestions(text);
        ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(answers)) << form;
        const auto& list = std::get<std::vector<Answer>>(answers);
        ASSERT_EQ(list.size(), 1U);
        // A realized question is covered by its package; do not freeze the
        // catalogue in its current, unimplemented state.
        if (list[0].actual != "error: question not implemented yet") {
            continue;
        }
        ++checked;
        const fs::path folder = makeCase("announced-question", {{"domande.tgq", text}});
        const Result failing = check(folder);
        EXPECT_EQ(failing.code, kExitFailed) << form;
        expectContains(failing.output, "question not implemented yet");
        const Result pending = check(folder, true);
        EXPECT_EQ(pending.code, kExitPassed) << form;
        expectContains(pending.output, "pending: ");
    }
    for (const std::string_view name : {"transformx", "hatch-boundaries"}) {
        std::string unknownText = drawing;
        unknownText += "? ";
        unknownText += name;
        unknownText += " A -> none\n";
        const fs::path unknown = makeCase("unknown-question", {{"domande.tgq", unknownText}});
        for (const bool pending : {false, true}) {
            const Result result = check(unknown, pending);
            EXPECT_EQ(result.code, kExitInvalid) << name;
            expectContains(result.output, "unknown question '" + std::string(name) + "'");
        }
    }
    if (checked == 0) {
        GTEST_SKIP() << "the program already answers all the announced questions";
    }
}

// The definition BLOCK-IMPORT and the questions import-* are announced for
// package PT19 of stage 0.8 (docs/tappe/fuori-tappa/F11): a case using them
// waits for the package, while an unknown definition or question keeps the
// case invalid. What PT19 has realized is left out, as above.
TEST(CheckCase, AnnouncedBlockImportCanWaitButUnknownFormsStayInvalid) {
    struct Form {
        std::string name;
        std::string text;
        std::string message;
    };

    const std::string drawing = "A = LINE start=0,0 end=10,0\n";
    std::vector<Form> forms{{"announced-block-import",
                             "I = BLOCK-IMPORT file=pezzo.dxf target-units=6\n? length A -> 10\n",
                             "is not implemented yet"}};
    const std::vector<std::string> questions{
        "import-error A",     "import-definition A",  "import-nested A",     "import-layers A",
        "import-linetypes A", "import-text-styles A", "import-dim-styles A", "import-unit-factor A",
        "import-next-id A",   "import-groups A 101"};
    for (const std::string& question : questions) {
        std::string text = drawing;
        text += "? ";
        text += question;
        text += " -> none\n";
        forms.push_back({"announced-" + question.substr(0, question.find(' ')), std::move(text),
                         "question not implemented yet"});
    }
    int checked = 0;
    for (const Form& form : forms) {
        const auto answers = answerQuestions(form.text);
        const auto* list = std::get_if<std::vector<Answer>>(&answers);
        const auto* failure = std::get_if<ParseError>(&answers);
        const bool waiting = (list != nullptr && list->size() == 1 &&
                              (*list)[0].actual == "error: question not implemented yet") ||
                             (failure != nullptr && failure->notImplemented);
        // A form realized by PT19 is covered by its package.
        if (!waiting) {
            continue;
        }
        ++checked;
        const fs::path folder = makeCase(form.name, {{"domande.tgq", form.text}});
        const Result failing = check(folder);
        EXPECT_EQ(failing.code, kExitFailed) << form.name;
        expectContains(failing.output, form.message);
        const Result pending = check(folder, true);
        EXPECT_EQ(pending.code, kExitPassed) << form.name;
        expectContains(pending.output, "pending: ");
    }

    const std::vector<std::pair<std::string, std::string>> unknown{
        {"I = BLOCK-IMPORTS file=pezzo.dxf\n", "unknown entity type 'BLOCK-IMPORTS'"},
        {drawing + "? import-entity A -> none\n", "unknown question 'import-entity'"},
    };
    for (const auto& [text, message] : unknown) {
        const fs::path folder = makeCase("unknown-import", {{"domande.tgq", text}});
        for (const bool pending : {false, true}) {
            const Result result = check(folder, pending);
            EXPECT_EQ(result.code, kExitInvalid) << text;
            expectContains(result.output, message);
        }
    }
    if (checked == 0) {
        GTEST_SKIP() << "the program already has BLOCK-IMPORT and the import-* questions";
    }
}

TEST(CheckCase, Questions) {
    const fs::path passing =
        makeCase("questions-pass",
                 {{"domande.tgq", "A = LWPOLYLINE vertex=0,0 vertex=10,0\n? length A -> 10\n"}});
    EXPECT_EQ(check(passing).code, kExitPassed);
    EXPECT_EQ(readFile(kOutput / "obtained" / "questions-pass" / kObtainedAnswers),
              "A = LWPOLYLINE vertex=0,0 vertex=10,0\n? length A -> 10\n");

    const fs::path failing =
        makeCase("questions-fail",
                 {{"domande.tgq", "A = LWPOLYLINE vertex=0,0 vertex=10,0\n? length A -> 12\n"}});
    const Result result = check(failing);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output, "  line 2\n    expected: 12\n    obtained: 10\n");
    EXPECT_EQ(readFile(kOutput / "obtained" / "questions-fail" / kObtainedAnswers),
              "A = LWPOLYLINE vertex=0,0 vertex=10,0\n? length A -> 10\n");
    EXPECT_EQ(check(failing, true).code, kExitFailed);
}

TEST(CheckCase, PendingQuestionsCompareBeforeFrontierAndAfterSkippedAnswers) {
    const std::string drawing = "A = LINE start=0,0 end=10,0\n";
    const fs::path wrong = makeCase(
        "question-prefix-wrong",
        {{"domande.tgq", drawing + "? length A -> 12\n; cambia con #346\n? length A -> 13\n"}});
    const Result failed = check(wrong, true);
    EXPECT_EQ(failed.code, kExitFailed);
    expectContains(failed.output, "differs before the point the program cannot do yet");
    expectContains(failed.output, "  line 2\n    expected: 12\n    obtained: 10\n");
    EXPECT_EQ(check(wrong, true, false).code, kExitPassed);

    const fs::path future =
        makeCase("question-prefix-future",
                 {{"domande.tgq", drawing + "? length A -> 10\n; cambia con #346\nmalformed\n"}});
    EXPECT_EQ(check(future, true).code, kExitPassed);
    EXPECT_EQ(check(future).code, kExitInvalid);
    expectContains(check(future, true).output, "domande.tgq, line 3: changes with #346");

    const std::string skipped = "? intersections A A -> none\n";
    const auto parsed = answerQuestions(drawing + skipped);
    ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(parsed));
    if (std::get<std::vector<Answer>>(parsed)[0].actual != "error: question not implemented yet") {
        return;  // The realized question is covered by its own package.
    }
    const fs::path pending =
        makeCase("question-skipped", {{"domande.tgq", drawing + skipped + "? length A -> 10\n"}});
    EXPECT_EQ(check(pending, true).code, kExitPassed);
    const fs::path after =
        makeCase("after-skipped", {{"domande.tgq", drawing + skipped + "? length A -> 12\n"}});
    EXPECT_EQ(check(after, true).code, kExitFailed);
    expectContains(check(after, true).output, "differs before the point the program cannot do yet");
}

TEST(CheckCase, AnnouncedDwgWritingQuestionsArePending) {
    const std::string drawing = io::dwg::testing::DwgBuild{}.build();
    for (const std::string_view question :
         {"rebuild W -> same", "losses W as=dxf -> none", "roundtrip W -> identical"}) {
        SCOPED_TRACE(question);
        const std::string questions =
            "W = DWG file=drawing.dwg\n? " + std::string{question} + "\n? version W -> AC1032\n";
        const fs::path folder = makeCase("announced-dwg-writing",
                                         {{"domande.tgq", questions}, {"drawing.dwg", drawing}});

        const Result ordinary = check(folder);
        EXPECT_EQ(ordinary.code, kExitFailed);
        expectContains(ordinary.output, "question not implemented yet");

        const Result pending = check(folder, true);
        EXPECT_EQ(pending.code, kExitPassed);
        expectContains(pending.output, "pending: ");
    }
}

TEST(CheckCase, MalformedDwgWritingQuestionsStayInvalid) {
    const std::string drawing = io::dwg::testing::DwgBuild{}.build();
    for (const std::string_view question :
         {"rebuild W types=LINE, -> same", "losses W as=dwg2007 -> none",
          "roundtrip W as=dwg2007 -> identical"}) {
        SCOPED_TRACE(question);
        const std::string questions = "W = DWG file=drawing.dwg\n? " + std::string{question} + "\n";
        const fs::path folder = makeCase("malformed-dwg-writing",
                                         {{"domande.tgq", questions}, {"drawing.dwg", drawing}});

        for (const bool pending : {false, true}) {
            const Result result = check(folder, pending);
            EXPECT_EQ(result.code, kExitInvalid);
            expectContains(result.output, "wrong arguments");
        }
    }
}

/// "P = PROBE <words>" and its questions, for the cases with an extension.
class ProbeExtension final : public QuestionExtension {
public:
    [[nodiscard]] std::optional<std::variant<std::any, ExtensionError>> define(
        std::string_view text, const ExtensionContext& /*context*/) const override {
        constexpr std::string_view kType = "PROBE ";
        if (!text.starts_with(kType)) {
            return std::nullopt;
        }
        return std::any{std::string{text.substr(kType.size())}};
    }

    [[nodiscard]] std::optional<ExtensionQuestion> question(std::string_view name) const override {
        if (name == "probe-words" || name == "probe-entity" || name == "probe-maybe") {
            return ExtensionQuestion{};
        }
        if (name == "probe-items") {
            return ExtensionQuestion{AnswerOrder::Any, true};
        }
        if (name == "probe-announced") {
            return ExtensionQuestion{AnswerOrder::Fixed, false};
        }
        return std::nullopt;
    }

    [[nodiscard]] std::variant<std::string, ExtensionError, NotYet> answer(
        std::string_view name, std::span<const std::string_view> arguments,
        const std::function<const std::any*(std::string_view)>& object,
        const ExtensionContext& context) const override {
        if (name == "probe-maybe") {
            return NotYet{};
        }
        if (name == "probe-entity") {
            const std::optional<core::EntityId> id =
                arguments.size() == 1 ? context.entity(arguments.front()) : std::nullopt;
            if (!id) {
                return ExtensionError{"expected the name of an entity"};
            }
            return context.entityName(*id);
        }
        const std::any* found = arguments.size() == 1 ? object(arguments.front()) : nullptr;
        if (found == nullptr) {
            return ExtensionError{"expected the name of a PROBE"};
        }
        return std::any_cast<const std::string&>(*found);
    }
};

/// The questions of a case after "P = PROBE a; b" and what its check gives.
struct ExtensionCase {
    std::string_view name;
    std::string_view questions;
    int code;
    std::string_view output;
    int pendingCode;
    std::string_view pendingOutput;
};

constexpr std::array<ExtensionCase, 11> kExtensionCases{{
    {"extension-right", "? probe-words P -> a; b\n? probe-items P -> b; a\n", kExitPassed,
     "passed: ", kExitFailed, "passes now"},
    {"extension-wrong", "? probe-words P -> b; a\n", kExitFailed,
     "  line 2\n    expected: b; a\n    obtained: a; b\n", kExitFailed,
     "fails, but uses nothing the program does not have yet"},
    {"extension-arguments", "? probe-words Q -> a; b\n", kExitInvalid,
     "line 2: probe-words: expected the name of a PROBE", kExitInvalid,
     "line 2: probe-words: expected the name of a PROBE"},
    {"extension-name", "P = PROBE c\n", kExitInvalid, "line 2: the name 'P' is already defined",
     kExitInvalid, "line 2: the name 'P' is already defined"},
    {"extension-announced", "? probe-announced P -> x\n? probe-words P -> a; b\n", kExitFailed,
     "question not implemented yet", kExitPassed, "pending: "},
    {"extension-not-yet", "? probe-maybe P -> x\n? probe-words P -> a; b\n", kExitFailed,
     "question not implemented yet", kExitPassed, "pending: "},
    // The questions after a skipped one are compared.
    {"extension-after-announced", "? probe-announced P -> x\n? probe-words P -> c\n", kExitFailed,
     "    expected: c\n    obtained: a; b\n", kExitFailed,
     "differs before the point the program cannot do yet"},
    {"extension-after-not-yet", "? probe-maybe P -> x\n? probe-words P -> c\n", kExitFailed,
     "    expected: c\n    obtained: a; b\n", kExitFailed,
     "differs before the point the program cannot do yet"},
    // The name of a definition goes to its entity and back; a name that is
    // not there and the name of an entity inside a block do not.
    {"extension-entity",
     "!block \"B\" base=0,0\nE1 = LINE start=0,0 end=10,0\n!endblock\n"
     "V1 = INSERT block=\"B\" insertion=5,5\n? probe-entity V1 -> V1\n",
     kExitPassed, "passed: ", kExitFailed, "passes now"},
    {"extension-entity-absent",
     "!block \"B\" base=0,0\nE1 = LINE start=0,0 end=10,0\n!endblock\n"
     "V1 = INSERT block=\"B\" insertion=5,5\n? probe-entity V2 -> V2\n",
     kExitInvalid, "line 6: probe-entity: expected the name of an entity", kExitInvalid,
     "line 6: probe-entity: expected the name of an entity"},
    {"extension-entity-in-block",
     "!block \"B\" base=0,0\nE1 = LINE start=0,0 end=10,0\n!endblock\n"
     "V1 = INSERT block=\"B\" insertion=5,5\n? probe-entity E1 -> E1\n",
     kExitInvalid, "line 6: probe-entity: expected the name of an entity", kExitInvalid,
     "line 6: probe-entity: expected the name of an entity"},
}};

TEST(CheckCase, QuestionsOfAnExtension) {
    const QuestionExtensions extensions{std::make_shared<const ProbeExtension>()};
    for (const ExtensionCase& wanted : kExtensionCases) {
        SCOPED_TRACE(wanted.name);
        const fs::path folder =
            makeCase(std::string{wanted.name},
                     {{"domande.tgq", "P = PROBE a; b\n" + std::string{wanted.questions}}});
        const Result ordinary = check(folder, false, true, extensions);
        EXPECT_EQ(ordinary.code, wanted.code);
        expectContains(ordinary.output, wanted.output);
        const Result pending = check(folder, true, true, extensions);
        EXPECT_EQ(pending.code, wanted.pendingCode);
        expectContains(pending.output, wanted.pendingOutput);

        // Without the family, its definition is an unknown type.
        for (const bool waiting : {false, true}) {
            const Result without = check(folder, waiting);
            EXPECT_EQ(without.code, kExitInvalid);
            expectContains(without.output, "line 1: unknown entity type 'PROBE'");
        }
    }
}

TEST(CheckCase, QuestionsOfAnExtensionThroughMcp) {
    const mcp::SessionOptions options{.root = kOutput / "cases",
                                      .sources = std::nullopt,
                                      .questions = true,
                                      .extensions = {std::make_shared<const ProbeExtension>()}};
    const auto call = [&options](std::string_view name, const nlohmann::json& arguments) {
        for (const std::unique_ptr<mcp::Tool>& tool : mcp::caseTools(options)) {
            if (tool->name() == name) {
                return tool->call(arguments);
            }
        }
        return mcp::ToolResult::error("no tool");
    };
    const std::map<int, std::string> outcomes{
        {kExitPassed, "passed"}, {kExitFailed, "not passed"}, {kExitInvalid, "invalid"}};
    for (const ExtensionCase& wanted : kExtensionCases) {
        SCOPED_TRACE(wanted.name);
        const std::string name = "mcp-" + std::string{wanted.name};
        const std::string text = "P = PROBE a; b\n" + std::string{wanted.questions};
        makeCase(name, {{"domande.tgq", text}});
        const nlohmann::json checked =
            call("check_case", {{"path", name}}).structured.value_or(nlohmann::json::object());
        EXPECT_EQ(checked.value("outcome", ""), outcomes.at(wanted.code));
        expectContains(checked.value("output", ""), wanted.output);

        const mcp::ToolResult asked = call("ask", {{"questions", text}});
        EXPECT_EQ(asked.isError, wanted.code == kExitInvalid) << asked.text;
        if (!asked.isError) {
            EXPECT_EQ(asked.structured.value_or(nlohmann::json::object()).value("outcome", ""),
                      outcomes.at(wanted.code));
        }
    }
}

TEST(CheckCase, PendingQuestionsWithoutFrontierRequireChangesWith) {
    const fs::path folder =
        makeCase("question-no-frontier", {{"domande.tgq", "? font-metrics -> wrong\n"}});
    const Result result = check(folder, true);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output, "fails, but uses nothing the program does not have yet");
    expectContains(result.output, "; cambia con #<issue>");
    EXPECT_EQ(check(folder, true, false).code, kExitPassed);
}

TEST(CheckCase, WrongFontMetricsFailAndWriteMeasuredValues) {
    const fs::path question =
        makeCase("wrong-font-metrics", {{"domande.tgq", "? font-metrics -> ascent=1 descent=0\n"}});
    const Result result = check(question);
    EXPECT_EQ(result.code, kExitFailed);
    expectContains(result.output, "expected: ascent=1 descent=0");
    expectContains(result.output,
                   "obtained: ascent=1.3158268275372604 descent=-0.3080198722498226");
    EXPECT_EQ(readFile(kOutput / "obtained" / "wrong-font-metrics" / kObtainedAnswers),
              "? font-metrics -> ascent=1.3158268275372604 descent=-0.3080198722498226\n");
    EXPECT_EQ(check(question, true).code, kExitFailed);
}

TEST(RunScriptFile, WritesTheReport) {
    const fs::path folder = makeCase("run", {{"script.tgs", std::string{kScript}}});
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(runScriptFile(folder / "script.tgs", std::nullopt, out, err), kExitPassed);
    EXPECT_EQ(out.str(), kReport);
    EXPECT_TRUE(err.str().empty());

    const fs::path report = kOutput / "run-report" / "report.txt";
    fs::remove_all(report.parent_path());
    std::ostringstream silent;
    EXPECT_EQ(runScriptFile(folder / "script.tgs", report, silent, err), kExitPassed);
    EXPECT_TRUE(silent.str().empty());
    EXPECT_EQ(readFile(report), kReport);
}

TEST(RunScriptFile, ErrorsAndLevelTwo) {
    const fs::path folder =
        makeCase("run-errors", {{"bad.tgs", "\n!snap maybe\n"}, {"level2.tgs", "!level 2\n"}});
    std::ostringstream out;
    std::ostringstream err;
    EXPECT_EQ(runScriptFile(folder / "bad.tgs", std::nullopt, out, err), kExitInvalid);
    expectContains(err.str(), "line 2:");
    EXPECT_EQ(runScriptFile(folder / "level2.tgs", std::nullopt, out, err), kExitNeedsLevel2);
    EXPECT_EQ(runScriptFile(folder / "missing.tgs", std::nullopt, out, err), kExitInvalid);
    EXPECT_TRUE(out.str().empty());
}

}  // namespace
}  // namespace tg::script
