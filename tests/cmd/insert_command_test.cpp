// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// -INSERT (docs/tappe/0.8/PT21-comando-insert.md, "Test richiesti").

#include "tg/cmd/commands/insert_command.hpp"

#include "../io/dwg_symbol.hpp"
#include "../io/saved_dimensions.hpp"
#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_description.hpp"
#include "tg/cmd/command_registry.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/attribute_definition.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/dimension.hpp"
#include "tg/core/insert.hpp"
#include "tg/core/line.hpp"
#include "tg/core/math.hpp"
#include "tg/edit/editor.hpp"
#include "tg/io/file_access.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::cmd {
namespace {

constexpr std::string_view kXScale =
    "Enter X scale factor, specify opposite corner, or [Corner/XYZ] <1>:";
constexpr std::string_view kYScale = "Enter Y scale factor <use X scale factor>:";
constexpr std::string_view kRotation = "Specify rotation angle <0>:";
constexpr std::string_view kPoint = "Specify insertion point or [Basepoint/Scale/Rotate]:";
constexpr std::string_view kName = "Enter block name or [?]:";

class MemoryFiles final : public io::FileAccess {
public:
    io::Result<std::string> read(std::string_view name) override {
        names.emplace_back(name);
        const auto found = contents.find(std::string{name});
        if (found == contents.end()) {
            return io::Error{io::Error::Kind::File, 0, "File not found."};
        }
        return found->second;
    }

    std::optional<io::Error> write(std::string_view name, std::string_view bytes) override {
        contents[std::string{name}] = bytes;
        return {};
    }

    [[nodiscard]] bool exists(std::string_view name) const override {
        return contents.contains(std::string{name});
    }

    std::map<std::string, std::string> contents;
    std::vector<std::string> names;  ///< every file read, in order
};

/// A DXF file whose model space holds `entity`, in `units`; with `layer`,
/// the entity is on a red layer of that name, which the drawing lacks.
std::string dxfFile(const core::Entity& entity, int units = 4, std::string_view layer = {}) {
    core::Document file = core::Document::newDrawing();
    file.setUnits(units);
    edit::Editor editor(file);
    editor.beginTransaction("File");
    const core::EntityId id = editor.add(entity);
    if (!layer.empty()) {
        core::Layer record;
        record.name = std::string{layer};
        record.color = core::Color::fromIndex(1);
        record.linetype = file.continuousLinetype();
        const std::optional<core::LayerId> added = editor.tables().addLayer(record);
        core::EntityProperties properties = file.find(id)->properties;
        properties.layer = added.value_or(properties.layer);
        editor.setProperties(id, properties);
    }
    editor.commit();
    return io::writeDxf(file, io::DxfVersion::R2018).value();
}

core::BlockDefinition lineBlock(std::string name, int units = 0, core::Vec2 end = {10, 0}) {
    core::BlockDefinition block{std::move(name)};
    block.units = units;
    block.entities.push_back({{}, core::Line{{0, 0}, end}});
    return block;
}

core::BlockDefinition attributeBlock(std::string defaultValue = "A1") {
    core::BlockDefinition block{"Labels"};
    core::AttributeDefinition first;
    first.tag = "CODE";
    first.prompt = "Part code";
    first.text.value = std::move(defaultValue);
    first.text.height = 1.0;
    first.flags.verify = true;
    core::AttributeDefinition preset = first;
    preset.tag = "FIXED";
    preset.text.value = "ready";
    preset.flags.verify = false;
    preset.flags.preset = true;
    block.entities.push_back({{}, first});
    block.entities.push_back({{}, preset});
    block.hasAttributes = true;
    return block;
}

class InsertCommandTest : public ::testing::Test {
public:
    InsertCommandTest()
        : document(core::Document::newDrawing()), editor(document), runner(registry, editor) {
        registerBuiltinCommands(registry);
        runner.setFileAccess(&files);
        runner.setMessageSink(
            [this](std::string message) { messages.push_back(std::move(message)); });
        document.replaceBlock("Part", lineBlock("Part"));
    }

    void type(std::initializer_list<std::string_view> lines) {
        for (const std::string_view line : lines) {
            runner.submitText(line);
        }
    }

    [[nodiscard]] bool heard(std::string_view message) const {
        return std::ranges::find(messages, message) != messages.end();
    }

    /// A copy of the last insert of the drawing; a test failure, and a default
    /// insert, if there is none. A copy rather than a pointer, so that no
    /// assertion can dereference a null pointer.
    [[nodiscard]] core::Insert lastInsert() const {
        const core::Insert* last = nullptr;
        for (const core::EntityRecord& record : document.entities()) {
            if (const auto* insert = std::get_if<core::Insert>(&record.entity)) {
                last = insert;
            }
        }
        if (last == nullptr) {
            ADD_FAILURE() << "no insert in the drawing";
            return {};
        }
        return *last;
    }

