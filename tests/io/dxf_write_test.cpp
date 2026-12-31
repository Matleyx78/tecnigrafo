// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dxf_entities.hpp"
#include "dxf_entity_common.hpp"
#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/block_table.hpp"
#include "tg/core/insert.hpp"
#include "tg/core/line.hpp"
#include "tg/core/raw_drawing.hpp"
#include "tg/core/start_handles.hpp"
#include "tg/edit/editor.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <limits>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io {
namespace {

std::string fixture(std::string_view name) {
    const std::ifstream input{std::filesystem::path{TG_IO_TEST_DATA} / "dxf" / name,
                              std::ios::binary};
    // Not std::istreambuf_iterator: GCC 13 at -O3 warns of a false null
    // dereference in it (-Wnull-dereference).
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return std::move(bytes).str();
}

TEST(DxfWrite, PreservesUnknownSectionsEntitiesAndSpelling) {
    const auto bytes = fixture("conservative.dxf");
    ASSERT_FALSE(bytes.empty());
    const auto before = readGroups(bytes);
    const auto read = readDxf(bytes);
    ASSERT_TRUE(read.ok()) << read.error().message;
    const auto written = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok()) << written.error().message;
    const auto after = readGroups(written.value());
    ASSERT_TRUE(after.ok());
    ASSERT_TRUE(before.ok());
    EXPECT_EQ(before.value().groups, after.value().groups);
    const auto reread = readDxf(written.value());
    ASSERT_TRUE(reread.ok());
    EXPECT_EQ(read.value().document.raw(), reread.value().document.raw());
    EXPECT_EQ(read.value().report.unhandled, reread.value().report.unhandled);
}

TEST(DxfWrite, UpdatesHandseedAndUnitsWithoutMovingHeaderVariables) {
    auto read = readDxf(fixture("conservative.dxf"));
    ASSERT_TRUE(read.ok());
    read.value().document.setNextId(0x200);
    read.value().document.setUnits(24);
    const auto written = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    const auto after = readDxf(written.value());
    ASSERT_TRUE(after.ok());
    EXPECT_EQ(after.value().document.units(), 24);
    EXPECT_EQ(after.value().document.nextId(), 0x200U);
    const auto& oldHeader = read.value().document.raw().sections.front().groups;
    const auto& newHeader = after.value().document.raw().sections.front().groups;
    ASSERT_EQ(oldHeader.size(), newHeader.size());
    for (std::size_t i = 0; i < oldHeader.size(); ++i) {
        EXPECT_EQ(oldHeader[i].code, newHeader[i].code);
        if (i == 0 ||
            (oldHeader[i - 1].value != "$HANDSEED" && oldHeader[i - 1].value != "$INSUNITS")) {
            EXPECT_EQ(oldHeader[i].value, newHeader[i].value);
        }
    }
}

