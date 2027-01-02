// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// Files in the control mode (docs/verifica/script.md and domande.md,
// "File"; docs/adr/0021, point 4): CaseFiles, the definitions and questions
// about files, --sources and the drawing fields of the report.

#include "dxf_compare.hpp"
#include "new_entities_format.hpp"
#include "tg/cmd/command_registry.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/document.hpp"
#include "tg/core/line.hpp"
#include "tg/edit/editor.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"
#include "tg/script/case_check.hpp"
#include "tg/script/case_files.hpp"
#include "tg/script/level1.hpp"
#include "tg/script/questions.hpp"
#include "tg/script/report.hpp"
#include "tg/script/script.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::script {
namespace {

namespace fs = std::filesystem;

const fs::path kRoot = fs::path{TG_SCRIPT_TEST_OUTPUT} / "files";

// A DXF R2000 written by hand: a LINE with handle 2F from (0,0) to (10,5),
// a HATCH (not handled) with handle 30, units 6 (metres).
constexpr std::string_view kDxf =
    "  0\nSECTION\n  2\nHEADER\n"
    "  9\n$ACADVER\n  1\nAC1015\n"
    "  9\n$HANDSEED\n  5\n40\n"
    "  9\n$INSUNITS\n 70\n6\n"
    "  0\nENDSEC\n"
    "  0\nSECTION\n  2\nENTITIES\n"
    "  0\nLINE\n  5\n2F\n100\nAcDbEntity\n  8\n0\n100\nAcDbLine\n"
    " 10\n0.0\n 20\n0.0\n 30\n0.0\n 11\n10.0\n 21\n5.0\n 31\n0.0\n"
    "  0\nHATCH\n  5\n30\n100\nAcDbEntity\n  8\n0\n"
    "  0\nENDSEC\n  0\nEOF\n";

// A DXF R2000 written by hand with the block PIN (record 40): the INSERT
// 100 of PIN with the ATTRIB 101 and 102 and the SEQEND 103, handled; the
// INSERT 110 of the missing block GONE with the ATTRIB 111 and the SEQEND
// 112, unhandled as a whole (docs/adr/0044, point 4).
constexpr std::string_view kAttributesDxf =
    "  0\nSECTION\n  2\nHEADER\n"
    "  9\n$ACADVER\n  1\nAC1015\n"
    "  9\n$HANDSEED\n  5\n200\n"
    "  0\nENDSEC\n"
    "  0\nSECTION\n  2\nTABLES\n"
    "  0\nTABLE\n  2\nBLOCK_RECORD\n  5\n3\n100\nAcDbSymbolTable\n 70\n2\n"
    "  0\nBLOCK_RECORD\n  5\n20\n330\n3\n100\nAcDbSymbolTableRecord\n"
    "100\nAcDbBlockTableRecord\n  2\n*Model_Space\n"
    "  0\nBLOCK_RECORD\n  5\n40\n330\n3\n100\nAcDbSymbolTableRecord\n"
    "100\nAcDbBlockTableRecord\n  2\nPIN\n"
    "  0\nENDTAB\n  0\nENDSEC\n"
    "  0\nSECTION\n  2\nBLOCKS\n"
    "  0\nBLOCK\n  5\n21\n330\n20\n100\nAcDbEntity\n  8\n0\n100\nAcDbBlockBegin\n"
    "  2\n*Model_Space\n 70\n0\n 10\n0.0\n 20\n0.0\n 30\n0.0\n  3\n*Model_Space\n"
    "  0\nENDBLK\n  5\n22\n330\n20\n100\nAcDbEntity\n  8\n0\n100\nAcDbBlockEnd\n"
    "  0\nBLOCK\n  5\n41\n330\n40\n100\nAcDbEntity\n  8\n0\n100\nAcDbBlockBegin\n"
    "  2\nPIN\n 70\n2\n 10\n0.0\n 20\n0.0\n 30\n0.0\n  3\nPIN\n"
    "  0\nLINE\n  5\n43\n330\n40\n100\nAcDbEntity\n  8\n0\n100\nAcDbLine\n"
    " 10\n0.0\n 20\n0.0\n 30\n0.0\n 11\n1.0\n 21\n0.0\n 31\n0.0\n"
    "  0\nENDBLK\n  5\n42\n330\n40\n100\nAcDbEntity\n  8\n0\n100\nAcDbBlockEnd\n"
    "  0\nENDSEC\n"
    "  0\nSECTION\n  2\nENTITIES\n"
    "  0\nINSERT\n  5\n100\n330\n20\n100\nAcDbEntity\n  8\n0\n100\nAcDbBlockReference\n"
    " 66\n1\n  2\nPIN\n 10\n10.0\n 20\n20.0\n 30\n0.0\n"
    "  0\nATTRIB\n  5\n101\n330\n100\n100\nAcDbEntity\n  8\n0\n 62\n1\n100\nAcDbText\n"
    " 10\n12.0\n 20\n24.0\n 30\n0.0\n 40\n2.5\n  1\n-K1\n100\nAcDbAttribute\n"
    "  2\nREF\n 70\n0\n"
    "  0\nATTRIB\n  5\n102\n330\n100\n100\nAcDbEntity\n  8\n0\n100\nAcDbText\n"
    " 10\n12.0\n 20\n20.0\n 30\n0.0\n 40\n2.5\n  1\nX9\n100\nAcDbAttribute\n"
    "  2\nCODE\n 70\n1\n"
    "  0\nSEQEND\n  5\n103\n330\n100\n100\nAcDbEntity\n  8\n0\n"
    "  0\nINSERT\n  5\n110\n330\n20\n100\nAcDbEntity\n  8\n0\n100\nAcDbBlockReference\n"
    " 66\n1\n  2\nGONE\n 10\n0.0\n 20\n0.0\n 30\n0.0\n"
    "  0\nATTRIB\n  5\n111\n330\n110\n100\nAcDbEntity\n  8\n0\n100\nAcDbText\n"
    " 10\n0.0\n 20\n0.0\n 30\n0.0\n 40\n2.5\n  1\nV\n100\nAcDbAttribute\n"
    "  2\nTAG\n 70\n0\n"
    "  0\nSEQEND\n  5\n112\n330\n110\n100\nAcDbEntity\n  8\n0\n"
    "  0\nENDSEC\n  0\nEOF\n";

// Not a DXF: a group code must be an integer.
constexpr std::string_view kBrokenDxf = "  0\nSECTION\nabc\nHEADER\n";

std::string readFile(const fs::path& path) {
    const std::ifstream file(path, std::ios::binary);
    // Not std::istreambuf_iterator: GCC 13 at -O3 warns of a false null
    // dereference in it (-Wnull-dereference).
    std::ostringstream bytes;
    bytes << file.rdbuf();
    return std::move(bytes).str();
}

void writeFile(const fs::path& path, std::string_view text) {
    fs::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary);
    file << text;
}

