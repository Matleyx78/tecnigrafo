// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_blocks.hpp"
#include "dwg/dwg_common.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_inserts.hpp"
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
#include <initializer_list>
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

    /// A CIRCLE of which nothing can be read: only the list of its block, if
    /// `listed`, tells where it is.
    void addUnreadable(std::uint64_t handle, std::uint64_t owner, bool listed = true) {
        m_file.objects.push_back(unreadable(handle, FixedType::Circle));
        if (listed) {
            (owner == kModel ? m_model : m_pin).push_back({3, handle});
        }
    }

    /// An INSERT of the model space that stays raw because nothing can be read
    /// of its ATTRIB and of its SEQEND: only its list names them.
    void addInsertOfUnreadable() {
        InsertEntity insert;
        insert.common = entity(0xDF, kModel);
        insert.hasAttributes = true;
        insert.block = {5, kPin};
        insert.attributes = {1, {{3, 0xE1}}, {3, 0xE3}};
        add(0xDF, FixedType::Insert, insert);
        m_file.objects.push_back(unreadable(0xE1, FixedType::Attrib));
        m_file.objects.push_back(unreadable(0xE3, FixedType::Seqend));
        m_model.push_back({3, 0xDF});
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
    static testing::ObjectBuild unreadable(std::uint64_t handle, FixedType type) {
        return {handle, static_cast<std::uint16_t>(type), {}, {}, {}};
    }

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

/// Takes the raw entities out of the block PIN, as edit::defineBlock().
void redefinePin(core::Document& document) {
    const core::BlockDefinition* pin = document.blocks().find("PIN");
    ASSERT_NE(pin, nullptr);
    ASSERT_EQ(pin->rawDwgLayers.size(), 1U);
    core::BlockDefinition redefined = *pin;
    redefined.rawDwgLayers.clear();
    document.replaceBlock("PIN", std::move(redefined));
}

TEST(DwgLosses, TheRawEntitiesOfARedefinedBlockAreNotCounted) {
    RawDrawingBuild build;
    build.addRaw(0x80, kModel, kSolid);
    build.addRaw(0x83, kPin, kTableType);
    core::Document document = build.read();
    redefinePin(document);
    EXPECT_EQ(lossesOf(document).omitted, (Counts{{"3DSOLID", 1}}));
}

TEST(DwgLosses, TheListOfABlockTellsThatAnUnreadableEntityIsErased) {
    RawDrawingBuild build;
    build.addUnreadable(0x21, kModel);
    build.addUnreadable(0x22, kPin);
    build.addUnreadable(0x23, kModel, false);
    core::Document document = build.read();
    EXPECT_EQ(lossesOf(document).omitted, (Counts{{"CIRCLE", 3}}));
    ASSERT_TRUE(document.removeRaw(core::EntityId{0x21}).has_value());
    EXPECT_EQ(lossesOf(document).omitted, (Counts{{"CIRCLE", 2}}));
    redefinePin(document);
    // Nothing tells where 23 is: it stays a loss.
    EXPECT_EQ(lossesOf(document).omitted, (Counts{{"CIRCLE", 1}}));
}

TEST(DwgLosses, TheListOfAnInsertTellsThatItsUnreadableMembersGoWithIt) {
    RawDrawingBuild build;
    build.addInsertOfUnreadable();
    core::Document document = build.read();
    EXPECT_EQ(lossesOf(document).omitted, (Counts{{"ATTRIB", 1}, {"INSERT", 1}, {"SEQEND", 1}}));
    ASSERT_TRUE(document.removeRaw(core::EntityId{0xDF}).has_value());
    EXPECT_TRUE(lossesOf(document).empty());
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

/// The entries, the owners and the default objects of the dictionaries that
/// lead nowhere.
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
            if (!wrapped &&
                (group.code == 330 || group.code == 340 || group.code == 350 ||
                 group.code == 360) &&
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

/// A drawing read from a DWG with these objects kept only as bits, or that the
/// drawing has erased, and this OBJECTS section.
core::Document drawingWith(std::vector<core::DwgObject> missing, core::RawGroups objects) {
    core::RawDrawing raw;
    raw.version = "AC1032";
    raw.dwg.emplace();
    raw.dwg->version = "AC1032";
    raw.dwg->objects = std::move(missing);
    raw.sections = {{"OBJECTS", std::move(objects)}};
    core::Document document;
    document.setRaw(std::move(raw));
    return document;
}

core::RawGroups objectsOf(const core::Document& document) {
    const auto kept = io::withoutOmitted(document);
    EXPECT_TRUE(kept.ok());
    return kept.ok() ? kept.value().raw().sections.front().groups : core::RawGroups{};
}

TEST(DwgLosses, AnOmittedDefaultObjectLeavesItsDictionary) {
    // The PLACEHOLDER E is kept only as bits; F is in the file.
    const auto objects = [](const core::RawGroups& entry, const char* defaultObject) {
        core::RawGroups groups{
            {0, "ACDBDICTIONARYWDFLT"}, {5, "C"}, {330, "0"}, {100, "AcDbDictionary"}, {281, "1"}};
        groups.insert(groups.end(), entry.begin(), entry.end());
        const core::RawGroups rest{{3, "Other"},
                                   {350, "F"},
                                   {100, "AcDbDictionaryWithDefault"},
                                   {340, defaultObject},
                                   {0, "ACDBPLACEHOLDER"},
                                   {5, "F"},
                                   {330, "C"}};
        groups.insert(groups.end(), rest.begin(), rest.end());
        return groups;
    };
    const std::vector<core::DwgObject> omitted{
        {core::EntityId{0xE}, 80, "ACDBPLACEHOLDER", {}, 0, false}};
    const core::RawGroups entry{{3, "Normal"}, {350, "E"}};
    const core::Document document = drawingWith(omitted, objects(entry, "E"));
    EXPECT_EQ(brokenReferences(writtenObjects(document)),
              (std::vector<std::string>{"C 350 E", "C 340 E"}));
    EXPECT_EQ(objectsOf(document), objects({}, "0"));
    // A default object that the file has stays.
    EXPECT_EQ(objectsOf(drawingWith(omitted, objects(entry, "F"))), objects({}, "F"));
}

TEST(DwgLosses, AGroupLosesTheEntitiesThatTheFileDoesNotHave) {
    // The LINE 20 was read, and then erased.
    const auto group = [](const char* handle, const core::RawGroups& members) {
        core::RawGroups groups{{0, "GROUP"}, {5, handle}, {330, "D"}, {100, "AcDbGroup"}};
        groups.insert(groups.end(), members.begin(), members.end());
        return groups;
    };
    const auto section = [](std::initializer_list<core::RawGroups> parts) {
        core::RawGroups groups;
        for (const core::RawGroups& part : parts) {
            groups.insert(groups.end(), part.begin(), part.end());
        }
        return groups;
    };
    const core::RawGroups names{{0, "DICTIONARY"}, {5, "D"}, {330, "0"}, {100, "AcDbDictionary"}};
    // 99 was not in the DWG either.
    const core::Document document = drawingWith(
        {{core::EntityId{0x20}, 19, "LINE", {}, 0, true}},
        section({names,
                 {{3, "BOTH"}, {350, "1A"}, {3, "GONE"}, {350, "1B"}, {3, "NONE"}, {350, "1C"}},
                 group("1A", {{340, "20"}, {340, "99"}}),
                 group("1B", {{340, "20"}}),
                 group("1C", {}),
                 {{0, "DICTIONARY"}, {5, "1D"}, {330, "1B"}, {100, "AcDbDictionary"}}}));
    EXPECT_EQ(objectsOf(document), section({names,
                                            {{3, "BOTH"}, {350, "1A"}, {3, "NONE"}, {350, "1C"}},
                                            group("1A", {{340, "99"}}),
                                            group("1C", {})}));
}

/// The handles of the GROUPs, and those of the objects whose owner is not in
/// the file.
struct Leftovers {
    std::vector<std::string> groups;
    std::vector<std::string> orphans;
};

Leftovers leftoversOf(const core::Document& document) {
    const auto objects = writtenObjects(document);
    std::set<std::string> handles{"0"};
    for (const WrittenObject& object : objects) {
        handles.insert(object.handle);
    }
    Leftovers leftovers;
    for (const WrittenObject& object : objects) {
        if (object.type == "GROUP") {
            leftovers.groups.push_back(object.handle);
        }
        bool wrapped = false;
        for (const core::RawGroup& group : object.groups) {
            if (group.code == 102) {
                wrapped = group.value != "}";
            } else if (!wrapped && group.code == 330) {
                if (!handles.contains(group.value)) {
                    leftovers.orphans.push_back(object.handle);
                }
                break;  // the owner comes first
            } else if (group.code == 100) {
                break;
            }
        }
    }
    return leftovers;
}

TEST(DwgLosses, TheObjectsOfAnErasedEntityGoWithIt) {
    // The texts of the drawing have fields and annotation scales in their
    // extension dictionaries, and the group has a line and a circle.
    const auto bytes = sourceBytes("dwg-non-gestiti-2010");
    if (!bytes) {
        GTEST_SKIP() << "DWG test sources are missing";
    }
    const auto read = readDwg(*bytes);
    ASSERT_TRUE(read.ok()) << read.error().message;
    core::Document document = read.value().document;
    const auto whole = io::withoutOmitted(document);
    ASSERT_TRUE(whole.ok());
    EXPECT_EQ(leftoversOf(whole.value()).groups, std::vector<std::string>{"9F"});
    EXPECT_TRUE(leftoversOf(whole.value()).orphans.empty());

    while (!document.entities().empty()) {
        ASSERT_TRUE(document.remove(document.entities().front().id).has_value());
    }
    EXPECT_FALSE(leftoversOf(document).orphans.empty());
    const auto kept = io::withoutOmitted(document);
    ASSERT_TRUE(kept.ok());
    EXPECT_TRUE(leftoversOf(kept.value()).groups.empty());
    EXPECT_EQ(leftoversOf(kept.value()).orphans, std::vector<std::string>{});
    EXPECT_EQ(brokenReferences(writtenObjects(kept.value())), std::vector<std::string>{});
}

/// Those of `handles` that are in the file saved, in the order given.
std::vector<std::string> savedOf(const core::Document& document,
                                 std::initializer_list<const char*> handles) {
    std::vector<std::string> saved;
    const auto kept = io::withoutOmitted(document);
    EXPECT_TRUE(kept.ok());
    if (!kept.ok()) {
        return saved;
    }
    const auto objects = writtenObjects(kept.value());
    EXPECT_EQ(brokenReferences(objects), std::vector<std::string>{});
    for (const char* handle : handles) {
        if (std::ranges::find(objects, handle, &WrittenObject::handle) != objects.end()) {
            saved.emplace_back(handle);
        }
    }
    return saved;
}

TEST(DwgLosses, OnlyWhatTheErasedEntityOwnedGoesWithIt) {
    // The example of docs/tappe/0.8.4/PT7, point 7. The MTEXT A2 has the
    // dictionary A3, which owns A4 and its FIELDs A5 and A6; the TEXT A8 has
    // the dictionary A9. The GROUP 9F has the LINE 9D and the CIRCLE 9E.
    const auto bytes = sourceBytes("dwg-non-gestiti-2010");
    if (!bytes) {
        GTEST_SKIP() << "DWG test sources are missing";
    }
    const auto read = readDwg(*bytes);
    ASSERT_TRUE(read.ok()) << read.error().message;
    core::Document document = read.value().document;
    const Counts omitted = lossesOf(document).omitted;
    const auto handles = {"A2", "A3", "A4", "A5", "A6", "A9", "9F", "A7"};
    ASSERT_EQ(savedOf(document, handles).size(), handles.size());

    ASSERT_TRUE(document.remove(core::EntityId{0xA2}).has_value());
    EXPECT_EQ(savedOf(document, handles), (std::vector<std::string>{"A9", "9F", "A7"}));
    ASSERT_TRUE(document.remove(core::EntityId{0x9D}).has_value());
    EXPECT_EQ(savedOf(document, handles), (std::vector<std::string>{"A9", "9F", "A7"}));
    ASSERT_TRUE(document.remove(core::EntityId{0x9E}).has_value());
    EXPECT_EQ(savedOf(document, handles), (std::vector<std::string>{"A9", "A7"}));
    EXPECT_EQ(lossesOf(document).omitted, omitted);

    // The accepted limit: the FIELDLIST A7 stays as read, with A5 and A6.
    const auto kept = io::withoutOmitted(document);
    ASSERT_TRUE(kept.ok());
    const auto objects = writtenObjects(kept.value());
    const auto list = std::ranges::find(objects, "A7", &WrittenObject::handle);
    ASSERT_NE(list, objects.end());
    for (const char* field : {"A5", "A6"}) {
        EXPECT_EQ(std::ranges::count(list->groups, core::RawGroup{330, field}), 1) << field;
    }
}

TEST(DwgLosses, TheDictionaryOfAnEntityErasedFromADxfStays) {
    const auto bytes = sourceBytes("dwg-non-gestiti-2010-dxf");
    if (!bytes) {
        GTEST_SKIP() << "DWG test sources are missing";
    }
    const auto read = readDxf(*bytes);
    ASSERT_TRUE(read.ok()) << read.error().message;
    core::Document document = read.value().document;
    for (const std::uint64_t handle : {0xA2U, 0x9DU, 0x9EU}) {
        ASSERT_TRUE(document.remove(core::EntityId{handle}).has_value());
    }
    const auto kept = io::withoutOmitted(document);
    ASSERT_TRUE(kept.ok());
    EXPECT_EQ(kept.value().raw(), document.raw());
    const auto objects = writtenObjects(kept.value());
    for (const char* handle : {"A3", "A4", "A5", "A6", "9F"}) {
        EXPECT_NE(std::ranges::find(objects, handle, &WrittenObject::handle), objects.end())
            << handle;
    }
}

TEST(DwgLosses, AnEntityMovedIntoABlockKeepsItsDictionary) {
    constexpr std::uint64_t kText = 0xA2;  // the MTEXT with the dictionary A3
    const auto bytes = sourceBytes("dwg-non-gestiti-2010");
    if (!bytes) {
        GTEST_SKIP() << "DWG test sources are missing";
    }
    const auto read = readDwg(*bytes);
    ASSERT_TRUE(read.ok()) << read.error().message;
    core::Document document = read.value().document;
    auto text = document.remove(core::EntityId{kText});
    if (!text) {
        FAIL() << "the MTEXT is not in the drawing";
    }
    core::BlockDefinition block{"MOVED"};
    block.entities.push_back(std::move(*text));
    document.replaceBlock("MOVED", std::move(block));
    const auto kept = io::withoutOmitted(document);
    ASSERT_TRUE(kept.ok());
    const auto objects = writtenObjects(kept.value());
    EXPECT_NE(std::ranges::find(objects, "A3", &WrittenObject::handle), objects.end());
    EXPECT_EQ(brokenReferences(objects), std::vector<std::string>{});
}

}  // namespace

}  // namespace tg::io::dwg