TEST(DxfWrite, NewDrawingHasACompleteR2018SkeletonWithoutWarnings) {
    const core::Document doc;
    const auto written = writeDxf(doc, DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    const auto read = readDxf(written.value());
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_EQ(read.value().document.raw().version, "AC1032");
    EXPECT_EQ(read.value().document.units(), core::Document::kDefaultUnits);
    EXPECT_TRUE(read.value().report.warnings.empty());
    EXPECT_TRUE(read.value().report.unhandled.empty());
    EXPECT_NE(modelSpaceHandle(read.value().document.raw()).value, 0U);
    for (const auto* const name :
         {"VPORT", "LTYPE", "LAYER", "STYLE", "VIEW", "UCS", "APPID", "DIMSTYLE", "BLOCK_RECORD",
          "*Model_Space", "*Paper_Space", "ACAD_GROUP", "ACAD_LAYOUT", "Model", "Layout1",
          "ByBlock", "ByLayer", "Continuous", "Standard"}) {
        EXPECT_NE(written.value().find(std::string{"\r\n"} + name + "\r\n"), std::string::npos)
            << name;
    }
    const auto again = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(again.ok());
    EXPECT_EQ(written.value(), again.value());
}

// The groups without which AutoCAD discards the drawing
// (docs/tappe/fuori-tappa/F14-dxf-che-autocad-apre.md).

TEST(DxfWrite, ANewDrawingHasTheGroupsAutocadWants) {
    // Without records in the document and with those of a new drawing.
    for (const core::Document& document : {core::Document{}, core::Document::newDrawing()}) {
        const auto written = writeDxf(document, DxfVersion::R2018);
        ASSERT_TRUE(written.ok());
        const std::string& bytes = written.value();
        const std::size_t table = bytes.find("  0\r\nTABLE\r\n  2\r\nDIMSTYLE\r\n");
        ASSERT_NE(table, std::string::npos);
        const std::string header = bytes.substr(table, bytes.find("105\r\n", table) - table);
        // Two styles: Standard and ISO-25.
        EXPECT_TRUE(
            header.ends_with("\r\n100\r\nAcDbSymbolTable\r\n 70\r\n2\r\n"
                             "100\r\nAcDbDimStyleTable\r\n 71\r\n1\r\n  0\r\nDIMSTYLE\r\n"))
            << header;
        EXPECT_NE(bytes.find("\r\nAcDbSymbolTableRecord\r\n100\r\nAcDbDimStyleTableRecord\r\n"),
                  std::string::npos);
        const std::size_t layer = bytes.find("\r\nAcDbLayerTableRecord\r\n");
        ASSERT_NE(layer, std::string::npos);
        const std::size_t end = bytes.find("\r\n  0\r\n", layer);
        EXPECT_TRUE(bytes.substr(layer, end - layer).ends_with("\r\n390\r\n0"));
    }
}

TEST(DxfWrite, AFileOfAnOlderTecnigrafoIsCompletedOnce) {
    // R2000 with the defects of 0.8.3: a layer without 390, the DIMSTYLE
    // table with the class of its records, a HATCH without 210, 71 and 97.
    const auto file = [](std::string_view tableClass, std::string_view plotStyle,
                         std::string_view normal, std::string_view associative,
                         std::string_view count) {
        std::string text =
            "  0\r\nSECTION\r\n  2\r\nHEADER\r\n  9\r\n$ACADVER\r\n  1\r\nAC1015\r\n"
            "  9\r\n$HANDSEED\r\n  5\r\n40\r\n  0\r\nENDSEC\r\n"
            "  0\r\nSECTION\r\n  2\r\nTABLES\r\n"
            "  0\r\nTABLE\r\n  2\r\nLAYER\r\n  5\r\n2\r\n330\r\n0\r\n100\r\nAcDbSymbolTable\r\n"
            " 70\r\n1\r\n  0\r\nLAYER\r\n  5\r\n10\r\n330\r\n2\r\n100\r\nAcDbSymbolTableRecord\r\n"
            "100\r\nAcDbLayerTableRecord\r\n  2\r\n0\r\n 70\r\n0\r\n 62\r\n7\r\n"
            "  6\r\nContinuous\r\n370\r\n-3\r\n";
        text += plotStyle;
        text +=
            "  0\r\nENDTAB\r\n"
            "  0\r\nTABLE\r\n  2\r\nDIMSTYLE\r\n  5\r\nA\r\n330\r\n0\r\n"
            "100\r\nAcDbSymbolTable\r\n 70\r\n1\r\n100\r\n";
        text += tableClass;
        text +=
            "\r\n 71\r\n1\r\n  0\r\nDIMSTYLE\r\n105\r\n27\r\n330\r\nA\r\n"
            "100\r\nAcDbSymbolTableRecord\r\n100\r\nAcDbDimStyleTableRecord\r\n"
            "  2\r\nStandard\r\n 70\r\n0\r\n  0\r\nENDTAB\r\n  0\r\nENDSEC\r\n"
            "  0\r\nSECTION\r\n  2\r\nENTITIES\r\n"
            "  0\r\nHATCH\r\n  5\r\n30\r\n100\r\nAcDbEntity\r\n  8\r\n0\r\n"
            "100\r\nAcDbHatch\r\n 10\r\n0\r\n 20\r\n0\r\n";
        text += normal;
        text += "  2\r\nSOLID\r\n 70\r\n1\r\n";
        text += associative;
        text +=
            " 91\r\n1\r\n 92\r\n3\r\n 72\r\n0\r\n 73\r\n1\r\n 93\r\n3\r\n"
            " 10\r\n0.0\r\n 20\r\n0.0\r\n 10\r\n4.0\r\n 20\r\n0.0\r\n 10\r\n4.0\r\n 20\r\n3.0\r\n";
        text += count;
        text += " 75\r\n0\r\n 76\r\n1\r\n 98\r\n0\r\n  0\r\nENDSEC\r\n  0\r\nEOF\r\n";
        return text;
    };
    const auto read = readDxf(file("AcDbDimStyleTableRecord", "", "", "", ""));
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_TRUE(read.value().document.rawEntities().empty());
    const auto written = writeDxf(read.value().document, DxfVersion::R2000);
    ASSERT_TRUE(written.ok()) << written.error().message;
    EXPECT_EQ(written.value(),
              file("AcDbDimStyleTable", "390\r\n0\r\n", "210\r\n0\r\n220\r\n0\r\n230\r\n1\r\n",
                   " 71\r\n0\r\n", " 97\r\n0\r\n"));
    const auto again = readDxf(written.value());
    ASSERT_TRUE(again.ok());
    const auto second = writeDxf(again.value().document, DxfVersion::R2000);
    ASSERT_TRUE(second.ok());
    EXPECT_EQ(second.value(), written.value());
}

/// The handles of the objects of `bytes` (5, or 105 for DIMSTYLE) outside
/// the ENTITIES section, and those of its entities.
std::pair<std::set<std::uint64_t>, std::set<std::uint64_t>> handlesOf(const std::string& bytes) {
    const auto groups = readGroups(bytes);
    EXPECT_TRUE(groups.ok());
    std::set<std::uint64_t> objects;
    std::set<std::uint64_t> entities;
    std::string section;
    std::string type;
    bool hasHandle = false;
    const auto& all = groups.value().groups;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const auto& group = all[i];
        if (group.code == 0) {
            type = group.value;
            hasHandle = false;
            if (type == "SECTION" && i + 1 < all.size()) {
                section = all[i + 1].value;
            }
        } else if (section != "HEADER" && !hasHandle &&
                   group.code == (type == "DIMSTYLE" ? 105 : 5)) {
            hasHandle = true;
            (section == "ENTITIES" ? entities : objects)
                .insert(parseHandle(group.value).value_or(0));
        }
    }
    return {objects, entities};
}