/// An empty folder kRoot/<suite>.<test>/<name>, named after the running test:
/// ctest runs every test in its own process and several at once, so a folder
/// shared by two tests would be emptied by one while the other uses it.
fs::path emptyFolder(const std::string& name) {
    const auto* const info = ::testing::UnitTest::GetInstance()->current_test_info();
    const fs::path folder =
        kRoot / (std::string{info->test_suite_name()} + "." + info->name()) / name;
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}

/// A folder of public files, as CMake downloads them, with "esempio".
fs::path sourcesFolder() {
    const fs::path folder = emptyFolder("sorgenti");
    writeFile(folder / "esempio", kDxf);
    return folder;
}

std::variant<std::vector<Answer>, ParseError> ask(std::string_view text, io::FileAccess* files) {
    return answerQuestions(text, files);
}

ParseError failure(std::string_view text, io::FileAccess* files) {
    std::variant<std::vector<Answer>, ParseError> result = ask(text, files);
    if (!std::holds_alternative<ParseError>(result)) {
        ADD_FAILURE() << "expected an error for:\n" << text;
        return {};
    }
    return std::get<ParseError>(std::move(result));
}

void expectContains(std::string_view text, std::string_view part) {
    EXPECT_NE(text.find(part), std::string_view::npos) << "missing: " << part << "\nin: " << text;
}

// ---------------------------------------------------------------------------
// CaseFiles

TEST(CaseFiles, ReadsAndWritesRelativeNamesInsideTheOutputFolder) {
    const fs::path output = emptyFolder("output");
    fs::create_directories(output / "sub");
    CaseFiles files{output, std::nullopt};
    EXPECT_FALSE(files.exists("plan.dxf"));
    EXPECT_FALSE(files.write("plan.dxf", "bytes").has_value());
    EXPECT_FALSE(files.write("sub/piano è.cadx", "more").has_value());
    EXPECT_TRUE(files.exists("plan.dxf"));
    EXPECT_EQ(readFile(output / "plan.dxf"), "bytes");
    const io::Result<std::string> read = files.read("sub/piano è.cadx");
    ASSERT_TRUE(read.ok());
    EXPECT_EQ(read.value(), "more");
}

TEST(CaseFiles, ErrorsNameTheFileAsWrittenNeverTheFolders) {
    CaseFiles files{emptyFolder("names"), std::nullopt};
    const io::Result<std::string> read = files.read("missing.dxf");
    ASSERT_FALSE(read.ok());
    EXPECT_EQ(read.error().kind, io::Error::Kind::File);
    EXPECT_EQ(read.error().message, "\"missing.dxf\": does not exist");
}

TEST(CaseFiles, RejectsEveryNameThatCouldLeaveTheFolder) {
    const fs::path output = emptyFolder("rejected");
    CaseFiles files{output, sourcesFolder()};
    const std::vector<std::string> names{
        "",       "/etc/passwd", "C:plan.dxf",       "c:/plan.dxf",    "../plan.dxf",
        "a/../b", "..",          "a\\b.dxf",         "a\tb.dxf",       std::string{"a\x7f"},
        "@other", "@sources/",   "@sources/Esempio", "@sources/a.dxf", "@sources/../x"};
    for (const std::string& name : names) {
        const io::Result<std::string> read = files.read(name);
        ASSERT_FALSE(read.ok()) << name;
        EXPECT_EQ(read.error().message, kInvalidFileName) << name;
        const std::optional<io::Error> write = files.write(name, "x");
        ASSERT_TRUE(write.has_value()) << name;
        EXPECT_EQ(write.value_or(io::Error{}).message, kInvalidFileName) << name;
        EXPECT_FALSE(files.exists(name)) << name;
    }
    EXPECT_TRUE(fs::is_empty(output));
}

TEST(CaseFiles, SourcesAreReadOnly) {
    const fs::path sources = sourcesFolder();
    CaseFiles files{emptyFolder("sources"), sources};
    EXPECT_TRUE(files.exists("@sources/esempio"));
    EXPECT_FALSE(files.exists("@sources/assente"));
    const io::Result<std::string> read = files.read("@sources/esempio");
    ASSERT_TRUE(read.ok());
    EXPECT_EQ(read.value(), kDxf);
    const std::optional<io::Error> write = files.write("@sources/esempio", "x");
    ASSERT_TRUE(write.has_value());
    EXPECT_EQ(write.value_or(io::Error{}).message,
              "\"@sources/esempio\": the files of @sources/ are read only");
    EXPECT_EQ(readFile(sources / "esempio"), kDxf);
}

TEST(CaseFiles, SourcesWithoutTheirFolderSayWhy) {
    CaseFiles files{emptyFolder("no-sources"), std::nullopt};
    const io::Result<std::string> read = files.read("@sources/esempio");
    ASSERT_FALSE(read.ok());
    expectContains(read.error().message, "--sources");
    EXPECT_FALSE(files.exists("@sources/esempio"));
}

// ---------------------------------------------------------------------------
// Definitions and questions about files

TEST(FileQuestions, DefinitionsReadThroughTheFileAccess) {
    const fs::path folder = emptyFolder("definitions");
    writeFile(folder / "plan.dxf", kDxf);
    CaseFiles files{folder, sourcesFolder()};
    // Definitions use io's real readers, including the native container.
    for (const std::string_view text : {"D = DXF source=esempio\n", "D = DXF file=plan.dxf\n"}) {
        const auto result = ask(text, &files);
        ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result)) << text;
    }
    const auto document = io::readDxf(kDxf);
    ASSERT_TRUE(document.ok());
    const auto cadx = io::writeCadx(document.value().document);
    ASSERT_TRUE(cadx.ok());
    writeFile(folder / "plan.cadx", cadx.value());
    const auto native = ask("C = CADX file=plan.cadx\n", &files);
    EXPECT_TRUE(std::holds_alternative<std::vector<Answer>>(native));

    const ParseError wrongFormat = failure("C = CADX file=plan.dxf\n", &files);
    EXPECT_FALSE(wrongFormat.notImplemented);
    EXPECT_EQ(wrongFormat.line, 1);
    expectContains(wrongFormat.message, "expected a ZIP archive");
}

