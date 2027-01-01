// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_new_objects.hpp"

#include "dwg/dwg_types.hpp"
#include "dxf_entities.hpp"
#include "tg/core/dim_style_table.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/text_style_table.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ranges>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using Groups = std::span<const core::RawGroup>;

constexpr std::string_view kEmptyFixture = "dwg-vuoto-2018-dxf";
constexpr std::string_view kQuoteFixture = "autocad-quote";

std::string readFixture(std::string_view name) {
    const std::ifstream input{std::filesystem::path{TG_DWG_WRITE_TEST_SOURCES} / name,
                              std::ios::binary};
    EXPECT_TRUE(input.is_open()) << name;
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return std::move(bytes).str();
}

GroupFile drawingGroups(const core::Document& document) {
    return std::move(readGroups(writeDxf(document, DxfVersion::R2018).value())).value();
}

GroupFile emptyDrawing() {
    return drawingGroups(core::Document{});
}

Groups section(const GroupFile& file, std::string_view name) {
    const Groups groups{file.groups};
    for (std::size_t i = 1; i < groups.size(); ++i) {
        if (groups[i - 1] == core::RawGroup{0, "SECTION"} && groups[i].code == 2 &&
            groups[i].value == name) {
            const auto body = groups.subspan(i + 1);
            return {body.begin(), std::ranges::find(body, core::RawGroup{0, "ENDSEC"})};
        }
    }
    return {};
}

std::vector<Groups> records(Groups groups) {
    std::vector<Groups> result;
    for (auto start = groups.begin(); start != groups.end();) {
        const auto next = std::ranges::find(start + 1, groups.end(), 0, &core::RawGroup::code);
        result.emplace_back(start, next);
        start = next;
    }
    return result;
}

std::string_view value(Groups groups, int code) {
    const auto found = std::ranges::find(groups, code, &core::RawGroup::code);
    return found == groups.end() ? std::string_view{} : trimDxf(found->value);
}

Groups recordOfType(Groups groups, std::string_view name) {
    for (const auto record : records(groups)) {
        if (record.front().code == 0 && record.front().value == name) {
            return record;
        }
    }
    return {};
}

std::string_view entry(Groups dictionary, std::string_view name) {
    for (std::size_t i = 0; i + 1 < dictionary.size(); ++i) {
        if (dictionary[i].code == 3 && trimDxf(dictionary[i].value) == name &&
            (dictionary[i + 1].code == 350 || dictionary[i + 1].code == 360)) {
            return dictionary[i + 1].value;
        }
    }
    return {};
}

Groups dictionary(const GroupFile& file, std::string_view name) {
    const auto objects = records(section(file, "OBJECTS"));
    if (!objects.empty()) {
        const auto handle = entry(objects.front(), name);
        for (const auto object : objects) {
            if (value(object, 5) == handle) {
                return object;
            }
        }
    }
    return {};
}

const core::RawGroup* headerValue(const GroupFile& file, std::string_view name) {
    const auto header = section(file, "HEADER");
    for (std::size_t i = 0; i + 1 < header.size(); ++i) {
        if (header[i].code == 9 && header[i].value == name) {
            return &header[i + 1];
        }
    }
    return nullptr;
}

void replace(GroupFile& file, Groups range, const core::RawGroups& replacement) {
    const auto first = range.data() - file.groups.data();
    const auto last = first + static_cast<std::ptrdiff_t>(range.size());
    file.groups.erase(file.groups.begin() + first, file.groups.begin() + last);
    file.groups.insert(file.groups.begin() + first, replacement.begin(), replacement.end());
    file.lines.erase(file.lines.begin() + first, file.lines.begin() + last);
    file.lines.insert(file.lines.begin() + first, replacement.size(), 0);
}

std::set<std::uint64_t> ownedHandles(const GroupFile& file) {
    std::set<std::uint64_t> used;
    for (const std::string_view name : {"TABLES", "BLOCKS", "ENTITIES", "OBJECTS"}) {
        for (const auto record : records(section(file, name))) {
            const auto hex = value(record, record.front().value == "DIMSTYLE" ? 105 : 5);
            if (!hex.empty()) {
                const auto handle = parseHandle(hex).value_or(0);
                EXPECT_NE(handle, 0);
                EXPECT_TRUE(used.insert(handle).second) << hex;
            }
        }
    }
    return used;
}