TEST(DxfWrite, ANewDrawingHasTheGridOfAcadisoInItsActiveViewport) {
    // docs/adr/0055, point 2: the skeleton writes the *Active record with the
    // values of acadiso.dwt, which read as those of a new drawing.
    const auto written = writeDxf(core::Document::newDrawing(), DxfVersion::R2018);
    ASSERT_TRUE(written.ok()) << written.error().message;
    const auto groups = readGroups(written.value());
    ASSERT_TRUE(groups.ok());
    const auto& all = groups.value().groups;
    const auto name = std::ranges::find(all, core::RawGroup{2, "*Active"});
    ASSERT_NE(name, all.end());
    std::vector<std::pair<int, std::string>> grid;
    for (auto at = name; at != all.end() && at->code != 0; ++at) {
        for (const int code : {13, 23, 14, 24, 15, 25, 50, 60, 61, 74, 75, 76, 77, 78}) {
            if (at->code == code) {
                grid.emplace_back(code, at->value);
            }
        }
    }
    EXPECT_EQ(grid, (std::vector<std::pair<int, std::string>>{{13, "0.0"},
                                                              {23, "0.0"},
                                                              {14, "10.0"},
                                                              {24, "10.0"},
                                                              {15, "10.0"},
                                                              {25, "10.0"},
                                                              {50, "0.0"},
                                                              {74, "3"},
                                                              {75, "0"},
                                                              {76, "1"},
                                                              {77, "0"},
                                                              {78, "0"},
                                                              {60, "3"},
                                                              {61, "5"}}));
    EXPECT_NE(written.value().find("$ATTMODE\r\n 70\r\n1\r\n"), std::string::npos);
    const auto read = readDxf(written.value());
    ASSERT_TRUE(read.ok());
    EXPECT_EQ(read.value().document.grid(), core::GridSettings{});
    EXPECT_EQ(read.value().document.attributeDisplay(), core::AttributeDisplay::Normal);
}