TEST(FileQuestions, DefinitionErrors) {
    const fs::path folder = emptyFolder("definition-errors");
    writeFile(folder / "broken.dxf", kBrokenDxf);
    CaseFiles files{folder, std::nullopt};
    CaseFiles withSources{folder, sourcesFolder()};

    // source= without --sources.
    ParseError error = failure("D = DXF source=esempio\n", &files);
    EXPECT_FALSE(error.notImplemented);
    expectContains(error.message, "--sources");
    // A name that does not exist, a name that is not valid.
    error = failure("D = DXF file=missing.dxf\n", &files);
    EXPECT_FALSE(error.notImplemented);
    expectContains(error.message, "cannot read missing.dxf: \"missing.dxf\": does not exist");
    expectContains(failure("D = DXF source=assente\n", &withSources).message, "does not exist");
    expectContains(failure("D = DXF file=../x.dxf\n", &files).message, kInvalidFileName);
    // A file that cannot be read makes the question file invalid.
    error = failure("D = DXF file=broken.dxf\n", &files);
    EXPECT_FALSE(error.notImplemented);
    expectContains(error.message, "cannot read broken.dxf: line ");
    // Wrong forms, and no file access at all.
    expectContains(failure("D = DXF plan.dxf\n", &files).message, "wrong arguments");
    expectContains(failure("D = DXF file=a.dxf file=b.dxf\n", &files).message, "wrong arguments");
    expectContains(failure("D = CADX name=a.cadx\n", &files).message, "wrong arguments");
    expectContains(failure("D = DXF file=plan.dxf\n", nullptr).message, "cannot read files");
    // A name defined twice, whatever it names.
    error = failure("D = LINE start=0,0 end=1,0\nD = DXF file=broken.dxf\n", &files);
    EXPECT_EQ(error.line, 2);
    expectContains(error.message, "already defined");
}

TEST(FileQuestions, QuestionsAboutADrawingNotReadAreErrors) {
    CaseFiles files{emptyFolder("not-read"), std::nullopt};
    for (const std::string_view question :
         {"entity D 2F", "count D", "unhandled D", "version D", "units D", "warnings D",
          "roundtrip D", "roundtrip D as=cadx"}) {
        const std::string text = "? " + std::string{question} + " -> none\n";
        expectContains(failure(text, &files).message, "no drawing named 'D' is read above");
    }
    expectContains(failure("? count -> none\n", &files).message, "wrong arguments");
    expectContains(failure("? entity D -> none\n", &files).message, "wrong arguments");
    expectContains(failure("? roundtrip -> identical\n", &files).message, "wrong arguments");
    // "D:2F" without a drawing D is an ordinary name, not defined.
    expectContains(failure("? bbox D:2F -> empty\n", &files).message, "no entity named 'D:2F'");
}

TEST(FileQuestions, OpenError) {
    const fs::path folder = emptyFolder("open-error");
    writeFile(folder / "broken.dxf", kBrokenDxf);
    writeFile(folder / "broken.cadx", kBrokenDxf);
    CaseFiles files{folder, sourcesFolder()};
    std::variant<std::vector<Answer>, ParseError> result =
        ask("? open-error file=broken.dxf -> \"line 3: x\"\n"
            "? open-error file=broken.cadx -> none\n"
            "? open-error source=esempio -> none\n",
            &files);
    ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result));
    const std::vector<Answer>& answers = std::get<std::vector<Answer>>(result);
    ASSERT_EQ(answers.size(), 3U);
    // The message of the reader, with its line, between quotes.
    EXPECT_TRUE(answers[0].actual.starts_with("\"line 3: ")) << answers[0].actual;
    EXPECT_TRUE(answers[0].actual.ends_with("\"")) << answers[0].actual;
    EXPECT_NE(answers[1].actual, "none");  // not an archive
    EXPECT_FALSE(answers[2].actual.empty());

    expectContains(failure("? open-error file=missing.dxf -> none\n", &files).message,
                   "does not exist");
    // A .dwg is read as a DWG: missing as any other file, there with the
    // error of io::readDwg.
    expectContains(failure("? open-error file=plan.dwg -> none\n", &files).message,
                   "does not exist");
    writeFile(folder / "plan.dwg", "AC1032");
    result =
        ask("? open-error file=plan.dwg -> \"damaged DWG file: the file header is incomplete\"\n",
            &files);
    ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result));
    EXPECT_TRUE(std::get<std::vector<Answer>>(result).at(0).matches);
    expectContains(failure("? open-error file=plan.txt -> none\n", &files).message,
                   ".dxf, .cadx and .dwg");
    expectContains(failure("? open-error plan.dxf -> none\n", &files).message, "wrong arguments");
    CaseFiles withoutSources{folder, std::nullopt};
    expectContains(failure("? open-error source=esempio -> none\n", &withoutSources).message,
                   "--sources");
}