void expectValidReferences(const GroupFile& file) {
    const auto handles = ownedHandles(file);
    for (const auto& group : file.groups) {
        const int code = group.code;
        if ((code >= 320 && code <= 369) || (code >= 390 && code <= 399) || code == 480 ||
            code == 481 || code == 1005) {
            if (const auto target = parseHandle(group.value)) {
                EXPECT_TRUE(*target == 0 || handles.contains(*target))
                    << code << ' ' << group.value;
            } else {
                ADD_FAILURE() << code << ' ' << group.value;
            }
        }
    }
    const auto tables = records(section(file, "TABLES"));
    const auto objects = records(section(file, "OBJECTS"));
    for (const auto& [variable, type] : {std::pair{"$CLAYER", "LAYER"},
                                         {"$CELTYPE", "LTYPE"},
                                         {"$TEXTSTYLE", "STYLE"},
                                         {"$DIMSTYLE", "DIMSTYLE"},
                                         {"$DIMTXSTY", "STYLE"},
                                         {"$CMLSTYLE", "MLINESTYLE"}}) {
        const auto* name = headerValue(file, variable);
        ASSERT_NE(name, nullptr) << variable;
        const auto& candidates = std::string_view{type} == "MLINESTYLE" ? objects : tables;
        EXPECT_TRUE(std::ranges::any_of(candidates,
                                        [&](Groups record) {
                                            return record.front().value == type &&
                                                   core::sameTableName(value(record, 2),
                                                                       trimDxf(name->value));
                                        }))
            << variable << ' ' << name->value;
    }
}

using Inventory = std::multiset<std::pair<std::string, std::string>>;

Inventory inventory(const GroupFile& file, bool reference) {
    const auto objects = records(section(file, "OBJECTS"));
    Inventory result;
    if (objects.empty()) {
        return result;
    }
    const auto productInfo = entry(objects.front(), "ACAD_CIP_PREVIOUS_PRODUCT_INFO");
    const auto layout2 = entry(dictionary(file, "ACAD_LAYOUT"), "Layout2");
    for (const auto object : objects) {
        const auto type = object.front().value;
        const auto handle = value(object, 5);
        // PT6 excludes the prior-product record. The existing layout dictionary
        // is preserved, so the reference's extra paper space is also excluded.
        if (reference && (handle == productInfo || handle == layout2)) {
            continue;
        }
        if (type == "DICTIONARY" || type == "ACDBDICTIONARYWDFLT") {
            std::multiset<std::string> keys;
            for (const auto& group : object) {
                if (group.code == 3 &&
                    !(reference && (group.value == "ACAD_CIP_PREVIOUS_PRODUCT_INFO" ||
                                    (group.value == "Layout2" &&
                                     value(object, 5) == entry(objects.front(), "ACAD_LAYOUT"))))) {
                    keys.insert(group.value);
                }
            }
            std::string names;
            for (const auto& key : keys) {
                names += key + '\n';
            }
            result.emplace(type, std::move(names));
        } else if (type == "LAYOUT") {
            const auto subclass = std::ranges::find(object, core::RawGroup{100, "AcDbLayout"});
            result.emplace(type, value({subclass, object.end()}, 1));
        } else {
            // DICTIONARYVAR and the anonymous objects are counted here. Their
            // keys, where present, were accounted for on the dictionaries.
            const auto nameCode = [&] {
                if (type == "ACDBDETAILVIEWSTYLE" || type == "ACDBSECTIONVIEWSTYLE" ||
                    type == "MLEADERSTYLE" || type == "TABLESTYLE") {
                    return 3;
                }
                if (type == "SCALE") {
                    return 300;
                }
                return type == "MATERIAL" || type == "DICTIONARYVAR" ? 1 : 2;
            }();
            result.emplace(type, value(object, nameCode));
        }
    }
    return result;
}