    core::Document document;
    edit::Editor editor;
    CommandRegistry registry;
    CommandRunner runner;
    MemoryFiles files;
    std::vector<std::string> messages;
};

TEST_F(InsertCommandTest, ScaleAndRotationAfterThePoint) {
    type({"-INSERT", "Part", "10,20"});
    EXPECT_EQ(runner.promptText(), kXScale);
    runner.submitText("2");
    EXPECT_EQ(runner.promptText(), kYScale);
    runner.submitText("1");
    EXPECT_EQ(runner.promptText(), kRotation);
    runner.submitText("30");
    EXPECT_FALSE(runner.isActive());
    const core::Insert insert = lastInsert();
    EXPECT_EQ(insert.block, "Part");
    EXPECT_EQ(insert.insertion, (core::Vec2{10, 20}));
    EXPECT_EQ(insert.scaleX, 2.0);
    EXPECT_EQ(insert.scaleY, 1.0);
    EXPECT_DOUBLE_EQ(insert.rotation, core::degreesToRadians(30.0));
    EXPECT_EQ(editor.undoNames(), (std::vector<std::string>{"Insert"}));
}

TEST_F(InsertCommandTest, AttreqAsksForValuesAndVerificationAfterRotation) {
    document.replaceBlock("Labels", attributeBlock());
    type({"-INSERT", "Labels", "0,0", "1", "1", "0"});
    EXPECT_TRUE(heard("Enter attribute values"));
    EXPECT_EQ(runner.promptText(), "Part code <A1>:");
    runner.submitText("panel 1");
    EXPECT_TRUE(heard("Verify attribute values"));
    EXPECT_EQ(runner.promptText(), "Part code <panel 1>:");
    runner.submitText("");
    ASSERT_EQ(lastInsert().attributes.size(), 2U);
    EXPECT_EQ(lastInsert().attributes[0].text.value, "panel 1");
    EXPECT_EQ(lastInsert().attributes[1].text.value, "ready");
}

TEST_F(InsertCommandTest, AttreqDescribesAndAcceptsAnEmptyDefault) {
    document.replaceBlock("Labels", attributeBlock(""));
    type({"-INSERT", "Labels", "0,0", "1", "1", "0"});
    EXPECT_EQ(runner.promptText(), "Part code <>:");
    runner.submitText("");
    EXPECT_EQ(runner.promptText(), "Part code <>:");
    runner.submitText("");
    ASSERT_EQ(lastInsert().attributes.size(), 2U);
    EXPECT_TRUE(lastInsert().attributes[0].text.value.empty());

    type({"-INSERT", "Labels", "1,1", "1", "1", "0"});
    EXPECT_EQ(runner.promptText(), "Part code <>:");
    runner.submitText("panel 2");
    EXPECT_EQ(runner.promptText(), "Part code <panel 2>:");
    runner.submitText("");
    ASSERT_EQ(lastInsert().attributes.size(), 2U);
    EXPECT_EQ(lastInsert().attributes[0].text.value, "panel 2");
}

TEST_F(InsertCommandTest, AttreqZeroUsesDefaultsAndEscRollsBackQuestions) {
    document.replaceBlock("Labels", attributeBlock());
    type({"ATTREQ", "0", "-INSERT", "Labels", "0,0", "1", "1", "0"});
    ASSERT_EQ(lastInsert().attributes.size(), 2U);
    EXPECT_EQ(lastInsert().attributes[0].text.value, "A1");

    type({"ATTREQ", "1", "-INSERT", "Labels", "1,1", "1", "1", "0"});
    runner.submit(CancelInput{});
    EXPECT_EQ(document.entityCount(), 1U);
}

TEST_F(InsertCommandTest, ScaleAndRotateBeforeThePointAskNothingAfterIt) {
    type({"INSERT", "Part", "Scale"});
    EXPECT_EQ(runner.promptText(), kXScale);
    type({"3", "Rotate"});
    EXPECT_EQ(runner.promptText(), kRotation);
    type({"45"});
    EXPECT_EQ(runner.promptText(), kPoint);
    type({"5,5"});
    EXPECT_FALSE(runner.isActive());
    const core::Insert insert = lastInsert();
    EXPECT_EQ(insert.scaleX, 3.0);
    EXPECT_EQ(insert.scaleY, 3.0);
    EXPECT_DOUBLE_EQ(insert.rotation, core::degreesToRadians(45.0));
}

TEST_F(InsertCommandTest, OnlyScaleBeforeThePointAsksOnlyTheRotation) {
    type({"-INSERT", "Part", "Scale", "2", "5,5"});
    EXPECT_EQ(runner.promptText(), kRotation);
    runner.submitText("");
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(lastInsert().scaleY, 2.0);
    EXPECT_EQ(lastInsert().rotation, 0.0);
}

TEST_F(InsertCommandTest, OnlyRotateBeforeThePointAsksBothScalesButNotTheRotation) {
    type({"-INSERT", "Part", "Rotate", "90", "5,5"});
    EXPECT_EQ(runner.promptText(), kXScale);
    runner.submitText("");
    EXPECT_EQ(runner.promptText(), kYScale);
    runner.submitText("");
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(lastInsert().scaleX, 1.0);
    EXPECT_DOUBLE_EQ(lastInsert().rotation, core::degreesToRadians(90.0));
}

TEST_F(InsertCommandTest, OppositeCornerAndCornerGiveTheScalesFromTheInsertionPoint) {
    type({"-INSERT", "Part", "10,10", "14,12"});
    EXPECT_EQ(runner.promptText(), kRotation);
    runner.submitText("");
    EXPECT_EQ(lastInsert().scaleX, 4.0);
    EXPECT_EQ(lastInsert().scaleY, 2.0);

    type({"-INSERT", "Part", "0,0", "Corner"});
    EXPECT_EQ(runner.promptText(), "Specify opposite corner:");
    type({"-2,3", ""});
    EXPECT_EQ(lastInsert().scaleX, -2.0);
    EXPECT_EQ(lastInsert().scaleY, 3.0);

    // Given before the point, the corner waits for it: the diagonal starts
    // from the insertion point.
    type({"-INSERT", "Part", "Scale", "3,4", "1,1"});
    EXPECT_EQ(runner.promptText(), kRotation);
    runner.submitText("");
    EXPECT_EQ(lastInsert().insertion, (core::Vec2{1, 1}));
    EXPECT_EQ(lastInsert().scaleX, 2.0);
    EXPECT_EQ(lastInsert().scaleY, 3.0);

    // A diagonal without width is no scale.
    type({"-INSERT", "Part", "0,0", "0,5"});
    EXPECT_TRUE(heard("Value must be nonzero."));
    EXPECT_EQ(runner.promptText(), kXScale);
}

TEST_F(InsertCommandTest, AFileWithANewNameBecomesABlockWithItsLayer) {
    files.contents["nuovo.dxf"] = dxfFile(core::Line{{2, 3}, {12, 3}}, 4, "IMPORTED");
    type({"-INSERT", "nuovo.dxf"});
    EXPECT_EQ(runner.promptText(), kPoint);
    type({"10,0", "", "", ""});
    EXPECT_FALSE(runner.isActive());
    const core::BlockDefinition* block = document.blocks().find("nuovo");
    ASSERT_NE(block, nullptr);
    ASSERT_EQ(block->entities.size(), 1U);
    EXPECT_EQ(std::get<core::Line>(block->entities[0].entity).start, (core::Vec2{2, 3}));
    EXPECT_NE(document.findLayer("IMPORTED"), nullptr);
    EXPECT_EQ(lastInsert().block, "nuovo");
    EXPECT_EQ(files.names, (std::vector<std::string>{"nuovo.dxf"}));
    EXPECT_FALSE(heard("Block \"nuovo\" defined"));
    EXPECT_EQ(editor.undoNames(), (std::vector<std::string>{"Insert"}));

    // The name it proposes next is that of the block.
    runner.submitText("-INSERT");
    EXPECT_EQ(runner.promptText(), "Enter block name or [?] <nuovo>:");
    runner.submitText("");
    EXPECT_EQ(runner.promptText(), kPoint);
    runner.submit(CancelInput{});

    // U takes back the block and its layer with the insert.
    runner.submitText("U");
    EXPECT_EQ(document.blocks().find("nuovo"), nullptr);
    EXPECT_EQ(document.findLayer("IMPORTED"), nullptr);
}

TEST_F(InsertCommandTest, EscAfterAPlainFileLeavesNothing) {
    files.contents["nuovo.dxf"] = dxfFile(core::Line{{2, 3}, {12, 3}});
    type({"-INSERT", "nuovo.dxf"});
    runner.submit(CancelInput{});
    EXPECT_EQ(document.blocks().find("nuovo"), nullptr);
    EXPECT_TRUE(editor.undoNames().empty());
}

TEST_F(InsertCommandTest, AFileNamedAsABlockInsertsTheBlockWithoutReadingIt) {
    files.contents["lib/Part.dxf"] = dxfFile(core::Circle{{0, 0}, 1});
    type({"-INSERT", "lib/Part.dxf"});
    EXPECT_EQ(runner.promptText(), kPoint);
    type({"0,0", "", "", ""});
    EXPECT_TRUE(files.names.empty());
    const core::BlockDefinition* block = document.blocks().find("Part");
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(std::holds_alternative<core::Line>(block->entities[0].entity));
    EXPECT_EQ(lastInsert().block, "Part");
}

TEST_F(InsertCommandTest, NameEqualsPathRedefinesAnExistingBlockAndItsInserts) {
    editor.beginTransaction("Insert");
    editor.add(core::Insert{"Part", {5, 5}, 1, 1, 0, {}});
    editor.commit();
    EXPECT_EQ(document.extents().max().x, 15.0);
    files.contents["simbolo.dxf"] = dxfFile(core::Line{{20, 0}, {30, 0}});

    type({"-INSERT", "part=simbolo.dxf"});
    EXPECT_TRUE(heard("Block \"Part\" redefined"));
    EXPECT_EQ(runner.promptText(), kPoint);
    type({"0,0", "", "", ""});
    const core::BlockDefinition* block = document.blocks().find("Part");
    ASSERT_NE(block, nullptr);
    EXPECT_EQ(block->name, "Part");
    EXPECT_EQ(std::get<core::Line>(block->entities[0].entity).end, (core::Vec2{30, 0}));
    // The insert that was there shows the new definition.
    EXPECT_EQ(document.extents().max().x, 35.0);

    type({"-INSERT", "Nuovo=simbolo.dxf"});
    EXPECT_TRUE(heard("Block \"Nuovo\" defined"));
    EXPECT_NE(document.blocks().find("Nuovo"), nullptr);
}

TEST_F(InsertCommandTest, TheFirstEqualsSignSeparatesTheNameFromThePath) {
    files.contents["a=b.dxf"] = dxfFile(core::Line{{100, 100}, {110, 100}});
    files.contents["b.dxf"] = dxfFile(core::Circle{{0, 0}, 2});
    type({"-INSERT", "a=b.dxf"});
    EXPECT_EQ(files.names, (std::vector<std::string>{"b.dxf"}));
    EXPECT_TRUE(heard("Block \"a\" defined"));
    const core::BlockDefinition* block = document.blocks().find("a");
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(std::holds_alternative<core::Circle>(block->entities[0].entity));
    EXPECT_EQ(document.blocks().find("b"), nullptr);
}

TEST_F(InsertCommandTest, ASecondEqualsSignIsAnInvalidFileName) {
    files.contents["a=b.dxf"] = dxfFile(core::Line{{100, 100}, {110, 100}});
    type({"-INSERT", "Part=a=b.dxf"});
    EXPECT_TRUE(heard("Invalid file name."));
    EXPECT_EQ(runner.promptText(), kName);
    EXPECT_TRUE(files.names.empty());

    runner.submitText("Unknown");
    EXPECT_TRUE(heard("Unknown block name: \"Unknown\"."));
    EXPECT_EQ(runner.promptText(), kName);
    runner.submitText("?");
    EXPECT_TRUE(heard("Part"));
}

TEST_F(InsertCommandTest, APathReusingABlockInMillimetresInMetresConvertsTheProposedScale) {
    document.setUnits(6);
    document.replaceBlock("assente", lineBlock("assente", 4));
    type({"-INSERT", "assente.dxf", "0,0"});
    EXPECT_EQ(runner.promptText(), kXScale);
    type({"", "", ""});
    EXPECT_FALSE(runner.isActive());
    EXPECT_TRUE(files.names.empty());
    EXPECT_DOUBLE_EQ(lastInsert().scaleX, 0.001);
    EXPECT_DOUBLE_EQ(lastInsert().scaleY, 0.001);
}

TEST_F(InsertCommandTest, EveryScaleFactorIsMultipliedByTheUnitFactor) {
    document.setUnits(6);
    document.replaceBlock("Mm", lineBlock("Mm", 4));
    type({"-INSERT", "Mm", "0,0", "", "", ""});
    EXPECT_DOUBLE_EQ(lastInsert().scaleX, 0.001);
    EXPECT_DOUBLE_EQ(lastInsert().scaleY, 0.001);

    type({"-INSERT", "Mm", "0,0", "2", "", ""});
    EXPECT_DOUBLE_EQ(lastInsert().scaleX, 0.002);
    EXPECT_DOUBLE_EQ(lastInsert().scaleY, 0.002);

    type({"-INSERT", "Mm", "Scale", "XYZ"});
    EXPECT_EQ(runner.promptText(), "Enter X scale factor <1>:");
    type({"2", "1"});
    EXPECT_EQ(runner.promptText(), "Enter Z scale factor <use X scale factor>:");
    type({"3", "0,0", ""});
    EXPECT_DOUBLE_EQ(lastInsert().scaleX, 0.002);
    EXPECT_DOUBLE_EQ(lastInsert().scaleY, 0.001);
    const core::EntityRecord& record = document.entities().back();
    ASSERT_FALSE(record.extras.specific.empty());
    EXPECT_EQ(record.extras.specific.back().code, 43);

    type({"-INSERT", "Mm", "0,0", "4,2", ""});
    EXPECT_DOUBLE_EQ(lastInsert().scaleX, 0.004);
    EXPECT_DOUBLE_EQ(lastInsert().scaleY, 0.002);
}

TEST_F(InsertCommandTest, UnitCodesZeroAndOutsideTheTableGiveFactorOne) {
    document.setUnits(6);
    document.replaceBlock("U0", lineBlock("U0", 0));
    document.replaceBlock("U24", lineBlock("U24", 24));
    document.replaceBlock("U25", lineBlock("U25", 25));
    type({"-INSERT", "U0", "0,0", "", "", ""});
    EXPECT_EQ(lastInsert().scaleX, 1.0);
    type({"-INSERT", "U24", "0,10", "", "", ""});
    EXPECT_DOUBLE_EQ(lastInsert().scaleX, 6336000.0 / 3937.0);
    EXPECT_DOUBLE_EQ(lastInsert().scaleY, 6336000.0 / 3937.0);
    type({"-INSERT", "U25", "0,20", "", "", ""});
    EXPECT_EQ(lastInsert().scaleX, 1.0);
    EXPECT_EQ(lastInsert().scaleY, 1.0);
    EXPECT_EQ(document.blocks().find("U25")->units, 25);
}

TEST_F(InsertCommandTest, EscAfterNameEqualsPathKeepsTheRedefinitionInOneStep) {
    editor.beginTransaction("Insert");
    editor.add(core::Insert{"Part", {5, 5}, 1, 1, 0, {}});
    editor.commit();
    const core::BlockDefinition original = *document.blocks().find("Part");
    files.contents["simbolo.dxf"] = dxfFile(core::Line{{20, 0}, {30, 0}}, 4, "IMPORTED");

    type({"-INSERT", "Part=simbolo.dxf"});
    runner.submit(CancelInput{});
    EXPECT_TRUE(heard("*Cancel*"));
    EXPECT_EQ(document.entityCount(), 1U);
    EXPECT_NE(*document.blocks().find("Part"), original);
    EXPECT_NE(document.findLayer("IMPORTED"), nullptr);
    EXPECT_EQ(editor.undoNames(), (std::vector<std::string>{"Insert", "Insert"}));
    runner.submitText("U");
    EXPECT_EQ(*document.blocks().find("Part"), original);
    EXPECT_EQ(document.findLayer("IMPORTED"), nullptr);
    EXPECT_EQ(document.entityCount(), 1U);

    // With a new name, also when Esc comes at the scale.
    type({"-INSERT", "Nuovo=simbolo.dxf", "0,0"});
    EXPECT_EQ(runner.promptText(), kXScale);
    runner.submit(CancelInput{});
    EXPECT_NE(document.blocks().find("Nuovo"), nullptr);
    EXPECT_NE(document.findLayer("IMPORTED"), nullptr);
    EXPECT_EQ(document.entityCount(), 1U);
    runner.submitText("U");
    EXPECT_EQ(document.blocks().find("Nuovo"), nullptr);
    EXPECT_EQ(document.findLayer("IMPORTED"), nullptr);
}

TEST_F(InsertCommandTest, BasepointChangesTheBasePointOfThisInsertOnly) {
    type({"-INSERT", "Part", "Basepoint"});
    EXPECT_EQ(runner.promptText(), "Specify base point <0,0>:");
    type({"5,0", "15,20", "", "", ""});
    EXPECT_EQ(lastInsert().insertion, (core::Vec2{10, 20}));
    EXPECT_EQ(document.blocks().find("Part")->base, (core::Vec2{0, 0}));

    // The base point lands on the insertion point after scale and rotation.
    type({"-INSERT", "Part", "Scale", "2", "Rotate", "90", "Basepoint", "5,0", "15,20"});
    EXPECT_NEAR(lastInsert().insertion.x, 15.0, 1e-12);
    EXPECT_NEAR(lastInsert().insertion.y, 10.0, 1e-12);
}

TEST_F(InsertCommandTest, ScaleZeroRepeatsThePromptAndUUndoesTheInsert) {
    type({"-INSERT", "Part", "0,0", "0"});
    EXPECT_TRUE(heard("Value must be nonzero."));
    EXPECT_EQ(runner.promptText(), kXScale);
    type({"1", "0"});
    EXPECT_EQ(runner.promptText(), kYScale);
    type({"", ""});
    EXPECT_EQ(document.entityCount(), 1U);
    runner.submitText("U");
    EXPECT_EQ(document.entityCount(), 0U);
}

TEST_F(InsertCommandTest, ThePreviewFollowsThePointer) {
    type({"-INSERT", "Part"});
    runner.pointerMoved({3, 4});
    ASSERT_EQ(runner.preview().size(), 1U);
    EXPECT_EQ(std::get<core::Insert>(runner.preview()[0]).insertion, (core::Vec2{3, 4}));
    runner.submit(CancelInput{});
    EXPECT_TRUE(runner.preview().empty());
}

// --- A DWG (docs/tappe/0.8.3/PT28-insert-dwg.md, point 3) ----------------------

using io::dwg::FixedType;
using io::dwg::testing::addBrokenDimension;
using io::dwg::testing::addBrokenInsert;
using io::dwg::testing::SymbolBuild;
using io::testing::dimensionGraphics;

constexpr std::uint64_t kModel = SymbolBuild::kModel;
constexpr std::string_view kWithoutThem = " Insert the block without them? [Yes/No] <No>:";

/// A line, and in the model space two 3DSOLID and a REGION as bits.
SymbolBuild symbolWithSolids() {
    SymbolBuild symbol;
    symbol.addLayer(0x90, "SIMBOLI");
    symbol.addLine(0x20, kModel, 0x90);
    symbol.addRaw(FixedType::Region, 0x21, kModel);
    symbol.addRaw(FixedType::Solid3d, 0x22, kModel);
    symbol.addRaw(FixedType::Solid3d, 0x23, kModel);
    return symbol;
}

class InsertDwgTest : public InsertCommandTest {
public:
    void put(const SymbolBuild& symbol) { files.contents["simbolo.dwg"] = symbol.file.build(); }

