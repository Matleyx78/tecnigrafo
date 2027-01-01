// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The BLOCKS section and the BLOCK_RECORD table (docs/tappe/0.8,
// PT18-blocchi-dxf.md, "Test richiesti"), and the locked position of the
// attributes of a block (docs/tappe/0.8.1/PT15-attributi-core.md).

#include "dxf_entities.hpp"
#include "tg/core/attribute_definition.hpp"
#include "tg/core/document.hpp"
#include "tg/core/hatch.hpp"
#include "tg/core/insert.hpp"
#include "tg/core/line.hpp"
#include "tg/core/text.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io {
namespace {

using Groups = core::RawGroups;

void append(Groups& out, const Groups& more) {
    out.insert(out.end(), more.begin(), more.end());
}

Groups record(std::string_view handle, std::string_view name) {
    return {{0, "BLOCK_RECORD"},
            {5, std::string{handle}},
            {330, "3"},
            {100, "AcDbSymbolTableRecord"},
            {100, "AcDbBlockTableRecord"},
            {2, std::string{name}},
            {70, "0"},
            {280, "1"},
            {281, "0"}};
}

/// A BLOCK whose record is `owner`, with `entities`, and its ENDBLK.
Groups block(std::string_view handle, std::string_view owner, std::string_view name, int flags,
             const Groups& entities, std::string_view end) {
    Groups out{{0, "BLOCK"},
               {5, std::string{handle}},
               {330, std::string{owner}},
               {100, "AcDbEntity"},
               {8, "0"},
               {100, "AcDbBlockBegin"},
               {2, std::string{name}},
               {70, std::to_string(flags)},
               {10, "0"},
               {20, "0"},
               {30, "0"},
               {3, std::string{name}},
               {1, ""}};
    append(out, entities);
    append(out, {{0, "ENDBLK"},
                 {5, std::string{end}},
                 {330, std::string{owner}},
                 {100, "AcDbEntity"},
                 {8, "0"},
                 {100, "AcDbBlockEnd"}});
    return out;
}

Groups line(std::string_view handle, std::string_view owner, std::string_view x) {
    return {{0, "LINE"},
            {5, std::string{handle}},
            {330, std::string{owner}},
            {100, "AcDbEntity"},
            {8, "0"},
            {100, "AcDbLine"},
            {10, "0"},
            {20, "0"},
            {30, "0"},
            {11, std::string{x}},
            {21, "0"},
            {31, "0"}};
}

Groups insert(std::string_view handle, std::string_view owner, std::string_view name) {
    return {{0, "INSERT"},
            {5, std::string{handle}},
            {330, std::string{owner}},
            {100, "AcDbEntity"},
            {8, "0"},
            {100, "AcDbBlockReference"},
            {2, std::string{name}},
            {10, "0"},
            {20, "0"},
            {30, "0"}};
}

/// A drawing with the records `records` after those of the two layouts
/// (20 and 30), the blocks `blocks` after theirs (the paper space holds
/// `paper`), and the entities `entities`.
std::string drawing(const Groups& records, const Groups& blocks, const Groups& entities,
                    const Groups& paper = {}, std::string_view handseed = "1000") {
    Groups out{{0, "SECTION"}, {2, "HEADER"},       {9, "$ACADVER"},
               {1, "AC1032"},  {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}};
    if (!handseed.empty()) {
        append(out, {{9, "$HANDSEED"}, {5, std::string{handseed}}});
    }
    append(out, {{0, "ENDSEC"},
                 {0, "SECTION"},
                 {2, "TABLES"},
                 {0, "TABLE"},
                 {2, "BLOCK_RECORD"},
                 {5, "3"},
                 {100, "AcDbSymbolTable"},
                 {70, "2"}});
    append(out, record("20", "*Model_Space"));
    append(out, record("30", "*Paper_Space"));
    append(out, records);
    append(out, {{0, "ENDTAB"}, {0, "ENDSEC"}, {0, "SECTION"}, {2, "BLOCKS"}});
    append(out, block("21", "20", "*Model_Space", 0, {}, "22"));
    append(out, block("31", "30", "*Paper_Space", 0, paper, "32"));
    append(out, blocks);
    append(out, {{0, "ENDSEC"}, {0, "SECTION"}, {2, "ENTITIES"}});
    append(out, entities);
    append(out, {{0, "ENDSEC"}, {0, "EOF"}});
    return writeGroups(out, TextEncoding::Utf8);
}

Groups groupsOf(std::string_view text) {
    auto groups = readGroups(text);
    return groups.ok() ? groups.value().groups : Groups{};
}

/// The groups of `text` written again after reading it, without changes.
Groups rewritten(std::string_view text) {
    auto read = readDxf(text);
    if (!read.ok()) {
        return {};
    }
    auto written = writeDxf(read.value().document, DxfVersion::R2018);
    return written.ok() ? groupsOf(written.value()) : Groups{};
}

/// The groups of `document` as written.
Groups rewritten(const core::Document& document) {
    auto written = writeDxf(document, DxfVersion::R2018);
    return written.ok() ? groupsOf(written.value()) : Groups{};
}

/// The value of the first group `code` after the group 0 `type` whose group
/// 2 is `name`, if any.
std::optional<std::string> valueOf(const Groups& groups, std::string_view type,
                                   std::string_view name, int code) {
    for (std::size_t i = 0; i < groups.size(); ++i) {
        if (groups[i].code != 0 || groups[i].value != type) {
            continue;
        }
        std::optional<std::string> value;
        bool named = false;
        for (std::size_t j = i + 1; j < groups.size() && groups[j].code != 0; ++j) {
            named = named || (groups[j].code == 2 && groups[j].value == name);
            if (groups[j].code == code && !value) {
                value = groups[j].value;
            }
        }
        if (named) {
            return value;
        }
    }
    return std::nullopt;
}

TEST(DxfBlocks, SimpleNestedAnonymousAndPaperSpaceAreWrittenBackAsRead) {
    Groups records = record("40", "SIMPLE");
    append(records, record("50", "OUTER"));
    append(records, record("60", "*U1"));
    Groups blocks = block("41", "40", "SIMPLE", 0, line("43", "40", "10"), "42");
    append(blocks, block("51", "50", "OUTER", 0, insert("53", "50", "SIMPLE"), "52"));
    append(blocks, block("61", "60", "*U1", 1, line("63", "60", "5"), "62"));
    Groups entities = insert("100", "20", "OUTER");
    append(entities, insert("101", "20", "*U1"));
    const std::string text = drawing(records, blocks, entities, line("33", "30", "7"));

    const auto read = readDxf(text);
    ASSERT_TRUE(read.ok());
    const auto& document = read.value().document;
    const auto definitions = document.blocks().definitions();
    ASSERT_EQ(definitions.size(), 3U);
    EXPECT_EQ(definitions[0].name, "SIMPLE");
    EXPECT_EQ(definitions[0].recordId, 0x40U);
    EXPECT_EQ(definitions[0].blockId, 0x41U);
    EXPECT_EQ(definitions[0].endBlockId, 0x42U);
    ASSERT_EQ(definitions[0].entities.size(), 1U);
    EXPECT_EQ(definitions[0].entities[0].id.value, 0x43U);
    EXPECT_TRUE(std::holds_alternative<core::Line>(definitions[0].entities[0].entity));
    ASSERT_EQ(definitions[1].entities.size(), 1U);
    EXPECT_EQ(std::get<core::Insert>(definitions[1].entities[0].entity).block, "SIMPLE");
    EXPECT_EQ(definitions[2].name, "*U1");
    EXPECT_TRUE(definitions[2].anonymous);
    // The layouts stay out of the table, the paper space with its line.
    EXPECT_EQ(document.blocks().find("*Paper_Space"), nullptr);
    EXPECT_EQ(document.find(core::EntityId{0x33}), nullptr);
    EXPECT_EQ(document.entityCount(), 2U);
    EXPECT_TRUE(document.rawEntities().empty());
    EXPECT_TRUE(read.value().report.unhandled.empty());

    EXPECT_EQ(rewritten(text), groupsOf(text));
}

/// A solid HATCH with one path, its numbers spelt as the writer would not;
/// `complete` with the groups AutoCAD wants, `derived` with a path from an
/// internal point (docs/tappe/fuori-tappa/F14-dxf-che-autocad-apre.md, point 1).
Groups hatch(std::string_view handle, std::string_view owner, bool complete, bool derived) {
    Groups out{{0, "HATCH"},
               {5, std::string{handle}},
               {330, std::string{owner}},
               {100, "AcDbEntity"},
               {8, "0"},
               {100, "AcDbHatch"},
               {10, "0.00"},
               {20, "0.00"},
               {30, "0.00"}};
    if (complete) {
        append(out, {{210, "0"}, {220, "0"}, {230, "1"}});
    }
    append(out, {{39, "7.50"}, {2, "SOLID"}, {70, "     1"}});
    if (complete) {
        out.push_back({71, "0"});
    }
    append(out, {{91, "     1"},
                 {92, derived ? "     7" : "     3"},
                 {72, "     0"},
                 {73, "     1"},
                 {93, "     3"},
                 {10, "0.00"},
                 {20, "0.00"},
                 {10, "4.00"},
                 {20, "0.00"},
                 {10, "4.00"},
                 {20, "3.00"}});
    if (complete) {
        out.push_back({97, "0"});
    }
    append(out, {{75, "     0"}, {76, "     1"}});
    if (complete && derived) {
        out.push_back({47, "1.0"});
    }
    append(out, {{98, "     0"}, {1001, "APP"}, {1000, "x"}});
    return out;
}

TEST(DxfBlocks, AHatchGoesBackAsReadWithTheGroupsAutocadWants) {
    for (const bool derived : {false, true}) {
        SCOPED_TRACE(derived);
        const auto file = [derived](bool complete) {
            return drawing(record("40", "PIN"),
                           block("41", "40", "PIN", 0, hatch("43", "40", complete, derived), "42"),
                           insert("100", "20", "PIN"));
        };
        const auto read = readDxf(file(false));
        ASSERT_TRUE(read.ok());
        const auto definitions = read.value().document.blocks().definitions();
        ASSERT_EQ(definitions.size(), 1U);
        ASSERT_EQ(definitions[0].entities.size(), 1U);
        EXPECT_TRUE(std::holds_alternative<core::Hatch>(definitions[0].entities[0].entity));

        EXPECT_EQ(rewritten(file(false)), groupsOf(file(true)));
        EXPECT_EQ(rewritten(file(true)), groupsOf(file(true)));
    }

    // The groups of an application are neither those of the hatch nor a place
    // for them.
    const auto withApplication = [](bool complete) {
        Groups groups = hatch("43", "40", complete, true);
        const auto seeds = std::ranges::find(groups, core::RawGroup{98, "     0"});
        groups.insert(seeds + 1, {{102, "{MYAPP"}, {210, "9"}, {47, "0.25"}, {102, "}"}});
        return drawing(record("40", "PIN"), block("41", "40", "PIN", 0, groups, "42"),
                       insert("100", "20", "PIN"));
    };
    EXPECT_EQ(rewritten(withApplication(false)), groupsOf(withApplication(true)));
    EXPECT_EQ(rewritten(withApplication(true)), groupsOf(withApplication(true)));

    // One the model does not handle stays as it is.
    Groups raw = hatch("43", "40", false, true);
    std::ranges::replace(raw, core::RawGroup{98, "     0"}, core::RawGroup{98, "     1"});
    const std::string unhandled = drawing(
        record("40", "PIN"), block("41", "40", "PIN", 0, raw, "42"), insert("100", "20", "PIN"));
    EXPECT_EQ(rewritten(unhandled), groupsOf(unhandled));
}

TEST(DxfBlocks, ANewBlockGetsItsRecordAndHandlesOwnedByIt) {
    const std::string text = drawing({}, {}, {});
    auto read = readDxf(text);
    ASSERT_TRUE(read.ok());
    auto& document = read.value().document;
    core::BlockDefinition definition{"NEW"};
    definition.base = {1, 2};
    definition.units = 4;
    definition.explodable = false;
    definition.entities.push_back({{}, core::Line{{0, 0}, {10, 0}}, {}, 1});
    document.replaceBlock("NEW", definition);
    document.add(core::Insert{"NEW", {5, 5}, 1, 1, 0, {}});

    const auto written = writeDxf(document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    const auto groups = groupsOf(written.value());
    const auto recordHandle = valueOf(groups, "BLOCK_RECORD", "NEW", 5);
    ASSERT_TRUE(recordHandle.has_value());
    EXPECT_EQ(valueOf(groups, "BLOCK_RECORD", "NEW", 280), "0");
    EXPECT_EQ(valueOf(groups, "BLOCK_RECORD", "NEW", 70), "4");
    EXPECT_EQ(valueOf(groups, "BLOCK", "NEW", 330), recordHandle);
    // The table counts the new record.
    EXPECT_EQ(valueOf(groups, "TABLE", "BLOCK_RECORD", 70), "3");
    // The line and the ENDBLK after the BLOCK are owned by the record.
    std::vector<std::uint64_t> handles;
    std::uint64_t handseed = 0;
    for (std::size_t i = 0; i + 1 < groups.size(); ++i) {
        if (groups[i].code == 9 && groups[i].value == "$HANDSEED") {
            handseed = parseHandle(groups[++i].value).value_or(0);
        } else if (groups[i].code == 5) {
            handles.push_back(parseHandle(groups[i].value).value_or(0));
        }
    }
    // From the name of the BLOCK (after its own owner) to the end of BLOCKS.
    const auto marker = std::ranges::find(groups, core::RawGroup{100, "AcDbBlockBegin"});
    const auto begin = std::find(marker, groups.end(), core::RawGroup{2, "NEW"});
    std::vector<std::string> owners;
    for (auto it = begin; it != groups.end() && (it->code != 0 || it->value != "ENDSEC"); ++it) {
        if (it->code == 330) {
            owners.push_back(it->value);
        }
    }
    ASSERT_EQ(owners.size(), 2U);  // the LINE and the ENDBLK
    EXPECT_EQ(owners[0], recordHandle.value_or(""));
    EXPECT_EQ(owners[1], recordHandle.value_or(""));
    std::ranges::sort(handles);
    EXPECT_EQ(std::ranges::adjacent_find(handles), handles.end());
    EXPECT_GT(handseed, handles.back());

    const auto again = readDxf(written.value());
    ASSERT_TRUE(again.ok());
    const auto* read2 = again.value().document.blocks().find("NEW");
    ASSERT_NE(read2, nullptr);
    EXPECT_EQ(read2->base, (core::Vec2{1, 2}));
    EXPECT_EQ(read2->units, 4);
    EXPECT_FALSE(read2->explodable);
    ASSERT_EQ(read2->entities.size(), 1U);
    EXPECT_EQ(std::get<core::Line>(read2->entities[0].entity).end, (core::Vec2{10, 0}));
}

TEST(DxfBlocks, TheRecordOfABlockOfAnotherFileIsOwnedByTheTableOfTheDrawing) {
    core::BlockDefinition imported{"IMPORTED"};
    imported.recordExtras = {{102, "{ACAD_REACTORS"},
                             {330, "ABC"},
                             {102, "}"},
                             {330, "1"},
                             {100, "AcDbSymbolTableRecord"},
                             {100, "AcDbBlockTableRecord"},
                             {2, "IMPORTED"}};
    // A record of the drawing stays as read, even with an owner of its own.
    Groups odd = record("40", "ODD");
    ASSERT_EQ(odd[2], (core::RawGroup{330, "3"}));
    odd[2].value = "9";
    const std::string text =
        drawing(odd, block("41", "40", "ODD", 0, line("43", "40", "10"), "42"), {});
    EXPECT_EQ(rewritten(text), groupsOf(text));
    // The second drawing has no BLOCK_RECORD table: the writer adds it.
    for (const std::string& file : {text, std::string{"0\nSECTION\n2\nENTITIES\n0\nENDSEC\n"
                                                      "0\nEOF\n"}}) {
        auto read = readDxf(file);
        ASSERT_TRUE(read.ok()) << read.error().message;
        core::Document& document = read.value().document;
        document.replaceBlock(imported.name, imported);
        const Groups groups = rewritten(document);
        const auto table = valueOf(groups, "TABLE", "BLOCK_RECORD", 5);
        ASSERT_TRUE(table.has_value());
        const auto name = std::ranges::find(groups, core::RawGroup{2, "IMPORTED"});
        ASSERT_GE(name - groups.begin(), 6);
        const Groups before(name - 6, name);
        EXPECT_EQ(before, (Groups{{102, "{ACAD_REACTORS"},
                                  {330, "ABC"},
                                  {102, "}"},
                                  {330, table.value_or("")},
                                  {100, "AcDbSymbolTableRecord"},
                                  {100, "AcDbBlockTableRecord"}}));
        if (document.blocks().find("ODD") != nullptr) {
            EXPECT_EQ(valueOf(groups, "BLOCK_RECORD", "ODD", 330), "9");
        }
    }
}

TEST(DxfBlocks, RecordsInAnotherOrderThanTheirBlocksGoBackWhereTheyWere) {
    Groups records = record("50", "SECOND");
    append(records, record("40", "FIRST"));
    Groups blocks = block("41", "40", "FIRST", 0, line("43", "40", "1"), "42");
    append(blocks, block("51", "50", "SECOND", 0, line("53", "50", "2"), "52"));
    const std::string text = drawing(records, blocks, insert("100", "20", "SECOND"));
    const auto read = readDxf(text);
    ASSERT_TRUE(read.ok());
    const auto definitions = read.value().document.blocks().definitions();
    ASSERT_EQ(definitions.size(), 2U);
    EXPECT_EQ(definitions[0].name, "FIRST");
    EXPECT_EQ(definitions[1].name, "SECOND");
    EXPECT_EQ(rewritten(text), groupsOf(text));
}

TEST(DxfBlocks, AnInsertThatMakesACycleStaysUnhandled) {
    Groups records = record("40", "SELF");
    append(records, record("50", "A"));
    append(records, record("60", "B"));
    Groups blocks = block("41", "40", "SELF", 0, insert("43", "40", "SELF"), "42");
    append(blocks, block("51", "50", "A", 0, insert("53", "50", "B"), "52"));
    append(blocks, block("61", "60", "B", 0, insert("63", "60", "A"), "62"));
    Groups entities = insert("100", "20", "SELF");
    append(entities, insert("101", "20", "A"));
    const std::string text = drawing(records, blocks, entities);

    const auto read = readDxf(text);
    ASSERT_TRUE(read.ok());
    const auto& document = read.value().document;
    const auto* self = document.blocks().find("SELF");
    ASSERT_NE(self, nullptr);
    EXPECT_TRUE(self->entities.empty());
    ASSERT_EQ(self->rawEntities.size(), 1U);
    EXPECT_EQ(self->rawEntities[0].id.value, 0x43U);
    const auto* a = document.blocks().find("A");
    const auto* b = document.blocks().find("B");
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(a->entities.size(), 1U);
    EXPECT_EQ(b->rawEntities.size(), 1U);
    EXPECT_EQ(document.entityCount(), 2U);
    const auto& warnings = read.value().report.warnings;
    EXPECT_NE(std::ranges::find(warnings, std::string{"2 inserts that would make a block contain "
                                                      "itself kept as unhandled data."}),
              warnings.end());

    EXPECT_EQ(rewritten(text), groupsOf(text));
}

TEST(DxfBlocks, ExternalDimensionAndUnrecordedBlocksStayAsTheyAre) {
    Groups records = record("40", "XREF");
    append(records, record("50", "*D1"));
    Groups blocks = block("41", "40", "XREF", 4, line("43", "40", "1"), "42");
    append(blocks, block("51", "50", "*D1", 1, line("53", "50", "1"), "52"));
    append(blocks, block("71", "70", "NORECORD", 0, line("73", "70", "1"), "72"));
    Groups entities = insert("100", "20", "XREF");
    append(entities, insert("101", "20", "NORECORD"));
    const std::string text = drawing(records, blocks, entities);

    const auto read = readDxf(text);
    ASSERT_TRUE(read.ok());
    const auto& document = read.value().document;
    EXPECT_TRUE(document.blocks().definitions().empty());
    EXPECT_EQ(document.entityCount(), 0U);
    EXPECT_EQ(document.rawEntities().size(), 2U);
    EXPECT_EQ(rewritten(text), groupsOf(text));
}

TEST(DxfBlocks, HandseedPassesTheHandlesOfTheBlocks) {
    // $HANDSEED below the handle of an entity of a block: the first entity
    // drawn takes the next one, and the file saved says so.
    const std::string text =
        drawing(record("40", "HIGH"), block("41", "40", "HIGH", 0, line("FFFE", "40", "1"), "42"),
                {}, {}, "100");
    auto read = readDxf(text);
    ASSERT_TRUE(read.ok());
    auto& document = read.value().document;
    EXPECT_EQ(document.add(core::Line{{0, 0}, {1, 0}}).value, 0xFFFFU);
    const auto written = writeDxf(document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    const auto groups = groupsOf(written.value());
    const auto seed = std::ranges::find(groups, core::RawGroup{9, "$HANDSEED"});
    ASSERT_NE(seed, groups.end());
    EXPECT_GT(parseHandle((seed + 1)->value).value_or(0), 0xFFFFU);
}

/// A chain of `levels` blocks, each inserting the next, and an INSERT of
/// the first in the drawing.
std::string chain(int levels) {
    Groups records;
    Groups blocks;
    for (int i = 0; i < levels; ++i) {
        const std::string name = "L" + std::to_string(i);
        const std::string recordHandle = handleText(0x1000 + (static_cast<std::uint64_t>(i) * 4));
        const std::string blockHandle = handleText(0x1001 + (static_cast<std::uint64_t>(i) * 4));
        const std::string endHandle = handleText(0x1002 + (static_cast<std::uint64_t>(i) * 4));
        const std::string entity = handleText(0x1003 + (static_cast<std::uint64_t>(i) * 4));
        append(records, record(recordHandle, name));
        append(blocks,
               block(blockHandle, recordHandle, name, 0,
                     i + 1 < levels ? insert(entity, recordHandle, "L" + std::to_string(i + 1))
                                    : line(entity, recordHandle, "1"),
                     endHandle));
    }
    return drawing(records, blocks, insert("100", "20", "L0"), {}, "");
}

TEST(DxfBlocks, InsertsDeeperThanTheLimitAreReported) {
    const auto deep = readDxf(chain(core::kMaxInsertDepth + 1));
    ASSERT_TRUE(deep.ok());
    EXPECT_EQ(deep.value().document.blocks().definitions().size(),
              static_cast<std::size_t>(core::kMaxInsertDepth + 1));
    const auto& warnings = deep.value().report.warnings;
    EXPECT_NE(std::ranges::find(warnings, std::string{"1 insert nest blocks deeper than 64 levels: "
                                                      "the deeper ones are not drawn."}),
              warnings.end());
    const auto limit = readDxf(chain(core::kMaxInsertDepth));
    ASSERT_TRUE(limit.ok());
    EXPECT_TRUE(limit.value().report.warnings.empty());
}

TEST(DxfBlocks, AUnitCodeOutsideTheTableIsReadAndWrittenAsItIs) {
    // INSUNITS stops at 24: a block with 25 is in an unknown unit, kept as
    // read (docs/tappe/0.8/PT21-comando-insert.md, point 2).
    Groups unknown = record("40", "U25");
    std::ranges::find(unknown, core::RawGroup{70, "0"})->value = "25";
    const std::string text =
        drawing(unknown, block("41", "40", "U25", 0, line("42", "40", "10"), "43"),
                insert("100", "20", "U25"));
    const auto read = readDxf(text);
    ASSERT_TRUE(read.ok());
    const auto* definition = read.value().document.blocks().find("U25");
    ASSERT_NE(definition, nullptr);
    EXPECT_EQ(definition->units, 25);
    EXPECT_EQ(read.value().document.entityCount(), 1U);
    EXPECT_TRUE(read.value().report.unhandled.empty());
    EXPECT_EQ(valueOf(rewritten(text), "BLOCK_RECORD", "U25", 70), "25");
}

/// The values of the groups 280 of the subclass `marker` of the first
/// entity `type` of `groups`, in order.
std::vector<std::string> subclass280(const Groups& groups, std::string_view type,
                                     std::string_view marker) {
    std::vector<std::string> values;
    const auto start = std::ranges::find(groups, core::RawGroup{0, std::string{type}});
    bool inside = false;
    for (auto it = start == groups.end() ? start : start + 1; it != groups.end() && it->code != 0;
         ++it) {
        if (it->code == 100) {
            inside = it->value == marker;
        } else if (inside && it->code == 280) {
            values.push_back(it->value);
        }
    }
    return values;
}

/// The groups of the subclass `marker` of the first entity `type` of
/// `groups`, up to the next marker or entity.
Groups subclassOf(const Groups& groups, std::string_view type, std::string_view marker) {
    Groups out;
    const auto start = std::ranges::find(groups, core::RawGroup{0, std::string{type}});
    bool inside = false;
    for (auto it = start == groups.end() ? start : start + 1; it != groups.end() && it->code != 0;
         ++it) {
        if (it->code == 100) {
            inside = it->value == marker;
        }
        if (inside) {
            out.push_back(*it);
        }
    }
    return out;
}

/// An ATTDEF as AutoCAD 2021 writes it (autocad-attributi.dxf): the version
/// 0 after the marker and, when `lock` is given, the locked position last.
Groups attdef(std::string_view handle, std::string_view owner,
              std::optional<std::string_view> lock) {
    Groups out{{0, "ATTDEF"},
               {5, std::string{handle}},
               {330, std::string{owner}},
               {100, "AcDbEntity"},
               {8, "0"},
               {100, "AcDbText"},
               {10, "2.0"},
               {20, "4.0"},
               {30, "0.0"},
               {40, "2.5"},
               {1, "S1"},
               {100, "AcDbAttributeDefinition"},
               {280, "     0"},
               {3, "Sigla"},
               {2, "SIGLA"},
               {70, "     0"}};
    if (lock) {
        out.push_back({280, std::string{*lock}});
    }
    return out;
}

/// An ATTRIB of the insert `owner`, as attdef().
Groups attrib(std::string_view handle, std::string_view owner,
              std::optional<std::string_view> lock) {
    Groups out{{0, "ATTRIB"},
               {5, std::string{handle}},
               {330, std::string{owner}},
               {100, "AcDbEntity"},
               {8, "0"},
               {100, "AcDbText"},
               {10, "12.0"},
               {20, "24.0"},
               {30, "0.0"},
               {40, "2.5"},
               {1, "S10"},
               {100, "AcDbAttribute"},
               {280, "     0"},
               {2, "SIGLA"},
               {70, "     0"}};
    if (lock) {
        out.push_back({280, std::string{*lock}});
    }
    return out;
}

/// The block SYM (record 40) with `definition`, and an insert of it with
/// `attribute` and its SEQEND.
std::string drawingWithAttribute(const Groups& definition, const Groups& attribute) {
    Groups entities = insert("100", "20", "SYM");
    entities.insert(entities.begin() + 6, {66, "     1"});
    append(entities, attribute);
    append(entities, {{0, "SEQEND"}, {5, "102"}, {330, "100"}, {100, "AcDbEntity"}, {8, "0"}});
    return drawing(record("40", "SYM"), block("41", "40", "SYM", 2, definition, "43"), entities);
}

const core::AttributeDefinition& definitionIn(const core::Document& document) {
    return std::get<core::AttributeDefinition>(
        document.blocks().find("SYM")->entities.front().entity);
}

/// A copy: a reference through the temporary span of entities() would
/// dangle for libc++, whose span::front() is lifetimebound.
core::Attribute attributeIn(const core::Document& document) {
    return std::get<core::Insert>(document.entities().front().entity).attributes.front();
}

TEST(DxfBlocks, ALockedAttdefAndAttribAreReadAndWrittenBackAsRead) {
    // docs/adr/0056, point 1: the second group 280 is the locked position.
    const std::string text =
        drawingWithAttribute(attdef("42", "40", "     1"), attrib("101", "100", "     1"));
    const auto read = readDxf(text);
    ASSERT_TRUE(read.ok());
    const auto& document = read.value().document;
    EXPECT_TRUE(read.value().report.unhandled.empty());
    EXPECT_TRUE(definitionIn(document).lockPosition);
    EXPECT_TRUE(attributeIn(document).lockPosition);
    EXPECT_EQ(rewritten(text), groupsOf(text));

    // A second 280 = 0 is not locked, and is written back as read.
    const std::string open =
        drawingWithAttribute(attdef("42", "40", "     0"), attrib("101", "100", "     0"));
    const auto unlocked = readDxf(open);
    ASSERT_TRUE(unlocked.ok());
    EXPECT_FALSE(definitionIn(unlocked.value().document).lockPosition);
    EXPECT_FALSE(attributeIn(unlocked.value().document).lockPosition);
    EXPECT_EQ(rewritten(open), groupsOf(open));
}

TEST(DxfBlocks, AnAttributeWithTheVersionAloneIsNotLockedUntilTurnedOn) {
    // The verbale of the revision of PT5, [bloccante] 4: a lone 280 is the
    // version; turning the locked position on adds the second right after it.
    const std::string text =
        drawingWithAttribute(attdef("42", "40", std::nullopt), attrib("101", "100", std::nullopt));
    auto read = readDxf(text);
    ASSERT_TRUE(read.ok());
    auto& document = read.value().document;
    EXPECT_FALSE(definitionIn(document).lockPosition);
    EXPECT_FALSE(attributeIn(document).lockPosition);
    EXPECT_EQ(rewritten(text), groupsOf(text));

    core::BlockDefinition locked = *document.blocks().find("SYM");
    std::get<core::AttributeDefinition>(locked.entities.front().entity).lockPosition = true;
    document.replaceBlock("SYM", std::move(locked));
    core::EntityRecord insertRecord = document.entities().front();
    std::get<core::Insert>(insertRecord.entity).attributes.front().lockPosition = true;
    document.replaceEntity(insertRecord.id, insertRecord.entity);

    const Groups groups = rewritten(document);
    Groups expected = groupsOf(text);
    for (const std::string_view type : {"ATTDEF", "ATTRIB"}) {
        const auto start = std::ranges::find(expected, core::RawGroup{0, std::string{type}});
        const auto version = std::find(start, expected.end(), core::RawGroup{280, "     0"});
        ASSERT_NE(version, expected.end());
        expected.insert(version + 1, {280, "1"});
    }
    EXPECT_EQ(groups, expected);

    const auto again = readDxf(writeDxf(document, DxfVersion::R2018).value());
    ASSERT_TRUE(again.ok());
    EXPECT_TRUE(definitionIn(again.value().document).lockPosition);
    EXPECT_TRUE(attributeIn(again.value().document).lockPosition);
}

TEST(DxfBlocks, ANewLockedAttdefAndItsAttribWriteTheVersionThenTheLock) {
    // A record without groups read writes the version 0 and then, when
    // locked, the locked position 1: a lone 280 = 1 is never read again as
    // the version (docs/tappe/0.8.1/PT15-attributi-core.md, point 1).
    for (const bool lock : {true, false}) {
        SCOPED_TRACE(lock ? "locked" : "not locked");
        core::Document document = core::Document::newDrawing();
        core::Text text;
        text.position = {2, 4};
        text.height = 2.5;
        text.value = "S1";
        core::AttributeDefinition definition;
        definition.text = text;
        definition.tag = "SIGLA";
        definition.prompt = "Sigla";
        definition.lockPosition = lock;
        core::BlockDefinition block{"SYM"};
        core::EntityRecord member{core::EntityId{}, definition};
        member.properties.layer = document.layerZero();
        member.properties.linetype = document.byLayerLinetype();
        block.entities.push_back(member);
        document.replaceBlock("SYM", std::move(block));
        core::Insert insert;
        insert.block = "SYM";
        insert.insertion = {10, 20};
        insert.attributes = core::defaultAttributes(document, insert);
        ASSERT_EQ(insert.attributes.size(), 1U);
        EXPECT_EQ(insert.attributes.front().lockPosition, lock);
        insert.attributes.front().id = core::EntityId{document.nextId()};
        document.reserveHandle(insert.attributes.front().id);
        document.add(insert);

        const Groups groups = rewritten(document);
        const std::vector<std::string> expected =
            lock ? std::vector<std::string>{"0", "1"} : std::vector<std::string>{"0"};
        EXPECT_EQ(subclass280(groups, "ATTDEF", "AcDbAttributeDefinition"), expected);
        EXPECT_EQ(subclass280(groups, "ATTRIB", "AcDbAttribute"), expected);
        // The two groups 280 come first, right after the marker.
        const Groups definitionGroups = subclassOf(groups, "ATTDEF", "AcDbAttributeDefinition");
        ASSERT_GE(definitionGroups.size(), 3U);
        EXPECT_EQ(definitionGroups[1], (core::RawGroup{280, "0"}));
        if (lock) {
            EXPECT_EQ(definitionGroups[2], (core::RawGroup{280, "1"}));
        }
        const Groups attributeGroups = subclassOf(groups, "ATTRIB", "AcDbAttribute");
        ASSERT_GE(attributeGroups.size(), 3U);
        EXPECT_EQ(attributeGroups[1], (core::RawGroup{280, "0"}));
        if (lock) {
            EXPECT_EQ(attributeGroups[2], (core::RawGroup{280, "1"}));
        }

        const auto again = readDxf(writeDxf(document, DxfVersion::R2018).value());
        ASSERT_TRUE(again.ok());
        EXPECT_EQ(definitionIn(again.value().document).lockPosition, lock);
        EXPECT_EQ(attributeIn(again.value().document).lockPosition, lock);
    }
}

}  // namespace
}  // namespace tg::io