TEST(DwgNewObjects, CompletesTheSkeletonWithReferenceObjects) {
    const auto source = readGroups(readFixture(kEmptyFixture));
    ASSERT_TRUE(source.ok()) << source.error().message;
    auto file = emptyDrawing();
    const auto oldLayouts = dictionary(file, "ACAD_LAYOUT");
    const core::RawGroups layouts{oldLayouts.begin(), oldLayouts.end()};
    NewHandles handles{*ownedHandles(file).rbegin() + 1};
    const auto first = handles.next();

    completeDrawing(file, handles);

    EXPECT_EQ(inventory(file, false), inventory(source.value(), true));
    EXPECT_TRUE(std::ranges::equal(layouts, dictionary(file, "ACAD_LAYOUT")));
    EXPECT_TRUE(entry(dictionary(file, "ACAD_LAYOUT"), "Layout2").empty());
    EXPECT_FALSE(std::ranges::any_of(section(file, "TABLES"), [](const auto& group) {
        return group.code == 2 && group.value == "*Paper_Space0";
    }));
    expectValidReferences(file);
    const auto* seed = headerValue(file, "$HANDSEED");
    ASSERT_NE(seed, nullptr);
    EXPECT_EQ(parseHandle(seed->value), handles.next());
    EXPECT_EQ(file.groups.size(), file.lines.size());
    for (std::size_t i = 0; i + 1 < file.groups.size(); ++i) {
        if (file.groups[i].code == 0 && file.groups[i + 1].code == 5 &&
            parseHandle(file.groups[i + 1].value).value_or(0) >= first) {
            EXPECT_EQ(file.lines[i], 0U) << file.groups[i].value;
        }
    }
    const auto reread = readDxf(writeGroups(file.groups, TextEncoding::Utf8));
    ASSERT_TRUE(reread.ok()) << reread.error().message;
    EXPECT_TRUE(reread.value().report.warnings.empty());

    const auto completed = file;
    const auto next = handles.next();
    completeDrawing(file, handles);
    EXPECT_EQ(file.groups, completed.groups);
    EXPECT_EQ(file.lines, completed.lines);
    EXPECT_EQ(handles.next(), next);
}

TEST(DwgNewObjects, UsesTheAllocatorEvenWhenTheHeaderSeedIsTooLow) {
    auto file = emptyDrawing();
    const auto* seed = headerValue(file, "$HANDSEED");
    ASSERT_NE(seed, nullptr);
    replace(file, {seed, 1}, {{5, "1"}});
    const auto previous = ownedHandles(file);
    NewHandles handles{*previous.rbegin() + 1};

    completeDrawing(file, handles);

    const auto current = ownedHandles(file);
    EXPECT_TRUE(std::ranges::includes(current, previous));
    EXPECT_EQ(current.size(), previous.size() + handles.next() - *previous.rbegin() - 1);
    expectValidReferences(file);
}

TEST(DwgNewObjects, MissingDimensionVariablesComeFromTheCurrentStyle) {
    core::Document document = core::Document::newDrawing();
    auto textStyles = document.textStyles();
    core::TextStyle textStyle;
    textStyle.name = "DimensionText";
    textStyle.font = "Arial.ttf";
    textStyles.put(std::move(textStyle), document);
    document.replaceTextStyles(std::move(textStyles));

    auto dimStyles = document.dimStyles();
    auto iso = core::newIso25DimStyle();
    iso.vars.textHeight = 5.0;
    iso.vars.textStyle = "DimensionText";
    iso.vars.post = "<> mm";
    dimStyles.put(std::move(iso), document);
    for (const std::string_view name : {"Standard", "ISO-25"}) {
        SCOPED_TRACE(name);
        dimStyles.setCurrent(std::string{name});
        auto current = dimStyles.find(name)->vars;
        current.gap = 3.0;  // A real override must survive too.
        dimStyles.setCurrentVariables(current);
        document.replaceDimStyles(dimStyles);
        auto file = drawingGroups(document);
        ASSERT_EQ(headerValue(file, "$DIMTXT"), nullptr);
        ASSERT_EQ(headerValue(file, "$DIMTXSTY"), nullptr);
        ASSERT_NE(headerValue(file, "$DIMGAP"), nullptr);
        if (name == "Standard") {
            if (const auto* style = headerValue(file, "$DIMSTYLE")) {
                replace(file, {style - 1, 2}, {});
            }
        }
        const auto before = readDxf(writeGroups(file.groups, TextEncoding::Utf8));
        ASSERT_TRUE(before.ok()) << before.error().message;
        ASSERT_EQ(before.value().document.dimStyles().currentVariables(), current);
        NewHandles handles{*ownedHandles(file).rbegin() + 1};

        completeDrawing(file, handles);

        for (const auto& info : core::dimVariableInfos()) {
            const auto* variable = headerValue(file, "$" + std::string{info.name});
            ASSERT_NE(variable, nullptr) << info.name;
            EXPECT_EQ(variable->code, info.headerCode) << info.name;
        }
        expectValidReferences(file);
        const auto after = readDxf(writeGroups(file.groups, TextEncoding::Utf8));
        ASSERT_TRUE(after.ok()) << after.error().message;
        EXPECT_TRUE(after.value().report.warnings.empty());
        EXPECT_EQ(after.value().document.dimStyles().current(), name);
        EXPECT_EQ(after.value().document.dimStyles().currentVariables(), current);
    }
}