    /// The question of `symbol`, which one of the descriptions of -INSERT
    /// must match; the command is left at the question.
    std::string questionOf(const SymbolBuild& symbol) {
        put(symbol);
        type({"-INSERT", "simbolo.dwg"});
        const Prompt prompt = runner.prompt();
        const auto prompts = InsertCommand::description().prompts;
        EXPECT_TRUE(std::ranges::any_of(prompts, [&prompt](const PromptDescription& each) {
            return matches(each, prompt);
        })) << prompt.text;
        return prompt.text;
    }

    /// Everything of the drawing.
    [[nodiscard]] std::string drawing() const {
        return io::writeDxf(document, io::DxfVersion::R2018).value();
    }
};

TEST_F(InsertDwgTest, TheThreeQuestions) {
    SymbolBuild symbol = symbolWithSolids();
    EXPECT_EQ(questionOf(symbol),
              "3 objects of simbolo.dwg cannot be inserted: 3DSOLID 2, REGION 1." +
                  std::string{kWithoutThem});
    type({"No"});
    symbol.addUnreadable(FixedType::Tolerance, 0xA0);
    symbol.addUnreadable(FixedType::Solid3d, 0xA1);
    EXPECT_EQ(questionOf(symbol),
              "3 objects of simbolo.dwg cannot be inserted: 3DSOLID 2, REGION 1. 2 objects have "
              "an unknown owner and may belong to the block, which may be incomplete: 3DSOLID 1, "
              "TOLERANCE 1." +
                  std::string{kWithoutThem});
    type({"No"});
    symbol = SymbolBuild{};
    symbol.addUnreadable(FixedType::Tolerance, 0xA0);
    symbol.addUnreadable(FixedType::Solid3d, 0xA1);
    EXPECT_EQ(questionOf(symbol),
              "2 objects of simbolo.dwg have an unknown owner and may belong to the block, which "
              "may be incomplete: 3DSOLID 1, TOLERANCE 1." +
                  std::string{kWithoutThem});
}

TEST_F(InsertDwgTest, TheQuestionsInTheSingular) {
    SymbolBuild line;
    line.addBrokenRecord(FixedType::Layer, 0x12);
    line.addLine(0x20, kModel, 0x12);
    EXPECT_EQ(questionOf(line),
              "1 object of simbolo.dwg cannot be inserted: LINE 1." + std::string{kWithoutThem});
    type({"Yes", "0,0", "", "", ""});
    EXPECT_FALSE(runner.isActive());
    EXPECT_TRUE(document.blocks().find("simbolo")->entities.empty());
    runner.submitText("U");

    SymbolBuild insert;
    insert.addBlock(0x40, "PIN");
    addBrokenInsert(insert, kModel);
    EXPECT_EQ(questionOf(insert),
              "1 object of simbolo.dwg cannot be inserted: INSERT 1." + std::string{kWithoutThem});
    type({"No"});

    SymbolBuild loose;
    loose.addBlock(0x40, "PIN");
    addBrokenInsert(loose, kModel, false);
    EXPECT_EQ(questionOf(loose),
              "1 object of simbolo.dwg has an unknown owner and may belong to the block, which may "
              "be incomplete: ATTRIB 1." +
                  std::string{kWithoutThem});
    type({"No"});
    loose.addRaw(FixedType::Region, 0x21, kModel);
    EXPECT_EQ(questionOf(loose),
              "1 object of simbolo.dwg cannot be inserted: REGION 1. 1 object has an unknown owner "
              "and may belong to the block, which may be incomplete: ATTRIB 1." +
                  std::string{kWithoutThem});
    type({"No"});

    SymbolBuild dimension;
    addBrokenDimension(dimension, kModel);
    EXPECT_EQ(questionOf(dimension),
              "1 object of simbolo.dwg cannot be inserted: MTEXT 1." + std::string{kWithoutThem});
    type({"y"});
    EXPECT_EQ(runner.promptText(), kPoint);
    const core::BlockDefinition* block = document.blocks().find("simbolo");
    ASSERT_NE(block, nullptr);
    ASSERT_EQ(block->entities.size(), 1U);
    EXPECT_TRUE(std::get<core::Dimension>(block->entities[0].entity).rawDwgLayers.empty());
}

constexpr std::uint64_t kOuter = 0x80;
constexpr std::array<std::string_view, 3> kDimensionTypes{"DIMENSION", "ARC_DIMENSION",
                                                          "LARGE_RADIAL_DIMENSION"};

/// A dimension of this type in `owner`, the model space or kOuter, the block
/// `outer`.
SymbolBuild symbolWithDimension(std::string_view type, std::uint64_t owner,
                                const std::string& outer = "OUTER") {
    SymbolBuild symbol;
    symbol.addBlock(kOuter, outer);
    symbol.addInsert(0x20, kModel, kOuter);
    addBrokenDimension(symbol, owner, type);
    // Graphics that stay as DXF groups, with their owners.
    symbol.addPoint(0x55, 0x50);
    symbol.addPolyline(0xA0, 0x50, 0xA3);
    return symbol;
}

/// The graphics of that dimension that can be inserted, as dimensionGraphics()
/// tells them.
constexpr std::string_view kGraphics = "LINE POINT POLYLINE VERTEX VERTEX SEQEND";

TEST_F(InsertDwgTest, ADimensionKeepsItsGraphicsInTheSavedDrawing) {
    // Entities with the handles that the file uses.
    editor.beginTransaction("Lines");
    for (int i = 0; i < 0x100; ++i) {
        editor.add(core::Line{{0, 0}, {1, 1}});
    }
    editor.commit();
    for (const std::string_view kind : kDimensionTypes) {
        for (const std::uint64_t owner : {kModel, kOuter}) {
            SCOPED_TRACE(std::string{kind} + " " + std::to_string(owner));
            EXPECT_EQ(
                questionOf(symbolWithDimension(kind, owner)),
                "1 object of simbolo.dwg cannot be inserted: MTEXT 1." + std::string{kWithoutThem});
            type({"Yes", "0,0", "", "", ""});
            EXPECT_FALSE(runner.isActive());

            // The dimension names a block with its graphics, all of its record.
            const std::string first = drawing();
            EXPECT_EQ(dimensionGraphics(first), std::vector<std::string>{std::string{kGraphics}});
            // No handle is there twice, and a second saving changes nothing.
            const auto saved = io::readDxf(first);
            ASSERT_TRUE(saved.ok()) << saved.error().message;
            const core::Document& read = saved.value().document;
            const core::BlockDefinition* block =
                read.blocks().find(owner == kModel ? "simbolo" : "OUTER");
            ASSERT_NE(block, nullptr);
            ASSERT_EQ(block->rawEntities.size(), 1U);
            EXPECT_EQ(block->rawEntities.front().type, kind);
            EXPECT_EQ(io::writeDxf(read, io::DxfVersion::R2018).value(), first);
            runner.submitText("U");
        }
    }
}

TEST_F(InsertDwgTest, DimensionsWithTheSameBlockNameKeepTheirGraphics) {
    // Each file has a *D1: only the first dimension can keep the name.
    std::vector<std::string> graphics;
    for (const std::string_view kind : kDimensionTypes) {
        for (const std::uint64_t owner : {kModel, kOuter}) {
            const std::string number = std::to_string(graphics.size());
            SCOPED_TRACE(std::string{kind} + " " + number);
            put(symbolWithDimension(kind, owner, "OUTER" + number));
            const std::string name = "S" + number + "=simbolo.dwg";
            type({"-INSERT", name, "Yes", "0,0", "", "", ""});
            EXPECT_FALSE(runner.isActive());
            graphics.emplace_back(kGraphics);
            const std::string saved = drawing();
            EXPECT_EQ(dimensionGraphics(saved), graphics);
            const auto read = io::readDxf(saved);
            ASSERT_TRUE(read.ok()) << read.error().message;
        }
    }
}

TEST_F(InsertDwgTest, TwoDimensionsOfOneBlockTakeOneEach) {
    // The reader gives a block that two dimensions name to neither.
    SymbolBuild symbol = symbolWithDimension("ARC_DIMENSION", kModel);
    symbol.addDimension(0x61, kModel, 0x50, "ARC_DIMENSION");
    symbol.addDimension(0x62, kModel, 0x50);
    put(symbol);
    type({"-INSERT", "simbolo.dwg", "Yes", "0,0", "", "", ""});
    const std::string saved = drawing();
    EXPECT_EQ(dimensionGraphics(saved), std::vector<std::string>(3, std::string{kGraphics}));
    const auto read = io::readDxf(saved);
    ASSERT_TRUE(read.ok()) << read.error().message;
}

TEST_F(InsertDwgTest, NothingChangesWithoutAYes) {
    SymbolBuild both = symbolWithSolids();
    both.addUnreadable(FixedType::Tolerance, 0xA0);
    SymbolBuild unknown;
    unknown.addUnreadable(FixedType::Tolerance, 0xA0);
    const std::string before = drawing();
    for (const SymbolBuild& symbol : {symbolWithSolids(), unknown, both}) {
        put(symbol);
        for (const std::string_view name : {"simbolo.dwg", "Part=simbolo.dwg"}) {
            for (const std::string_view answer : {"No", "n", "", "Esc"}) {
                SCOPED_TRACE(std::string{name} + " " + std::string{answer});
                type({"-INSERT", name});
                const std::string question = runner.promptText();
                EXPECT_TRUE(question.ends_with(kWithoutThem)) << question;
                messages.clear();
                type({"Maybe"});
                EXPECT_TRUE(heard("Invalid option keyword."));
                EXPECT_EQ(runner.promptText(), question);
                if (answer == "Esc") {
                    runner.submit(CancelInput{});
                } else {
                    type({answer});
                }
                EXPECT_FALSE(runner.isActive());
                EXPECT_EQ(drawing(), before);
                EXPECT_TRUE(editor.undoNames().empty());
            }
        }
    }
}

TEST_F(InsertDwgTest, YesInsertsTheBlockWithoutThem) {
    put(symbolWithSolids());
    type({"-INSERT", "simbolo.dwg", "Yes"});
    EXPECT_EQ(runner.promptText(), kPoint);
    type({"5,5", "", "", ""});
    EXPECT_FALSE(runner.isActive());
    EXPECT_EQ(lastInsert().block, "simbolo");
    const core::BlockDefinition* block = document.blocks().find("simbolo");
    ASSERT_NE(block, nullptr);
    EXPECT_EQ(block->entities.size(), 1U);
    EXPECT_TRUE(block->rawEntities.empty());
    EXPECT_NE(document.findLayer("SIMBOLI"), nullptr);
    EXPECT_EQ(editor.undoNames(), (std::vector<std::string>{"Insert"}));

    // Esc at the insertion point keeps the definition only with name=path.
    type({"-INSERT", "Nuovo=simbolo.dwg", "Yes"});
    EXPECT_TRUE(heard("Block \"Nuovo\" defined"));
    EXPECT_EQ(runner.promptText(), kPoint);
    runner.submit(CancelInput{});
    EXPECT_NE(document.blocks().find("Nuovo"), nullptr);
    EXPECT_EQ(document.entityCount(), 1U);
    EXPECT_EQ(editor.undoNames(), (std::vector<std::string>{"Insert", "Insert"}));
}

TEST_F(InsertDwgTest, NoQuestionWithoutOmissions) {
    SymbolBuild symbol;
    symbol.addLine(0x20, kModel);
    symbol.addBlock(0x40, "B");
    symbol.addRaw(FixedType::Solid3d, 0x43, 0x40);
    put(symbol);
    // The B of the file does not enter, in any case of its name.
    for (const std::string_view name : {"B=simbolo.dwg", "b=simbolo.dwg"}) {
        type({"-INSERT", name});
        EXPECT_EQ(runner.promptText(), kPoint);
        runner.submit(CancelInput{});
        runner.submitText("U");
        EXPECT_EQ(document.blocks().find("B"), nullptr);
    }
    type({"-INSERT", "C=simbolo.dwg"});
    EXPECT_EQ(runner.promptText(),
              "1 object of simbolo.dwg cannot be inserted: 3DSOLID 1." + std::string{kWithoutThem});
    type({"Yes"});
    EXPECT_EQ(runner.promptText(), kPoint);
    ASSERT_NE(document.blocks().find("B"), nullptr);
    EXPECT_TRUE(document.blocks().find("B")->rawDwgLayers.empty());
}

}  // namespace
}  // namespace tg::cmd