// The questions about a drawing read from a file, once io reads it (P10).
// Before, the definition is "not implemented yet" and the test is skipped.
// Only what P10 answers: the LINE of kDxf is handled from P11 (below).
TEST(FileQuestions, QuestionsAboutADrawing) {
    const fs::path folder = emptyFolder("drawing");
    writeFile(folder / "plan.dxf", kDxf);
    CaseFiles files{folder, std::nullopt};
    const std::string text =
        "D = DXF file=plan.dxf\n"
        "? entity D 30 -> unhandled HATCH\n"
        "? entity D 99 -> none\n"
        "? version D -> AC1015\n"
        "? units D -> 6\n";
    std::variant<std::vector<Answer>, ParseError> result = ask(text, &files);
    if (const auto* error = std::get_if<ParseError>(&result)) {
        ASSERT_TRUE(error->notImplemented) << error->message;
        GTEST_SKIP() << "io does not read DXF drawings yet: " << error->message;
    }
    for (const Answer& answer : std::get<std::vector<Answer>>(result)) {
        EXPECT_TRUE(answer.matches) << "line " << answer.line << "\n  expected: " << answer.expected
                                    << "\n  obtained: " << answer.actual;
    }
    // An unhandled entity in a question about an object: not passed, not an
    // invalid case, because a later package may handle its type
    // (docs/verifica/casi.md, exit codes).
    result = ask("D = DXF file=plan.dxf\n? bbox D:30 -> empty\n", &files);
    ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result));
    const std::vector<Answer>& answers = std::get<std::vector<Answer>>(result);
    ASSERT_EQ(answers.size(), 1U);
    EXPECT_FALSE(answers[0].matches);
    EXPECT_EQ(answers[0].actual, "error: D:30 is an unhandled HATCH entity");
    // A handle without an entity, a drawing read twice, a wrong as=.
    expectContains(failure("D = DXF file=plan.dxf\n? bbox D:99 -> empty\n", &files).message,
                   "D has no entity with handle '99'");
    EXPECT_EQ(failure("D = DXF file=plan.dxf\nD = DXF file=plan.dxf\n", &files).line, 2);
    expectContains(
        failure("D = DXF file=plan.dxf\n? roundtrip D as=svg -> identical\n", &files).message,
        "wrong arguments");
}

TEST(FileQuestions, LossesOfADrawingNotReadFromADwg) {
    const fs::path folder = emptyFolder("losses");
    writeFile(folder / "plan.dxf", kDxf);
    CaseFiles files{folder, std::nullopt};
    // Its HATCH is not handled, but it has its groups: nothing is lost.
    const std::variant<std::vector<Answer>, ParseError> result =
        ask("D = DXF file=plan.dxf\n"
            "? losses D as=dxf -> none\n"
            "? losses D as=cadx -> none\n"
            "? losses D as=dwg2010 -> none\n"
            "? losses D as=dwg2013 -> none\n"
            "? losses D as=dwg2018 -> none\n",
            &files);
    ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result));
    const auto& answers = std::get<std::vector<Answer>>(result);
    EXPECT_EQ(answers.size(), 5U);
    for (const Answer& answer : answers) {
        EXPECT_TRUE(answer.matches) << "line " << answer.line << ": " << answer.actual;
    }
}

// The questions about a handled entity of a drawing read from a file: io
// handles LINE since P11.
TEST(FileQuestions, QuestionsAboutAHandledEntity) {
    const fs::path folder = emptyFolder("handled");
    writeFile(folder / "plan.dxf", kDxf);
    CaseFiles files{folder, std::nullopt};
    std::variant<std::vector<Answer>, ParseError> probe =
        ask("D = DXF file=plan.dxf\n? entity D 2F -> unhandled LINE\n", &files);
    if (const auto* error = std::get_if<ParseError>(&probe)) {
        ASSERT_TRUE(error->notImplemented) << error->message;
        GTEST_SKIP() << "io does not read DXF drawings yet: " << error->message;
    }
    EXPECT_FALSE(std::get<std::vector<Answer>>(probe).at(0).matches);
    const std::string text =
        "D = DXF file=plan.dxf\n"
        "? entity D 2F -> LINE start=0,0 end=10,5\n"
        "? entity D 2f -> LINE start=0,0 end=10,5\n"
        "? count D -> LINE 1\n"
        "? unhandled D -> HATCH 1\n"
        "? bbox D:2F -> 0,0 10,5\n"
        "? length D:2f -> 11.180339887498949\n";
    std::variant<std::vector<Answer>, ParseError> result = ask(text, &files);
    ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result));
    for (const Answer& answer : std::get<std::vector<Answer>>(result)) {
        EXPECT_TRUE(answer.matches) << "line " << answer.line << "\n  expected: " << answer.expected
                                    << "\n  obtained: " << answer.actual;
    }
}

// roundtrip and the groups the writer adds because AutoCAD wants them
// (docs/adr/0018, point 6; docs/tappe/fuori-tappa/F14-dxf-che-autocad-apre.md,
// point 3).

// A path from an internal point: bit 4 of its 92.
constexpr std::string_view kPath =
    " 91\n1\n 92\n7\n 72\n0\n 73\n1\n 93\n3\n 10\n0.0\n 20\n0.0\n 10\n4.0\n 20\n0.0\n"
    " 10\n4.0\n 20\n3.0\n";

/// The parts of a DXF that the writer completes, as text.
struct Completed {
    std::string plotStyle;                              ///< after the 370 of the layer
    std::string tableClass{"AcDbDimStyleTableRecord"};  ///< of the DIMSTYLE table
    std::string normal;                                 ///< after the 20 of the HATCH
    std::string associative;                            ///< after its 70
    std::string count;                                  ///< at the end of its path
    std::string plainPlotStyle;                         ///< at the end of a layer of markers alone
    std::string pixelSize;                              ///< before the 98 of the HATCH
    std::string classVersion{"280\n0\n"};               ///< after the marker of AcDbDimension
    std::string version{"AC1032"};
};