TEST(DwgNewObjects, MissingHeaderNamesFallBackToExistingRecords) {
    auto file = emptyDrawing();
    if (const auto* style = headerValue(file, "$TEXTSTYLE")) {
        replace(file, {style - 1, 2}, {});
    }
    const auto tables = section(file, "TABLES");
    for (const auto record : records(tables)) {
        if (record.front().value == "DIMSTYLE" || record.front().value == "STYLE") {
            const auto name = std::ranges::find(record, 2, &core::RawGroup::code);
            ASSERT_NE(name, record.end());
            file.groups[static_cast<std::size_t>(&*name - file.groups.data())].value = "Custom";
        }
    }
    const auto root = records(section(file, "OBJECTS")).front();
    const std::string rootHandle{value(root, 5)};
    replace(file, {root.data() + root.size(), 0}, {{3, "ACAD_MLINESTYLE"}, {350, "400"}});
    const auto objects = section(file, "OBJECTS");
    replace(file, {objects.data() + objects.size(), 0},
            {{0, "DICTIONARY"},
             {5, "400"},
             {330, rootHandle},
             {3, "Other"},
             {350, "401"},
             {0, "MLINESTYLE"},
             {5, "401"},
             {330, "400"},
             {2, "Other"}});
    NewHandles handles{0x402};

    completeDrawing(file, handles);

    for (const std::string_view variable : {"$DIMSTYLE", "$TEXTSTYLE", "$DIMTXSTY"}) {
        const auto* name = headerValue(file, variable);
        ASSERT_NE(name, nullptr) << variable;
        EXPECT_EQ(name->value, "Custom") << variable;
    }
    const auto* mline = headerValue(file, "$CMLSTYLE");
    ASSERT_NE(mline, nullptr);
    EXPECT_EQ(mline->value, "Other");
    expectValidReferences(file);
}

TEST(DwgNewObjects, AFileWithoutInsertionUnitsStaysUnitless) {
    auto file = emptyDrawing();
    if (const auto* units = headerValue(file, "$INSUNITS")) {
        replace(file, {units - 1, 2}, {});
    }
    const auto input = readDxf(writeGroups(file.groups, TextEncoding::Utf8));
    ASSERT_TRUE(input.ok()) << input.error().message;
    ASSERT_EQ(input.value().document.units(), 0);
    const auto saved = writeDxf(input.value().document, DxfVersion::R2018);
    ASSERT_TRUE(saved.ok()) << saved.error().message;
    auto parsed = readGroups(saved.value());
    ASSERT_TRUE(parsed.ok()) << parsed.error().message;
    file = std::move(parsed).value();
    ASSERT_EQ(headerValue(file, "$INSUNITS"), nullptr);
    NewHandles handles{*ownedHandles(file).rbegin() + 1};

    completeDrawing(file, handles);

    const auto* units = headerValue(file, "$INSUNITS");
    ASSERT_NE(units, nullptr);
    EXPECT_EQ(*units, (core::RawGroup{70, "0"}));
    const auto completed = readDxf(writeGroups(file.groups, TextEncoding::Utf8));
    ASSERT_TRUE(completed.ok()) << completed.error().message;
    EXPECT_EQ(completed.value().document.units(), input.value().document.units());
}