TEST(DxfWrite, SnapModeAndAttdispAreSavedAndReopened) {
    // A new drawing saved in R2018 and a drawing read from R2000 saved in
    // R2000, reopened with SNAPMODE 1 and ATTDISP ON; written again from
    // what was read, the same file.
    core::Document created = core::Document::newDrawing();
    created.add(core::Line{{0, 0}, {1, 1}});
    auto older = readDxf(fixture("r2000.dxf"));
    ASSERT_TRUE(older.ok()) << older.error().message;
    std::vector<std::pair<core::Document, DxfVersion>> drawings;
    drawings.emplace_back(std::move(created), DxfVersion::R2018);
    drawings.emplace_back(std::move(older).value().document, DxfVersion::R2000);
    for (auto& [document, version] : drawings) {
        SCOPED_TRACE(static_cast<int>(version));
        core::GridSettings grid;
        grid.snapOn = true;
        grid.gridUnit = {0, 10};
        grid.snapUnit = {2.5, 5};
        document.setGrid(grid);
        document.setAttributeDisplay(core::AttributeDisplay::On);
        const auto written = writeDxf(document, version);
        ASSERT_TRUE(written.ok()) << written.error().message;
        const auto read = readDxf(written.value());
        ASSERT_TRUE(read.ok()) << read.error().message;
        EXPECT_EQ(read.value().document.grid(), grid);
        EXPECT_EQ(read.value().document.attributeDisplay(), core::AttributeDisplay::On);
        const auto again = writeDxf(read.value().document, version);
        ASSERT_TRUE(again.ok());
        EXPECT_EQ(again.value(), written.value());
    }
}

TEST(DxfWrite, ANewDrawingHasTheFixedStartHandlesWhateverItsEntities) {
    // docs/adr/0023, point 1: the start objects have handles from 1 to 256,
    // the same with 0, 1 or 100 entities, and the entities start at 257.
    std::set<std::uint64_t> first;
    for (const int count : {0, 1, 100}) {
        core::Document document = core::Document::newDrawing();
        for (int i = 0; i < count; ++i) {
            document.add(core::Line{{static_cast<double>(i), 0.0}, {0.0, 1.0}});
        }
        const auto written = writeDxf(document, DxfVersion::R2018);
        ASSERT_TRUE(written.ok()) << written.error().message;
        const auto [objects, entities] = handlesOf(written.value());
        ASSERT_FALSE(objects.empty());
        EXPECT_GE(*objects.begin(), core::start_handles::kLowest);
        EXPECT_LE(*objects.rbegin(), core::start_handles::kLastReserved);
        if (count == 0) {
            first = objects;
        }
        EXPECT_EQ(objects, first) << count;
        EXPECT_EQ(entities.size(), static_cast<std::size_t>(count));
        if (count != 0) {
            EXPECT_EQ(*entities.begin(), core::start_handles::kFirstEntity);
        }
        // Read again and written, the file is the same.
        const auto read = readDxf(written.value());
        ASSERT_TRUE(read.ok()) << read.error().message;
        EXPECT_TRUE(read.value().report.warnings.empty());
        EXPECT_EQ(read.value().document.layers().size(), 1U);
        EXPECT_EQ(read.value().document.linetypes().size(), 3U);
        EXPECT_EQ(read.value().document.layerZero().value, core::start_handles::kLayerZero);
        EXPECT_EQ(read.value().document.nextId(), document.nextId());
        const auto again = writeDxf(read.value().document, DxfVersion::R2018);
        ASSERT_TRUE(again.ok());
        EXPECT_EQ(again.value(), written.value()) << count;
    }
    // 5 records of the tables (with the dimension style ISO-25) and 24
    // objects of the skeleton.
    EXPECT_EQ(first.size(), 29U);
    EXPECT_EQ(*first.begin(), core::start_handles::kLowest);
}