std::string drawingWith(const Completed& parts) {
    const auto hatch = [&parts](const std::string& handle, const std::string& owner) {
        return "  0\nHATCH\n  5\n" + handle + (owner.empty() ? "" : "\n330\n" + owner) +
               "\n100\nAcDbEntity\n  8\n0\n100\nAcDbHatch\n 10\n0\n 20\n0\n" + parts.normal +
               "  2\nSOLID\n 70\n1\n" + parts.associative + std::string{kPath} + parts.count +
               " 75\n0\n 76\n1\n" + parts.pixelSize + " 98\n0\n";
    };
    return "  0\nSECTION\n  2\nHEADER\n  9\n$ACADVER\n  1\n" + parts.version +
           "\n  9\n$HANDSEED\n  5\n40\n"
           "  0\nENDSEC\n  0\nSECTION\n  2\nTABLES\n"
           "  0\nTABLE\n  2\nLAYER\n  5\n2\n330\n0\n100\nAcDbSymbolTable\n 70\n1\n"
           "  0\nLAYER\n  5\n10\n330\n2\n100\nAcDbSymbolTableRecord\n100\nAcDbLayerTableRecord\n"
           "  2\n0\n 70\n0\n 62\n7\n  6\nContinuous\n370\n-3\n" +
           parts.plotStyle +
           "347\n98\n"
           // Kept raw: a duplicate with a 290 after its 370, and one without a name.
           "  0\nLAYER\n  5\n11\n330\n2\n100\nAcDbSymbolTableRecord\n100\nAcDbLayerTableRecord\n"
           "  2\n0\n 70\n0\n 62\n7\n  6\nContinuous\n370\n-3\n" +
           parts.plotStyle +
           "290\n1\n"
           "  0\nLAYER\n  5\n12\n330\n2\n100\nAcDbSymbolTableRecord\n100\nAcDbLayerTableRecord\n" +
           parts.plainPlotStyle +
           "  0\nENDTAB\n"
           "  0\nTABLE\n  2\nDIMSTYLE\n  5\nA\n330\n0\n100\nAcDbSymbolTable\n 70\n1\n100\n" +
           parts.tableClass +
           "\n 71\n1\n  0\nDIMSTYLE\n105\n27\n330\nA\n100\nAcDbSymbolTableRecord\n"
           "100\nAcDbDimStyleTableRecord\n  2\nStandard\n 70\n0\n  0\nENDTAB\n"
           "  0\nTABLE\n  2\nBLOCK_RECORD\n  5\n1\n330\n0\n100\nAcDbSymbolTable\n 70\n1\n"
           "  0\nBLOCK_RECORD\n  5\n20\n330\n1\n100\nAcDbSymbolTableRecord\n"
           "100\nAcDbBlockTableRecord\n  2\nPIN\n"
           "  0\nBLOCK_RECORD\n  5\n24\n330\n1\n100\nAcDbSymbolTableRecord\n"
           "100\nAcDbBlockTableRecord\n  2\n*D1\n  0\nENDTAB\n  0\nENDSEC\n"
           "  0\nSECTION\n  2\nBLOCKS\n  0\nBLOCK\n  5\n21\n330\n20\n100\nAcDbEntity\n  8\n0\n"
           "100\nAcDbBlockBegin\n  2\nPIN\n 70\n0\n 10\n0.0\n 20\n0.0\n 30\n0.0\n  3\nPIN\n"
           "  1\n\n" +
           hatch("22", "20") +
           "  0\nENDBLK\n  5\n23\n330\n20\n100\nAcDbEntity\n  8\n0\n100\nAcDbBlockEnd\n"
           "  0\nBLOCK\n  5\n25\n330\n24\n100\nAcDbEntity\n  8\n0\n"
           "100\nAcDbBlockBegin\n  2\n*D1\n 70\n1\n 10\n0.0\n 20\n0.0\n 30\n0.0\n  3\n*D1\n"
           "  1\n\n" +
           hatch("26", "24") +
           "  0\nENDBLK\n  5\n28\n330\n24\n100\nAcDbEntity\n  8\n0\n100\nAcDbBlockEnd\n"
           "  0\nENDSEC\n  0\nSECTION\n  2\nENTITIES\n" +
           hatch("30", "") +
           "  0\nDIMENSION\n  5\n31\n100\nAcDbEntity\n  8\n0\n100\nAcDbDimension\n" +
           parts.classVersion +
           "  2\n*D1\n 10\n150.0\n 20\n30.0\n 30\n0.0\n 11\n20.0\n 21\n11.875\n 31\n0.0\n"
           " 70\n33\n 71\n5\n 42\n40.0\n 73\n0\n 74\n0\n 75\n0\n  3\nStandard\n"
           "100\nAcDbAlignedDimension\n 13\n140.0\n 23\n0.0\n 33\n0.0\n"
           " 14\n160.0\n 24\n20.0\n 34\n0.0\n"
           "  0\nENDSEC\n  0\nEOF\n";
}

const Completed kComplete{"390\n0\n",  "AcDbDimStyleTable", "210\n0\n220\n0\n230\n1\n",
                          " 71\n0\n",  " 97\n0\n",          "390\n0\n",
                          " 47\n1.0\n"};

/// The groups of a DXF text.
core::RawGroups groupsIn(const std::string& text) {
    const auto groups = io::readGroups(text);
    EXPECT_TRUE(groups.ok());
    return groups.ok() ? groups.value().groups : core::RawGroups{};
}