TEST(DwgNewObjects, CreatesMissingHeaderAndClassesSections) {
    auto file = emptyDrawing();
    for (const std::string_view name : {"HEADER", "CLASSES"}) {
        const auto groups = section(file, name);
        ASSERT_NE(groups.data(), nullptr);
        replace(file, {groups.data() - 2, groups.size() + 3}, {});
    }
    file.version.clear();
    file.codePage.clear();
    NewHandles handles{*ownedHandles(file).rbegin() + 1};

    completeDrawing(file, handles);

    EXPECT_EQ(file.version, "AC1032");
    EXPECT_EQ(file.codePage, "ANSI_1252");
    const auto classes = records(section(file, "CLASSES"));
    EXPECT_TRUE(std::ranges::any_of(classes, [](Groups record) {
        return value(record, 1) == "VISUALSTYLE" && value(record, 91) == "24";
    }));
    const auto reread = readDxf(writeGroups(file.groups, TextEncoding::Utf8));
    ASSERT_TRUE(reread.ok()) << reread.error().message;
    EXPECT_TRUE(reread.value().report.warnings.empty());
}

TEST(DwgNewObjects, PreservesTheExistingNormalHandleAndAddsMissingRequiredEntries) {
    auto file = emptyDrawing();
    const auto objects = section(file, "OBJECTS");
    replace(file, objects,
            {{0, "DICTIONARY"},
             {5, "400"},
             {330, "0"},
             {100, "AcDbDictionary"},
             {281, "1"},
             {3, "ACAD_PLOTSTYLENAME"},
             {350, "401"},
             {3, "ACAD_MATERIAL"},
             {350, "403"},
             {0, "ACDBDICTIONARYWDFLT"},
             {5, "401"},
             {330, "400"},
             {100, "AcDbDictionary"},
             {281, "1"},
             {3, "Normal"},
             {350, "402"},
             {100, "AcDbDictionaryWithDefault"},
             {340, "402"},
             {0, "ACDBPLACEHOLDER"},
             {5, "402"},
             {330, "401"},
             {0, "DICTIONARY"},
             {5, "403"},
             {330, "400"},
             {100, "AcDbDictionary"},
             {281, "1"},
             {3, "ByLayer"},
             {350, "404"},
             {0, "MATERIAL"},
             {5, "404"},
             {330, "403"},
             {1, "ByLayer"}});
    // This fixture has no layout objects, so the block records have no
    // associated layout yet.
    for (const auto block : records(section(file, "TABLES"))) {
        if (block.front().value == "BLOCK_RECORD") {
            const auto layout = std::ranges::find(block, 340, &core::RawGroup::code);
            if (layout != block.end()) {
                file.groups[static_cast<std::size_t>(&*layout - file.groups.data())].value = "0";
            }
        }
    }
    const auto layer = recordOfType(section(file, "TABLES"), "LAYER");
    replace(file, {layer.data() + layer.size(), 0}, {{390, "0"}});
    NewHandles handles{0x405};

    completeDrawing(file, handles);

    const auto completedLayer = recordOfType(section(file, "TABLES"), "LAYER");
    EXPECT_EQ(value(completedLayer, 390), "402");
    EXPECT_EQ(entry(dictionary(file, "ACAD_MATERIAL"), "ByLayer"), "404");
    EXPECT_EQ(value(completedLayer, 347), entry(dictionary(file, "ACAD_MATERIAL"), "Global"));
    EXPECT_FALSE(value(completedLayer, 347).empty());
    EXPECT_FALSE(entry(dictionary(file, "ACAD_MATERIAL"), "ByBlock").empty());
    EXPECT_FALSE(entry(dictionary(file, "ACAD_LAYOUT"), "Layout1").empty());
    EXPECT_FALSE(entry(dictionary(file, "ACAD_LAYOUT"), "Model").empty());
    EXPECT_TRUE(entry(dictionary(file, "ACAD_LAYOUT"), "Layout2").empty());
    expectValidReferences(file);
}