/// The groups after the group 0 of the entity of ENTITIES whose handle is
/// `handle`, up to the next group 0.
core::RawGroups entityGroups(const std::string& bytes, std::string_view handle) {
    const auto groups = readGroups(bytes);
    EXPECT_TRUE(groups.ok());
    const auto& all = groups.value().groups;
    std::string section;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].code == 0 && all[i].value == "SECTION" && i + 1 < all.size()) {
            section = all[i + 1].value;
        }
        if (section != "ENTITIES" || all[i].code != 0 || i + 1 >= all.size() ||
            all[i + 1].code != 5 || all[i + 1].value != handle) {
            continue;
        }
        core::RawGroups entity;
        for (std::size_t j = i + 1; j < all.size() && all[j].code != 0; ++j) {
            entity.push_back(all[j]);
        }
        return entity;
    }
    ADD_FAILURE() << "no entity " << handle;
    return {};
}

TEST(DxfWrite, AnUnhandledEntityOfTheDrawingIsWrittenWithTheModelSpaceAsOwner) {
    // docs/tappe/0.8/PT29-explode-blocchi-quote.md, point 4: an entity copied
    // from a block by EXPLODE still names the BLOCK_RECORD of the definition.
    core::Document document = core::Document::newDrawing();
    core::BlockDefinition definition{"Piece"};
    definition.recordId = 0x2F0;
    document.replaceBlock("Piece", definition);
    const auto raw = [](std::uint64_t id, std::string handle, core::RawGroups owner) {
        core::RawGroups groups{{5, handle}};
        groups.insert(groups.end(), owner.begin(), owner.end());
        groups.push_back({100, "AcDbEntity"});
        groups.push_back({8, "0"});
        return core::RawEntity{core::EntityId{id}, id, "ACAD_PROXY_ENTITY", std::move(groups)};
    };
    const core::RawEntity copied = raw(0x300, "300", {{330, "2F0"}});
    const core::RawEntity right = raw(0x301, "301", {{330, "EF"}});
    const core::RawEntity ownerless = raw(0x302, "302", {});
    const core::RawEntity paper = raw(0x303, "303", {{330, "EE"}});
    const core::RawEntity reactors =
        raw(0x304, "304", {{102, "{ACAD_REACTORS"}, {330, "2F0"}, {102, "}"}, {330, "2F0"}});
    for (const core::RawEntity& entity : {copied, right, ownerless, paper, reactors}) {
        document.insertRaw(entity);
    }
    const auto written = writeDxf(document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok()) << written.error().message;
    const std::string model = handleText(core::start_handles::kBlockRecordModel);
    ASSERT_EQ(model, "EF");
    EXPECT_EQ(entityGroups(written.value(), "300"),
              (core::RawGroups{{5, "300"}, {330, model}, {100, "AcDbEntity"}, {8, "0"}}));
    // Already right, or without an owner: written as they are.
    EXPECT_EQ(entityGroups(written.value(), "301"), right.groups);
    EXPECT_EQ(entityGroups(written.value(), "302"), ownerless.groups);
    // The paper space keeps its entities (docs/adr/0006).
    ASSERT_EQ(handleText(core::start_handles::kBlockRecordPaper), "EE");
    EXPECT_EQ(entityGroups(written.value(), "303"), paper.groups);
    // Only the owner changes, not a 330 of the reactors.
    EXPECT_EQ(entityGroups(written.value(), "304"), (core::RawGroups{{5, "304"},
                                                                     {102, "{ACAD_REACTORS"},
                                                                     {330, "2F0"},
                                                                     {102, "}"},
                                                                     {330, model},
                                                                     {100, "AcDbEntity"},
                                                                     {8, "0"}}));
}

