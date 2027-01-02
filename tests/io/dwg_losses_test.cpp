// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_blocks.hpp"
#include "dwg/dwg_common.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_tables.hpp"
#include "dwg_build.hpp"
#include "tg/core/block_table.hpp"
#include "tg/core/document.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Save-loss reporting (PT7).
namespace tg::io::dwg {

namespace {

using Counts = std::map<std::string, int>;

constexpr std::array kFormats{SaveFormat::Cadx, SaveFormat::Dxf, SaveFormat::Dwg2010,
                              SaveFormat::Dwg2013, SaveFormat::Dwg2018};

SaveLosses lossesOf(const core::Document& document, SaveFormat format = SaveFormat::Dxf) {
    const auto result = io::saveLosses(document, format);
    EXPECT_TRUE(result.ok());
    return result.ok() ? result.value() : SaveLosses{};
}

// ---------------------------------------------------------------------------
// A DWG 2018 with raw entities, in the model space and in the block PIN

constexpr std::uint64_t kModel = 0x70;
constexpr std::uint64_t kPin = 0x40;
constexpr std::uint16_t kTableType = 500;

CommonEntity entity(std::uint64_t handle, std::uint64_t owner) {
    CommonEntity common;
    common.object.handle = {0, handle};
    common.mode = owner == kModel ? CommonEntity::kModelSpace : CommonEntity::kOwned;
    if (common.mode == CommonEntity::kOwned) {
        common.object.owner = {4, owner};
    }
    common.layer = {5, 0x10};
    return common;
}

CommonTableRecord record(std::uint64_t handle, std::uint64_t owner, std::string name) {
    CommonTableRecord common;
    common.object.handle = {0, handle};
    common.object.owner = {4, owner};
    common.name = std::move(name);
    common.xref = {5, 0};
    return common;
}

class RawDrawingBuild {
public:
    RawDrawingBuild() {
        DwgClass table;
        table.number = kTableType;
        table.dxfName = "ACAD_TABLE";
        table.cppName = "AcDbTable";
        table.isEntity = true;
        m_file.classes.push_back(table);
        TableControl<FixedType::BlockControl> blocks;
        blocks.common.handle = {0, 0x1};
        blocks.common.owner = {4, 0};
        blocks.recordCount = 1;
        blocks.records = {{2, kPin}};
        blocks.fixedRecords = {Handle{3, kModel}, Handle{3, 0}};
        add(0x1, FixedType::BlockControl, blocks);
        LtypeRecord linetype;
        linetype.common = record(0x5D, 0x5, "Continuous");
        add(0x5D, FixedType::Ltype, linetype);
        LayerRecord layer;
        layer.common = record(0x10, 0x2, "0");
        layer.linetype = {5, 0x5D};
        add(0x10, FixedType::Layer, layer);
    }

    /// An entity of a type that is not decoded, with its common data only.
    void addRaw(std::uint64_t handle, std::uint64_t owner, std::uint16_t type) {
        m_file.objects.push_back(testing::objectOf(handle, type, entity(handle, owner)));
        (owner == kModel ? m_model : m_pin).push_back({3, handle});
    }

    /// An INSERT of the model space that stays raw for its second ATTRIB.
    void addRawInsert() {
        add(0xDF, FixedType::Insert, entity(0xDF, kModel));
        add(0xE1, FixedType::Attrib, entity(0xE1, 0xDF));
        add(0xE3, FixedType::Seqend, entity(0xE3, 0xDF));
        m_model.push_back({3, 0xDF});
    }

    [[nodiscard]] core::Document read() {
        addBlock(kModel, "*Model_Space", m_model);
        addBlock(kPin, "PIN", m_pin);
        auto result = readDwg(m_file.build());
        EXPECT_TRUE(result.ok());
        return result.ok() ? std::move(result).value().document : core::Document{};
    }

private:
    template <class T>
    void add(std::uint64_t handle, FixedType type, T object) {
        m_file.objects.push_back(
            testing::objectOf(handle, static_cast<std::uint16_t>(type), std::move(object)));
    }

    void addBlock(std::uint64_t handle, const std::string& name,
                  const std::vector<Handle>& entities) {
        BlockRecord block;
        block.common = record(handle, 0x1, name);
        block.entityCount = static_cast<std::int32_t>(entities.size());
        block.entities = entities;
        add(handle, FixedType::BlockHeader, block);
        add(handle + 1, FixedType::Block, BlockBegin{entity(handle + 1, handle), name});
        add(handle + 2, FixedType::Endblk, BlockEnd{entity(handle + 2, handle)});
    }

