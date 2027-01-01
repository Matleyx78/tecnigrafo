// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// Layers, linetypes, header variables and entity properties in the DXF
// (docs/adr/0023, 0024 and 0025; package 0.6-P10).

#include "dxf_tables.hpp"

#include "tg/core/line.hpp"
#include "tg/edit/editor.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io {
namespace {

using core::RawGroups;

/// A linetype record, from group 0 on.
RawGroups linetype(std::string_view handle, std::string_view name, const RawGroups& elements = {},
                   std::string_view description = "") {
    RawGroups groups{{0, "LTYPE"},
                     {5, std::string{handle}},
                     {330, "5"},
                     {100, "AcDbSymbolTableRecord"},
                     {100, "AcDbLinetypeTableRecord"},
                     {2, std::string{name}},
                     {70, "     0"},
                     {3, std::string{description}},
                     {72, "    65"}};
    groups.insert(groups.end(), elements.begin(), elements.end());
    return groups;
}

/// A layer record, from group 0 on; `body` follows the name.
RawGroups layer(std::string_view handle, std::string_view name, const RawGroups& body) {
    RawGroups groups{{0, "LAYER"},
                     {5, std::string{handle}},
                     {330, "2"},
                     {100, "AcDbSymbolTableRecord"},
                     {100, "AcDbLayerTableRecord"},
                     {2, std::string{name}}};
    groups.insert(groups.end(), body.begin(), body.end());
    return groups;
}

RawGroups style(std::string_view handle, std::string_view name, long long flags = 0,
                std::string_view font = "arial.ttf", double height = 0.0) {
    return {{0, "STYLE"},
            {5, std::string{handle}},
            {330, "3"},
            {100, "AcDbSymbolTableRecord"},
            {100, "AcDbTextStyleTableRecord"},
            {2, std::string{name}},
            {70, std::to_string(flags)},
            {40, std::to_string(height)},
            {41, "1.0"},
            {50, "0.0"},
            {71, "0"},
            {42, "2.5"},
            {3, std::string{font}},
            {4, ""}};
}

std::string drawingWithStyles(const std::vector<RawGroups>& styles, const RawGroups& header = {}) {
    RawGroups groups{{0, "SECTION"}, {2, "HEADER"},    {9, "$ACADVER"},
                     {1, "AC1032"},  {9, "$HANDSEED"}, {5, "100"}};
    groups.insert(groups.end(), header.begin(), header.end());
    groups.insert(groups.end(), {{0, "ENDSEC"},
                                 {0, "SECTION"},
                                 {2, "TABLES"},
                                 {0, "TABLE"},
                                 {2, "STYLE"},
                                 {5, "3"},
                                 {70, std::to_string(styles.size())}});
    for (const RawGroups& record : styles) {
        groups.insert(groups.end(), record.begin(), record.end());
    }
    groups.insert(groups.end(), {{0, "ENDTAB"}, {0, "ENDSEC"}, {0, "EOF"}});
    return writeGroups(groups, TextEncoding::Utf8);
}

/// The three linetypes every drawing has, and a dashed one with handle 17.
RawGroups standardLinetypes() {
    RawGroups groups;
    for (const auto& record :
         {linetype("14", "ByBlock", {{73, "     0"}, {40, "0.0"}}),
          linetype("15", "ByLayer", {{73, "     0"}, {40, "0.0"}}),
          linetype("16", "Continuous", {{73, "     0"}, {40, "0.0"}}, "Solid line"),
          linetype("17", "DASHED",
                   {{73, "     2"},
                    {40, "15.0"},
                    {49, "12.0"},
                    {74, "     0"},
                    {49, "-3.0"},
                    {74, "     0"}},
                   "Dashed __ __")}) {
        groups.insert(groups.end(), record.begin(), record.end());
    }
    return groups;
}

/// A DXF R2018 file with these tables, header variables and entities.
std::string drawing(const RawGroups& linetypes, const RawGroups& layers, const RawGroups& entities,
                    const RawGroups& header = {}) {
    RawGroups groups{{0, "SECTION"},      {2, "HEADER"},    {9, "$ACADVER"},  {1, "AC1032"},
                     {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}, {9, "$HANDSEED"}, {5, "100"}};
    groups.insert(groups.end(), header.begin(), header.end());
    groups.insert(groups.end(), {{0, "ENDSEC"}, {0, "SECTION"}, {2, "TABLES"}});
    if (!linetypes.empty()) {
        groups.insert(groups.end(), {{0, "TABLE"},
                                     {2, "LTYPE"},
                                     {5, "5"},
                                     {330, "0"},
                                     {100, "AcDbSymbolTable"},
                                     {70, "     2"}});
        groups.insert(groups.end(), linetypes.begin(), linetypes.end());
        groups.push_back({0, "ENDTAB"});
    }
    if (!layers.empty()) {
        groups.insert(groups.end(), {{0, "TABLE"},
                                     {2, "LAYER"},
                                     {5, "2"},
                                     {330, "0"},
                                     {100, "AcDbSymbolTable"},
                                     {70, "     9"}});
        groups.insert(groups.end(), layers.begin(), layers.end());
        groups.push_back({0, "ENDTAB"});
    }
    groups.insert(groups.end(), {{0, "ENDSEC"}, {0, "SECTION"}, {2, "ENTITIES"}});
    groups.insert(groups.end(), entities.begin(), entities.end());
    groups.insert(groups.end(), {{0, "ENDSEC"}, {0, "EOF"}});
    return writeGroups(groups, TextEncoding::Utf8);
}

/// A LINE with these AcDbEntity groups.
RawGroups line(std::string_view handle, const RawGroups& common) {
    RawGroups groups{{0, "LINE"}, {5, std::string{handle}}, {100, "AcDbEntity"}};
    groups.insert(groups.end(), common.begin(), common.end());
    groups.insert(groups.end(), {{100, "AcDbLine"},
                                 {10, "0.0"},
                                 {20, "0.0"},
                                 {30, "0.0"},
                                 {11, "1.0"},
                                 {21, "0.0"},
                                 {31, "0.0"}});
    return groups;
}

ReadResult readOk(const std::string& bytes) {
    auto result = readDxf(bytes);
    EXPECT_TRUE(result.ok()) << (result.ok() ? "" : result.error().message);
    if (!result.ok()) {
        ADD_FAILURE() << "line " << result.error().line << ": " << result.error().message;
    }
    return result.ok() ? std::move(result).value() : ReadResult{};
}

std::string writeOk(const core::Document& document, DxfVersion version = DxfVersion::R2018) {
    auto written = writeDxf(document, version);
    EXPECT_TRUE(written.ok()) << (written.ok() ? "" : written.error().message);
    return written.ok() ? std::move(written).value() : std::string{};
}

RawGroups groupsOf(const std::string& bytes) {
    auto groups = readGroups(bytes);
    EXPECT_TRUE(groups.ok());
    return groups.ok() ? std::move(groups).value().groups : RawGroups{};
}

/// The groups of the first object of type `type` named `name` (group 2,
/// or 8 for an entity named by its handle with `byHandle`), from group 0.
RawGroups objectGroups(const std::string& bytes, std::string_view type, std::string_view name,
                       bool byHandle = false) {
    const auto all = groupsOf(bytes);
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].code != 0 || all[i].value != type) {
            continue;
        }
        std::size_t end = i + 1;
        while (end < all.size() && all[end].code != 0) {
            ++end;
        }
        const RawGroups object(all.begin() + static_cast<std::ptrdiff_t>(i),
                               all.begin() + static_cast<std::ptrdiff_t>(end));
        const int code = byHandle ? 5 : 2;
        if (std::ranges::any_of(object, [&](const core::RawGroup& group) {
                return group.code == code && group.value == name;
            })) {
            return object;
        }
    }
    return {};
}

const core::Layer& layerNamed(const core::Document& document, std::string_view name) {
    const core::Layer* found = document.findLayer(name);
    EXPECT_NE(found, nullptr) << name;
    static const core::Layer kNone;
    return found != nullptr ? *found : kNone;
}

// --- Tables ----------------------------------------------------------------

TEST(DxfTables, LayerGroupsEnterTheModelAndAreWrittenAgainAsRead) {
    const RawGroups layers = [] {
        RawGroups groups;
        for (const auto& record :
             {layer("10", "0",
                    {{70, "     0"},
                     {62, "     7"},
                     {6, "Continuous"},
                     {370, "    -3"},
                     {390, "F"},
                     {347, "98"}}),
              layer("11", "Off",
                    {{70, "     0"}, {62, "    -3"}, {6, "DASHED"}, {370, "    25"}, {390, "F"}}),
              layer("12", "Frozen",
                    {{70, "    17"}, {62, "     1"}, {6, "Continuous"}, {390, "F"}}),
              layer("13", "Locked",
                    {{70, "     4"},
                     {62, "     5"},
                     {6, "Continuous"},
                     {290, "     0"},
                     {370, "   211"},
                     {390, "F"}}),
              layer("18", "Rgb",
                    {{70, "     0"},
                     {62, "    30"},
                     {420, "  4745408"},
                     {6, "Continuous"},
                     {370, "     0"},
                     {390, "F"}}),
              layer("1A", "Xdata",
                    {{70, "0"},
                     {62, "2"},
                     {6, "Continuous"},
                     {390, "0"},
                     {1001, "APP"},
                     {1000, "Xdata"},
                     {1070, "62"}})}) {
            groups.insert(groups.end(), record.begin(), record.end());
        }
        return groups;
    }();
    const std::string bytes = drawing(standardLinetypes(), layers, line("30", {{8, "Off"}}));
    const auto read = readOk(bytes);
    EXPECT_TRUE(read.report.warnings.empty());
    const auto& document = read.document;
    ASSERT_EQ(document.layers().size(), 6U);
    ASSERT_EQ(document.linetypes().size(), 4U);
    EXPECT_EQ(document.layers()[0].name, "0");
    EXPECT_EQ(document.layers()[0].id.value, 0x10U);
    EXPECT_EQ(document.layers()[0].lineweight, core::lineweight::kDefault);

    const auto& off = layerNamed(document, "Off");
    EXPECT_FALSE(off.on);
    EXPECT_EQ(off.color, core::Color::fromIndex(3));
    EXPECT_EQ(document.linetype(off.linetype)->name, "DASHED");
    EXPECT_EQ(off.lineweight, 25);

    const auto& frozen = layerNamed(document, "Frozen");
    EXPECT_TRUE(frozen.frozen);
    EXPECT_FALSE(frozen.locked);
    const auto& locked = layerNamed(document, "Locked");
    EXPECT_TRUE(locked.locked);
    EXPECT_FALSE(locked.plot);
    EXPECT_EQ(locked.lineweight, 211);

    // With a 420 the colour is RGB and the 62 is ignored (docs/adr/0024).
    EXPECT_EQ(layerNamed(document, "Rgb").color, core::Color::fromRgb({72, 104, 192}));

    const auto& dashed = *document.findLinetype("dashed");
    EXPECT_EQ(dashed.id.value, 0x17U);
    EXPECT_EQ(dashed.description, "Dashed __ __");
    EXPECT_EQ(dashed.pattern.elements, (std::vector<double>{12.0, -3.0}));

    // Written again group for group, spelling included; only $HANDSEED may
    // change.
    const auto written = writeOk(document);
    EXPECT_EQ(objectGroups(written, "LAYER", "Rgb"), objectGroups(bytes, "LAYER", "Rgb"));
    auto before = groupsOf(bytes);
    auto after = groupsOf(written);
    ASSERT_EQ(before.size(), after.size());
    for (std::size_t i = 0; i < before.size(); ++i) {
        if (i == 0 || before[i - 1].value != "$HANDSEED") {
            EXPECT_EQ(before[i], after[i]) << i << " " << before[i].value;
        }
    }
}