TEST(DxfWrite, PolylineMembersKeepTheirOwnerThroughDxfRoundTrip) {
    constexpr std::string_view kSequence =
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOLYLINE\n5\n300\n330\nEF\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDb2dPolyline\n66\n1\n10\n0\n20\n0\n30\n0\n"
        "0\nVERTEX\n5\n301\n102\n{ACAD_REACTORS\n330\nABC\n102\n}\n"
        "330\n300\n100\nAcDbEntity\n8\n0\n100\nAcDbVertex\n100\nAcDb2dVertex\n"
        "10\n1\n20\n2\n30\n0\n"
        "0\nSEQEND\n5\n302\n330\n300\n100\nAcDbEntity\n8\n0\n"
        "0\nENDSEC\n0\nEOF\n";
    const auto read = readDxf(kSequence);
    ASSERT_TRUE(read.ok()) << read.error().message;
    const auto written = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok()) << written.error().message;
    const auto reread = readDxf(written.value());
    ASSERT_TRUE(reread.ok()) << reread.error().message;
    const auto raw = reread.value().document.rawEntities();
    ASSERT_EQ(raw.size(), 3U);
    EXPECT_EQ(raw[0].type, "POLYLINE");
    EXPECT_EQ(raw[1].type, "VERTEX");
    EXPECT_EQ(raw[2].type, "SEQEND");
    EXPECT_EQ(entityGroups(written.value(), "301"), (core::RawGroups{{5, "301"},
                                                                     {102, "{ACAD_REACTORS"},
                                                                     {330, "ABC"},
                                                                     {102, "}"},
                                                                     {330, "300"},
                                                                     {100, "AcDbEntity"},
                                                                     {8, "0"},
                                                                     {100, "AcDbVertex"},
                                                                     {100, "AcDb2dVertex"},
                                                                     {10, "1"},
                                                                     {20, "2"},
                                                                     {30, "0"}}));
    EXPECT_EQ(entityGroups(written.value(), "302"),
              (core::RawGroups{{5, "302"}, {330, "300"}, {100, "AcDbEntity"}, {8, "0"}}));
}

TEST(DxfWrite, ExplodeWritesTheNewPolylineHandleAsOwnerOfItsCopies) {
    core::Document document = core::Document::newDrawing();
    core::BlockDefinition block{"Piece"};
    block.recordId = 0x300;
    // Use raw entities without coordinates so EXPLODE can copy them.
    block.rawEntities = {
        {core::EntityId{0x301}, 1, "POLYLINE", {{5, "301"}, {330, "300"}, {66, "1"}}},
        {core::EntityId{0x302}, 2, "VERTEX", {{5, "302"}, {330, "301"}, {8, "0"}}},
        {core::EntityId{0x303}, 3, "SEQEND", {{5, "303"}, {330, "301"}, {8, "0"}}},
        {core::EntityId{0x304}, 4, "ACAD_PROXY_ENTITY", {{5, "304"}, {330, "300"}}},
    };
    document.replaceBlock("Piece", block);
    core::Insert insert;
    insert.block = "Piece";
    const auto id = document.add(insert);
    edit::Editor editor{document};
    cmd::CommandRegistry registry;
    cmd::registerBuiltinCommands(registry);
    cmd::CommandRunner runner{registry, editor};
    ASSERT_TRUE(runner.replaceSelection({id}));
    runner.submitText("EXPLODE");
    ASSERT_EQ(document.find(id), nullptr);
    const auto copied = document.rawEntities();
    ASSERT_EQ(copied.size(), 4U);
    const std::string polyline = handleText(copied[0].id.value);
    EXPECT_NE(polyline, "301");
    const auto written = writeDxf(document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok()) << written.error().message;
    const auto ownerGroup = [&](std::size_t index) {
        const auto groups = entityGroups(written.value(), handleText(copied[index].id.value));
        const auto at = dxf_groups::firstOwn(groups, dxf_groups::ownGroups(groups), 330);
        return at ? groups[*at].value : std::string{};
    };
    const auto model = handleText(core::start_handles::kBlockRecordModel);
    EXPECT_EQ(ownerGroup(0), model);
    EXPECT_EQ(ownerGroup(1), polyline);
    EXPECT_EQ(ownerGroup(2), polyline);
    EXPECT_EQ(ownerGroup(3), model);
}