TEST(FileQuestions, RoundtripAcceptsTheGroupsThatAutocadWants) {
    const fs::path folder = emptyFolder("roundtrip");
    writeFile(folder / "old.dxf", drawingWith({}));
    writeFile(folder / "complete.dxf", drawingWith(kComplete));
    // With the data of an application at the end of every HATCH, and with a
    // part of the normal in the common groups.
    const auto replaced = [](std::string_view old, std::string_view now) {
        std::string text = drawingWith({});
        for (std::size_t at = text.find(old); at != std::string::npos;
             at = text.find(old, at + now.size())) {
            text.replace(at, old.size(), now);
        }
        return text;
    };
    writeFile(folder / "application.dxf",
              replaced(" 98\n0\n", " 98\n0\n102\n{MYAPP\n210\n9.0\n 47\n0.25\n102\n}\n"));
    writeFile(folder / "common.dxf", replaced("100\nAcDbHatch\n", "230\n1.0\n100\nAcDbHatch\n"));
    CaseFiles files{folder, std::nullopt};
    const auto result =
        ask("D = DXF file=old.dxf\n"
            "E = DXF file=complete.dxf\n"
            "F = DXF file=application.dxf\n"
            "G = DXF file=common.dxf\n"
            "? unhandled F -> none\n"
            "? roundtrip F -> identical\n"
            "? unhandled G -> none\n"
            "? roundtrip G -> identical\n"
            "? count D -> DIMENSION 1; HATCH 1\n"
            "? unhandled D -> none\n"
            "? roundtrip D -> identical\n"
            "? roundtrip D as=cadx -> identical\n"
            "? roundtrip E -> identical\n"
            "? roundtrip E as=cadx -> identical\n",
            &files);
    if (const auto* error = std::get_if<ParseError>(&result)) {
        FAIL() << error->message;
    }
    for (const Answer& answer : std::get<std::vector<Answer>>(result)) {
        EXPECT_TRUE(answer.matches) << "line " << answer.line << "\n  expected: " << answer.expected
                                    << "\n  obtained: " << answer.actual;
    }
    // The HATCH in the block, in the block of the dimension and in the drawing
    // are completed for real.
    const auto read = io::readDxf(drawingWith({}));
    ASSERT_TRUE(read.ok());
    const auto written = io::writeDxf(read.value().document, io::DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    EXPECT_EQ(std::ranges::count(groupsIn(written.value()), core::RawGroup{47, "1.0"}), 3);
}

TEST(FileQuestions, RoundtripAcceptsADimensionWithoutItsClassVersionBefore2010) {
    const auto difference = [](const std::string& original, const std::string& rewritten) {
        const auto read = io::readDxf(original);
        const auto before = io::readGroups(original);
        const auto after = io::readGroups(rewritten);
        EXPECT_TRUE(read.ok() && before.ok() && after.ok());
        return detail::firstDifference(before.value(), after.value(), read.value().document,
                                       Tolerances{});
    };
    const auto drawing = [](const std::string& version, const std::string& classVersion) {
        Completed parts = kComplete;
        parts.version = version;
        parts.classVersion = classVersion;
        return drawingWith(parts);
    };
    const std::string zero = "280\n0\n";
    const std::string other = "280\n1\n";
    const fs::path folder = emptyFolder("class-version");
    CaseFiles files{folder, std::nullopt};
    for (const std::string version : {"AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"}) {
        SCOPED_TRACE(version);
        const bool dropped = version < "AC1024";
        const std::string original = drawing(version, zero);
        writeFile(folder / (version + ".dxf"), original);
        const auto result = ask("D = DXF file=" + version +
                                    ".dxf\n"
                                    "? unhandled D -> none\n"
                                    "? roundtrip D -> identical\n",
                                &files);
        ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result));
        for (const Answer& answer : std::get<std::vector<Answer>>(result)) {
            EXPECT_TRUE(answer.matches) << answer.expected << " / " << answer.actual;
        }
        EXPECT_EQ(difference(original, original), std::nullopt);
        EXPECT_EQ(difference(original, drawing(version, "")).has_value(), !dropped);
        // With another value, twice, or out of its place it is a difference.
        EXPECT_NE(difference(original, drawing(version, other)), std::nullopt);
        EXPECT_NE(difference(drawing(version, other), drawing(version, "")), std::nullopt);
        EXPECT_NE(difference(drawing(version, zero + zero), drawing(version, "")), std::nullopt);
        std::string moved = drawing(version, "");
        const std::string_view name = "  2\n*D1\n 10\n150.0\n";
        const std::size_t at = moved.find(name);
        ASSERT_NE(at, std::string::npos);
        moved.replace(at, name.size(), "  2\n*D1\n280\n0\n 10\n150.0\n");
        EXPECT_NE(difference(moved, drawing(version, "")), std::nullopt);
        // Nor is it in its place after the data of an application.
        const std::string application = "102\n{MYAPP\n 70\n1\n102\n}\n";
        const std::string apart = drawing(version, application + zero);
        EXPECT_NE(difference(apart, drawing(version, application)), std::nullopt);
        writeFile(folder / "apart.dxf", apart);
        const auto answers =
            ask("D = DXF file=apart.dxf\n"
                "? unhandled D -> none\n"
                "? roundtrip D -> identical\n",
                &files);
        ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(answers));
        const auto& both = std::get<std::vector<Answer>>(answers);
        ASSERT_EQ(both.size(), 2U);
        EXPECT_TRUE(both[0].matches) << both[0].actual;
        EXPECT_EQ(both[1].matches, !dropped) << both[1].actual;
        // Never added, nor dropped by a conversion to 2018.
        EXPECT_NE(difference(drawing(version, ""), original), std::nullopt);
        EXPECT_NE(difference(original, drawing("AC1032", "")), std::nullopt);
    }
}

TEST(FileQuestions, RoundtripKeepsTheVersionRead) {
    const fs::path folder = emptyFolder("roundtrip-version");
    CaseFiles files{folder, std::nullopt};
    for (const std::string version : {"AC1015", "AC1027"}) {
        SCOPED_TRACE(version);
        Completed parts;
        parts.version = version;
        const std::string original = drawingWith(parts);
        writeFile(folder / "plan.dxf", original);
        const auto read = io::readDxf(original);
        ASSERT_TRUE(read.ok());
        const auto cadx = io::writeCadx(read.value().document);
        ASSERT_TRUE(cadx.ok());
        writeFile(folder / "plan.cadx", cadx.value());
        const std::string questions =
            "D = DXF file=plan.dxf\n"
            "C = CADX file=plan.cadx\n"
            "? roundtrip D -> identical\n"
            "? roundtrip D as=cadx -> identical\n"
            "? roundtrip C -> identical\n"
            "? roundtrip C as=dxf -> identical\n"
            "? version C -> " +
            version + "\n";
        const auto result = ask(questions, &files);
        ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result));
        for (const Answer& answer : std::get<std::vector<Answer>>(result)) {
            EXPECT_TRUE(answer.matches) << "line " << answer.line << ": " << answer.actual;
        }
    }
}