TEST(DxfTables, AnRgbWithoutIndexGetsTheNearestOne) {
    // A layer with a 420 and no 62: RGB, on; written with the nearest index
    // as every RGB (docs/adr/0024, point 2).
    RawGroups layers = layer("10", "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}});
    const auto blue = layer("19", "Blue", {{70, "0"}, {420, "255"}, {6, "Continuous"}});
    layers.insert(layers.end(), blue.begin(), blue.end());
    const auto read = readOk(drawing(standardLinetypes(), layers, {}));
    EXPECT_EQ(layerNamed(read.document, "Blue").color, core::Color::fromRgb({0, 0, 255}));
    EXPECT_TRUE(layerNamed(read.document, "Blue").on);
    const auto groups = objectGroups(writeOk(read.document), "LAYER", "Blue");
    EXPECT_NE(std::ranges::search(groups, RawGroups{{62, "5"}, {420, "255"}}).begin(),
              groups.end());
}

TEST(DxfTables, ChangedLayersAreWrittenFromTheModel) {
    RawGroups layers = layer("10", "0", {{70, "     0"}, {62, "     7"}, {6, "Continuous"}});
    const RawGroups rgb = layer(
        "18", "Rgb",
        {{70, "    16"}, {62, "    30"}, {420, "  4745408"}, {6, "Continuous"}, {370, "    -3"}});
    layers.insert(layers.end(), rgb.begin(), rgb.end());
    auto read = readOk(drawing(standardLinetypes(), layers, {}));
    auto& document = read.document;
    core::Layer changed = layerNamed(document, "Rgb");
    changed.on = false;
    changed.frozen = true;
    changed.locked = true;
    changed.plot = false;
    changed.lineweight = 50;
    changed.linetype = document.findLinetype("DASHED")->id;
    document.replaceLayer(changed);
    // An RGB still the one read keeps the 62 read with it, negative for off.
    EXPECT_EQ(objectGroups(writeOk(document), "LAYER", "Rgb"),
              (RawGroups{{0, "LAYER"},
                         {5, "18"},
                         {330, "2"},
                         {100, "AcDbSymbolTableRecord"},
                         {100, "AcDbLayerTableRecord"},
                         {2, "Rgb"},
                         {70, "21"},  // bit 16 kept as read, 1 frozen, 4 locked
                         {62, "-30"},
                         {420, "  4745408"},
                         {6, "DASHED"},
                         {290, "0"},
                         {370, "50"},
                         {390, "0"}}));
    // A new RGB takes the nearest index (docs/adr/0024, point 4); an index
    // drops the 420.
    changed.on = true;
    changed.color = core::Color::fromRgb({255, 0, 0});
    document.replaceLayer(changed);
    auto groups = objectGroups(writeOk(document), "LAYER", "Rgb");
    EXPECT_NE(std::ranges::find(groups, core::RawGroup{62, "1"}), groups.end());
    EXPECT_NE(std::ranges::find(groups, core::RawGroup{420, "16711680"}), groups.end());
    changed.color = core::Color::fromIndex(4);
    document.replaceLayer(changed);
    groups = objectGroups(writeOk(document), "LAYER", "Rgb");
    EXPECT_NE(std::ranges::find(groups, core::RawGroup{62, "4"}), groups.end());
    EXPECT_EQ(std::ranges::find(groups, 420, &core::RawGroup::code), groups.end());
}

TEST(DxfTables, NewRecordsGoAtTheEndOfTheirTableAndTheCountFollows) {
    auto read = readOk(drawing(standardLinetypes(),
                               layer("10", "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}}), {}));
    auto& document = read.document;
    core::Layer walls;
    walls.name = "Walls";
    walls.color = core::Color::fromRgb({1, 2, 3});
    walls.linetype = document.continuousLinetype();
    walls.lineweight = 35;
    const core::LayerId id = document.addLayer(walls);
    const core::LinetypeId hidden = document.addLinetype(
        core::Linetype{{}, "HIDDEN", "Hidden __ __", core::LinetypePattern{{6.35, -3.175}}, {}});
    const auto written = writeOk(document);
    const auto all = groupsOf(written);
    // The counts change by the records added: AutoCAD's 2 for four linetypes
    // becomes 3, 9 layers become 10.
    EXPECT_NE(
        std::ranges::search(
            all, RawGroups{{2, "LTYPE"}, {5, "5"}, {330, "0"}, {100, "AcDbSymbolTable"}, {70, "3"}})
            .begin(),
        all.end());
    EXPECT_NE(std::ranges::search(all, RawGroups{{100, "AcDbSymbolTable"}, {70, "10"}}).begin(),
              all.end());
    EXPECT_EQ(objectGroups(written, "LAYER", "Walls"),
              (RawGroups{{0, "LAYER"},
                         {5, handleText(id.value)},
                         {330, "2"},
                         {100, "AcDbSymbolTableRecord"},
                         {100, "AcDbLayerTableRecord"},
                         {2, "Walls"},
                         {70, "0"},
                         {62, std::to_string(core::nearestAci({1, 2, 3}))},
                         {420, "66051"},
                         {6, "Continuous"},
                         {370, "35"},
                         {390, "0"}}));
    EXPECT_EQ(objectGroups(written, "LTYPE", "HIDDEN"),
              (RawGroups{{0, "LTYPE"},
                         {5, handleText(hidden.value)},
                         {330, "5"},
                         {100, "AcDbSymbolTableRecord"},
                         {100, "AcDbLinetypeTableRecord"},
                         {2, "HIDDEN"},
                         {70, "0"},
                         {3, "Hidden __ __"},
                         {72, "65"},
                         {73, "2"},
                         {40, formatNumber(core::LinetypePattern{{6.35, -3.175}}.length())},
                         {49, "6.35"},
                         {74, "0"},
                         {49, "-3.175"},
                         {74, "0"}}));
    // The new records come after those read, which stay at their place.
    const auto reread = readOk(written);
    EXPECT_EQ(reread.document.layers().back().name, "Walls");
    EXPECT_EQ(reread.document.linetypes().back().name, "HIDDEN");
    EXPECT_EQ(writeOk(reread.document), written);
    // Removing a record lowers the count and leaves the others in order.
    ASSERT_TRUE(document.removeLayer(id).has_value());
    const auto removed = groupsOf(writeOk(document));
    EXPECT_NE(
        std::ranges::search(removed, RawGroups{{100, "AcDbSymbolTable"}, {70, "     9"}}).begin(),
        removed.end());
}

// AutoCAD discards a drawing with a layer without its 390 or a DIMSTYLE table
// without its class (docs/tappe/fuori-tappa/F14-dxf-che-autocad-apre.md).

TEST(DxfTables, EveryLayerIsWrittenWithAPlotStyle) {
    // A layer as AutoCAD writes it, a duplicate the model does not hold, and
    // a layer without a plot style.
    const RawGroups autocad{{70, "     0"}, {62, "     7"}, {6, "Continuous"}, {370, "    -3"},
                            {390, "F"},     {347, "98"},    {348, "0"}};
    RawGroups layers = layer("10", "0", autocad);
    for (const RawGroups& record :
         {layer("11", "Bare", {{70, "0"}, {62, "1"}, {6, "Continuous"}, {347, "98"}}),
          layer("12", "BARE", {{70, "0"}, {62, "2"}, {6, "Continuous"}, {1001, "APP"}})}) {
        layers.insert(layers.end(), record.begin(), record.end());
    }
    const std::string bytes = drawing(standardLinetypes(), layers, {});
    auto read = readOk(bytes);
    auto& document = read.document;
    ASSERT_EQ(document.layers().size(), 2U);
    core::Layer added;
    added.name = "New";
    added.linetype = document.continuousLinetype();
    document.addLayer(added);
    core::Layer thicker = layerNamed(document, "Bare");
    thicker.lineweight = 50;
    document.replaceLayer(thicker);

    const std::string written = writeOk(document);
    EXPECT_EQ(objectGroups(written, "LAYER", "0"), objectGroups(bytes, "LAYER", "0"));
    const auto tail = [&written](std::string_view name) {
        const RawGroups groups = objectGroups(written, "LAYER", name);
        const auto linetype = std::ranges::find(groups, 6, &core::RawGroup::code);
        return linetype == groups.end() ? RawGroups{} : RawGroups(linetype + 1, groups.end());
    };
    EXPECT_EQ(tail("Bare"), (RawGroups{{370, "50"}, {390, "0"}, {347, "98"}}));
    EXPECT_EQ(tail("BARE"), (RawGroups{{390, "0"}, {1001, "APP"}}));
    EXPECT_EQ(tail("New"), (RawGroups{{370, "-3"}, {390, "0"}}));

    // The same in a new drawing.
    core::Document fresh = core::Document::newDrawing();
    added.linetype = fresh.continuousLinetype();
    fresh.addLayer(added);
    const std::string freshBytes = writeOk(fresh);
    for (const std::string_view name : {"0", "New"}) {
        EXPECT_EQ(objectGroups(freshBytes, "LAYER", name).back(), (core::RawGroup{390, "0"}))
            << name;
    }
}

TEST(DxfTables, ThePlotStyleFollowsTheLineweightOrGoesInItsOrder) {
    // A 290 after the 370, in a layer of the model and in a duplicate; and a
    // record without a name, with nothing after its markers.
    const RawGroups body{{70, "0"},   {62, "7"},  {6, "Continuous"},
                         {370, "-3"}, {290, "1"}, {347, "98"}};
    const RawGroups completed{{70, "0"},  {62, "7"},  {6, "Continuous"}, {370, "-3"},
                              {390, "0"}, {290, "1"}, {347, "98"}};
    RawGroups nameless = layer("12", "", {});
    nameless.pop_back();
    RawGroups layers = layer("10", "Walls", body);
    for (const RawGroups& record : {layer("11", "WALLS", body), nameless}) {
        layers.insert(layers.end(), record.begin(), record.end());
    }
    const auto read = readOk(drawing(standardLinetypes(), layers, {}));
    EXPECT_NE(read.document.findLayer("Walls"), nullptr);

    const std::string written = writeOk(read.document);
    EXPECT_EQ(objectGroups(written, "LAYER", "10", true), layer("10", "Walls", completed));
    EXPECT_EQ(objectGroups(written, "LAYER", "11", true), layer("11", "WALLS", completed));
    nameless.push_back({390, "0"});
    EXPECT_EQ(objectGroups(written, "LAYER", "12", true), nameless);
}

TEST(DxfTables, TheDimstyleTableIsWrittenWithItsClass) {
    // The header read, from its 70, and the one written.
    const RawGroups wrong{{70, "1"}, {100, "AcDbDimStyleTableRecord"}, {71, "1"}};
    const RawGroups right{{70, "1"}, {100, "AcDbDimStyleTable"}, {71, "1"}};
    const RawGroups bare{{70, "1"}};
    const RawGroups completed{{70, "1"}, {100, "AcDbDimStyleTable"}};
    const RawGroups standard{{0, "DIMSTYLE"},
                             {105, "27"},
                             {330, "A"},
                             {100, "AcDbSymbolTableRecord"},
                             {100, "AcDbDimStyleTableRecord"},
                             {2, "Standard"},
                             {70, "0"}};
    for (const auto& [header, expected] :
         {std::pair{wrong, right}, std::pair{right, right}, std::pair{bare, completed}}) {
        RawGroups groups{{0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"},
                         {1, "AC1032"},  {0, "ENDSEC"}, {0, "SECTION"},
                         {2, "TABLES"},  {0, "TABLE"},  {2, "DIMSTYLE"},
                         {5, "A"},       {330, "0"},    {100, "AcDbSymbolTable"}};
        groups.insert(groups.end(), header.begin(), header.end());
        groups.insert(groups.end(), standard.begin(), standard.end());
        groups.insert(groups.end(), {{0, "ENDTAB"}, {0, "ENDSEC"}, {0, "EOF"}});
        const auto written =
            groupsOf(writeOk(readOk(writeGroups(groups, TextEncoding::Utf8)).document));
        RawGroups whole{{100, "AcDbSymbolTable"}};
        whole.insert(whole.end(), expected.begin(), expected.end());
        whole.insert(whole.end(), standard.begin(), standard.end());
        whole.push_back({0, "ENDTAB"});
        EXPECT_NE(std::ranges::search(written, whole).begin(), written.end()) << header.size();
    }
}

TEST(DxfTables, ComplexLinetypesKeepWhatTheModelDoesNotRepresent) {
    // A linetype with a text element (74 = 2): the model has dashes, gaps
    // and dots, the rest stays to write it again (docs/adr/0025, point 1).
    const RawGroups gas = linetype("20", "GAS_LINE",
                                   {{73, "     3"},
                                    {40, "24.13"},
                                    {49, "12.7"},
                                    {74, "     0"},
                                    {49, "-5.08"},
                                    {74, "     2"},
                                    {75, "     0"},
                                    {340, "11"},
                                    {46, "2.54"},
                                    {50, "0.0"},
                                    {44, "-2.54"},
                                    {45, "-1.27"},
                                    {9, "GAS"},
                                    {49, "-6.35"},
                                    {74, "     0"}},
                                   "Gas line ----GAS----");
    RawGroups linetypes = standardLinetypes();
    linetypes.insert(linetypes.end(), gas.begin(), gas.end());
    const std::string bytes = drawing(linetypes, {}, {});
    const auto read = readOk(bytes);
    const core::Linetype* found = read.document.findLinetype("gas_line");
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->pattern.elements, (std::vector<double>{12.7, -5.08, -6.35}));
    EXPECT_EQ(found->description, "Gas line ----GAS----");
    EXPECT_EQ(objectGroups(writeOk(read.document), "LTYPE", "GAS_LINE"), gas);
}

TEST(DxfTables, FileWithoutTablesStaysWithoutRecords) {
    // Layer 0 and ByLayer only: no record, and the handles of the file are
    // those of a file read before the tables (docs/verifica/domande.md).
    RawGroups groups{{0, "SECTION"}, {2, "HEADER"},    {9, "$ACADVER"},
                     {1, "AC1032"},  {9, "$HANDSEED"}, {5, "100"},
                     {0, "ENDSEC"},  {0, "SECTION"},   {2, "ENTITIES"}};
    const RawGroups entity = line("30", {{8, "0"}, {62, "1"}, {370, "13"}});
    groups.insert(groups.end(), entity.begin(), entity.end());
    groups.insert(groups.end(), {{0, "ENDSEC"}, {0, "EOF"}});
    const std::string bytes = writeGroups(groups, TextEncoding::Utf8);
    auto read = readOk(bytes);
    auto& document = read.document;
    EXPECT_TRUE(document.layers().empty());
    EXPECT_TRUE(document.linetypes().empty());
    ASSERT_EQ(document.entityCount(), 1U);
    EXPECT_EQ(document.entities()[0].properties.color, core::Color::fromIndex(1));
    EXPECT_EQ(document.entities()[0].properties.lineweight, 13);
    EXPECT_EQ(writeOk(document), bytes);
    EXPECT_EQ(document.add(core::Line{}).value, 0x100U);
}

TEST(DxfTables, ImpliedLinetypesKeepTheSpellingOfTheFile) {
    // FreeCAD writes layers with CONTINUOUS and no LTYPE table: the implied
    // record is Continuous, the layer writes CONTINUOUS again.
    const std::string bytes = drawing(
        {}, layer("10", "0", {{70, "     0"}, {62, "     7"}, {6, "CONTINUOUS"}, {390, "0"}}),
        line("30", {{8, "0"}}));
    const auto read = readOk(bytes);
    EXPECT_TRUE(read.report.warnings.empty());
    ASSERT_NE(read.document.findLinetype("Continuous"), nullptr);
    EXPECT_EQ(read.document.findLinetype("Continuous")->name, "Continuous");
    EXPECT_EQ(objectGroups(writeOk(read.document), "LAYER", "0"),
              objectGroups(bytes, "LAYER", "0"));
}

TEST(DxfTables, LinetypesTheFileLacksDoNotSpendTheHandleSeed) {
    // The standard linetypes exist only in the model: the entity drawn after
    // OPEN still takes the first free handle of the file.
    const std::string bytes = drawing(
        {}, layer("10", "0", {{70, "     0"}, {62, "     7"}, {6, "CONTINUOUS"}, {390, "0"}}),
        line("30", {{8, "0"}}));
    auto read = readOk(bytes);
    const std::uint64_t seed = read.document.nextId();
    std::vector<std::uint64_t> ids;
    for (const char* name : {"ByBlock", "ByLayer", "Continuous"}) {
        const core::Linetype* found = read.document.findLinetype(name);
        ASSERT_NE(found, nullptr);
        EXPECT_LT(found->id.value, seed);
        EXPECT_NE(found->id.value, 0x10U);
        EXPECT_NE(found->id.value, 0x30U);
        ids.push_back(found->id.value);
    }
    std::sort(ids.begin(), ids.end());
    EXPECT_EQ(std::adjacent_find(ids.begin(), ids.end()), ids.end());
    EXPECT_EQ(read.document.add(core::Line{}).value, seed);
    EXPECT_EQ(read.document.nextId(), seed + 1);
}

TEST(DxfTables, EntitiesWithoutHandleDoNotClashWithTheImpliedLinetypes) {
    // An entity without a handle takes one from the counter, above the seed:
    // the implied linetypes must stay below it.
    RawGroups entity = line("30", {{8, "0"}});
    entity.erase(std::remove_if(entity.begin(), entity.end(),
                                [](const core::RawGroup& group) { return group.code == 5; }),
                 entity.end());
    auto read = readOk(drawing({}, layer("10", "0", {{70, "     0"}, {6, "CONTINUOUS"}}), entity));
    const std::uint64_t seed = read.document.nextId() - 1;
    for (const char* name : {"ByBlock", "ByLayer", "Continuous"}) {
        ASSERT_NE(read.document.findLinetype(name), nullptr);
        EXPECT_LT(read.document.findLinetype(name)->id.value, seed);
    }
}

// --- Entities --------------------------------------------------------------

RawGroups lineCommon(const std::string& bytes, std::string_view handle) {
    const auto groups = objectGroups(bytes, "LINE", handle, true);
    const auto begin = std::ranges::find(groups, core::RawGroup{100, "AcDbEntity"});
    const auto end = std::ranges::find(groups, core::RawGroup{100, "AcDbLine"});
    if (begin == groups.end() || end == groups.end() || begin >= end) {
        ADD_FAILURE() << "Missing LINE subclass for handle " << handle;
        return {};
    }
    return {begin + 1, end};
}

TEST(DxfTables, EntityPropertiesEnterTheModel) {
    const RawGroups layers = [] {
        RawGroups groups = layer("10", "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}});
        const auto walls = layer("11", "Walls", {{70, "0"}, {62, "1"}, {6, "Continuous"}});
        groups.insert(groups.end(), walls.begin(), walls.end());
        return groups;
    }();
    RawGroups entities;
    for (const auto& entity :
         {line("30", {{8, "Walls"}, {6, "DASHED"}, {62, "     5"}, {370, "    50"}, {48, "2.5"}}),
          line("31", {{8, "0"}, {62, "     0"}, {370, "    -2"}}),
          line("32", {{8, "0"}, {62, "    30"}, {420, "  4745408"}, {60, "1"}}),
          line("33", {{8, "0"}, {420, "255"}}),
          line("34", {{8, "0"},
                      {6, "ByLayer"},
                      {62, "   256"},
                      {370, "    -1"},
                      {48, "1.0"},
                      {430, "BOOK$RED"}})}) {
        entities.insert(entities.end(), entity.begin(), entity.end());
    }
    const std::string bytes = drawing(standardLinetypes(), layers, entities);
    const auto read = readOk(bytes);
    const auto& document = read.document;
    const auto properties = [&](std::uint64_t handle) {
        return document.find(core::EntityId{handle})->properties;
    };
    const auto first = properties(0x30);
    EXPECT_EQ(document.layer(first.layer)->name, "Walls");
    EXPECT_EQ(document.linetype(first.linetype)->name, "DASHED");
    EXPECT_EQ(first.color, core::Color::fromIndex(5));
    EXPECT_EQ(first.lineweight, 50);
    EXPECT_EQ(first.linetypeScale, 2.5);
    EXPECT_TRUE(document.find(core::EntityId{0x30})->extras.common.empty());

    const auto second = properties(0x31);
    EXPECT_EQ(second.color, core::Color::byBlock());
    EXPECT_EQ(second.lineweight, core::lineweight::kByBlock);
    EXPECT_EQ(second.layer, document.layerZero());
    EXPECT_EQ(second.linetype, document.byLayerLinetype());

    EXPECT_EQ(properties(0x32).color, core::Color::fromRgb({72, 104, 192}));
    EXPECT_EQ(properties(0x33).color, core::Color::fromRgb({0, 0, 255}));
    // The defaults written anyway and the other groups stay where they are.
    const auto defaults = properties(0x34);
    EXPECT_EQ(defaults.color, core::Color::byLayer());
    EXPECT_EQ(defaults.linetype, document.byLayerLinetype());
    EXPECT_EQ(defaults.lineweight, core::lineweight::kByLayer);
    EXPECT_EQ(defaults.linetypeScale, 1.0);
    EXPECT_EQ(
        document.find(core::EntityId{0x34})->extras.common,
        (RawGroups{
            {6, "ByLayer"}, {62, "   256"}, {370, "    -1"}, {48, "1.0"}, {430, "BOOK$RED"}}));
    EXPECT_EQ(document.find(core::EntityId{0x32})->extras.common,
              (RawGroups{{62, "    30"}, {60, "1"}}));

    // The groups read keep their order and the fallback index of the unchanged RGB.
    const auto written = writeOk(document);
    const auto common = [&](std::string_view handle) {
        return lineCommon(written, handle);
    };
    EXPECT_EQ(common("30"),
              (RawGroups{{8, "Walls"}, {6, "DASHED"}, {62, "5"}, {370, "50"}, {48, "2.5"}}));
    EXPECT_EQ(common("31"), (RawGroups{{8, "0"}, {62, "0"}, {370, "-2"}}));
    EXPECT_EQ(common("32"), (RawGroups{{8, "0"}, {62, "    30"}, {420, "4745408"}, {60, "1"}}));
    EXPECT_EQ(common("33"), (RawGroups{{8, "0"}, {62, "5"}, {420, "255"}}));
    EXPECT_EQ(common("34"), (RawGroups{{8, "0"},
                                       {6, "ByLayer"},
                                       {62, "   256"},
                                       {370, "    -1"},
                                       {48, "1.0"},
                                       {430, "BOOK$RED"}}));
}

TEST(DxfTables, ChangedEntityPropertiesReplaceTheGroupsRead) {
    auto read = readOk(drawing(
        standardLinetypes(), layer("10", "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}}),
        line("30",
             {{8, "0"}, {6, "BYLAYER"}, {62, "    30"}, {420, "  4745408"}, {370, "    -1"}})));
    auto& document = read.document;
    core::EntityProperties properties = document.find(core::EntityId{0x30})->properties;
    properties.color = core::Color::byLayer();
    properties.linetype = document.findLinetype("DASHED")->id;
    properties.lineweight = 9;
    document.setProperties(core::EntityId{0x30}, properties);
    const auto groups = objectGroups(writeOk(document), "LINE", "30", true);
    const auto begin = std::ranges::find(groups, core::RawGroup{100, "AcDbEntity"});
    const auto end = std::ranges::find(groups, core::RawGroup{100, "AcDbLine"});
    EXPECT_EQ(RawGroups(begin + 1, end), (RawGroups{{8, "0"}, {6, "DASHED"}, {370, "9"}}));
}

TEST(DxfTables, EntityCommonOrderSurvivesEdits) {
    const RawGroups common94{
        {8, "0"},          {6, "DASHED"}, {62, "142"}, {420, "1544649"},
        {440, "33554582"}, {48, "1.7"},   {370, "50"},
    };
    const RawGroups common95{{8, "0"}, {6, "ByBlock"}, {62, "0"}, {440, "16777216"}, {370, "-2"}};
    const RawGroups foreignOrder{{8, "0"}, {62, "5"}, {370, "50"}, {420, "255"}};
    const RawGroups onlyIndex{{8, "0"}, {62, "5"}, {370, "50"}};
    const RawGroups blue{{8, "0"}, {62, "5"}, {420, "255"}};
    RawGroups lines;
    for (const auto& groups : {line("94", common94), line("95", common95), line("96", foreignOrder),
                               line("97", onlyIndex), line("98", blue)}) {
        lines.insert(lines.end(), groups.begin(), groups.end());
    }
    RawGroups blocks{{0, "SECTION"},
                     {2, "BLOCKS"},
                     {0, "BLOCK"},
                     {5, "40"},
                     {100, "AcDbEntity"},
                     {8, "0"},
                     {100, "AcDbBlockBegin"},
                     {2, "PT15"},
                     {70, "0"},
                     {10, "0"},
                     {20, "0"},
                     {30, "0"},
                     {3, "PT15"}};
    const auto blockLine = line("41", common94);
    blocks.insert(blocks.end(), blockLine.begin(), blockLine.end());
    blocks.insert(blocks.end(), {{0, "ENDBLK"},
                                 {5, "42"},
                                 {100, "AcDbEntity"},
                                 {8, "0"},
                                 {100, "AcDbBlockEnd"},
                                 {0, "ENDSEC"}});
    auto groups = groupsOf(drawing(standardLinetypes(), {}, lines));
    groups.insert(groups.end() - 1, blocks.begin(), blocks.end());
    auto read = readOk(writeGroups(groups, TextEncoding::Utf8));
    auto& document = read.document;

    const auto written = writeOk(document);
    EXPECT_EQ(lineCommon(written, "94"), common94);
    EXPECT_EQ(lineCommon(written, "95"), common95);
    EXPECT_EQ(lineCommon(written, "96"), foreignOrder);
    EXPECT_EQ(lineCommon(written, "41"), common94);
    const core::EntityId id94{0x94};
    ASSERT_NE(document.find(id94), nullptr);
    EXPECT_TRUE(document.find(core::EntityId{0x98})->extras.commonPlacement.empty());

    auto properties = document.find(id94)->properties;
    properties.lineweight = 30;
    document.setProperties(id94, properties);
    auto expected = common94;
    expected.back().value = "30";
    EXPECT_EQ(lineCommon(writeOk(document), "94"), expected);

    properties.color = core::Color::fromRgb({255, 0, 0});
    document.setProperties(id94, properties);
    expected[2].value = "1";
    expected[3].value = "16711680";
    EXPECT_EQ(lineCommon(writeOk(document), "94"), expected);
    properties.color = core::Color::fromRgb({23, 145, 201});
    document.setProperties(id94, properties);
    expected[2].value = "142";
    expected[3].value = "1544649";
    EXPECT_EQ(lineCommon(writeOk(document), "94"), expected);

    properties.color = core::Color::fromIndex(1);
    document.setProperties(id94, properties);
    expected[2].value = "1";
    expected.erase(expected.begin() + 3);
    EXPECT_EQ(lineCommon(writeOk(document), "94"), expected);
    properties.color = core::Color::byLayer();
    document.setProperties(id94, properties);
    expected.erase(expected.begin() + 2);
    EXPECT_EQ(lineCommon(writeOk(document), "94"), expected);

    const core::EntityId id97{0x97};
    properties = document.find(id97)->properties;
    properties.linetypeScale = 1.7;
    document.setProperties(id97, properties);
    EXPECT_EQ(lineCommon(writeOk(document), "97"),
              (RawGroups{{8, "0"}, {62, "5"}, {370, "50"}, {48, "1.7"}}));
    properties.linetypeScale = 1.0;
    properties.color = core::Color::fromRgb({255, 0, 0});
    document.setProperties(id97, properties);
    EXPECT_EQ(lineCommon(writeOk(document), "97"),
              (RawGroups{{8, "0"}, {62, "1"}, {370, "50"}, {420, "16711680"}}));

    const core::EntityId id98{0x98};
    properties = document.find(id98)->properties;
    properties.color = core::Color::fromRgb({255, 0, 0});
    document.setProperties(id98, properties);
    EXPECT_EQ(lineCommon(writeOk(document), "98"),
              (RawGroups{{8, "0"}, {62, "1"}, {420, "16711680"}}));
}

TEST(DxfTables, CanonicalEntityPropertiesNeedNoPlacement) {
    auto document = core::Document::newDrawing();
    const auto id = document.add(core::Line{{0, 0}, {1, 0}});
    auto properties = document.find(id)->properties;
    properties.color = core::Color::fromRgb({0, 0, 255});
    properties.lineweight = 50;
    properties.linetypeScale = 1.7;
    document.setProperties(id, properties);
    const auto read = readOk(writeOk(document));
    ASSERT_NE(read.document.find(id), nullptr);
    EXPECT_EQ(read.document.find(id)->properties, properties);
    EXPECT_TRUE(read.document.find(id)->extras.commonPlacement.empty());
}

TEST(DxfTables, EntityCommonOrderSurvivesColourBookRemoval) {
    const RawGroups withScale{{8, "0"},          {62, "5"},   {420, "255"}, {430, "BOOK$BLUE"},
                              {440, "33554582"}, {48, "1.7"}, {60, "1"},    {370, "50"}};
    const RawGroups withLineweight{{8, "0"},           {62, "5"},   {420, "255"},
                                   {430, "BOOK$BLUE"}, {370, "50"}, {284, "1"}};
    auto entities = line("30", withScale);
    const auto second = line("31", withLineweight);
    entities.insert(entities.end(), second.begin(), second.end());
    auto read =
        readOk(drawing(standardLinetypes(),
                       layer("10", "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}}), entities));
    auto& document = read.document;
    const auto before = writeOk(document);
    EXPECT_EQ(lineCommon(before, "30"), withScale);
    EXPECT_EQ(lineCommon(before, "31"), withLineweight);

    edit::Editor editor(document);
    editor.beginTransaction("Change colour");
    for (const core::EntityId id : {core::EntityId{0x30}, core::EntityId{0x31}}) {
        ASSERT_NE(document.find(id), nullptr);
        auto properties = document.find(id)->properties;
        properties.color = core::Color::fromIndex(3);
        ASSERT_TRUE(editor.setProperties(id, properties));
    }
    editor.commit();

    const auto after = writeOk(document);
    EXPECT_EQ(
        lineCommon(after, "30"),
        (RawGroups{{8, "0"}, {62, "3"}, {440, "33554582"}, {48, "1.7"}, {60, "1"}, {370, "50"}}));
    EXPECT_EQ(lineCommon(after, "31"), (RawGroups{{8, "0"}, {62, "3"}, {370, "50"}, {284, "1"}}));
}

TEST(DxfTables, NamesSpeltOtherwiseAreWrittenAsRead) {
    const std::string bytes =
        drawing(standardLinetypes(),
                layer("10", "Walls", {{70, "0"}, {62, "1"}, {6, "dashed"}, {390, "0"}}),
                line("30", {{8, "WALLS"}, {6, "Dashed"}}));
    const auto read = readOk(bytes);
    EXPECT_TRUE(read.report.warnings.empty());
    const auto& entity = *read.document.find(core::EntityId{0x30});
    EXPECT_EQ(read.document.layer(entity.properties.layer)->name, "Walls");
    EXPECT_EQ(read.document.linetype(entity.properties.linetype)->name, "DASHED");
    const auto written = writeOk(read.document);
    EXPECT_EQ(objectGroups(written, "LINE", "30", true), objectGroups(bytes, "LINE", "30", true));
    EXPECT_EQ(objectGroups(written, "LAYER", "Walls"), objectGroups(bytes, "LAYER", "Walls"));
}

TEST(DxfTables, EntitiesWithInvalidPropertiesStayUnhandled) {
    for (const RawGroups& common :
         {RawGroups{{8, "0"}, {62, "257"}}, RawGroups{{8, "0"}, {62, "-1"}},
          RawGroups{{8, "0"}, {420, "16777216"}}, RawGroups{{8, "0"}, {420, "-1"}},
          RawGroups{{8, "0"}, {48, "0.0"}}, RawGroups{{8, "0"}, {48, "-2"}}, RawGroups{{8, "a*b"}},
          RawGroups{{8, "0"}, {6, "a|b"}}}) {
        const auto read = readOk(drawing(standardLinetypes(), {}, line("30", common)));
        EXPECT_EQ(read.document.entityCount(), 0U);
        EXPECT_EQ(read.report.unhandled.at("LINE"), 1);
        ASSERT_EQ(read.document.rawEntities().size(), 1U);
    }
}

// --- Inconsistent files (docs/adr/0023, point 6; docs/adr/0025, point 6) --

TEST(DxfTables, InconsistentFilesAreCompletedAndCounted) {
    RawGroups layers = layer("10", "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}});
    for (const auto& record :
         {layer("11", "Walls", {{70, "0"}, {62, "1"}, {6, "Continuous"}, {370, "45"}}),
          layer("12", "WALLS", {{70, "0"}, {62, "2"}, {6, "Continuous"}}),
          layer("13", "Bad", {{70, "0"}, {62, "300"}, {6, "Continuous"}}),
          layer("1C", "Bylayer", {{70, "0"}, {62, "3"}, {6, "ByLayer"}}),
          layer("1B", "Unknown", {{70, "0"}, {62, "3"}, {6, "MissingType"}})}) {
        layers.insert(layers.end(), record.begin(), record.end());
    }
    RawGroups linetypes = standardLinetypes();
    const auto twice = linetype("21", "dashed", {{73, "0"}, {40, "0.0"}});
    linetypes.insert(linetypes.end(), twice.begin(), twice.end());
    RawGroups entities;
    for (const auto& entity :
         {line("30", {{8, "Missing"}, {370, "7"}}), line("31", {{8, "missing"}, {6, "Other"}}),
          line("32", {{8, "Second"}, {370, "1000"}})}) {
        entities.insert(entities.end(), entity.begin(), entity.end());
    }
    const auto read =
        readOk(drawing(linetypes, layers, entities,
                       {{9, "$CLAYER"}, {8, "Current"}, {9, "$LWDEFAULT"}, {370, "26"}}));
    std::vector<std::string> warnings = read.report.warnings;
    std::ranges::sort(warnings);
    EXPECT_EQ(
        warnings,
        (std::vector<std::string>{
            "1 duplicate layer kept as unhandled data.",
            "1 duplicate linetype kept as unhandled data.",
            "1 invalid layer kept as unhandled data.", "1 layer linetype replaced by Continuous.",
            "2 missing linetypes added.", "3 missing layers added.", "4 lineweights rounded."}));
    const auto& document = read.document;
    // Created with the values of a new layer 0, at the end of the table.
    const auto& missing = layerNamed(document, "MISSING");
    EXPECT_EQ(missing.name, "Missing");
    EXPECT_EQ(missing.color, core::Color::fromIndex(7));
    EXPECT_EQ(missing.linetype, document.continuousLinetype());
    EXPECT_EQ(document.layers().back().name, "Current");
    EXPECT_EQ(document.layer(document.current().layer)->name, "Current");
    EXPECT_TRUE(document.findLinetype("Other")->pattern.continuous());
    EXPECT_EQ(layerNamed(document, "Walls").color, core::Color::fromIndex(1));
    EXPECT_EQ(layerNamed(document, "Walls").lineweight, 40);
    EXPECT_EQ(document.linetype(layerNamed(document, "Bylayer").linetype)->name, "Continuous");
    EXPECT_EQ(document.lwdefault(), 25);
    EXPECT_EQ(document.find(core::EntityId{0x30})->properties.lineweight, 5);
    EXPECT_EQ(document.find(core::EntityId{0x32})->properties.lineweight, 211);
    EXPECT_EQ(document.findLayer("Bad"), nullptr);
    // The records kept raw are written where they were, with their handles.
    const auto written = writeOk(document);
    EXPECT_FALSE(objectGroups(written, "LAYER", "WALLS").empty());
    EXPECT_FALSE(objectGroups(written, "LAYER", "Bad").empty());
    EXPECT_FALSE(objectGroups(written, "LTYPE", "dashed").empty());
    const auto reread = readOk(written);
    EXPECT_EQ(reread.document.layers().size(), document.layers().size());
}

TEST(DxfTables, RecordsWithoutHandleGetOne) {
    const RawGroups layers{{0, "LAYER"},
                           {100, "AcDbSymbolTableRecord"},
                           {100, "AcDbLayerTableRecord"},
                           {2, "0"},
                           {70, "0"},
                           {62, "7"},
                           {6, "Continuous"}};
    const auto read = readOk(drawing(standardLinetypes(), layers, {}));
    ASSERT_EQ(read.document.layers().size(), 1U);
    EXPECT_EQ(read.document.layers()[0].id.value, 0x100U);
    ASSERT_EQ(read.report.warnings.size(), 1U);
    EXPECT_NE(read.report.warnings[0].find("LAYER record had no handle; assigned 100"),
              std::string::npos);
}

TEST(DxfTables, EveryTableStartsANewOneEvenWithoutEndtab) {
    // Found by fuzz_dxf (issue #382): a STYLE table the file does not end
    // before the LTYPE one, and an LTYPE table it does not end before the
    // LAYER one. Their records enter the model with the handles of the file.
    RawGroups groups{{0, "SECTION"},   {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1032"},
                     {9, "$HANDSEED"}, {5, "100"},    {0, "ENDSEC"},   {0, "SECTION"},
                     {2, "TABLES"},    {0, "TABLE"},  {2, "STYLE"},    {5, "3"},
                     {70, "0"},        {0, "TABLE"},  {2, "LTYPE"},    {5, "5"},
                     {70, "4"}};
    const RawGroups linetypes = standardLinetypes();
    groups.insert(groups.end(), linetypes.begin(), linetypes.end());
    groups.insert(groups.end(), {{0, "TABLE"}, {2, "LAYER"}, {5, "2"}, {70, "1"}});
    const RawGroups zero = layer("10", "0", {{70, "0"}, {62, "7"}, {6, "DASHED"}});
    groups.insert(groups.end(), zero.begin(), zero.end());
    groups.insert(
        groups.end(),
        {{0, "ENDTAB"}, {0, "ENDSEC"}, {0, "SECTION"}, {2, "ENTITIES"}, {0, "ENDSEC"}, {0, "EOF"}});
    const auto read = readOk(writeGroups(groups, TextEncoding::Utf8));
    const core::Linetype* dashed = read.document.findLinetype("DASHED");
    ASSERT_NE(dashed, nullptr);
    EXPECT_EQ(dashed->id.value, 0x17U);
    EXPECT_EQ(read.document.linetypes().size(), 4U);
    EXPECT_EQ(layerNamed(read.document, "0").id.value, 0x10U);
    EXPECT_EQ(layerNamed(read.document, "0").linetype, dashed->id);
    const auto reread = readOk(writeOk(read.document));
    EXPECT_NE(reread.document.findLinetype("DASHED"), nullptr);
    EXPECT_EQ(reread.document.layers().size(), 1U);
}

TEST(DxfTables, MissingOrAbsentCurrentTextStyleFallsBackToStandard) {
    const auto missing =
        readOk(drawingWithStyles({style("20", "Custom")}, {{9, "$TEXTSTYLE"}, {7, "Missing"}}));
    ASSERT_NE(missing.document.textStyles().find("Standard"), nullptr);
    EXPECT_EQ(missing.document.textStyles().current(), "Standard");

    const auto absent = readOk(drawingWithStyles({style("21", "Standard")}));
    EXPECT_EQ(absent.document.textStyles().current(), "Standard");
}

TEST(DxfTables, AnImplicitStandardDoesNotAddAStyleTable) {
    const std::string bytes = drawing({}, {}, {});
    const auto read = readOk(bytes);
    ASSERT_NE(read.document.textStyles().find("Standard"), nullptr);
    EXPECT_EQ(read.document.textStyles().current(), "Standard");
    EXPECT_EQ(writeOk(read.document), bytes);
}

TEST(DxfTables, StylesAndShapeRecordsKeepTheirOrderAndFlags) {
    const auto standard = style("22", "Standard", 64);
    const auto shape = style("23", "ShapeFile", 1, "ltypeshp.shx");
    const auto custom = style("24", "Custom", 4, "romans.shx", 2.0);
    const auto read =
        readOk(drawingWithStyles({standard, shape, custom}, {{9, "$TEXTSTYLE"}, {7, "Custom"}}));
    EXPECT_EQ(read.document.textStyles().current(), "Custom");
    ASSERT_EQ(read.document.textStyles().styles().size(), 2U);
    EXPECT_EQ(read.document.textStyles().rawRecords().size(), 1U);

    const std::string written = writeOk(read.document);
    const RawGroups groups = groupsOf(written);
    std::vector<std::string> names;
    for (std::size_t i = 0; i + 1 < groups.size(); ++i) {
        if (groups[i].code == 0 && groups[i].value == "STYLE") {
            const auto end = std::ranges::find(groups.begin() + static_cast<std::ptrdiff_t>(i + 1),
                                               groups.end(), 0, &core::RawGroup::code);
            const auto name = std::ranges::find(groups.begin() + static_cast<std::ptrdiff_t>(i + 1),
                                                end, 2, &core::RawGroup::code);
            if (name != end) {
                names.push_back(name->value);
            }
        }
    }
    EXPECT_EQ(names, (std::vector<std::string>{"Standard", "ShapeFile", "Custom"}));
    EXPECT_TRUE(std::ranges::any_of(
        objectGroups(written, "STYLE", "Standard"),
        [](const core::RawGroup& group) { return group.code == 70 && group.value == "64"; }));
    EXPECT_TRUE(std::ranges::any_of(
        objectGroups(written, "STYLE", "Custom"),
        [](const core::RawGroup& group) { return group.code == 70 && group.value == "4"; }));
}

TEST(DxfTables, AShapeBeforeTheSkeletonStandardIsNotReplaced) {
    const auto read = readOk(
        drawingWithStyles({style("23", "ShapeFile", 1, "ltypeshp.shx"), style("F2", "Standard")}));
    const std::string written = writeOk(read.document);
    EXPECT_FALSE(objectGroups(written, "STYLE", "ShapeFile").empty());
    EXPECT_FALSE(objectGroups(written, "STYLE", "Standard").empty());
}

TEST(DxfTables, ANewDrawingStyleTableCountMatchesItsRecords) {
    const RawGroups groups = groupsOf(writeOk(core::Document::newDrawing()));
    auto table = std::ranges::find_if(groups, [](const core::RawGroup& group) {
        return group.code == 2 && group.value == "STYLE";
    });
    ASSERT_NE(table, groups.end());
    const auto count = std::ranges::find(table, groups.end(), 70, &core::RawGroup::code);
    ASSERT_NE(count, groups.end());
    EXPECT_EQ(count->value, "1");
}

// --- Header variables (docs/adr/0023, point 3; docs/adr/0025) -------------

RawGroups currentColorGroups(const RawGroups& groups) {
    const auto variable = std::ranges::find(groups, core::RawGroup{9, "$CECOLOR"});
    if (variable == groups.end()) {
        return {};
    }
    const auto end = std::find_if(variable + 1, groups.end(), [](const core::RawGroup& group) {
        return group.code == 9 || group.code == 0;
    });
    return {variable + 1, end};
}

TEST(DxfTables, HeaderVariablesEnterTheDocumentAndKeepTheirSpelling) {
    const RawGroups header{{9, "$LTSCALE"},   {40, "2.5"},     {9, "$CLAYER"},    {8, "Walls"},
                           {9, "$CELTYPE"},   {6, "DASHED"},   {9, "$CECOLOR"},   {62, "     3"},
                           {9, "$CELTSCALE"}, {40, "0.5"},     {9, "$CELWEIGHT"}, {370, "    30"},
                           {9, "$LWDISPLAY"}, {290, "     1"}, {9, "$LWDEFAULT"}, {370, "    18"}};
    RawGroups layers = layer("10", "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}, {390, "0"}});
    const auto walls = layer("11", "Walls", {{70, "0"}, {62, "1"}, {6, "Continuous"}, {390, "0"}});
    layers.insert(layers.end(), walls.begin(), walls.end());
    const std::string bytes = drawing(standardLinetypes(), layers, {}, header);
    auto read = readOk(bytes);
    auto& document = read.document;
    EXPECT_EQ(document.ltscale(), 2.5);
    EXPECT_TRUE(document.lwdisplay());
    EXPECT_EQ(document.lwdefault(), 18);
    const auto& current = document.current();
    EXPECT_EQ(document.layer(current.layer)->name, "Walls");
    EXPECT_EQ(document.linetype(current.linetype)->name, "DASHED");
    EXPECT_EQ(current.color, core::Color::fromIndex(3));
    EXPECT_EQ(current.linetypeScale, 0.5);
    EXPECT_EQ(current.lineweight, 30);
    // A renamed current layer leaves no old name in the raw header.
    for (const auto& section : document.raw().sections) {
        if (section.name == "HEADER") {
            EXPECT_EQ(std::ranges::find(section.groups, core::RawGroup{8, "Walls"}),
                      section.groups.end());
        }
    }
    auto before = groupsOf(bytes);
    auto after = groupsOf(writeOk(document));
    ASSERT_EQ(before.size(), after.size());
    for (std::size_t i = 0; i < before.size(); ++i) {
        if (i == 0 || before[i - 1].value != "$HANDSEED") {
            EXPECT_EQ(before[i], after[i]) << i;
        }
    }
    // Changed values replace those read, with only an ACI in $CECOLOR.
    core::CurrentProperties changed = current;
    changed.color = core::Color::fromRgb({255, 0, 0});
    changed.layer = document.layerZero();
    document.setCurrent(changed);
    document.setLwdisplay(false);
    const auto written = groupsOf(writeOk(document));
    EXPECT_EQ(currentColorGroups(written), (RawGroups{{62, "1"}}));
    for (const RawGroups& expected :
         {RawGroups{{9, "$CLAYER"}, {8, "0"}}, RawGroups{{9, "$LWDISPLAY"}, {290, "0"}},
          RawGroups{{9, "$LWDEFAULT"}, {370, "    18"}}}) {
        EXPECT_NE(std::ranges::search(written, expected).begin(), written.end())
            << expected[0].value;
    }
}

TEST(DxfTables, NewDrawingWritesCurrentRgbAsAciAndKeepsEntityRgb) {
    const auto rgb = core::Color::fromRgb({254, 0, 0});
    auto document = core::Document::newDrawing();
    auto current = document.current();
    current.color = rgb;
    document.setCurrent(current);
    const auto id = document.add(core::Line{{0.0, 0.0}, {1.0, 1.0}});

    const auto written = writeOk(document);
    EXPECT_EQ(document.current().color, rgb);
    EXPECT_EQ(currentColorGroups(groupsOf(written)), (RawGroups{{62, "1"}}));
    const auto entity = objectGroups(written, "LINE", handleText(id.value), true);
    EXPECT_NE(std::ranges::find(entity, core::RawGroup{420, "16646144"}), entity.end());
    const auto read = readOk(written);
    EXPECT_EQ(read.document.current().color, core::Color::fromIndex(1));
    ASSERT_NE(read.document.find(id), nullptr);
    EXPECT_EQ(read.document.find(id)->properties.color, rgb);
}

TEST(DxfTables, LegacyCurrentRgbIsReadAndWrittenAsNearestAciInEveryVersion) {
    const auto legacy = readOk(
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n"
        "9\n$CECOLOR\n62\n3\n420\n16646144\n0\nENDSEC\n0\nEOF\n");
    const auto rgb = core::Color::fromRgb({254, 0, 0});
    ASSERT_EQ(legacy.document.current().color, rgb);

    for (const auto version : {DxfVersion::R2000, DxfVersion::R2004, DxfVersion::R2007,
                               DxfVersion::R2010, DxfVersion::R2013, DxfVersion::R2018}) {
        SCOPED_TRACE(static_cast<int>(version));
        const auto written = writeOk(legacy.document, version);
        EXPECT_EQ(currentColorGroups(groupsOf(written)), (RawGroups{{62, "1"}}));
        EXPECT_EQ(readOk(written).document.current().color, core::Color::fromIndex(1));
        EXPECT_EQ(legacy.document.current().color, rgb);
    }
}

TEST(DxfTables, MissingHeaderVariablesAreAddedOnlyWhenTheyDiffer) {
    auto read = readOk(drawing(standardLinetypes(),
                               layer("10", "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}}), {}));
    auto& document = read.document;
    EXPECT_EQ(writeOk(document).find("$LTSCALE"), std::string::npos);
    document.setLtscale(3.0);
    const auto written = groupsOf(writeOk(document));
    EXPECT_NE(std::ranges::search(written, RawGroups{{9, "$LTSCALE"}, {40, "3.0"}}).begin(),
              written.end());
    EXPECT_EQ(std::ranges::find(written, core::RawGroup{9, "$CLAYER"}), written.end());
}

// --- The *ACTIVE record of the VPORT table (docs/adr/0055, point 2) --------

/// A VPORT record with the groups AutoCAD 2021 writes for the *Active one of
/// the files autocad-griglia-*, -ucsicon-*, -snap-* and -attdisp-* (the same
/// starting state, docs/tappe/0.8.1/dxf-di-prova.md), with `changes` in place
/// of the groups of the same code.
RawGroups viewport(std::string_view handle, std::string_view name, const RawGroups& changes = {}) {
    RawGroups groups{{0, "VPORT"},
                     {5, std::string{handle}},
                     {330, "8"},
                     {100, "AcDbSymbolTableRecord"},
                     {100, "AcDbViewportTableRecord"},
                     {2, std::string{name}},
                     {70, "     0"},
                     {10, "0.0"},
                     {20, "0.0"},
                     {11, "1.0"},
                     {21, "1.0"},
                     {12, "24.99710159259513"},
                     {22, "15.0027242299434"},
                     {13, "0.0"},
                     {23, "0.0"},
                     {14, "10.0"},
                     {24, "10.0"},
                     {15, "10.0"},
                     {25, "10.0"},
                     {16, "0.0"},
                     {26, "0.0"},
                     {36, "1.0"},
                     {17, "0.0"},
                     {27, "0.0"},
                     {37, "0.0"},
                     {40, "44.67939230725607"},
                     {41, "1.124481327800829"},
                     {42, "50.0"},
                     {43, "0.0"},
                     {44, "0.0"},
                     {50, "0.0"},
                     {51, "0.0"},
                     {71, "     0"},
                     {72, "  1000"},
                     {73, "     1"},
                     {74, "     3"},
                     {75, "     0"},
                     {76, "     1"},
                     {77, "     0"},
                     {78, "     0"},
                     {281, "     0"},
                     {65, "     1"},
                     {146, "0.0"},
                     {348, "2F"},
                     {60, "     2"},
                     {61, "     5"},
                     {292, "     1"},
                     {282, "     1"},
                     {141, "0.0"},
                     {142, "0.0"},
                     {63, "   250"}};
    for (const core::RawGroup& change : changes) {
        const auto at = std::ranges::find(groups, change.code, &core::RawGroup::code);
        EXPECT_NE(at, groups.end()) << change.code;
        if (at != groups.end()) {
            at->value = change.value;
        }
    }
    return groups;
}

/// A DXF R2018 file with a line, these HEADER groups and, unless
/// std::nullopt, a VPORT table (handle 8) with these records.
std::string drawingWithViewports(const std::optional<std::vector<RawGroups>>& viewports,
                                 const RawGroups& header = {}) {
    RawGroups groups{{0, "SECTION"}, {2, "HEADER"},    {9, "$ACADVER"},
                     {1, "AC1032"},  {9, "$HANDSEED"}, {5, "100"}};
    groups.insert(groups.end(), header.begin(), header.end());
    groups.insert(groups.end(), {{0, "ENDSEC"}, {0, "SECTION"}, {2, "TABLES"}});
    if (viewports) {
        groups.insert(groups.end(), {{0, "TABLE"},
                                     {2, "VPORT"},
                                     {5, "8"},
                                     {330, "0"},
                                     {100, "AcDbSymbolTable"},
                                     {70, "     " + std::to_string(viewports->size())}});
        for (const RawGroups& record : *viewports) {
            groups.insert(groups.end(), record.begin(), record.end());
        }
        groups.push_back({0, "ENDTAB"});
    }
    groups.insert(groups.end(), {{0, "ENDSEC"}, {0, "SECTION"}, {2, "ENTITIES"}});
    const RawGroups entity = line("30", {{8, "0"}});
    groups.insert(groups.end(), entity.begin(), entity.end());
    groups.insert(groups.end(), {{0, "ENDSEC"}, {0, "EOF"}});
    return writeGroups(groups, TextEncoding::Utf8);
}

/// The VPORT records of `bytes`, from group 0, in file order.
std::vector<RawGroups> viewportsOf(const std::string& bytes) {
    const auto all = groupsOf(bytes);
    std::vector<RawGroups> found;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].code != 0 || all[i].value != "VPORT") {
            continue;
        }
        std::size_t end = i + 1;
        while (end < all.size() && all[end].code != 0) {
            ++end;
        }
        found.emplace_back(all.begin() + static_cast<std::ptrdiff_t>(i),
                           all.begin() + static_cast<std::ptrdiff_t>(end));
    }
    return found;
}

/// The value of the first group `code` of `record`, empty if it has none.
std::string valueOf(const RawGroups& record, int code) {
    const auto at = std::ranges::find(record, code, &core::RawGroup::code);
    return at != record.end() ? at->value : std::string{};
}

/// Every handle (group 5) of `bytes`, in file order, and $HANDSEED.
std::pair<std::vector<std::uint64_t>, std::uint64_t> handlesOf(const std::string& bytes) {
    const auto all = groupsOf(bytes);
    std::vector<std::uint64_t> handles;
    std::uint64_t seed = 0;
    for (std::size_t i = 0; i + 1 < all.size(); ++i) {
        if (all[i].code == 9 && all[i].value == "$HANDSEED") {
            seed = std::stoull(all[i + 1].value, nullptr, 16);
        } else if (all[i].code == 5 && (i == 0 || all[i - 1].code != 9)) {
            handles.push_back(std::stoull(all[i].value, nullptr, 16));
        }
    }
    return {handles, seed};
}

TEST(DxfTables, EveryAutocadActiveViewportGivesItsGridAndIsWrittenAsRead) {
    // The variants of the files autocad-griglia-*, -ucsicon-* and -snap-*
    // (docs/tappe/0.8.1/dxf-di-prova.md); autocad-snap-polare changes only
    // SNAPTYPE, which is not in the VPORT table.
    core::GridSettings start;
    start.gridDisplay = 2;

    struct Variant {
        std::string_view file;
        RawGroups changes;
        core::GridSettings expected;
    };

    const auto with = [&](auto change) {
        core::GridSettings grid = start;
        change(grid);
        return grid;
    };
    const std::vector<Variant> variants{
        {"griglia-spenta", {{76, "     0"}}, with([](auto& g) { g.gridOn = false; })},
        {"griglia-passi",
         {{14, "2.5"}, {24, "5.0"}, {15, "5.0"}, {25, "10.0"}, {75, "     1"}},
         with([](auto& g) {
             g.snapUnit = {2.5, 5};
             g.gridUnit = {5, 10};
             g.snapOn = true;
         })},
        {"griglia-snapbase", {{13, "3.0"}, {23, "4.0"}}, with([](auto& g) {
             g.snapBase = {3, 4};
         })},
        {"griglia-display0", {{60, "     0"}}, with([](auto& g) { g.gridDisplay = 0; })},
        {"griglia-display2", {}, start},
        {"griglia-display6", {{60, "     6"}}, with([](auto& g) { g.gridDisplay = 6; })},
        {"griglia-major", {{61, "    10"}}, with([](auto& g) { g.gridMajor = 10; })},
        {"ucsicon-off", {{74, "     0"}}, with([](auto& g) { g.ucsIcon = 0; })},
        {"ucsicon-noorigin", {{74, "     1"}}, with([](auto& g) { g.ucsIcon = 1; })},
        {"ucsicon-origin", {}, start},
        {"snap-ang30", {{50, "30.0"}}, with([](auto& g) { g.snapAngle = 30; })},
        {"snap-iso", {{77, "     1"}}, with([](auto& g) { g.snapStyle = 1; })},
        {"snap-polare", {}, start},
        {"attdisp-on", {{76, "     0"}, {60, "     3"}}, with([](auto& g) {
             g.gridOn = false;
             g.gridDisplay = 3;
         })},
    };
    for (const Variant& variant : variants) {
        SCOPED_TRACE(variant.file);
        const std::string bytes = drawingWithViewports(
            std::vector<RawGroups>{viewport("29", "*Active", variant.changes)});
        auto read = readOk(bytes);
        EXPECT_EQ(read.document.grid(), variant.expected);
        // Without changes, written again as read.
        EXPECT_EQ(writeOk(read.document), bytes);
        // A change rewrites only its group, and is read back.
        core::GridSettings changed = variant.expected;
        changed.snapOn = !changed.snapOn;
        read.document.setGrid(changed);
        const std::string written = writeOk(read.document);
        RawGroups expectedRecord = viewport("29", "*Active", variant.changes);
        std::ranges::find(expectedRecord, 75, &core::RawGroup::code)->value =
            changed.snapOn ? "1" : "0";
        EXPECT_EQ(viewportsOf(written), std::vector<RawGroups>{expectedRecord});
        EXPECT_EQ(readOk(written).document.grid(), changed);
    }
}

TEST(DxfTables, TheGridSpacingKeepsAnAxisAtZero) {
    // GRIDUNIT 0,10: X takes the snap spacing, and the value is kept as
    // written (docs/DECISIONI.md, 2026-11-22, "Revisione delle interfacce PT5").
    const std::string bytes =
        drawingWithViewports(std::vector<RawGroups>{viewport("29", "*Active", {{15, "0.0"}})});
    auto read = readOk(bytes);
    EXPECT_EQ(read.document.grid().gridUnit, (core::Vec2{0, 10}));
    EXPECT_EQ(writeOk(read.document), bytes);
    core::GridSettings grid = read.document.grid();
    grid.gridMajor = 4;
    read.document.setGrid(grid);
    const auto written = viewportsOf(writeOk(read.document));
    ASSERT_EQ(written.size(), 1U);
    EXPECT_EQ(valueOf(written[0], 15), "0.0");
    EXPECT_EQ(valueOf(written[0], 25), "10.0");
    EXPECT_EQ(valueOf(written[0], 61), "4");
}

TEST(DxfTables, InvalidViewportGroupsReadAsANewDrawingAndAreKept) {
    // A group out of its range takes the value of a new drawing; its text
    // stays as long as that value does not change.
    const RawGroups invalid{{14, "-1.0"}, {15, "-2.0"}, {61, "   500"}};
    const std::string bytes =
        drawingWithViewports(std::vector<RawGroups>{viewport("29", "*Active", invalid)});
    auto read = readOk(bytes);
    core::GridSettings expected;
    expected.gridDisplay = 2;
    EXPECT_EQ(read.document.grid(), expected);
    EXPECT_EQ(writeOk(read.document), bytes);
    expected.gridMajor = 8;
    read.document.setGrid(expected);
    const auto written = viewportsOf(writeOk(read.document));
    ASSERT_EQ(written.size(), 1U);
    EXPECT_EQ(valueOf(written[0], 14), "-1.0");
    EXPECT_EQ(valueOf(written[0], 61), "8");
}

TEST(DxfTables, OnlyTheFirstActiveViewportGivesTheGrid) {
    // Two *Active records (in any case): the first counts and gets the
    // grid, the second stays as read.
    const RawGroups second = viewport("2A", "*Active", {{75, "     1"}, {14, "5.0"}});
    const std::string bytes = drawingWithViewports(
        std::vector<RawGroups>{viewport("28", "*ALT", {{76, "     0"}}),
                               viewport("29", "*ACTIVE", {{74, "     1"}}), second});
    auto read = readOk(bytes);
    EXPECT_FALSE(read.document.grid().snapOn);
    EXPECT_TRUE(read.document.grid().gridOn);
    EXPECT_EQ(read.document.grid().ucsIcon, 1);
    EXPECT_EQ(writeOk(read.document), bytes);
    core::GridSettings grid = read.document.grid();
    grid.gridOn = false;
    read.document.setGrid(grid);
    const auto written = viewportsOf(writeOk(read.document));
    ASSERT_EQ(written.size(), 3U);
    EXPECT_EQ(written[0], viewport("28", "*ALT", {{76, "     0"}}));
    EXPECT_EQ(written[1], viewport("29", "*ACTIVE", {{74, "     1"}, {76, "0"}}));
    EXPECT_EQ(written[2], second);
}

TEST(DxfTables, WithoutAnActiveViewportOneIsAddedOnlyForANewGrid) {
    // No VPORT table, or one with *ALT alone: the grid of a new drawing, and
    // the file written as read; with SNAPMODE 1 an *Active record with a new
    // and unique handle, in a VPORT table added first if missing
    // (docs/adr/0055, point 2).
    const RawGroups alt = viewport("28", "*Alt", {{75, "     1"}, {14, "5.0"}});
    for (const auto& viewports :
         {std::optional<std::vector<RawGroups>>{}, std::optional{std::vector<RawGroups>{alt}}}) {
        SCOPED_TRACE(viewports ? "*Alt" : "no VPORT");
        const std::string bytes = drawingWithViewports(viewports);
        auto read = readOk(bytes);
        EXPECT_EQ(read.document.grid(), core::GridSettings{});
        EXPECT_EQ(writeOk(read.document), bytes);
        core::GridSettings grid;
        grid.snapOn = true;
        read.document.setGrid(grid);
        const std::string written = writeOk(read.document);
        const auto records = viewportsOf(written);
        ASSERT_EQ(records.size(), viewports ? 2U : 1U);
        if (viewports) {
            EXPECT_EQ(records[0], alt);
        }
        const RawGroups& active = records.back();
        EXPECT_EQ(valueOf(active, 2), "*Active");
        EXPECT_EQ(valueOf(active, 75), "1");
        const auto groups = groupsOf(written);
        const auto table = std::ranges::search(groups, RawGroups{{0, "TABLE"}, {2, "VPORT"}});
        ASSERT_FALSE(table.empty());
        const auto count =
            std::ranges::find(table.begin(), groups.end(), 70, &core::RawGroup::code);
        ASSERT_NE(count, groups.end());
        EXPECT_EQ(std::stoi(count->value), viewports ? 2 : 1);
        // The owner is the VPORT table.
        EXPECT_EQ(valueOf(active, 330), valueOf(RawGroups(table.begin(), count), 5));
        const auto [handles, seed] = handlesOf(written);
        const std::uint64_t handle = std::stoull(valueOf(active, 5), nullptr, 16);
        EXPECT_EQ(std::ranges::count(handles, handle), 1);
        for (const std::uint64_t each : handles) {
            EXPECT_LT(each, seed);
        }
        const auto reread = readOk(written);
        EXPECT_TRUE(reread.document.grid().snapOn);
        // A new entity does not take a handle of the new records.
        auto again = readOk(written);
        const auto added = again.document.add(core::Line{});
        EXPECT_EQ(std::ranges::count(handles, added.value), 0);
        // Written again without changes, the same file.
        EXPECT_EQ(writeOk(readOk(written).document), written);
    }
}

TEST(DxfTables, AttmodeGivesTheAttributeDisplay) {
    // $ATTMODE 0, 1 and 2 (docs/adr/0056, point 1), written as read.
    const std::vector<std::pair<std::string, core::AttributeDisplay>> values{
        {"     0", core::AttributeDisplay::Off},
        {"     1", core::AttributeDisplay::Normal},
        {"     2", core::AttributeDisplay::On}};
    for (const auto& [text, display] : values) {
        SCOPED_TRACE(text);
        const std::string bytes = drawingWithViewports(std::nullopt, {{9, "$ATTMODE"}, {70, text}});
        auto read = readOk(bytes);
        EXPECT_EQ(read.document.attributeDisplay(), display);
        EXPECT_EQ(writeOk(read.document), bytes);
    }
    // Another value reads as Normal and is written as 1, as $LWDISPLAY
    // writes the value it reads: the variable is held by the model.
    const auto other =
        readOk(drawingWithViewports(std::nullopt, {{9, "$ATTMODE"}, {70, "     7"}}));
    EXPECT_EQ(other.document.attributeDisplay(), core::AttributeDisplay::Normal);
    const auto rewritten = groupsOf(writeOk(other.document));
    EXPECT_NE(std::ranges::search(rewritten, RawGroups{{9, "$ATTMODE"}, {70, "1"}}).begin(),
              rewritten.end());
    auto read = readOk(drawingWithViewports(std::nullopt, {{9, "$ATTMODE"}, {70, "     2"}}));
    read.document.setAttributeDisplay(core::AttributeDisplay::Off);
    const auto written = groupsOf(writeOk(read.document));
    EXPECT_NE(std::ranges::search(written, RawGroups{{9, "$ATTMODE"}, {70, "0"}}).begin(),
              written.end());
    EXPECT_EQ(readOk(writeOk(read.document)).document.attributeDisplay(),
              core::AttributeDisplay::Off);
    // Missing: not added for Normal, added for another value.
    auto missing = readOk(drawingWithViewports(std::nullopt));
    EXPECT_EQ(missing.document.attributeDisplay(), core::AttributeDisplay::Normal);
    EXPECT_EQ(writeOk(missing.document).find("$ATTMODE"), std::string::npos);
    missing.document.setAttributeDisplay(core::AttributeDisplay::On);
    EXPECT_EQ(readOk(writeOk(missing.document)).document.attributeDisplay(),
              core::AttributeDisplay::On);
}

// --- Random drawings ----------------------------------------------------------

/// Numbers from 0 to count - 1, the same at every run.
class FixtureNumbers {
public:
    explicit FixtureNumbers(std::uint32_t seed) : m_engine(seed) {}

    int operator()(int count) {
        return static_cast<int>(m_engine() % static_cast<unsigned>(count));
    }

private:
    std::mt19937 m_engine;
};

core::Color randomColor(FixtureNumbers& pick) {
    switch (pick(4)) {
        case 0:
            return core::Color::byLayer();
        case 1:
            return core::Color::byBlock();
        case 2:
            return core::Color::fromIndex(1 + pick(255));
        default:
            return core::Color::fromRgb({static_cast<std::uint8_t>(pick(256)), 7, 9});
    }
}

TEST(DxfTables, RandomDrawingsSurviveReadingAndWriting) {
    FixtureNumbers pick(20261026);
    for (int trial = 0; trial < 40; ++trial) {
        core::Document document = core::Document::newDrawing();
        std::vector<core::LinetypeId> linetypes{
            document.byLayerLinetype(), document.byBlockLinetype(), document.continuousLinetype()};
        for (int i = 0; i < pick(4); ++i) {
            std::vector<double> elements;
            const int count = 1 + pick(5);
            elements.reserve(static_cast<std::size_t>(count));
            for (int e = 0; e < count; ++e) {
                elements.push_back(static_cast<double>(pick(41) - 20) / 4.0);
            }
            linetypes.push_back(document.addLinetype(core::Linetype{
                {}, "T" + std::to_string(i), "type " + std::to_string(i), {elements}, {}}));
        }
        std::vector<core::LayerId> layers{document.layerZero()};
        for (int i = 0; i < pick(6); ++i) {
            core::Layer layer;
            layer.name = "Layer " + std::to_string(i);
            layer.color = pick(2) == 0
                              ? core::Color::fromIndex(1 + pick(255))
                              : core::Color::fromRgb({static_cast<std::uint8_t>(pick(256)),
                                                      static_cast<std::uint8_t>(pick(256)),
                                                      static_cast<std::uint8_t>(pick(256))});
            const auto drawn = linetypes.at(
                2 + static_cast<std::size_t>(pick(static_cast<int>(linetypes.size()) - 2)));
            layer.linetype = drawn;
            layer.lineweight = core::lineweight::kAllowed.at(static_cast<std::size_t>(pick(24)));
            layer.on = pick(3) != 0;
            layer.frozen = pick(4) == 0;
            layer.locked = pick(4) == 0;
            layer.plot = pick(5) != 0;
            layers.push_back(document.addLayer(layer));
        }
        for (int i = 0; i < 1 + pick(10); ++i) {
            const auto id = document.add(core::Line{{static_cast<double>(i), 0.0}, {0.0, 1.0}});
            core::EntityProperties properties;
            properties.layer =
                layers.at(static_cast<std::size_t>(pick(static_cast<int>(layers.size()))));
            properties.linetype =
                linetypes.at(static_cast<std::size_t>(pick(static_cast<int>(linetypes.size()))));
            properties.color = randomColor(pick);
            properties.lineweight =
                pick(2) == 0 ? -1 - pick(3)
                             : core::lineweight::kAllowed.at(static_cast<std::size_t>(pick(24)));
            properties.linetypeScale = pick(2) == 0 ? 1.0 : 0.25 * (1 + pick(8));
            document.setProperties(id, properties);
        }
        core::CurrentProperties current = document.current();
        current.layer = layers.back();
        current.color = core::Color::fromIndex(1 + pick(255));
        document.setCurrent(current);
        document.setLtscale(0.5 * (1 + pick(4)));
        document.setLwdisplay(pick(2) == 0);

        const auto written = writeOk(document);
        const auto read = readOk(written);
        EXPECT_TRUE(read.report.warnings.empty()) << trial;
        const auto& copy = read.document;
        ASSERT_EQ(copy.layers().size(), document.layers().size());
        for (std::size_t i = 0; i < copy.layers().size(); ++i) {
            core::Layer layer = copy.layers()[i];
            layer.extras = document.layers()[i].extras;
            EXPECT_EQ(layer, document.layers()[i]) << trial << " layer " << i;
        }
        ASSERT_EQ(copy.linetypes().size(), document.linetypes().size());
        for (std::size_t i = 0; i < copy.linetypes().size(); ++i) {
            core::Linetype linetype = copy.linetypes()[i];
            linetype.extras = document.linetypes()[i].extras;
            EXPECT_EQ(linetype, document.linetypes()[i]) << trial << " linetype " << i;
        }
        ASSERT_EQ(copy.entityCount(), document.entityCount());
        for (std::size_t i = 0; i < copy.entityCount(); ++i) {
            EXPECT_EQ(copy.entities()[i].properties, document.entities()[i].properties)
                << trial << " entity " << i;
        }
        EXPECT_EQ(copy.current(), document.current());
        EXPECT_EQ(copy.ltscale(), document.ltscale());
        EXPECT_EQ(copy.lwdisplay(), document.lwdisplay());
        // Read again and written, the file is the same.
        EXPECT_EQ(writeOk(copy), written) << trial;
    }
}

}  // namespace
}  // namespace tg::io
