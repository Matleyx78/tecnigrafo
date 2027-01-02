// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The questions about drawings read from DWG files (docs/verifica/domande.md,
// "I DWG"; docs/tappe/0.8.3/PT4-domande-dwg.md). The files are built here
// (io/dwg_build.hpp); the drawings with entities, which the reader does not
// decode yet, are documents, and the questions are called directly.

#include "../io/dwg_build.hpp"
#include "dwg/dwg_entities_simple.hpp"
#include "dwg/dwg_tables.hpp"
#include "question_table.hpp"
#include "tg/core/color.hpp"
#include "tg/core/dim_style_table.hpp"
#include "tg/core/dimension.hpp"
#include "tg/core/document.hpp"
#include "tg/core/line.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/text.hpp"
#include "tg/core/text_style_table.hpp"
#include "tg/io/file_access.hpp"
#include "tg/io/io.hpp"
#include "tg/script/case_files.hpp"
#include "tg/script/compare.hpp"
#include "tg/script/number_format.hpp"
#include "tg/script/questions.hpp"
#include "tg/script/script.hpp"
#include "tg/script/text_format.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::script::detail {
namespace {

constexpr std::string_view kCutFile = "damaged DWG file: the file header is incomplete";

/// Files kept in memory, by name.
class MemoryFiles final : public io::FileAccess {
public:
    explicit MemoryFiles(std::map<std::string, std::string, std::less<>> files)
        : m_files(std::move(files)) {}

    [[nodiscard]] io::Result<std::string> read(std::string_view name) override {
        const auto found = m_files.find(name);
        if (found == m_files.end()) {
            return io::Error{io::Error::Kind::File, 0, "does not exist"};
        }
        return found->second;
    }

    [[nodiscard]] std::optional<io::Error> write(std::string_view name,
                                                 std::string_view bytes) override {
        m_files.insert_or_assign(std::string{name}, std::string{bytes});
        return std::nullopt;
    }