TEST(DwgNewObjects, KeepsPartialDictionariesAndResolvesHeaderRolesInFileOrder) {
    auto file = emptyDrawing();
    const auto objects = section(file, "OBJECTS");
    const auto root = records(objects).front();
    replace(file, {root.data() + root.size(), 0},
            {{3, "ACAD_SCALELIST"}, {350, "400"}, {3, "ACAD_VISUALSTYLE"}, {350, "402"}});
    const auto objectSection = section(file, "OBJECTS");
    const auto* firstObject = objectSection.data() + objectSection.size();
    replace(file, {firstObject, 0},
            {{0, "DICTIONARY"},
             {5, "400"},
             {330, "0"},
             {100, "AcDbDictionary"},
             {281, "1"},
             {3, "Only"},
             {360, "401"},
             {0, "SCALE"},
             {5, "401"},
             {330, "400"},
             {300, "Only"},
             {0, "DICTIONARY"},
             {5, "402"},
             {330, "0"},
             {100, "AcDbDictionary"},
             {281, "1"},
             {3, "2dWireframe"},
             {350, "403"},
             {3, "Realistic"},
             {350, "404"},
             {0, "VISUALSTYLE"},
             {5, "403"},
             {330, "402"},
             {2, "2dWireframe"},
             {0, "VISUALSTYLE"},
             {5, "404"},
             {330, "402"},
             {2, "Realistic"}});
    const auto oldScale = dictionary(file, "ACAD_SCALELIST");
    const core::RawGroups savedScale{oldScale.begin(), oldScale.end()};
    const auto oldStyles = dictionary(file, "ACAD_VISUALSTYLE");
    const core::RawGroups savedStyles{oldStyles.begin(), oldStyles.end()};
    NewHandles handles{0x405};

    completeDrawing(file, handles);

    EXPECT_TRUE(std::ranges::equal(savedScale, dictionary(file, "ACAD_SCALELIST")));
    EXPECT_TRUE(std::ranges::equal(savedStyles, dictionary(file, "ACAD_VISUALSTYLE")));
    const auto* objectStyle = headerValue(file, "$INTERFEREOBJVS");
    const auto* viewportStyle = headerValue(file, "$INTERFEREVPVS");
    ASSERT_NE(objectStyle, nullptr);
    ASSERT_NE(viewportStyle, nullptr);
    EXPECT_EQ(*objectStyle, (core::RawGroup{345, "404"}));
    EXPECT_EQ(*viewportStyle, (core::RawGroup{346, "403"}));
    expectValidReferences(file);

    // Re-completion preserves supplied values even when the named role exists.
    replace(file, {objectStyle, 1}, {{345, "403"}});
    const auto before = file.groups;
    completeDrawing(file, handles);
    EXPECT_EQ(file.groups, before);
}

TEST(DwgNewObjects, LeavesCompleteFixturesUnchangedExceptForTheSeed) {
    for (const auto name : {kEmptyFixture, kQuoteFixture}) {
        SCOPED_TRACE(name);
        auto parsed = readGroups(readFixture(name));
        ASSERT_TRUE(parsed.ok()) << parsed.error().message;
        auto& file = parsed.value();
        const auto* seed = headerValue(file, "$HANDSEED");
        ASSERT_NE(seed, nullptr);
        auto expected = file;
        const auto parsedSeed = parseHandle(seed->value);
        ASSERT_TRUE(parsedSeed.has_value());
        const auto first = std::max(*ownedHandles(file).rbegin(), parsedSeed.value_or(0));
        NewHandles handles{first + 1};
        const auto offset = static_cast<std::size_t>(seed - file.groups.data());
        expected.groups[offset].value = handleText(handles.next());

        completeDrawing(file, handles);

        EXPECT_EQ(handles.next(), first + 1);
        EXPECT_EQ(file.groups, expected.groups);
        EXPECT_EQ(file.lines, expected.lines);
    }
}

TEST(DwgNewObjects, DefaultDataHasNoProductIdentifiersOrDocumentIdentity) {
    std::string data;
    for (const auto chunk : newDrawingDefaults()) {
        EXPECT_LT(chunk.size(), 16384U);
        data += chunk;
    }
    for (const std::string_view excluded :
         {"Autodesk", "AutoCAD", "ACAD_CIP", "$LASTSAVEDBY", "$FINGERPRINTGUID", "$VERSIONGUID"}) {
        EXPECT_EQ(data.find(excluded), std::string::npos) << excluded;
    }
}

}  // namespace
}  // namespace tg::io::dwg