TEST(DxfWrite, AnUnhandledEntityWithoutGroupsIsNotWritten) {
    // An entity of a DWG kept only as bits between two handled lines
    // (docs/adr/0062, points 4 and 10; PT3 of the 0.8.3, point 2).
    core::Document document = core::Document::newDrawing();
    const std::uint64_t first = document.nextId() + 0x10;
    core::EntityRecord before{core::EntityId{first}, core::Line{{0, 0}, {1, 0}}};
    before.properties = document.current();
    before.order = 1;
    core::EntityRecord after{core::EntityId{first + 2}, core::Line{{0, 1}, {1, 1}}};
    after.properties = document.current();
    after.order = 3;
    document.insert(before);
    document.insert(after);
    document.insertRaw({core::EntityId{first + 1}, 2, "3DSOLID", {}});
    const auto written = writeDxf(document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok()) << written.error().message;
    const auto groups = readGroups(written.value());
    ASSERT_TRUE(groups.ok());
    std::vector<std::string> types;
    bool inEntities = false;
    for (std::size_t index = 0; index + 1 < groups.value().groups.size(); ++index) {
        const core::RawGroup& group = groups.value().groups[index];
        if (group.code == 2 && group.value == "ENTITIES") {
            inEntities = true;
        } else if (inEntities && group.code == 0) {
            if (group.value == "ENDSEC") {
                break;
            }
            types.push_back(group.value + " " + groups.value().groups[index + 1].value);
        }
    }
    const auto hex = [](std::uint64_t value) {
        std::ostringstream text;
        text << std::uppercase << std::hex << value;
        return text.str();
    };
    EXPECT_EQ(types, (std::vector<std::string>{"LINE " + hex(first), "LINE " + hex(first + 2)}));
    const auto read = readDxf(written.value());
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_TRUE(read.value().document.rawEntities().empty());
    ASSERT_EQ(read.value().document.entityCount(), 2U);
    EXPECT_EQ(read.value().document.entities()[0].entity, before.entity);
    EXPECT_EQ(read.value().document.entities()[1].entity, after.entity);
    EXPECT_TRUE(read.value().report.raw.empty());
}