    testing::DwgBuild m_file;
    std::vector<Handle> m_model;
    std::vector<Handle> m_pin;
};

constexpr auto kSolid = static_cast<std::uint16_t>(FixedType::Solid3d);

TEST(DwgLosses, ADrawingNotReadFromADwgLosesNothing) {
    for (const SaveFormat format : kFormats) {
        EXPECT_TRUE(lossesOf(core::Document{}, format).empty());
        EXPECT_TRUE(lossesOf(core::Document::newDrawing(), format).empty());
    }
}

TEST(DwgLosses, NothingRawNothingLost) {
    RawDrawingBuild build;
    const core::Document document = build.read();
    ASSERT_TRUE(document.raw().dwg.has_value());
    for (const SaveFormat format : kFormats) {
        EXPECT_TRUE(lossesOf(document, format).empty());
    }
}

TEST(DwgLosses, OneRawObject) {
    RawDrawingBuild build;
    build.addRaw(0x80, kModel, kSolid);
    const core::Document document = build.read();
    EXPECT_EQ(lossesOf(document).omitted, (Counts{{"3DSOLID", 1}}));
    EXPECT_TRUE(lossesOf(document).basicTableStyles.empty());
}

TEST(DwgLosses, RawObjectsAreCountedByTypeExceptInTheVersionRead) {
    RawDrawingBuild build;
    build.addRaw(0x80, kModel, kSolid);
    build.addRaw(0x81, kModel, kTableType);
    build.addRaw(0x82, kModel, kTableType);
    build.addRaw(0x83, kPin, kSolid);
    const core::Document document = build.read();
    const Counts all{{"3DSOLID", 2}, {"ACAD_TABLE", 2}};
    EXPECT_EQ(lossesOf(document, SaveFormat::Dxf).omitted, all);
    EXPECT_EQ(lossesOf(document, SaveFormat::Cadx).omitted, all);
    EXPECT_EQ(lossesOf(document, SaveFormat::Dwg2010).omitted, all);
    EXPECT_EQ(lossesOf(document, SaveFormat::Dwg2013).omitted, all);
    EXPECT_TRUE(lossesOf(document, SaveFormat::Dwg2018).empty());
}

TEST(DwgLosses, AnErasedRawEntityIsNotCounted) {
    RawDrawingBuild build;
    build.addRaw(0x80, kModel, kSolid);
    build.addRaw(0x81, kModel, kTableType);
    build.addRaw(0x83, kPin, kTableType);
    core::Document document = build.read();
    ASSERT_TRUE(document.removeRaw(core::EntityId{0x81}).has_value());
    // The one of the block stays: nothing was erased there.
    EXPECT_EQ(lossesOf(document).omitted, (Counts{{"3DSOLID", 1}, {"ACAD_TABLE", 1}}));
    ASSERT_TRUE(document.removeRaw(core::EntityId{0x80}).has_value());
    EXPECT_EQ(lossesOf(document, SaveFormat::Dwg2013).omitted, (Counts{{"ACAD_TABLE", 1}}));
}

TEST(DwgLosses, TheAttributesOfAnErasedRawInsertGoWithIt) {
    RawDrawingBuild build;
    build.addRawInsert();
    core::Document document = build.read();
    EXPECT_EQ(lossesOf(document).omitted, (Counts{{"ATTRIB", 1}, {"INSERT", 1}, {"SEQEND", 1}}));
    ASSERT_TRUE(document.removeRaw(core::EntityId{0xDF}).has_value());
    EXPECT_TRUE(lossesOf(document).empty());
}

TEST(DwgLosses, TheRawEntitiesOfARedefinedBlockAreNotCounted) {
    RawDrawingBuild build;
    build.addRaw(0x80, kModel, kSolid);
    build.addRaw(0x83, kPin, kTableType);
    core::Document document = build.read();
    const core::BlockDefinition* pin = document.blocks().find("PIN");
    ASSERT_NE(pin, nullptr);
    ASSERT_EQ(pin->rawDwgLayers.size(), 1U);
    core::BlockDefinition redefined = *pin;
    redefined.rawDwgLayers.clear();  // as edit::defineBlock()
    document.replaceBlock("PIN", std::move(redefined));
    EXPECT_EQ(lossesOf(document).omitted, (Counts{{"3DSOLID", 1}}));
}

// ---------------------------------------------------------------------------
// The dictionaries of the drawing saved

std::optional<std::string> sourceBytes(std::string_view name) {
    const std::filesystem::path path =
        std::filesystem::path{TG_DWG_WRITE_TEST_SOURCES} / std::string{name};
    const std::ifstream input{path, std::ios::binary};
    if (!input.is_open()) {
        return std::nullopt;
    }
    std::ostringstream bytes;
    bytes << input.rdbuf();
    return std::move(bytes).str();
}

/// The type, the handle and the groups of every object with a handle.
struct WrittenObject {
    std::string type;
    std::string handle;
    core::RawGroups groups;
};

std::vector<WrittenObject> writtenObjects(const core::Document& document) {
    std::vector<WrittenObject> objects;
    const auto bytes = writeDxf(document, DxfVersion::R2018);
    EXPECT_TRUE(bytes.ok());
    const auto file = bytes.ok() ? readGroups(bytes.value()) : Result<GroupFile>{bytes.error()};
    EXPECT_TRUE(file.ok());
    if (!file.ok()) {
        return objects;
    }
    for (const core::RawGroup& group : file.value().groups) {
        if (group.code == 0) {
            objects.push_back({group.value, {}, {}});
            continue;
        }
        if (objects.empty()) {
            continue;
        }
        WrittenObject& object = objects.back();
        if (object.handle.empty() && group.code == (object.type == "DIMSTYLE" ? 105 : 5)) {
            object.handle = group.value;
        }
        object.groups.push_back(group);
    }
    return objects;
}

/// The entries and the owners of the dictionaries that lead nowhere.
std::vector<std::string> brokenReferences(const std::vector<WrittenObject>& objects) {
    std::set<std::string> handles{"0"};
    for (const WrittenObject& object : objects) {
        handles.insert(object.handle);
    }
    std::vector<std::string> broken;
    for (const WrittenObject& object : objects) {
        if (object.type != "DICTIONARY" && object.type != "ACDBDICTIONARYWDFLT") {
            continue;
        }
        bool wrapped = false;
        for (const core::RawGroup& group : object.groups) {
            if (group.code == 102) {
                wrapped = group.value != "}";
            }
            if (!wrapped && (group.code == 330 || group.code == 350 || group.code == 360) &&
                !handles.contains(group.value)) {
                broken.push_back(object.handle + " " + std::to_string(group.code) + " " +
                                 group.value);
            }
        }
    }
    return broken;
}

TEST(DwgLosses, TheDictionariesSavedNameOnlyWhatTheFileHas) {
    for (const char* name : {"dwg-non-gestiti-2010", "dwg-non-gestiti-2013", "dwg-non-gestiti-2018",
                             "dwg-acis-2010", "dwg-acis-2013", "dwg-acis-2018"}) {
        SCOPED_TRACE(name);
        const auto bytes = sourceBytes(name);
        if (!bytes) {
            GTEST_SKIP() << "DWG test sources are missing";
        }
        const auto read = readDwg(*bytes);
        ASSERT_TRUE(read.ok()) << read.error().message;
        const core::Document& document = read.value().document;
        ASSERT_FALSE(lossesOf(document).empty());
        // The writer alone keeps the groups as read.
        EXPECT_FALSE(brokenReferences(writtenObjects(document)).empty());
        const auto kept = io::withoutOmitted(document);
        ASSERT_TRUE(kept.ok());
        EXPECT_EQ(brokenReferences(writtenObjects(kept.value())), std::vector<std::string>{});
        // The drawing open still has its data, and the copy its entities.
        EXPECT_TRUE(document.raw().dwg.has_value());
        EXPECT_EQ(kept.value().entityCount(), document.entityCount());
    }
}

TEST(DwgLosses, OnlyTheExtensionDictionaryOfAnOmittedObjectGoesWithIt) {
    // Omitted: the table A and the dictionary B, kept only as bits.
    core::RawDrawing raw;
    raw.version = "AC1032";
    raw.dwg.emplace();
    raw.dwg->version = "AC1032";
    raw.dwg->objects = {{core::EntityId{0xA}, kTableType, "ACAD_TABLE", {}, 0, false},
                        {core::EntityId{0xB}, 42, "DICTIONARY", {}, 0, false}};
    const auto object = [](const char* type, const char* handle, const char* owner,
                           const core::RawGroups& rest) {
        core::RawGroups groups{{0, type}, {5, handle}, {330, owner}, {100, "AcDbDictionary"}};
        groups.insert(groups.end(), rest.begin(), rest.end());
        return groups;
    };
    core::RawGroups objects;
    for (const core::RawGroups& groups :
         {object("DICTIONARY", "C", "0", {{3, "GONE"}, {350, "B"}, {3, "KEPT"}, {350, "D"}}),
          object("XRECORD", "12", "11", {}),  // before its owner
          object("DICTIONARY", "D", "B", {{3, "ONE"}, {350, "13"}}),
          object("DICTIONARY", "11", "A", {{3, "DATA"}, {360, "12"}}),
          object("XRECORD", "13", "D", {})}) {
        objects.insert(objects.end(), groups.begin(), groups.end());
    }
    raw.sections = {{"OBJECTS", objects}};
    core::Document document;
    document.setRaw(raw);

    const auto kept = io::withoutOmitted(document);
    ASSERT_TRUE(kept.ok());
    core::RawGroups expected;
    for (const core::RawGroups& groups : {object("DICTIONARY", "C", "0", {{3, "KEPT"}, {350, "D"}}),
                                          object("DICTIONARY", "D", "0", {{3, "ONE"}, {350, "13"}}),
                                          object("XRECORD", "13", "D", {})}) {
        expected.insert(expected.end(), groups.begin(), groups.end());
    }
    EXPECT_EQ(kept.value().raw().sections.front().groups, expected);
    EXPECT_EQ(document.raw(), raw);
}

}  // namespace

}  // namespace tg::io::dwg