TEST(FileQuestions, RoundtripRefusesAnyOtherGroupAdded) {
    const std::string old = drawingWith({});
    const auto read = io::readDxf(old);
    ASSERT_TRUE(read.ok());
    const auto before = io::readGroups(old);
    ASSERT_TRUE(before.ok());
    const auto difference = [&](const std::string& rewritten) {
        const auto after = io::readGroups(rewritten);
        EXPECT_TRUE(after.ok());
        return after.ok() ? detail::firstDifference(before.value(), after.value(),
                                                    read.value().document, Tolerances{})
                          : std::optional<std::string>{"unreadable"};
    };
    EXPECT_EQ(difference(drawingWith(kComplete)), std::nullopt);
    EXPECT_EQ(difference(old), std::nullopt);

    const auto changed = [](auto member, const std::string& text) {
        Completed parts = kComplete;
        parts.*member = text;
        return drawingWith(parts);
    };
    // Another value, or a second group.
    for (const std::string& rewritten :
         {changed(&Completed::plotStyle, "390\nF\n"), changed(&Completed::plotStyle, "348\n0\n"),
          changed(&Completed::plotStyle, "390\n0\n390\n0\n"),
          changed(&Completed::plainPlotStyle, "390\nF\n"),
          changed(&Completed::tableClass, "AcDbDimStyle"),
          changed(&Completed::normal, "210\n0\n220\n0\n230\n-1\n"),
          changed(&Completed::normal, "210\n0\n220\n0\n230\n1\n 39\n1.0\n"),
          changed(&Completed::associative, " 71\n1\n"), changed(&Completed::count, " 97\n1\n"),
          changed(&Completed::pixelSize, " 47\n0.5\n"),
          changed(&Completed::pixelSize, " 47\n1.0\n 47\n1.0\n")}) {
        EXPECT_NE(difference(rewritten), std::nullopt) << rewritten;
    }
    // Nor a 47 where no path comes from an internal point.
    const auto fromObjects = [](std::string text) {
        const std::string_view flags = " 92\n7\n";
        for (std::size_t at = text.find(flags); at != std::string::npos; at = text.find(flags)) {
            text.replace(at, flags.size(), " 92\n3\n");
        }
        return text;
    };
    const std::string objects = fromObjects(changed(&Completed::pixelSize, ""));
    const auto objectsRead = io::readDxf(objects);
    const auto objectsBefore = io::readGroups(objects);
    const auto objectsAfter = io::readGroups(fromObjects(drawingWith(kComplete)));
    ASSERT_TRUE(objectsRead.ok() && objectsBefore.ok() && objectsAfter.ok());
    EXPECT_NE(detail::firstDifference(objectsBefore.value(), objectsAfter.value(),
                                      objectsRead.value().document, Tolerances{}),
              std::nullopt);
    // The right group out of its place.
    Completed misplaced = kComplete;
    misplaced.associative = "";
    misplaced.normal += " 71\n0\n";
    EXPECT_NE(difference(drawingWith(misplaced)), std::nullopt);
    misplaced = kComplete;
    misplaced.pixelSize = "";
    misplaced.count += " 47\n1.0\n";
    EXPECT_NE(difference(drawingWith(misplaced)), std::nullopt);
    std::string afterPlot = drawingWith(kComplete);
    const std::string_view right = "370\n-3\n390\n0\n290\n1\n";
    const std::size_t at = afterPlot.find(right);
    ASSERT_NE(at, std::string::npos);
    afterPlot.replace(at, right.size(), "370\n-3\n290\n1\n390\n0\n");
    EXPECT_NE(difference(afterPlot), std::nullopt);
    EXPECT_EQ(difference(changed(&Completed::plotStyle, "390\nF\n")).value_or(""),
              "line 51: 347 \"98\" became 390 \"F\"");
}

// The ATTRIB of an INSERT are entities of the DXF with their own handle:
// count counts those of the handled INSERT as "statistics:" does, unhandled
// those inside an unhandled INSERT, and entity answers with the line of
// "entities:" (docs/tappe/0.8/PT18-blocchi-dxf.md; decision of 2026-11-17 in
// issue #697). A SEQEND is no entity.
TEST(FileQuestions, AttributesOfAnInsertAreEntitiesOfTheDrawing) {
    const fs::path folder = emptyFolder("attributes");
    writeFile(folder / "plan.dxf", kAttributesDxf);
    CaseFiles files{folder, std::nullopt};
    const std::string text =
        "D = DXF file=plan.dxf\n"
        "? count D -> ATTRIB 2; INSERT 1\n"
        "? unhandled D -> ATTRIB 1; INSERT 1\n"
        "? entity D 100 -> INSERT block=\"PIN\" insertion=10,20 scale=1,1 rotation=0\n"
        "? entity D 110 -> unhandled INSERT\n"
        "? entity D 111 -> unhandled ATTRIB\n"
        "? entity D 103 -> none\n"
        "? entity D 112 -> none\n";
    std::variant<std::vector<Answer>, ParseError> result = ask(text, &files);
    ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result))
        << std::get<ParseError>(result).message;
    for (const Answer& answer : std::get<std::vector<Answer>>(result)) {
        EXPECT_TRUE(answer.matches) << "line " << answer.line << "\n  expected: " << answer.expected
                                    << "\n  obtained: " << answer.actual;
    }

    // entity gives the line of "entities:" of the ATTRIB, without its
    // identifier: owner, TEXT properties, tag, properties and ~box.
    const std::string answered = [&files] {
        std::variant<std::vector<Answer>, ParseError> lines =
            ask("D = DXF file=plan.dxf\n? entity D 102 -> none\n", &files);
        return std::holds_alternative<std::vector<Answer>>(lines)
                   ? std::get<std::vector<Answer>>(lines).at(0).actual
                   : std::string{};
    }();
    const auto read = io::readDxf(kAttributesDxf);
    ASSERT_TRUE(read.ok());
    const core::Document& document = read.value().document;
    std::vector<const core::EntityRecord*> records;
    for (const core::EntityRecord& record : document.entities()) {
        records.push_back(&record);
    }
    std::string expected;
    for (const detail::EntityLine& line : detail::entityLines(records, document)) {
        if (line.id == 0x102) {
            expected = line.text.substr(line.text.find(' ') + 1);
        }
    }
    ASSERT_FALSE(expected.empty());
    EXPECT_EQ(answered, expected);
    expectContains(answered, "ATTRIB owner=256 position=12,20 ");
    expectContains(answered, R"( value="X9" tag="CODE" invisible=yes ~box=)");
    result = ask("D = DXF file=plan.dxf\n? entity D 101 -> none\n", &files);
    ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result));
    expectContains(std::get<std::vector<Answer>>(result).at(0).actual,
                   R"( value="-K1" tag="REF" color=1 ~box=)");
}

// ---------------------------------------------------------------------------
// tecnigrafo-script with files

struct Outcome {
    int code{0};
    std::string output;
};

Outcome check(const fs::path& folder, const fs::path& output,
              const std::optional<fs::path>& sources) {
    std::ostringstream out;
    CheckOptions options;
    options.output = output;
    const int code = checkCase(folder, options, out, sources);
    return {code, out.str()};
}

TEST(CheckWithFiles, QuestionsReadSourcesOnlyWithTheirFolder) {
    const fs::path folder = emptyFolder("case-sources");
    writeFile(folder / "domande.tgq", "D = DXF source=esempio\n? count D -> LINE 1\n");
    const fs::path output = kRoot / "case-sources-output";
    const Outcome without = check(folder, output, std::nullopt);
    EXPECT_EQ(without.code, kExitInvalid);
    expectContains(without.output, "--sources");
    // With it the case is valid: passed once io reads DXF, failed before.
    const Outcome with = check(folder, output, sourcesFolder());
    EXPECT_NE(with.code, kExitInvalid) << with.output;
}