    [[nodiscard]] bool exists(std::string_view name) const override {
        return m_files.contains(name);
    }

private:
    std::map<std::string, std::string, std::less<>> m_files;
};

FileDrawing drawingOf(FileFormat format, core::Document document, std::string bytes = {}) {
    return FileDrawing{format, std::move(bytes), io::ReadResult{std::move(document), {}}};
}

/// Asks a question written as in a .tgq file about `files`.
QuestionResult ask(const FileDrawings& files, std::string_view question,
                   const Tolerances& tolerances = {}) {
    std::vector<std::string_view> words;
    while (!question.empty()) {
        words.push_back(question.substr(0, question.find(' ')));
        question.remove_prefix(std::min(words.back().size() + 1, question.size()));
    }
    const core::Document document = core::Document::newDrawing();
    const std::vector<std::string> names;
    const std::vector<core::EntityId> ids;
    const ImportedBlocks imports;
    const QuestionRow* row = findQuestion(words.front());
    if (row == nullptr || row->function == nullptr) {
        return ArgumentError{"no such question"};
    }
    words.erase(words.begin());
    return row->function({document, names, ids, files, tolerances, nullptr, imports}, words);
}

std::string answer(const FileDrawings& files, std::string_view question,
                   const Tolerances& tolerances = {}) {
    const QuestionResult result = ask(files, question, tolerances);
    if (const auto* error = std::get_if<ArgumentError>(&result)) {
        return (error->notImplemented ? "pending: " : "invalid: ") + error->message;
    }
    return std::get<std::string>(result);
}

core::EntityRecord line(std::uint64_t handle, core::Vec2 end) {
    return core::EntityRecord{core::EntityId{handle}, core::Line{{0.0, 0.0}, end}};
}

/// Answers `versions A B`.
std::string versions(core::Document a, core::Document b, const Tolerances& tolerances = {}) {
    FileDrawings files;
    files.emplace("A", drawingOf(FileFormat::Dwg, std::move(a)));
    files.emplace("B", drawingOf(FileFormat::Dwg, std::move(b)));
    return answer(files, "versions A B", tolerances);
}

/// A drawing with the layer "Muri" and the line 300 on it.
core::Document sample() {
    core::Document document = core::Document::newDrawing();
    core::Layer layer;
    layer.name = "Muri";
    layer.linetype = document.layers().front().linetype;
    const core::LayerId id = document.addLayer(layer);
    core::EntityRecord record = line(0x300, {10.0, 5.0});
    record.properties = document.current();
    record.properties.layer = id;
    document.insert(std::move(record));
    return document;
}

core::Layer layerNamed(const core::Document& document, std::string_view name) {
    for (const core::Layer& layer : document.layers()) {
        if (layer.name == name) {
            return layer;
        }
    }
    ADD_FAILURE() << "no layer " << name;
    return {};
}

// ---------------------------------------------------------------------------
// Definitions, open-error, recode: the files are read with readDwg

/// A DWG with the LINE 2F, whose data cannot be read.
std::string builtDwg() {
    io::dwg::testing::DwgBuild file;
    file.objects.push_back({0x2F, 0x13, {}, {}, {}});
    return file.build();
}

/// A whole DWG and a truncated one, as sources and beside the case.
MemoryFiles dwgFiles() {
    const std::string sources{kSourcesPrefix};
    return MemoryFiles{{{sources + "whole", builtDwg()},
                        {sources + "cut", "AC1032"},
                        {"whole.dwg", builtDwg()},
                        {"cut.dwg", "AC1032"}}};
}

TEST(DwgQuestions, DefinitionsReadTheFile) {
    MemoryFiles files = dwgFiles();
    for (const std::string_view from : {"source=whole", "file=whole.dwg"}) {
        const auto result = answerQuestions("W = DWG " + std::string{from} +
                                                "\n? version W -> AC1032"
                                                "\n? raw W types=LINE -> LINE 1"
                                                "\n? recode W -> same"
                                                "\n? recode W types=LINE,LAYER -> same\n",
                                            &files);
        const auto* error = std::get_if<ParseError>(&result);
        ASSERT_EQ(error, nullptr) << error->message;
        ASSERT_EQ(std::get<std::vector<Answer>>(result).size(), 4U);
        for (const Answer& each : std::get<std::vector<Answer>>(result)) {
            EXPECT_TRUE(each.matches) << from << ": " << each.actual;
        }
    }
}

TEST(DwgQuestions, ADefinitionThatCannotBeReadStopsTheFile) {
    MemoryFiles files = dwgFiles();
    for (const std::string_view text : {"W = DWG source=cut\n", "W = DWG file=cut.dwg\n"}) {
        const auto result = answerQuestions(text, &files);
        const auto* error = std::get_if<ParseError>(&result);
        ASSERT_NE(error, nullptr) << text;
        EXPECT_FALSE(error->notImplemented) << text;
        EXPECT_NE(error->message.find(kCutFile), std::string::npos) << error->message;
        // No frontier for the early check: it is an error of the case.
        const auto prefix = answerQuestionsUntilFrontier(text, &files);
        EXPECT_TRUE(std::holds_alternative<ParseError>(prefix)) << text;
    }
}

TEST(DwgQuestions, OpenErrorReadsADwg) {
    MemoryFiles files = dwgFiles();
    const std::string expected = "\"" + std::string{kCutFile} + "\"";
    const auto result = answerQuestions(
        "? open-error source=cut -> " + expected + "\n? open-error file=cut.dwg -> " + expected +
            "\n? open-error source=whole -> none\n? open-error file=whole.dwg -> none\n",
        &files);
    ASSERT_TRUE(std::holds_alternative<std::vector<Answer>>(result));
    ASSERT_EQ(std::get<std::vector<Answer>>(result).size(), 4U);
    for (const Answer& each : std::get<std::vector<Answer>>(result)) {
        EXPECT_TRUE(each.matches) << each.actual;
    }
    const auto missing = answerQuestions("? open-error file=missing.dwg -> none\n", &files);
    const auto* error = std::get_if<ParseError>(&missing);
    ASSERT_NE(error, nullptr);
    EXPECT_FALSE(error->notImplemented);
    EXPECT_NE(error->message.find("does not exist"), std::string::npos) << error->message;
}

TEST(DwgQuestions, RecodeOfAFileThatCannotBeReadIsAnError) {
    FileDrawings files;
    files.emplace("W", drawingOf(FileFormat::Dwg, sample(), "AC1032"));
    const std::string expected = "error: " + std::string{kCutFile};
    EXPECT_EQ(answer(files, "recode W"), expected);
    EXPECT_EQ(answer(files, "recode W types=LINE,LAYER"), expected);
}

TEST(DwgQuestions, RebuildComparesTheTypesThatCanBeWritten) {
    io::dwg::testing::DwgBuild file;
    io::dwg::LtypeRecord linetype;
    linetype.common.object.handle = {0, 0x15};
    linetype.common.name = "Continuous";
    io::dwg::LayerRecord layer;
    layer.common.object.handle = {0, 0x10};
    layer.common.name = "0";
    layer.linetype = {5, 0x15};
    io::dwg::LineEntity line;
    line.common.object.handle = {0, 0x2F};
    line.common.layer = {5, 0x10};
    line.end = {10.0, 5.0, 0.0};
    file.objects.push_back(io::dwg::testing::objectOf(0x10, 0x33, layer));
    file.objects.push_back(io::dwg::testing::objectOf(0x15, 0x39, linetype));
    file.objects.push_back(io::dwg::testing::objectOf(0x2F, 0x13, line));
    FileDrawings files;
    files.emplace("W", drawingOf(FileFormat::Dwg, sample(), file.build()));
    files.emplace("Cut", drawingOf(FileFormat::Dwg, sample(), "AC1032"));
    EXPECT_EQ(answer(files, "rebuild W types=LINE"), "same");
    EXPECT_EQ(answer(files, "rebuild W types=LINE,VIEWPORT,ARC"), "none VIEWPORT; none ARC");
    EXPECT_EQ(answer(files, "rebuild Cut"), "error: " + std::string{kCutFile});
}

TEST(DwgQuestions, WritingQuestionsValidateTheirArgumentsBeforeAnswering) {
    FileDrawings files;
    files.emplace("W", drawingOf(FileFormat::Dwg, sample(), "AC1032"));
    files.emplace("D", drawingOf(FileFormat::Dxf, sample()));
    for (const std::string_view question : {"roundtrip W", "roundtrip D as=dwg2010",
                                            "roundtrip W as=dwg2013", "roundtrip D as=dwg2018"}) {
        EXPECT_TRUE(std::holds_alternative<NotYet>(ask(files, question))) << question;
    }
    for (const std::string_view question :
         {"rebuild W types=", "rebuild W types=LINE,", "rebuild W types=LINE,,LAYER", "losses W",
          "losses W as=dwg2007", "roundtrip W as=dwg2007"}) {
        EXPECT_TRUE(answer(files, question).starts_with("invalid: wrong arguments")) << question;
    }
    EXPECT_EQ(answer(files, "rebuild D"), "invalid: the drawing 'D' is not a DWG");
    EXPECT_EQ(answer(files, "losses X as=dxf"), "invalid: no drawing named 'X' is read above");
}

TEST(DwgQuestions, LossesCountsTheRawObjectsExceptInTheVersionRead) {
    constexpr std::uint16_t kObjectType = 79;  // not an entity
    core::RawDrawing raw;
    raw.version = "AC1027";
    raw.dwg.emplace();
    raw.dwg->version = "AC1027";
    raw.dwg->objects = {{core::EntityId{0x30}, kObjectType, "XRECORD", {}, 0, false},
                        {core::EntityId{0x31}, kObjectType, "ACAD_PROXY_OBJECT", {}, 0, false},
                        {core::EntityId{0x32}, kObjectType, "XRECORD", {}, 0, false},
                        {core::EntityId{0x33}, kObjectType, "DICTIONARY", {}, 0, true}};
    core::Document document = sample();
    document.setRaw(std::move(raw));
    FileDrawings files;
    files.emplace("W", drawingOf(FileFormat::Dwg, std::move(document)));
    for (const std::string_view format : {"dxf", "cadx", "dwg2010", "dwg2018"}) {
        EXPECT_EQ(answer(files, "losses W as=" + std::string{format}),
                  "ACAD_PROXY_OBJECT 1; XRECORD 2")
            << format;
    }
    EXPECT_EQ(answer(files, "losses W as=dwg2013"), "none");
}

// ---------------------------------------------------------------------------
// twin and raw

TEST(DwgQuestions, TwinComparesWithTheDxf) {
    const core::Document document = sample();
    const io::Result<std::string> written = io::writeDxf(document, io::DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    core::Document moved = sample();
    moved.replaceEntity(core::EntityId{0x300}, core::Line{{0.0, 0.0}, {10.0, 6.0}});
    const io::Result<std::string> other = io::writeDxf(moved, io::DxfVersion::R2018);
    ASSERT_TRUE(other.ok());
    FileDrawings files;
    files.emplace("W", drawingOf(FileFormat::Dwg, document));
    files.emplace("T", drawingOf(FileFormat::Dxf, document, written.value()));
    files.emplace("Other", drawingOf(FileFormat::Dxf, moved, other.value()));
    EXPECT_EQ(answer(files, "twin W T types=LINE,LAYER,HEADER,CLASSES"), "same");
    EXPECT_EQ(answer(files, "twin W Other types=LINE"), "different 300 LINE 21");
    EXPECT_EQ(answer(files, "twin W Other types=LAYER"), "same");
    EXPECT_EQ(answer(files, "twin W Other types=LINE", {2.0}), "same");
    // Without types=, every object and the two pseudo-types.
    EXPECT_EQ(answer(files, "twin W T"), "same");
    EXPECT_EQ(answer(files, "twin W Other"), "different 300 LINE 21");
}

TEST(DwgQuestions, TwinWritesTheVersionOfTheDrawing) {
    const std::string twin =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1024\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n0\nLINE\n5\n2F\n100\nAcDbEntity\n8\n0\n100\nAcDbLine\n"
        "10\n0.0\n20\n0.0\n30\n0.0\n11\n10.0\n21\n5.0\n31\n0.0\n0\nENDSEC\n0\nEOF\n";
    const io::Result<io::ReadResult> read = io::readDxf(twin);
    ASSERT_TRUE(read.ok());
    FileDrawings files;
    files.emplace("W", drawingOf(FileFormat::Dwg, read.value().document));
    files.emplace("T", drawingOf(FileFormat::Dxf, read.value().document, twin));
    // In another version $ACADVER would differ.
    const std::string header = answer(files, "twin W T types=HEADER");
    EXPECT_EQ(header.find("$ACADVER"), std::string::npos) << header;
    EXPECT_EQ(answer(files, "twin W T types=LINE"), "same");
}

TEST(DwgQuestions, RawListsTheTypesAskedFor) {
    FileDrawing drawing = drawingOf(FileFormat::Dwg, sample());
    drawing.read.report.raw = {{"SUN", 1}, {"SURFACE", 3}, {"MATERIAL", 2}};
    FileDrawings files;
    files.emplace("W", std::move(drawing));
    EXPECT_EQ(answer(files, "raw W types=SURFACE,SUN"), "SUN 1; SURFACE 3");
    EXPECT_EQ(answer(files, "raw W types=LINE"), "none");
}

TEST(DwgQuestions, RawWithoutTypesListsEveryType) {
    FileDrawing drawing = drawingOf(FileFormat::Dwg, sample());
    drawing.read.report.raw = {{"SUN", 1}, {"SURFACE", 3}, {"MATERIAL", 2}};
    FileDrawings files;
    files.emplace("W", std::move(drawing));
    files.emplace("Empty", drawingOf(FileFormat::Dwg, sample()));
    EXPECT_EQ(answer(files, "raw W"), "MATERIAL 2; SUN 1; SURFACE 3");
    EXPECT_EQ(answer(files, "raw Empty"), "none");
}

TEST(DwgQuestions, WrongArgumentsAreErrorsOfTheFile) {
    FileDrawings files;
    files.emplace("W", drawingOf(FileFormat::Dwg, sample()));
    files.emplace("T", drawingOf(FileFormat::Dxf, sample()));
    const auto expectInvalid = [&files](std::string_view question, std::string_view part) {
        const std::string text = answer(files, question);
        EXPECT_TRUE(text.starts_with("invalid: ")) << question << ": " << text;
        EXPECT_NE(text.find(part), std::string::npos) << question << ": " << text;
    };
    expectInvalid("twin W W types=LINE", "'W' is not a DXF");
    expectInvalid("twin W W", "'W' is not a DXF");
    expectInvalid("twin T T types=LINE", "'T' is not a DWG");
    expectInvalid("versions W T", "'T' is not a DWG");
    expectInvalid("recode T", "'T' is not a DWG");
    expectInvalid("raw T types=LINE", "'T' is not a DWG");
    expectInvalid("twin W X types=LINE", "no drawing named 'X' is read above");
    expectInvalid("raw X", "no drawing named 'X' is read above");
    for (const std::string_view question :
         {"twin W", "twin W T types=", "twin W T types=LINE,", "twin W T types=,LINE",
          "twin W T type=LINE", "twin W T types=LINE types=ARC", "versions W", "versions W W W",
          "versions W W types=LINE", "recode", "recode W LINE", "raw", "raw W types=A,,B"}) {
        expectInvalid(question, "wrong arguments, expected: ");
    }
}

// ---------------------------------------------------------------------------
// versions

TEST(DwgVersions, RawGroupsDoNotCount) {
    core::Document a = sample();
    core::Layer layer = layerNamed(a, "Muri");
    layer.extras = {{348, "0"}};
    a.replaceLayer(layer);
    core::Document b = core::Document::newDrawing();
    layer.extras.clear();
    b.insertLayer(layer, b.layers().size());
    core::EntityRecord record = a.entities().front();
    record.extras.extended = {{1001, "ACAD"}, {1000, "data"}};
    b.insert(std::move(record));
    EXPECT_EQ(versions(a, a), "same");
    EXPECT_EQ(versions(a, b), "same");
    EXPECT_EQ(versions(core::Document::newDrawing(), core::Document::newDrawing()), "same");
}

TEST(DwgVersions, EntitiesByHandle) {
    core::Document moved = sample();
    moved.replaceEntity(core::EntityId{0x300}, core::Line{{0.0, 0.0}, {10.0, 5.25}});
    EXPECT_EQ(versions(sample(), moved), "different entities 300");
    EXPECT_EQ(versions(sample(), moved, {0.5}), "same");
    core::Document more = sample();
    more.insert(line(0x3A0, {1.0, 1.0}));
    EXPECT_EQ(versions(more, sample()), "only-a entities 3A0");
    EXPECT_EQ(versions(sample(), more), "only-b entities 3A0");
}

TEST(DwgVersions, UnhandledEntities) {
    core::Document a = sample();
    core::Document b = sample();
    b.insertRaw({core::EntityId{0x3A0}, 0x3A0, "SURFACE", {}});
    EXPECT_EQ(versions(a, b), "only-b entities 3A0");
    // Its groups do not count, its type does.
    a.insertRaw({core::EntityId{0x3A0}, 0x3A0, "SURFACE", {{8, "0"}}});
    EXPECT_EQ(versions(a, b), "same");
    a.replaceRaw({core::EntityId{0x3A0}, 0x3A0, "3DSOLID", {}});
    EXPECT_EQ(versions(a, b), "different entities 3A0");
}

TEST(DwgVersions, RecordsByName) {
    core::Document b = sample();
    core::Layer layer = layerNamed(b, "Muri");
    layer.color = core::Color::fromIndex(1);
    b.replaceLayer(layer);
    EXPECT_EQ(versions(sample(), b), "different layers \"Muri\"");
    // The lists that a report leaves out because they are those of a new
    // session: compared all the same.
    core::Document changed = core::Document::newDrawing();
    core::TextStyleTable styles = changed.textStyles();
    core::TextStyle style = styles.styles().front();
    style.widthFactor = 0.5;
    styles.put(style, changed);
    changed.replaceTextStyles(styles);
    EXPECT_EQ(versions(core::Document::newDrawing(), changed),
              "different text styles " + quoteText(style.name));
}

TEST(DwgVersions, Blocks) {
    const auto withBlock = [](core::Vec2 base, core::Vec2 end) {
        core::Document document = core::Document::newDrawing();
        core::BlockDefinition block{"PIN"};
        block.base = base;
        block.entities.push_back(line(0x200, end));
        block.rawEntities.push_back({core::EntityId{0x201}, 0x201, "SURFACE", {}});
        document.replaceBlock("PIN", std::move(block));
        return document;
    };
    const core::Document block = withBlock({0.0, 0.0}, {1.0, 0.0});
    // The block alone, not its entities one by one.
    EXPECT_EQ(versions(block, core::Document::newDrawing()), "only-a blocks \"PIN\"");
    EXPECT_EQ(versions(core::Document::newDrawing(), block), "only-b blocks \"PIN\"");
    EXPECT_EQ(versions(block, block), "same");
    EXPECT_EQ(versions(block, withBlock({1.0, 0.0}, {1.0, 0.0})), "different blocks \"PIN\"");
    EXPECT_EQ(versions(block, withBlock({0.0, 0.0}, {2.0, 0.0})), "different blocks 200");
}

/// A drawing with the blocks `names`, the entity 200 in the block `owner`, or
/// in the drawing when no block has that name.
core::Document documentWithOwner(const std::vector<std::string>& names, std::string_view owner,
                                 core::Vec2 end = {1.0, 0.0}) {
    core::Document document = core::Document::newDrawing();
    bool placed = false;
    for (const std::string& name : names) {
        core::BlockDefinition block{name};
        if (name == owner) {
            block.entities.push_back(line(0x200, end));
            placed = true;
        }
        document.replaceBlock(name, std::move(block));
    }
    if (!placed) {
        document.insert(line(0x200, end));
    }
    return document;
}

TEST(DwgVersions, AnEntityInAnotherBlockIsOneDifference) {
    const std::vector<std::string> both{"PIN", "SUPPORTO"};
    const core::Document inPin = documentWithOwner(both, "PIN");
    EXPECT_EQ(versions(inPin, documentWithOwner(both, "SUPPORTO")), "different blocks 200");
    EXPECT_EQ(versions(inPin, documentWithOwner(both, "SUPPORTO", {2.0, 0.0})),
              "different blocks 200");
    // Between the drawing and a block: the list of the first drawing.
    const core::Document inDrawing = documentWithOwner(both, "");
    EXPECT_EQ(versions(inPin, inDrawing), "different blocks 200");
    EXPECT_EQ(versions(inDrawing, inPin), "different entities 200");
    // From a block that the other drawing does not have.
    EXPECT_EQ(versions(inPin, documentWithOwner({"SUPPORTO"}, "SUPPORTO")),
              "only-a blocks \"PIN\"; different blocks 200");
    // Each of the two blocks in one drawing only: the handle matches all the
    // same, whether the entity itself is equal or not.
    for (const core::Vec2 end : {core::Vec2{1.0, 0.0}, core::Vec2{2.0, 0.0}}) {
        EXPECT_EQ(versions(documentWithOwner({"PIN"}, "PIN"),
                           documentWithOwner({"SUPPORTO"}, "SUPPORTO", end)),
                  "only-a blocks \"PIN\"; different blocks 200; only-b blocks \"SUPPORTO\"");
    }
}

TEST(DwgVersions, NumbersThatTheReportLeavesOut) {
    // Same within the tolerance in force also when only one of the two is the
    // default, which the report does not write.
    const auto expectTolerance = [](const std::function<core::Document(double)>& withDelta,
                                    std::string_view different) {
        EXPECT_EQ(versions(withDelta(0.0), withDelta(1e-10)), "same") << different;
        EXPECT_EQ(versions(withDelta(1e-10), withDelta(0.0)), "same") << different;
        EXPECT_EQ(versions(withDelta(0.0), withDelta(1e-6)), different);
        EXPECT_EQ(versions(withDelta(1e-6), withDelta(0.0)), different);
        // Two numbers written are compared with each other, not each one with
        // the default.
        EXPECT_EQ(versions(withDelta(8e-10), withDelta(-8e-10)), different);
    };
    const auto withRecord = [](const std::function<void(core::EntityRecord&)>& change) {
        core::Document document = core::Document::newDrawing();
        core::EntityRecord record = line(0x300, {1.0, 0.0});
        change(record);
        document.insert(std::move(record));
        return document;
    };
    expectTolerance(
        [&withRecord](double delta) {
            return withRecord([delta](core::EntityRecord& record) {
                record.properties.linetypeScale = 1.0 + delta;
            });
        },
        "different entities 300");
    for (const std::int16_t code :
         {std::int16_t{30}, std::int16_t{31}, std::int16_t{39}, std::int16_t{210}}) {
        expectTolerance(
            [&withRecord, code](double delta) {
                return withRecord([code, delta](core::EntityRecord& record) {
                    record.extras.placement = {{code, formatNumber(delta)}};
                });
            },
            "different entities 300");
    }
    expectTolerance(
        [](double delta) {
            core::Document document = core::Document::newDrawing();
            core::DimStyleTable styles = document.dimStyles();
            core::DimStyle style = styles.styles().front();
            style.vars = core::DimVariables{};
            style.vars.textHeight += delta;
            styles.put(style, document);
            document.replaceDimStyles(styles);
            return document;
        },
        "different dimension styles " +
            quoteText(core::Document::newDrawing().dimStyles().styles().front().name));
}

TEST(DwgVersions, TextsAreNotNumbers) {
    const auto withText = [](std::string value, double height) {
        core::Text text;
        text.value = std::move(value);
        text.height = height;
        core::Document document = core::Document::newDrawing();
        document.insert(core::EntityRecord{core::EntityId{0x300}, std::move(text)});
        return document;
    };
    const core::Document document = withText("1.0", 2.5);
    EXPECT_EQ(versions(document, document), "same");
    EXPECT_EQ(versions(document, withText("1.00", 2.5)), "different entities 300");
    EXPECT_EQ(versions(document, withText("1.5", 2.5), {1.0}), "different entities 300");
    // The numbers around the text (its height, its box) keep the tolerance,
    // whatever it contains.
    for (const std::string value : {"1.0", "say \"2.0\"", "\\", "\\\" 3"}) {
        const core::Document higher = withText(value, 2.5625);
        EXPECT_EQ(versions(withText(value, 2.5), higher, {1.0}), "same") << value;
        EXPECT_EQ(versions(withText(value, 2.5), higher), "different entities 300") << value;
    }
}

TEST(DwgVersions, TextsOfTheDimensionVariables) {
    // The report writes them without quotes; DIMPOST may have one (inches).
    const auto withStyle = [](std::string post, double height) {
        core::Document document = core::Document::newDrawing();
        core::DimStyleTable styles = document.dimStyles();
        core::DimStyle style = styles.styles().front();
        style.vars.post = std::move(post);
        style.vars.textHeight = height;
        styles.put(style, document);
        document.replaceDimStyles(styles);
        return document;
    };
    const std::string name =
        quoteText(core::Document::newDrawing().dimStyles().styles().front().name);
    EXPECT_EQ(versions(withStyle("1.0", 3.0), withStyle("1.00", 3.0)),
              "different dimension styles " + name);
    EXPECT_EQ(versions(withStyle("<>\"", 3.0), withStyle("<>\"", 3.25), {0.5}), "same");

    const auto withOverride = [](std::string post, std::string height) {
        core::Dimension dimension;
        dimension.presentation.overrides = {{"DIMPOST", std::move(post)},
                                            {"DIMTXT", std::move(height)}};
        core::Document document = core::Document::newDrawing();
        document.insert(core::EntityRecord{core::EntityId{0x300}, std::move(dimension)});
        return document;
    };
    EXPECT_EQ(versions(withOverride("1.0", "3"), withOverride("1.00", "3")),
              "different entities 300");
    EXPECT_EQ(versions(withOverride("<>\"", "3"), withOverride("<>\"", "3.0")), "same");
    EXPECT_EQ(versions(withOverride("<>\"", "3"), withOverride("<>\"", "3.25"), {0.5}), "same");
}

/// The spline 300 with a control point and a knot moved, and fit points if
/// asked for.
core::Document splineDocument(double point, double knot, bool fitPoints) {
    core::Spline spline;
    spline.controlPoints = {{0.0, 0.0}, {1e6 + point, 0.0}, {2e6, 1e6}, {4e6, 0.0}, {5e6, 0.0}};
    spline.knots = {0.0, 0.0, 0.0, 0.0, 4e6 + knot, 8e6, 8e6, 8e6, 8e6};
    if (fitPoints) {
        spline.fitPoints = {{0.0, 0.0}, {5e6, 0.0}};
        spline.fitTolerance = 0.0;
    }
    core::Document document = core::Document::newDrawing();
    document.insert(core::EntityRecord{core::EntityId{0x300}, std::move(spline)});
    return document;
}

TEST(DwgVersions, SplinesWithinTheBand) {
    // The bands: 2^-44 of 5e6 is 2.8e-7, of 8e6 is 4.5e-7.
    for (const bool fit : {false, true}) {
        const core::Document document = splineDocument(0.0, 0.0, fit);
        EXPECT_EQ(versions(document, splineDocument(2.5e-7, 4e-7, fit)), "same") << fit;
        EXPECT_EQ(versions(document, splineDocument(3e-7, 0.0, fit)), "different entities 300")
            << fit;
        EXPECT_EQ(versions(document, splineDocument(0.0, 5e-7, fit)), "different entities 300")
            << fit;
    }
    // One of the two keeps the fit points (the 2018 of dwg-spline), the other
    // does not: the documents differ and the answer says it.
    EXPECT_EQ(versions(splineDocument(0.0, 0.0, true), splineDocument(0.0, 0.0, false)),
              "different entities 300");
}

TEST(DwgVersions, TheCommonZIsInTheBandOfASpline) {
    const auto withSpline = [](double x, double z, bool fitPoints) {
        core::Spline spline;
        spline.controlPoints = {{0.0, 0.0}, {x, 0.0}, {1.0, 1.0}, {0.0, 1.0}};
        spline.knots = {0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0};
        spline.z = z;
        if (fitPoints) {
            spline.fitPoints = {{0.0, 0.0}, {0.0, 1.0}};
            spline.fitTolerance = 0.0;
        }
        core::Document document = core::Document::newDrawing();
        document.insert(core::EntityRecord{core::EntityId{0x300}, std::move(spline)});
        return document;
    };
    // 2^-44 of 1000 is 5.7e-11, of 1 is 5.7e-14.
    for (const bool fit : {false, true}) {
        const core::Document document = withSpline(1.0, 1000.0, fit);
        EXPECT_EQ(versions(document, withSpline(1.0 + 2e-11, 1000.0, fit)), "same") << fit;
        EXPECT_EQ(versions(document, withSpline(1.0 + 6e-11, 1000.0, fit)),
                  "different entities 300")
            << fit;
        // The Z itself, which is within the tolerance in force.
        EXPECT_EQ(versions(document, withSpline(1.0, 1000.0 + 6e-10, fit)),
                  "different entities 300")
            << fit;
    }
    // 2^-44 of 1e6 is 5.7e-8: beyond the tolerance in force, which is that of
    // the fit points (31).
    EXPECT_EQ(versions(withSpline(1.0, 1e6, false), withSpline(1.0, 1e6 + 2e-8, false)), "same");
    EXPECT_EQ(versions(withSpline(1.0, 1e6, true), withSpline(1.0, 1e6 + 2e-8, true)),
              "different entities 300");
}

TEST(DwgVersions, TheCommonZOfASplineThroughZero) {
    // The report does not write a Z of 0.
    const auto withSpline = [](double size, double z, bool fitPoints) {
        core::Spline spline;
        spline.controlPoints = {{0.0, 0.0}, {size, 0.0}, {size, size}, {0.0, size}};
        spline.knots = {0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0};
        spline.z = z;
        if (fitPoints) {
            spline.fitPoints = {{0.0, 0.0}, {0.0, size}};
            spline.fitTolerance = 0.0;
        }
        core::Document document = core::Document::newDrawing();
        document.insert(core::EntityRecord{core::EntityId{0x300}, std::move(spline)});
        return document;
    };
    const auto bothWays = [&withSpline](double size, double z, bool fit) {
        const std::string forth = versions(withSpline(size, 0.0, fit), withSpline(size, z, fit));
        EXPECT_EQ(versions(withSpline(size, z, fit), withSpline(size, 0.0, fit)), forth);
        return forth;
    };
    // 2^-44 of 1000 is 5.7e-11.
    for (const bool fit : {false, true}) {
        EXPECT_EQ(bothWays(1000.0, 2e-11, fit), "same") << fit;
        EXPECT_EQ(bothWays(1000.0, -2e-11, fit), "same") << fit;
        EXPECT_EQ(bothWays(1000.0, 6e-11, fit), "different entities 300") << fit;
    }
    // 2^-44 of 1e6 is 5.7e-8, beyond the tolerance in force of the fit points.
    EXPECT_EQ(bothWays(1e6, 2e-8, false), "same");
    EXPECT_EQ(bothWays(1e6, 2e-8, true), "different entities 300");
}

}  // namespace
}  // namespace tg::script::detail