TEST(DxfWrite, SkeletonHandlesNeverCollideWithExistingEntities) {
    core::Document doc;
    doc.insertRaw({{1}, 2, "POINT", {{5, "1"}, {10, "0"}}});
    doc.insertRaw({{0x100}, 1, "POINT", {{5, "100"}, {10, "1"}}});
    const auto written = writeDxf(doc, DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    const auto read = readDxf(written.value());
    ASSERT_TRUE(read.ok()) << read.error().message;
    ASSERT_EQ(read.value().document.rawEntities().size(), 2U);
    EXPECT_EQ(read.value().document.rawEntities()[0].id.value, 0x100U);
    EXPECT_EQ(read.value().document.rawEntities()[1].id.value, 1U);
    EXPECT_GT(read.value().document.nextId(), doc.nextId());
}

TEST(DxfWrite, ConvertsAnsiTextAndKeepsOriginalVersionOnSave) {
    const auto original = fixture("r2000.dxf");
    auto read = readDxf(original);
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_EQ(read.value().document.rawEntities()[0].groups.back().value, "caf\xC3\xA9");
    const auto saved = writeDxf(read.value().document, DxfVersion::R2000);
    ASSERT_TRUE(saved.ok());
    EXPECT_EQ(saved.value().find("caf\xC3\xA9"), std::string::npos);
    EXPECT_NE(saved.value().find("caf\xE9"), std::string::npos);
    const auto converted = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(converted.ok());
    EXPECT_NE(converted.value().find("caf\xC3\xA9"), std::string::npos);
    const auto reread = readDxf(converted.value());
    ASSERT_TRUE(reread.ok());
    EXPECT_EQ(reread.value().document.raw().version, "AC1032");
    EXPECT_EQ(reread.value().document.rawEntities()[0], read.value().document.rawEntities()[0]);
}

TEST(DxfWrite, RejectsDowngradesWithoutDroppingEntities) {
    auto read = readDxf(fixture("conservative.dxf"));
    ASSERT_TRUE(read.ok());
    const auto older = writeDxf(read.value().document, DxfVersion::R2000);
    ASSERT_FALSE(older.ok());
    EXPECT_EQ(older.error().kind, Error::Kind::Unsupported);
    core::Document fresh;
    EXPECT_FALSE(writeDxf(fresh, DxfVersion::R2000).ok());
    // Since P11 every entity type of the model has a codec: a new LINE is
    // written, not refused.
    fresh.add(core::Line{{1, 2}, {3, 4}});
    EXPECT_TRUE(writeDxf(fresh, DxfVersion::R2018).ok());
    EXPECT_FALSE(makeSkeleton(std::numeric_limits<std::uint64_t>::max()).ok());
}

TEST(DxfWrite, AddsAbsentHeaderValuesAndRejectsInvalidRawText) {
    const auto read = readDxf("0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\nEOF\n");
    ASSERT_TRUE(read.ok());
    const auto written = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    const auto reread = readDxf(written.value());
    ASSERT_TRUE(reread.ok());
    EXPECT_TRUE(reread.value().report.warnings.empty());
    core::Document doc;
    doc.insertRaw({{1}, 1, "POINT", {{5, "1"}, {1, "invalid\nvalue"}}});
    EXPECT_FALSE(writeDxf(doc, DxfVersion::R2018).ok());
}

TEST(DxfWrite, LeavesMissingHeaderVariablesAbsentUntilTheDocumentChanges) {
    const core::RawGroups original{
        {0, "SECTION"},    {2, "HEADER"},  {9, "$ACADVER"}, {1, "AC1032"},
        {0, "ENDSEC"},     {0, "SECTION"}, {2, "ENTITIES"}, {0, "POINT"},
        {5, "20"},         {0, "ENDSEC"},  {0, "SECTION"},  {2, "OBJECTS"},
        {0, "DICTIONARY"}, {5, "30"},      {0, "ENDSEC"},   {0, "EOF"}};
    auto read = readDxf(writeGroups(original, TextEncoding::Utf8));
    ASSERT_TRUE(read.ok());
    auto written = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    auto groups = readGroups(written.value());
    ASSERT_TRUE(groups.ok());
    EXPECT_EQ(groups.value().groups, original);

    read.value().document.setUnits(4);
    written = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    EXPECT_NE(written.value().find("$INSUNITS"), std::string::npos);
    EXPECT_EQ(written.value().find("$HANDSEED"), std::string::npos);
    EXPECT_EQ(written.value().find("$DWGCODEPAGE"), std::string::npos);

    // Even an entity allocated and then deleted must never reuse its handle.
    const auto id = read.value().document.add(core::Line{});
    ASSERT_TRUE(read.value().document.remove(id).has_value());
    written = writeDxf(read.value().document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok());
    EXPECT_NE(written.value().find("$HANDSEED"), std::string::npos);
    const auto reread = readDxf(written.value());
    ASSERT_TRUE(reread.ok());
    EXPECT_EQ(reread.value().document.nextId(), id.value + 1);
}

TEST(DxfWrite, AddsMissingCodePageWhenTheOutputEncodingChanges) {
    const std::string bytes =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n"
        "0\nENDSEC\n0\nEOF\n";
    auto read = readDxf(bytes);
    ASSERT_TRUE(read.ok());
    auto raw = read.value().document.raw();
    raw.codePage = "ANSI_1250";
    read.value().document.setRaw(std::move(raw));
    const auto written = writeDxf(read.value().document, DxfVersion::R2000);
    ASSERT_TRUE(written.ok());
    EXPECT_NE(written.value().find("$DWGCODEPAGE\r\n  3\r\nANSI_1250"), std::string::npos);
    EXPECT_EQ(written.value().find("$HANDSEED"), std::string::npos);
    EXPECT_EQ(written.value().find("$INSUNITS"), std::string::npos);
}

}  // namespace
}  // namespace tg::io