TEST(CheckWithFiles, ScriptsWorkOnFreshCopiesOfTheFilesOfTheCase) {
    const fs::path folder = emptyFolder("case-copies");
    writeFile(folder / "script.tgs", "PLINE\n0,0\n10,0\n\n");
    // Not the report the script gives, but with the echo of every line, so
    // that the case runs and fails (docs/adr/0037, point 3).
    writeFile(folder / "atteso.txt",
              "messages:\n  Command: PLINE\n  Specify start point: 0,0\n"
              "  Specify next point or [Arc/Undo]: 10,0\n  Specify next point or [Arc/Undo]:\n");
    writeFile(folder / "plan.dxf", kDxf);
    writeFile(folder / "dati" / "altro.dxf", kDxf);
    const fs::path output = kRoot / "case-copies-output";
    const fs::path files = output / std::string{kCaseFilesFolder};
    writeFile(files / "stale.dxf", "saved by a previous run");

    EXPECT_EQ(check(folder, output, std::nullopt).code, kExitFailed);
    EXPECT_EQ(readFile(files / "plan.dxf"), kDxf);
    EXPECT_EQ(readFile(files / "dati" / "altro.dxf"), kDxf);
    EXPECT_FALSE(fs::exists(files / "stale.dxf"));
    EXPECT_FALSE(fs::exists(files / "script.tgs"));
    EXPECT_FALSE(fs::exists(files / "atteso.txt"));
}

TEST(CheckWithFiles, RunAcceptsSources) {
    const fs::path folder = emptyFolder("run-sources");
    writeFile(folder / "script.tgs", "PLINE\n0,0\n10,0\n\n");
    std::ostringstream withSources;
    std::ostringstream without;
    std::ostringstream err;
    EXPECT_EQ(runScriptFile(folder / "script.tgs", std::nullopt, withSources, err, sourcesFolder()),
              kExitPassed);
    EXPECT_EQ(runScriptFile(folder / "script.tgs", std::nullopt, without, err), kExitPassed);
    EXPECT_EQ(withSources.str(), without.str());
}

// ---------------------------------------------------------------------------
// The report

TEST(Level1WithFiles, AReportOfMilestone04StaysTheSame) {
    const std::string text = readFile(fs::path{TG_SCRIPT_TEST_DATA} / "pline.tgs");
    std::variant<Script, ParseError> parsed = parseScript(text);
    ASSERT_TRUE(std::holds_alternative<Script>(parsed));
    CaseFiles files{emptyFolder("level1"), sourcesFolder()};
    const std::string report = runLevel1(std::get<Script>(parsed), {&files});
    EXPECT_EQ(report, runLevel1(std::get<Script>(parsed)));
    EXPECT_EQ(report.find("drawing:"), std::string::npos);
    EXPECT_EQ(report.find("units:"), std::string::npos);
    EXPECT_EQ(report.find("unhandled:"), std::string::npos);
}

/// The section of the report for this editor, with an idle runner.
std::string section(edit::Editor& editor, edit::DocumentFile& file) {
    const cmd::CommandRegistry registry;
    cmd::CommandRunner runner(registry, editor);
    runner.setDocumentFile(&file);
    std::string out;
    writeState({"final", editor, runner, runner.documentFile(), {}, std::nullopt, {}}, out);
    return out;
}

/// The line of `field` in `text`, or "" if it is not written.
std::string field(const std::string& text, std::string_view name) {
    const std::string start = "\n" + std::string{name} + ": ";
    const std::size_t at = text.find(start);
    if (at == std::string::npos) {
        return {};
    }
    const std::size_t end = text.find('\n', at + 1);
    return text.substr(at + 1, end - at - 1);
}

TEST(ReportFields, WrittenOnlyWhenDifferentFromANewSession) {
    core::Document document;
    edit::Editor editor(document);
    edit::DocumentFile file;
    std::string text = section(editor, file);
    EXPECT_EQ(field(text, "drawing"), "");
    EXPECT_EQ(field(text, "units"), "");
    EXPECT_EQ(field(text, "unhandled"), "");

    // A drawing never saved: its changes alone write nothing.
    editor.beginTransaction("Line");
    static_cast<void>(editor.add(core::Line{{0.0, 0.0}, {1.0, 0.0}}));
    editor.commit();
    EXPECT_EQ(field(section(editor, file), "drawing"), "");

    file.setSaved("plan.dxf");
    editor.markSaved();
    text = section(editor, file);
    EXPECT_EQ(field(text, "drawing"), "drawing: plan.dxf");
    // After ortho, before pointer, in this order.
    expectContains(text, "ortho: off\ndrawing: plan.dxf\npointer: none\n");

    editor.beginTransaction("INSUNITS");
    EXPECT_TRUE(editor.tables().setUnits(6));
    editor.commit();
    text = section(editor, file);
    expectContains(text, "ortho: off\ndrawing: plan.dxf, modified\nunits: 6\npointer: none\n");

    // Undo back to the saved position: not modified, units of a new drawing.
    EXPECT_TRUE(editor.undo());
    text = section(editor, file);
    EXPECT_EQ(field(text, "drawing"), "drawing: plan.dxf");
    EXPECT_EQ(field(text, "units"), "");
}

TEST(ReportFields, UnhandledEntitiesByTypeInAlphabeticalOrder) {
    core::Document read;
    read.insertRaw({core::EntityId{0x30}, 1, "INSERT", {}});
    read.insertRaw({core::EntityId{0x31}, 2, "HATCH", {}});
    read.insertRaw({core::EntityId{0x32}, 3, "HATCH", {}});
    core::Document document;
    edit::Editor editor(document);
    edit::DocumentFile file;
    file.setSaved("plan.dxf");
    editor.replaceDocument(std::move(read));
    const std::string text = section(editor, file);
    expectContains(text, "ortho: off\ndrawing: plan.dxf\nunhandled: HATCH 2, INSERT 1\n");
    // Not drawn, not listed among the entities nor in the statistics.
    expectContains(text, "entities:\nmessages:\n");
    expectContains(text, "statistics:\n");
    EXPECT_EQ(text.find("HATCH 2\n"), std::string::npos);
}

}  // namespace
}  // namespace tg::script
