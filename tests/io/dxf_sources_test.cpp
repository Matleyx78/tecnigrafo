// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The texts of a DXF whose code page has no table in io (ANSI_932, ANSI_1253):
// the bytes of the file where nothing has changed, `\U+XXXX` elsewhere
// (docs/tappe/fuori-tappa/F15-salvare-nella-versione-letta.md).

#include "dxf_sources.hpp"

#include "tg/io/block_import.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"
#include "zip.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io {
namespace {

/// A group with the bytes of its value in the file.
using Line = std::pair<int, std::string>;
using Lines = std::vector<Line>;

// Texts of ANSI_932, two bytes for each character. Read as ANSI_1252 they are
// "Ž²", "”j" and "•\": the second byte of the last one is a backslash, which a
// name cannot have (core::isValidTableName).
const std::string kAxis = "\x8E\xB2";
const std::string kDash = "\x94\x6A";
const std::string kTable = "\x95\\";

std::string textOf(const Lines& lines) {
    std::string out;
    for (const auto& [code, value] : lines) {
        out += std::to_string(code) + "\n" + value + "\n";
    }
    return out;
}

/// A DXF 2000 in `codePage` with the layer `layer`, current, the text style
/// "文" of ANSI_932 and the block `block`, with one TEXT in it.
std::string drawing(const std::string& codePage, const std::string& layer, const std::string& block,
                    const Lines& entities) {
    Lines lines{{0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1015"}};
    const auto add = [&lines](const Lines& more) {
        lines.insert(lines.end(), more.begin(), more.end());
    };
    add({{9, "$DWGCODEPAGE"}, {3, codePage}, {9, "$CLAYER"}, {8, layer}});
    add({{0, "ENDSEC"}, {0, "SECTION"}, {2, "TABLES"}});
    add({{0, "TABLE"}, {2, "LTYPE"}, {5, "5"}, {100, "AcDbSymbolTable"}, {70, "1"}});
    add({{0, "LTYPE"}, {5, "15"}, {100, "AcDbSymbolTableRecord"}});
    add({{100, "AcDbLinetypeTableRecord"}, {2, kDash}, {70, "0"}, {3, kAxis + " - -"}});
    add({{72, "65"}, {73, "2"}, {40, "15.0"}, {49, "12.0"}, {74, "0"}, {49, "-3.0"}, {74, "0"}});
    add({{0, "ENDTAB"}});
    add({{0, "TABLE"}, {2, "LAYER"}, {5, "2"}, {100, "AcDbSymbolTable"}, {70, "2"}});
    for (const auto& [handle, name] :
         {std::pair<std::string, std::string>{"10", "0"}, {"11", layer}}) {
        add({{0, "LAYER"}, {5, handle}, {100, "AcDbSymbolTableRecord"}});
        add({{100, "AcDbLayerTableRecord"}, {2, name}, {70, "0"}, {62, "7"}, {6, kDash}});
        add({{390, "0"}});
    }
    add({{0, "ENDTAB"}});
    add({{0, "TABLE"}, {2, "STYLE"}, {5, "3"}, {100, "AcDbSymbolTable"}, {70, "1"}});
    add({{0, "STYLE"}, {5, "12"}, {100, "AcDbSymbolTableRecord"}});
    add({{100, "AcDbTextStyleTableRecord"}, {2, "\x95\xB6"}, {70, "0"}, {40, "0.0"}});
    add({{41, "1.0"}, {50, "0.0"}, {71, "0"}, {42, "2.5"}, {3, kAxis + ".shx"}, {4, ""}});
    add({{0, "ENDTAB"}});
    add({{0, "TABLE"}, {2, "BLOCK_RECORD"}, {5, "4"}, {100, "AcDbSymbolTable"}, {70, "2"}});
    for (const auto& [handle, name] :
         {std::pair<std::string, std::string>{"1F", "*Model_Space"}, {"20", block}}) {
        add({{0, "BLOCK_RECORD"}, {5, handle}, {330, "4"}, {100, "AcDbSymbolTableRecord"}});
        add({{100, "AcDbBlockTableRecord"}, {2, name}});
    }
    add({{0, "ENDTAB"}, {0, "ENDSEC"}, {0, "SECTION"}, {2, "BLOCKS"}});
    add({{0, "BLOCK"}, {5, "21"}, {330, "20"}, {100, "AcDbEntity"}, {8, layer}});
    add({{100, "AcDbBlockBegin"}, {2, block}, {70, "2"}, {10, "0.0"}, {20, "0.0"}, {30, "0.0"}});
    add({{3, block}, {1, ""}, {4, kTable + " description"}});
    add({{0, "TEXT"}, {5, "22"}, {330, "20"}, {100, "AcDbEntity"}, {8, layer}});
    add({{100, "AcDbText"}, {10, "0.0"}, {20, "0.0"}, {30, "0.0"}, {40, "1.0"}});
    add({{1, kTable + "U+0041"}, {100, "AcDbText"}});
    add({{0, "ENDBLK"}, {5, "23"}, {330, "20"}, {100, "AcDbEntity"}, {8, layer}});
    add({{100, "AcDbBlockEnd"}, {0, "ENDSEC"}, {0, "SECTION"}, {2, "ENTITIES"}});
    add(entities);
    add({{0, "ENDSEC"}, {0, "EOF"}});
    return textOf(lines);
}

Lines text(const std::string& handle, const std::string& layer, const std::string& value) {
    return {{0, "TEXT"},       {5, handle},     {330, "1F"},      {100, "AcDbEntity"}, {8, layer},
            {100, "AcDbText"}, {10, "0.0"},     {20, "0.0"},      {30, "0.0"},         {40, "1.0"},
            {1, value},        {7, "\x95\xB6"}, {100, "AcDbText"}};
}

Lines mtext(const std::string& handle, const std::vector<std::string>& chunks) {
    Lines lines{{0, "MTEXT"},       {5, handle}, {330, "1F"}, {100, "AcDbEntity"}, {8, "0"},
                {100, "AcDbMText"}, {10, "0.0"}, {20, "0.0"}, {30, "0.0"},         {40, "1.0"},
                {41, "0.0"},        {71, "1"},   {72, "1"}};
    for (std::size_t i = 0; i < chunks.size(); ++i) {
        lines.emplace_back(i + 1 < chunks.size() ? 3 : 1, chunks[i]);
    }
    return lines;
}

/// An INSERT of `block` with the attribute `value`.
Lines insert(const std::string& layer, const std::string& block, const std::string& value) {
    return {{0, "INSERT"},
            {5, "40"},
            {330, "1F"},
            {100, "AcDbEntity"},
            {8, layer},
            {100, "AcDbBlockReference"},
            {66, "1"},
            {2, block},
            {10, "1.0"},
            {20, "2.0"},
            {30, "0.0"},
            {0, "ATTRIB"},
            {5, "41"},
            {330, "40"},
            {100, "AcDbEntity"},
            {8, layer},
            {100, "AcDbText"},
            {10, "0.0"},
            {20, "0.0"},
            {30, "0.0"},
            {40, "1.0"},
            {1, value},
            {100, "AcDbAttribute"},
            {2, kAxis},
            {70, "0"},
            {0, "SEQEND"},
            {5, "42"},
            {330, "40"},
            {100, "AcDbEntity"},
            {8, layer}};
}

Lines joined(std::initializer_list<Lines> parts) {
    Lines out;
    for (const auto& part : parts) {
        out.insert(out.end(), part.begin(), part.end());
    }
    return out;
}

core::Document read(const std::string& bytes) {
    auto result = readDxf(bytes);
    if (!result.ok()) {
        ADD_FAILURE() << result.error().message;
        return {};
    }
    EXPECT_TRUE(result.value().report.unhandled.empty());
    return std::move(result.value().document);
}

/// The DXF of `document`, which its .cadx holds too.
std::string written(const core::Document& document) {
    const auto dxf = writeDxf(document, DxfVersion::R2000);
    const auto archive = writeCadx(document);
    if (!dxf.ok() || !archive.ok()) {
        ADD_FAILURE() << (dxf.ok() ? archive.error() : dxf.error()).message;
        return {};
    }
    const auto parts = detail::readZip(archive.value());
    EXPECT_TRUE(parts.ok() && parts.value().back().bytes == dxf.value());
    return dxf.value();
}

/// The bytes of the values of `bytes` that are not ASCII or have a backslash,
/// with their codes, sorted.
Lines specialTexts(const std::string& bytes) {
    Lines found;
    std::size_t at = 0;
    const auto line = [&] {
        const std::size_t end = bytes.find('\n', at);
        std::string value = bytes.substr(at, end - at);
        at = end == std::string::npos ? bytes.size() : end + 1;
        if (value.ends_with('\r')) {
            value.pop_back();
        }
        return value;
    };
    while (at < bytes.size()) {
        const int code = std::stoi(line());
        std::string value = line();
        if (std::ranges::any_of(
                value, [](char c) { return c == '\\' || static_cast<unsigned char>(c) >= 0x80; })) {
            found.emplace_back(code, std::move(value));
        }
    }
    std::ranges::sort(found);
    return found;
}

/// The bytes of the groups `code` of the entity `handle` written in `bytes`.
std::vector<std::string> valuesOf(const std::string& bytes, std::string_view handle, int code) {
    std::vector<std::string> values;
    const auto file = readGroups(bytes);
    EXPECT_TRUE(file.ok());
    std::string current;
    for (const auto& group : file.value().groups) {
        if (group.code == 0) {
            current.clear();
        } else if (group.code == 5) {
            current = group.value;
        } else if (group.code == code && current == handle) {
            values.push_back(group.source != nullptr ? *group.source : group.value);
        }
    }
    return values;
}

using Values = std::vector<std::string>;

const core::EntityRecord& entity(const core::Document& document, std::uint64_t id) {
    const auto* found = document.find(core::EntityId{id});
    EXPECT_NE(found, nullptr);
    static const core::EntityRecord kNone{};
    return found != nullptr ? *found : kNone;
}

std::string valueOf(const core::Document& document, std::uint64_t id) {
    const auto* found = std::get_if<core::Text>(&entity(document, id).entity);
    return found != nullptr ? found->value : std::string{};
}

/// The drawing with every kind of text the model holds.
std::string wholeDrawing() {
    return drawing("ANSI_932", kAxis, kDash,
                   joined({text("30", kAxis, kTable + "U+0041"), text("31", "0", "caf\\U+00E9"),
                           mtext("32", {std::string(249, 'a') + "\x95", "\\ fine"}),
                           insert(kAxis, kDash, kTable + " caf\\U+00E9")}));
}

TEST(DxfSources, TheModelReadsEveryEscapeAsItsCharacter) {
    const core::Document document = read(wholeDrawing());
    EXPECT_EQ(valueOf(document, 0x31), "café");
    // The backslash is half of a character, but ANSI_1252 cannot tell.
    EXPECT_EQ(valueOf(document, 0x30), "•A");
    EXPECT_NE(document.findLayer("Ž²"), nullptr);
}

TEST(DxfSources, AnUnchangedDrawingKeepsItsBytes) {
    const std::string source = wholeDrawing();
    const std::string dxf = written(read(source));
    EXPECT_EQ(specialTexts(dxf), specialTexts(source));
    EXPECT_EQ(valuesOf(dxf, "30", 1), Values{kTable + "U+0041"});
    EXPECT_EQ(valuesOf(dxf, "32", 3), Values{std::string(249, 'a') + "\x95"});
    // And once more, from what was written.
    EXPECT_EQ(written(read(dxf)), dxf);
}

TEST(DxfSources, AnEntityChangedElsewhereKeepsItsTexts) {
    core::Document document = read(wholeDrawing());
    for (const std::uint64_t id : {0x30U, 0x32U, 0x40U}) {
        core::Entity moved = entity(document, id).entity;
        if (auto* line = std::get_if<core::Text>(&moved)) {
            line->height = 7.0;
        } else if (auto* paragraph = std::get_if<core::MText>(&moved)) {
            paragraph->height = 7.0;
        } else {
            std::get<core::Insert>(moved).insertion = {5.0, 5.0};
        }
        document.replaceEntity(core::EntityId{id}, std::move(moved));
    }
    EXPECT_EQ(specialTexts(written(document)), specialTexts(wholeDrawing()));
}

TEST(DxfSources, ACopyKeepsTheBytesAndANewTextHasEscapes) {
    core::Document document = read(drawing("ANSI_1253", kAxis, "B", text("30", "0", "caf\xE9")));
    EXPECT_EQ(valueOf(document, 0x30), "café");
    core::EntityRecord copy = entity(document, 0x30);
    copy.id = core::EntityId{document.nextId()};
    document.insert(copy);
    core::Text typed;
    typed.value = "café";
    const core::EntityId added = document.add(typed);

    // The same text on the screen, but the file said "cafι".
    const std::string dxf = written(document);
    EXPECT_EQ(valuesOf(dxf, "30", 1), Values{"caf\xE9"});
    EXPECT_EQ(valuesOf(dxf, std::to_string(copy.id.value), 1).size(), 0U);
    const auto file = readGroups(dxf);
    ASSERT_TRUE(file.ok());
    Values texts;
    for (const auto& group : file.value().groups) {
        if (group.code == 1 && group.value == "café") {
            texts.push_back(group.source != nullptr ? *group.source : group.value);
        }
    }
    EXPECT_EQ(texts, (Values{"caf\xE9", "caf\xE9", "caf\\U+00E9"}));
    EXPECT_EQ(valueOf(read(dxf), added.value), "café");
}

TEST(DxfSources, AChangedTextHasNoByteOfTheFile) {
    core::Document document = read(wholeDrawing());
    core::Entity line = entity(document, 0x30).entity;
    std::get<core::Text>(line).value += "é";
    document.replaceEntity(core::EntityId{0x30}, line);
    core::Entity paragraph = entity(document, 0x32).entity;
    // The first group of 250 characters stays the same: it ends in the middle
    // of a character, so it cannot keep its bytes.
    std::get<core::MText>(paragraph).value += "!";
    document.replaceEntity(core::EntityId{0x32}, paragraph);

    const std::string dxf = written(document);
    EXPECT_EQ(valuesOf(dxf, "30", 1), Values{"\\U+2022A\\U+00E9"});
    EXPECT_EQ(valuesOf(dxf, "32", 3), Values{std::string(249, 'a') + "\\U+2022"});
    EXPECT_EQ(valuesOf(dxf, "32", 1), Values{"\\ fine!"});
    EXPECT_EQ(valueOf(read(dxf), 0x30), "•Aé");
}

TEST(DxfSources, WhatIsPutOnALayerNamesItWithItsBytes) {
    core::Document document = read(wholeDrawing());
    core::EntityProperties properties = entity(document, 0x31).properties;
    properties.layer = document.findLayer("Ž²")->id;
    document.setProperties(core::EntityId{0x31}, properties);
    EXPECT_EQ(valuesOf(written(document), "31", 8), Values{kAxis});

    // With a new name the record and the references change together.
    core::Layer renamed = *document.findLayer("Ž²");
    renamed.name = "è";
    document.replaceLayer(renamed);
    const std::string dxf = written(document);
    EXPECT_EQ(valuesOf(dxf, "11", 2), Values{"\\U+00E8"});
    EXPECT_EQ(valuesOf(dxf, "31", 8), Values{"\\U+00E8"});
    EXPECT_EQ(valuesOf(dxf, "30", 8), Values{"\\U+00E8"});
    EXPECT_NE(dxf.find("$CLAYER\r\n  8\r\n\\U+00E8\r\n"), std::string::npos);
}

/// One file in memory.
class OneFile final : public FileAccess {
public:
    explicit OneFile(std::string bytes) : m_bytes(std::move(bytes)) {}

    [[nodiscard]] Result<std::string> read(std::string_view /*name*/) override { return m_bytes; }

    [[nodiscard]] std::optional<Error> write(std::string_view /*name*/,
                                             std::string_view /*bytes*/) override {
        return std::nullopt;
    }

    [[nodiscard]] bool exists(std::string_view /*name*/) const override { return true; }

private:
    std::string m_bytes;
};

/// `target` with the drawing `bytes` as the block "symbol".
std::string withBlock(core::Document target, const std::string& bytes) {
    OneFile files{bytes};
    auto import = importBlock(std::filesystem::path{"symbol.dxf"}, target, files);
    if (!import.ok()) {
        ADD_FAILURE() << import.error().message;
        return {};
    }
    BlockImport& block = import.value();
    for (const auto& linetype : block.linetypes) {
        target.addLinetype(linetype);
    }
    for (const auto& layer : block.layers) {
        target.addLayer(layer);
    }
    target.replaceBlock("symbol", std::move(block.definition));
    return written(target);
}

TEST(DxfSources, AnImportedBlockKeepsItsBytesOnlyInItsCodePage) {
    // "é" is the layer E9 of the drawing, and the layer \U+00E9 of the file.
    const std::string file =
        drawing("ansi_932", "\\U+00E9", "B", text("30", "\\U+00E9", kAxis + " \\U+00E9"));
    const auto count = [](const std::string& dxf, const Line& line) {
        return std::ranges::count(specialTexts(dxf), line);
    };
    const std::string same =
        withBlock(read(drawing("ANSI_932", "\xE9", "B", text("30", "0", "x"))), file);
    EXPECT_EQ(count(same, {1, kAxis + " \\U+00E9"}), 1);
    EXPECT_EQ(count(same, {8, "\\U+00E9"}), 0);

    const std::string other =
        withBlock(read(drawing("ANSI_1253", "0A", "B", text("30", "0", "x"))), file);
    EXPECT_EQ(count(other, {1, kAxis + " \\U+00E9"}), 0);
    EXPECT_EQ(count(other, {1, "\\U+017D\\U+00B2 \\U+00E9"}), 1);
    EXPECT_EQ(count(other, {2, "\\U+00E9"}), 1);
    EXPECT_EQ(count(other, {8, "\\U+00E9"}), 1);
}

TEST(DxfSources, OnlyAnUnsupportedCodePageHasSources) {
    for (const std::string codePage : {"ANSI_1252", "ANSI_1250", "ANSI_1251"}) {
        const auto file = readGroups(drawing(codePage, "L", "B", text("30", "0", "\xE9\\U+00E9")));
        ASSERT_TRUE(file.ok());
        EXPECT_TRUE(sourcesOf(file.value().groups).empty());
    }
}

}  // namespace
}  // namespace tg::io
