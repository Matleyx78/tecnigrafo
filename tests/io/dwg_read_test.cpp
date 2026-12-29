// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// The DWG reader from the bits to the document
// (docs/tappe/0.8.3/PT10-read-dwg.md, "Test richiesti"), on whole files built
// here. The registry of the reader has no types yet: these ones are of the
// test, and carry their DXF groups as literals.

#include "dwg/dwg_read.hpp"

#include "dwg/dwg_common.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_header.hpp"
#include "dwg/dwg_inserts.hpp"
#include "dwg/dwg_leaders.hpp"
#include "dwg/dwg_polylines.hpp"
#include "dwg/dwg_tables.hpp"
#include "dwg/dwg_texts.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "dxf_entities.hpp"
#include "tg/core/dimension.hpp"
#include "tg/core/document.hpp"
#include "tg/core/explode.hpp"
#include "tg/core/insert.hpp"
#include "tg/core/line.hpp"
#include "tg/core/spline.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io::dwg {
namespace {

using testing::DwgBuild;
using testing::ObjectBuild;
using testing::objectOf;

// ---------------------------------------------------------------------------
// The types of the test
// ---------------------------------------------------------------------------

/// A DXF group kept in the bits: its value as a text, or the record whose
/// name it asks.
struct Literal {
    std::int16_t code{0};
    std::string text;
    bool named{false};
    Handle record{};
};

Literal nameOf(std::int16_t code, std::uint64_t record) {
    return {code, {}, true, {5, record}};
}

struct Literals {
    std::int32_t count{0};
    std::vector<Literal> items;

    Literals() = default;

    Literals(std::initializer_list<Literal> list)
        : count(static_cast<std::int32_t>(list.size())), items(list) {}
};

template <class Io>
void describe(Io& io, Literals& groups) {
    io.bl(groups.count, kNoDxf);
    io.resize(groups.items, groups.count, Stream::Data, 3);
    for (auto& item : groups.items) {
        io.bs(item.code, kNoDxf);
        io.b(item.named, kNoDxf);
        if (item.named) {
            io.name(item.record, item.code);
        } else {
            io.text(item.text, item.code);
        }
    }
}

/// The handles of the entities an object lists.
struct Owned {
    std::int32_t count{0};
    std::vector<Handle> items;

    Owned() = default;

    Owned(std::initializer_list<std::uint64_t> handles)
        : count(static_cast<std::int32_t>(handles.size())) {
        for (const std::uint64_t handle : handles) {
            items.push_back({4, handle});
        }
    }
};

template <class Io>
void describe(Io& io, Owned& owned) {
    io.bl(owned.count, kNoDxf);
    io.resize(owned.items, owned.count, Stream::Handles, kMinHandleBits);
    for (auto& item : owned.items) {
        io.handle(item, kNoDxf);
    }
}

std::vector<std::uint64_t> handlesOf(const Owned& owned) {
    std::vector<std::uint64_t> handles;
    handles.reserve(owned.items.size());
    for (const Handle& item : owned.items) {
        handles.push_back(item.value);
    }
    return handles;
}

/// The fit data that a spline with bit `fit` hands over beside its groups.
core::Spline fitData() {
    core::Spline fit;
    fit.fitPoints = {{0.0, 0.0}, {2.0, 3.0}, {4.0, 0.0}};
    fit.startTangent = core::Vec2{1.0, 0.0};
    fit.endTangent = core::Vec2{0.0, -1.0};
    fit.fitTolerance = 0.25;
    fit.flags = core::kSplineFitMethod | core::kSplineKnotsChord;
    fit.fitByTecnigrafo = true;
    return fit;
}

struct SampleEntity {
    CommonEntity common;
    Literals groups;
    Owned owned;
    bool fit{false};
};

template <class Io>
void describe(Io& io, SampleEntity& entity) {
    describe(io, entity.common);
    describe(io, entity.groups);
    describe(io, entity.owned);
    io.b(entity.fit, kNoDxf);
    if (entity.fit) {
        io.spline(fitData);
    }
}

std::vector<std::uint64_t> ownedObjects(const SampleEntity& entity) {
    return handlesOf(entity.owned);
}

struct SampleRecord {
    CommonTableRecord common;
    Literals groups;
    Owned owned;
};

template <class Io>
void describe(Io& io, SampleRecord& record) {
    describe(io, record.common, "AcDbSampleTableRecord");
    describe(io, record.groups);
    describe(io, record.owned);
}

std::vector<std::uint64_t> ownedObjects(const SampleRecord& record) {
    return handlesOf(record.owned);
}

/// An object from which the DXF has `created` more.
struct SampleObject {
    CommonObject common;
    Literals groups;
    std::int16_t created{0};
};

template <class Io>
void describe(Io& io, SampleObject& object) {
    describe(io, object.common);
    describe(io, object.groups);
    io.bs(object.created, kNoDxf);
}

std::vector<DxfOnlyObject> dxfOnlyObjects(const SampleObject& object, Version /*version*/,
                                          const GroupsContext& /*context*/, NewHandles& handles) {
    std::vector<DxfOnlyObject> objects;
    for (std::int16_t index = 0; index < object.created; ++index) {
        objects.push_back({"CREATED", {{5, handleText(handles.take())}, {330, "0"}}});
    }
    return objects;
}

constexpr std::uint16_t number(FixedType type) {
    return static_cast<std::uint16_t>(type);
}

constexpr std::uint16_t kSampleClass = 500;
constexpr std::uint16_t kUnknownClass = 501;

/// The registry of the test.
std::span<const ObjectType> sampleTypes() {
    static const std::vector<ObjectType> kTypes{
        fixedType<AppidRecord>(FixedType::Appid, DxfSection::Tables),
        fixedType<SampleEntity>(FixedType::Attrib, DxfSection::Entities),
        fixedType<SampleEntity>(FixedType::Block, DxfSection::Blocks),
        fixedType<SampleRecord>(FixedType::BlockHeader, DxfSection::Tables),
        fixedType<SampleEntity>(FixedType::DimensionLinear, DxfSection::Entities),
        fixedType<SampleRecord>(FixedType::Dimstyle, DxfSection::Tables),
        fixedType<SampleEntity>(FixedType::Endblk, DxfSection::Blocks),
        fixedType<SampleEntity>(FixedType::Insert, DxfSection::Entities),
        fixedType<SampleRecord>(FixedType::Layer, DxfSection::Tables),
        fixedType<LeaderEntity>(FixedType::Leader, DxfSection::Entities),
        fixedType<SampleEntity>(FixedType::Line, DxfSection::Entities),
        fixedType<SampleRecord>(FixedType::Ltype, DxfSection::Tables),
        fixedType<MTextEntity>(FixedType::Mtext, DxfSection::Entities),
        classType<SampleObject>("SAMPLE", DxfSection::Objects),
        fixedType<SampleEntity>(FixedType::Seqend, DxfSection::Entities),
        fixedType<SampleEntity>(FixedType::Spline, DxfSection::Entities),
        fixedType<SampleRecord>(FixedType::Style, DxfSection::Tables),
    };
    return kTypes;
}

// ---------------------------------------------------------------------------
// The file of the test
// ---------------------------------------------------------------------------

constexpr std::uint64_t kBlockControl = 0x1;
constexpr std::uint64_t kLayerZero = 0x10;
constexpr std::uint64_t kModel = 0x70;
constexpr std::uint64_t kPaper = 0x6C;
constexpr std::uint64_t kOtherLayout = 0x95;

/// The control object of the blocks.
struct ControlObject {
    CommonObject common;
    std::vector<Handle> blocks;
    Handle model;
    Handle paper;
};

template <class Io>
void describe(Io& io, ControlObject& control) {
    describe(io, control.common);
    auto count = static_cast<std::int32_t>(control.blocks.size());
    io.bl(count, kNoDxf);
    for (auto& block : control.blocks) {
        io.handle(block, kNoDxf);
    }
    io.handle(control.model, kNoDxf);
    io.handle(control.paper, kNoDxf);
}

CommonObject commonObject(std::uint64_t handle, std::uint64_t owner) {
    CommonObject common;
    common.handle = {0, handle};
    common.owner = {4, owner};
    return common;
}

/// The common data of an entity of `owner`: one of the two spaces, which the
/// mode tells, or a block, a layout or an entity.
CommonEntity commonEntity(std::uint64_t handle, std::uint64_t owner,
                          std::uint64_t layer = kLayerZero) {
    CommonEntity common;
    common.object = commonObject(handle, owner);
    common.mode = CommonEntity::kOwned;
    if (owner == kModel || owner == kPaper) {
        common.object.owner = {};
        common.mode = owner == kModel ? CommonEntity::kModelSpace : CommonEntity::kPaperSpace;
    }
    common.layer = {5, layer};
    return common;
}

ObjectBuild entity(FixedType type, const CommonEntity& common, Literals groups, Owned owned = {}) {
    return objectOf(common.object.handle.value, number(type),
                    SampleEntity{common, std::move(groups), std::move(owned), false});
}

/// An entity whose own data are missing: only the common ones can be read.
ObjectBuild brokenEntity(FixedType type, const CommonEntity& common) {
    return objectOf(common.object.handle.value, number(type), common);
}

ObjectBuild record(FixedType type, std::uint64_t handle, std::string name, Literals groups = {},
                   Owned owned = {}) {
    SampleRecord sample;
    sample.common.object = commonObject(handle, 0);
    sample.common.name = std::move(name);
    sample.groups = std::move(groups);
    sample.owned = std::move(owned);
    return objectOf(handle, number(type), std::move(sample));
}

/// A record cut before its name.
ObjectBuild brokenRecord(FixedType type, std::uint64_t handle) {
    return objectOf(handle, number(type), commonObject(handle, 0));
}

/// An object of which nothing can be read.
ObjectBuild unreadable(FixedType type, std::uint64_t handle) {
    return {handle, number(type), {}, {}, {}};
}

Literals lineGroups(std::string_view y = "0.0") {
    const std::string at{y};
    return {{100, "AcDbLine"}, {10, "0.0"}, {20, at},   {30, "0.0"},
            {11, "10.0"},      {21, at},    {31, "0.0"}};
}

ObjectBuild line(std::uint64_t handle, std::uint64_t owner, std::uint64_t layer = kLayerZero,
                 std::string_view y = "0.0") {
    return entity(FixedType::Line, commonEntity(handle, owner, layer), lineGroups(y));
}

/// The BLOCK_RECORD `handle`, its BLOCK handle + 1 and its ENDBLK handle + 2.
void addBlock(DwgBuild& file, std::uint64_t handle, const std::string& name, Owned owned = {}) {
    file.objects.push_back(
        record(FixedType::BlockHeader, handle, name, {{340, "0"}, {70, "0"}}, std::move(owned)));
    file.objects.push_back(entity(FixedType::Block, commonEntity(handle + 1, handle),
                                  {{100, "AcDbBlockBegin"},
                                   {2, name},
                                   {70, name.starts_with("*") ? "1" : "0"},
                                   {10, "0.0"},
                                   {20, "0.0"},
                                   {30, "0.0"},
                                   {3, name},
                                   {1, ""}}));
    file.objects.push_back(
        entity(FixedType::Endblk, commonEntity(handle + 2, handle), {{100, "AcDbBlockEnd"}}));
}

/// The two spaces, with the entities that the model space lists, and the
/// layer 0.
DwgBuild emptyFile(Owned modelEntities = {}) {
    DwgBuild file;
    ControlObject control;
    control.common = commonObject(kBlockControl, 0);
    control.blocks = {{2, kOtherLayout}};
    control.model = {3, kModel};
    control.paper = {3, kPaper};
    file.objects.push_back(objectOf(kBlockControl, number(FixedType::BlockControl), control));
    file.objects.push_back(
        record(FixedType::Layer, kLayerZero, "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}}));
    addBlock(file, kModel, "*Model_Space", std::move(modelEntities));
    addBlock(file, kPaper, "*Paper_Space");
    return file;
}

/// Reads the file. Its header section holds no variables (DwgBuild::header):
/// that warning, always the last one, is checked here and left out.
DwgRead readSample(const DwgBuild& file) {
    auto result = readDwgFull(file.build(), sampleTypes());
    if (!result.ok()) {
        ADD_FAILURE() << result.error().message;
        return {};
    }
    DwgRead read = std::move(result).value();
    auto& warnings = read.result.report.warnings;
    if (warnings.empty() ||
        warnings.back() != "header variables kept as DWG data: the header section is damaged") {
        ADD_FAILURE() << "no warning for the header";
        return read;
    }
    warnings.pop_back();
    return read;
}

// --- What the tests look at --------------------------------------------------

using Counts = std::map<std::string, int>;
using RawList = std::vector<RawDwgEntity>;
using RawByOwner = std::map<std::uint64_t, RawList>;
using Layers = std::vector<core::LayerId>;
using Warnings = std::vector<std::string>;

/// The entities of the document in the order of the drawing, those that are
/// not handled with their type: "1F, 20 LINE, 21".
std::string inOrder(const core::Document& document) {
    std::vector<std::pair<std::uint64_t, std::string>> entries;
    for (const auto& each : document.entities()) {
        entries.emplace_back(each.order, handleText(each.id.value));
    }
    for (const auto& each : document.rawEntities()) {
        entries.emplace_back(each.order, handleText(each.id.value) + " " + each.type);
    }
    std::ranges::sort(entries);
    std::string text;
    for (const auto& [order, entry] : entries) {
        text += (text.empty() ? "" : ", ") + entry;
    }
    return text;
}

/// What the document keeps of the file.
const core::DwgSource& sourceOf(const DwgRead& read) {
    static const core::DwgSource kNone;
    const auto& dwg = read.result.document.raw().dwg;
    if (!dwg) {
        ADD_FAILURE() << "the document has no DWG";
        return kNone;
    }
    return *dwg;
}

/// Every object of the file is in the source with its bits, and it is
/// decoded exactly when the DXF has its handle.
void expectEveryObject(const DwgBuild& file, const DwgRead& read) {
    const core::DwgSource& dwg = sourceOf(read);
    ASSERT_EQ(dwg.objects.size(), file.objects.size());
    for (const ObjectBuild& built : file.objects) {
        SCOPED_TRACE(handleText(built.handle));
        const core::DwgObject* object = dwg.find(core::EntityId{built.handle});
        ASSERT_NE(object, nullptr);
        EXPECT_EQ(object->type, built.type);
        EXPECT_EQ(object->bytes, testing::storedBytes(built));
        const auto& groups = read.groups.groups;
        const bool inGroups =
            std::ranges::find(groups, core::RawGroup{5, handleText(built.handle)}) != groups.end();
        EXPECT_EQ(object->decoded, inGroups);
    }
}

/// The warning that begins with `start`, or "".
std::string warningOf(const DwgRead& read, std::string_view start) {
    for (const auto& warning : read.result.report.warnings) {
        if (warning.starts_with(start)) {
            return warning;
        }
    }
    return {};
}

std::vector<RecodeDifference> recodeSample(const DwgBuild& file,
                                           std::span<const std::string> types = {}) {
    const auto differences = recodeDwg(file.build(), types, sampleTypes());
    if (!differences.ok()) {
        ADD_FAILURE() << differences.error().message;
        return {};
    }
    return differences.value();
}

// ---------------------------------------------------------------------------
// A record that stays raw keeps raw those that ask its name
// ---------------------------------------------------------------------------

/// The lines 1F, 20 and 21 of `owner`; the middle one is on `layer`.
void addLines(DwgBuild& file, std::uint64_t owner, std::uint64_t layer) {
    file.objects.push_back(line(0x1F, owner));
    file.objects.push_back(line(0x20, owner, layer, "5.0"));
    file.objects.push_back(line(0x21, owner));
}

TEST(DwgRead, ALineOnALayerThatCannotBeReadStaysRaw) {
    // The layer comes before the line in the map, and after it; the objects
    // in the file go in the same order as the map, and backwards.
    for (const std::uint64_t broken : {std::uint64_t{0x12}, std::uint64_t{0x30}}) {
        for (const bool backwards : {false, true}) {
            SCOPED_TRACE(handleText(broken) + (backwards ? " backwards" : ""));
            DwgBuild file = emptyFile();
            file.objects.push_back(brokenRecord(FixedType::Layer, broken));
            addLines(file, kModel, broken);
            if (backwards) {
                std::ranges::reverse(file.objects);
            }
            const DwgRead read = readSample(file);
            const auto& document = read.result.document;
            const auto& report = read.result.report;
            expectEveryObject(file, read);

            const std::string name = handleText(broken);
            EXPECT_EQ(report.warnings.size(), 2U);
            EXPECT_FALSE(warningOf(read, "object " + name + " (LAYER) kept as DWG data: ").empty());
            EXPECT_EQ(warningOf(read, "object 20 "),
                      "object 20 (LINE) kept as DWG data: LAYER " + name + " cannot be read");
            EXPECT_EQ(report.raw, (Counts{{"LAYER", 1}, {"LINE", 1}, {"TABLE", 1}}));
            EXPECT_EQ(report.unhandled, (Counts{{"LINE", 1}}));

            EXPECT_EQ(inOrder(document), "1F, 20 LINE, 21");
            ASSERT_EQ(document.rawEntities().size(), 1U);
            EXPECT_TRUE(document.rawEntities().front().groups.empty());
            // No layer takes the place of the broken one.
            ASSERT_EQ(document.layers().size(), 1U);
            EXPECT_EQ(document.layerZero(), core::LayerId{kLayerZero});
            EXPECT_EQ(sourceOf(read).rawDwgLayers, (Layers{core::LayerId{broken}}));
            EXPECT_EQ(read.rawByOwner, (RawByOwner{{kModel, {{0x20, "LINE"}}}}));
        }
    }
}

TEST(DwgRead, TheNamesThatCannotBeReadAreFollowedToTheEnd) {
    // A line type keeps raw its layer, which keeps raw the line 20.
    struct Case {
        std::uint64_t linetype;
        std::uint64_t layer;
    };

    for (const auto& [linetype, layer] : {Case{0x14, 0x12}, Case{0x32, 0x34}, Case{0x34, 0x32}}) {
        const std::string linetypeName = handleText(linetype);
        const std::string layerName = handleText(layer);
        SCOPED_TRACE(layerName);
        DwgBuild file = emptyFile();
        file.objects.push_back(brokenRecord(FixedType::Ltype, linetype));
        file.objects.push_back(
            record(FixedType::Layer, layer, "Muri", {{70, "0"}, {62, "7"}, nameOf(6, linetype)}));
        addLines(file, kModel, layer);
        const DwgRead read = readSample(file);
        expectEveryObject(file, read);
        EXPECT_EQ(read.result.report.warnings.size(), 3U);
        std::string ofLayer = "object " + layerName;
        ofLayer += " (LAYER) kept as DWG data: LTYPE ";
        ofLayer += linetypeName;
        ofLayer += " cannot be read";
        EXPECT_EQ(warningOf(read, "object " + layerName), ofLayer);
        EXPECT_EQ(warningOf(read, "object 20 "),
                  "object 20 (LINE) kept as DWG data: LAYER " + layerName + " cannot be read");
        EXPECT_EQ(read.result.report.raw,
                  (Counts{{"LAYER", 1}, {"LINE", 1}, {"LTYPE", 1}, {"TABLE", 1}}));
        EXPECT_EQ(inOrder(read.result.document), "1F, 20 LINE, 21");
        EXPECT_EQ(read.result.document.findLayer("Muri"), nullptr);
    }
}

TEST(DwgRead, TellsTheFirstNameThatCannotBeRead) {
    // The line asks the layer 30 and then the line type 14: the layer can be
    // read, and stays raw only for its own line type.
    DwgBuild file = emptyFile();
    file.objects.push_back(brokenRecord(FixedType::Ltype, 0x14));
    file.objects.push_back(
        record(FixedType::Layer, 0x30, "Muri", {{70, "0"}, {62, "7"}, nameOf(6, 0x14)}));
    CommonEntity common = commonEntity(0x20, kModel, 0x30);
    common.linetypeFlags = CommonEntity::kWithHandle;
    common.linetype = {5, 0x14};
    file.objects.push_back(entity(FixedType::Line, common, lineGroups()));
    file.objects.push_back(line(0x21, kModel, 0x33));  // no object 33
    const DwgRead read = readSample(file);
    EXPECT_EQ(warningOf(read, "object 20 "),
              "object 20 (LINE) kept as DWG data: LAYER 30 cannot be read");
    EXPECT_EQ(warningOf(read, "object 21 "),
              "object 21 (LINE) kept as DWG data: the record 33 it names is not in the file");
    EXPECT_EQ(inOrder(read.result.document), "20 LINE, 21 LINE");
}

TEST(DwgRead, ARawEntityOfTheActiveLayoutIsInTheDocument) {
    DwgBuild file = emptyFile();
    file.objects.push_back(brokenRecord(FixedType::Layer, 0x12));
    addLines(file, kPaper, 0x12);
    file.objects.push_back(line(0x40, kModel));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    // The model space first. The other lines of the layout are not handled
    // either, but have their groups.
    const auto& document = read.result.document;
    EXPECT_EQ(inOrder(document), "40, 1F LINE, 20 LINE, 21 LINE");
    ASSERT_EQ(document.rawEntities().size(), 3U);
    EXPECT_FALSE(document.rawEntities()[0].groups.empty());
    EXPECT_TRUE(document.rawEntities()[1].groups.empty());
    EXPECT_EQ(read.result.report.unhandled, (Counts{{"LINE", 3}}));
    EXPECT_EQ(read.result.report.raw, (Counts{{"LAYER", 1}, {"LINE", 1}, {"TABLE", 1}}));
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{kPaper, {{0x20, "LINE"}}}}));
}

TEST(DwgRead, ARawEntityOfABlockStaysInTheBits) {
    DwgBuild file = emptyFile();
    addBlock(file, 0x40, "PIN");
    file.objects.push_back(brokenRecord(FixedType::Layer, 0x12));
    addLines(file, 0x40, 0x12);
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    const auto& document = read.result.document;
    EXPECT_EQ(inOrder(document), "");
    EXPECT_TRUE(read.result.report.unhandled.empty());
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{0x40, {{0x20, "LINE"}}}}));
    const core::BlockDefinition* pin = document.blocks().find("PIN");
    ASSERT_NE(pin, nullptr);
    EXPECT_EQ(pin->entities.size(), 2U);
    EXPECT_EQ(pin->rawDwgLayers, (Layers{core::LayerId{0x12}}));
    EXPECT_TRUE(sourceOf(read).rawDwgLayers.empty());
}

TEST(DwgRead, ABlockWithRawEntitiesOnlyHasTheirLayers) {
    DwgBuild file = emptyFile();
    addBlock(file, 0x40, "PIN");
    // One of a type that is not registered, one with a broken body.
    file.objects.push_back(brokenEntity(FixedType::Circle, commonEntity(0x20, 0x40)));
    file.objects.push_back(brokenEntity(FixedType::Line, commonEntity(0x21, 0x40, 0x77)));
    const DwgRead read = readSample(file);
    const core::BlockDefinition* pin = read.result.document.blocks().find("PIN");
    ASSERT_NE(pin, nullptr);
    EXPECT_TRUE(pin->entities.empty());
    EXPECT_EQ(pin->rawDwgLayers, (Layers{core::LayerId{kLayerZero}, core::LayerId{0x77}}));
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{0x40, {{0x20, "CIRCLE"}, {0x21, "LINE"}}}}));
}

TEST(DwgRead, TheLayersOfTheGraphicsOfADimensionGoToTheDimension) {
    DwgBuild file = emptyFile();
    addBlock(file, 0x50, "*D1");
    file.objects.push_back(brokenRecord(FixedType::Layer, 0x12));
    addLines(file, 0x50, 0x12);
    file.objects.push_back(entity(FixedType::DimensionLinear, commonEntity(0x60, kModel),
                                  {{100, "AcDbDimension"},
                                   {280, "0"},
                                   {2, "*D1"},
                                   {10, "40.0"},
                                   {20, "10.0"},
                                   {30, "0.0"},
                                   {11, "20.0"},
                                   {21, "11.875"},
                                   {31, "0.0"},
                                   {70, "32"},
                                   {71, "5"},
                                   {42, "40.0"},
                                   {73, "0"},
                                   {74, "0"},
                                   {75, "0"},
                                   {3, "ISO-25"},
                                   {100, "AcDbAlignedDimension"},
                                   {13, "0.0"},
                                   {23, "0.0"},
                                   {33, "0.0"},
                                   {14, "40.0"},
                                   {24, "0.0"},
                                   {34, "0.0"},
                                   {100, "AcDbRotatedDimension"},
                                   {50, "0.0"}}));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    const auto& document = read.result.document;
    const core::EntityRecord* found = document.find(core::EntityId{0x60});
    ASSERT_NE(found, nullptr);
    const auto* dimension = std::get_if<core::Dimension>(&found->entity);
    ASSERT_NE(dimension, nullptr);
    EXPECT_EQ(dimension->graphics.size(), 2U);
    EXPECT_EQ(dimension->rawDwgLayers, (Layers{core::LayerId{0x12}}));
    EXPECT_FALSE(core::explodeDimension(document, *dimension).refusal.empty());
    EXPECT_TRUE(sourceOf(read).rawDwgLayers.empty());
    // Under the block, although its graphics are now of the dimension.
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{0x50, {{0x20, "LINE"}}}}));
}

TEST(DwgRead, TheLayersThatNoDefinitionTakesStayInTheSource) {
    // A block *D1 without its dimension.
    DwgBuild file = emptyFile();
    addBlock(file, 0x50, "*D1");
    file.objects.push_back(brokenEntity(FixedType::Line, commonEntity(0x20, 0x50, 0x12)));
    const DwgRead read = readSample(file);
    EXPECT_EQ(sourceOf(read).rawDwgLayers, (Layers{core::LayerId{0x12}}));
}

// ---------------------------------------------------------------------------
// The sequence of an INSERT
// ---------------------------------------------------------------------------

Literals attribGroups(const std::string& tag) {
    return {{100, "AcDbText"},      {10, "1.0"}, {20, "2.0"}, {30, "0.0"}, {40, "2.5"}, {1, "S1"},
            {100, "AcDbAttribute"}, {280, "0"},  {2, tag},    {70, "0"}};
}

/// The INSERT DF of the block PIN in `owner`, which lists its ATTRIB E1 and
/// E2 (`second`) and its SEQEND E3.
void addInsert(DwgBuild& file, std::uint64_t owner, ObjectBuild second) {
    file.objects.push_back(entity(
        FixedType::Insert, commonEntity(0xDF, owner),
        {{100, "AcDbBlockReference"}, {66, "1"}, {2, "PIN"}, {10, "5.0"}, {20, "5.0"}, {30, "0.0"}},
        {0xE1, 0xE2, 0xE3}));
    file.objects.push_back(entity(FixedType::Attrib, commonEntity(0xE1, 0xDF), attribGroups("A")));
    file.objects.push_back(std::move(second));
    file.objects.push_back(entity(FixedType::Seqend, commonEntity(0xE3, 0xDF), {}));
}

ObjectBuild brokenAttrib() {
    return brokenEntity(FixedType::Attrib, commonEntity(0xE2, 0xDF));
}

TEST(DwgRead, AnInsertAndItsAttributesAreOneEntity) {
    DwgBuild file = emptyFile();
    addBlock(file, 0x40, "PIN");
    addInsert(file, kModel, entity(FixedType::Attrib, commonEntity(0xE2, 0xDF), attribGroups("B")));
    const DwgRead read = readSample(file);
    EXPECT_EQ(read.result.report.warnings, Warnings{});
    EXPECT_EQ(inOrder(read.result.document), "DF");
    const core::EntityRecord* found = read.result.document.find(core::EntityId{0xDF});
    ASSERT_NE(found, nullptr);
    const auto* insert = std::get_if<core::Insert>(&found->entity);
    ASSERT_NE(insert, nullptr);
    EXPECT_EQ(insert->attributes.size(), 2U);
    EXPECT_TRUE(read.rawByOwner.empty());
}

TEST(DwgRead, ABrokenAttributeKeepsRawTheWholeInsert) {
    DwgBuild file = emptyFile();
    addBlock(file, 0x40, "PIN");
    file.objects.push_back(line(0xD0, kModel));
    addInsert(file, kModel, brokenAttrib());
    file.objects.push_back(line(0xF0, kModel));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(inOrder(read.result.document), "D0, DF INSERT, F0");
    ASSERT_EQ(read.result.document.rawEntities().size(), 1U);
    EXPECT_TRUE(read.result.document.rawEntities().front().groups.empty());
    // Only the fault has a warning.
    ASSERT_EQ(read.result.report.warnings.size(), 1U);
    EXPECT_FALSE(warningOf(read, "object E2 (ATTRIB) kept as DWG data: ").empty());
    EXPECT_EQ(read.result.report.unhandled, (Counts{{"INSERT", 1}}));
    EXPECT_EQ(read.result.report.raw,
              (Counts{{"ATTRIB", 2}, {"INSERT", 1}, {"SEQEND", 1}, {"TABLE", 1}}));
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{kModel, {{0xDF, "INSERT"}}}}));
}

TEST(DwgRead, ABrokenInsertInABlockRefusesToExplodeIt) {
    DwgBuild file = emptyFile();
    addBlock(file, 0x40, "PIN");
    addBlock(file, 0x80, "OUTER");
    file.objects.push_back(line(0x20, 0x80));
    addInsert(file, 0x80, brokenAttrib());
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    const auto& document = read.result.document;
    EXPECT_TRUE(read.result.report.unhandled.empty());
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{0x80, {{0xDF, "INSERT"}}}}));
    const core::BlockDefinition* outer = document.blocks().find("OUTER");
    ASSERT_NE(outer, nullptr);
    EXPECT_EQ(outer->entities.size(), 1U);
    EXPECT_TRUE(outer->rawEntities.empty());
    EXPECT_EQ(outer->rawDwgLayers.size(), 4U);
    core::Insert insert;
    insert.block = "OUTER";
    EXPECT_EQ(core::explodeInsert(document, insert).refusal,
              "Block \"OUTER\" contains objects Tecnigrafo cannot explode.");
}

TEST(DwgRead, ABrokenInsertKeepsRawItsAttributes) {
    DwgBuild file = emptyFile();
    file.objects.push_back(brokenEntity(FixedType::Insert, commonEntity(0xDF, kModel)));
    file.objects.push_back(entity(FixedType::Attrib, commonEntity(0xE1, 0xDF), attribGroups("A")));
    file.objects.push_back(entity(FixedType::Seqend, commonEntity(0xE2, 0xDF), {}));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(inOrder(read.result.document), "DF INSERT");
    EXPECT_EQ(read.result.report.warnings.size(), 1U);
    EXPECT_EQ(read.result.report.unhandled, (Counts{{"INSERT", 1}}));
}

TEST(DwgRead, AnAttributeThatNothingTiesToAnInsertIsUnderZero) {
    DwgBuild file = emptyFile();
    addBlock(file, 0x40, "PIN");
    file.objects.push_back(
        entity(FixedType::Insert, commonEntity(0xDF, kModel),
               {{100, "AcDbBlockReference"}, {2, "PIN"}, {10, "5.0"}, {20, "5.0"}, {30, "0.0"}}));
    file.objects.push_back(unreadable(FixedType::Attrib, 0xE2));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(inOrder(read.result.document), "DF");
    EXPECT_TRUE(read.result.report.unhandled.empty());
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{0, {{0xE2, "ATTRIB"}}}}));
    EXPECT_EQ(sourceOf(read).rawDwgLayers, (Layers{core::LayerId{}}));
}

TEST(DwgRead, AListTiesAnUnreadableAttributeToItsInsert) {
    DwgBuild file = emptyFile();
    addBlock(file, 0x40, "PIN");
    addInsert(file, kModel, unreadable(FixedType::Attrib, 0xE2));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(inOrder(read.result.document), "DF INSERT");
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{kModel, {{0xDF, "INSERT"}}}}));
}

TEST(DwgRead, TheEndOfARawPolylineIsNotOfTheInsertBefore) {
    for (const std::uint64_t owner : {kModel, std::uint64_t{0x80}}) {
        SCOPED_TRACE(handleText(owner));
        DwgBuild file = emptyFile();
        addBlock(file, 0x40, "PIN");
        addBlock(file, 0x80, "OUTER");
        file.objects.push_back(entity(
            FixedType::Insert, commonEntity(0x20, owner),
            {{100, "AcDbBlockReference"}, {2, "PIN"}, {10, "5.0"}, {20, "5.0"}, {30, "0.0"}}));
        // POLYLINE is not registered, its SEQEND can be read.
        file.objects.push_back(brokenEntity(FixedType::Polyline2d, commonEntity(0x21, owner)));
        file.objects.push_back(entity(FixedType::Seqend, commonEntity(0x22, 0x21), {}));
        const DwgRead read = readSample(file);
        expectEveryObject(file, read);
        EXPECT_EQ(read.result.report.warnings, Warnings{});
        EXPECT_EQ(read.rawByOwner, (RawByOwner{{owner, {{0x21, "POLYLINE"}, {0x22, "SEQEND"}}}}));
        const auto& document = read.result.document;
        const core::BlockDefinition* outer = document.blocks().find("OUTER");
        ASSERT_NE(outer, nullptr);
        EXPECT_TRUE(outer->rawEntities.empty());
        if (owner == kModel) {
            EXPECT_EQ(inOrder(document), "20, 21 POLYLINE, 22 SEQEND");
            EXPECT_EQ(read.result.report.unhandled, (Counts{{"POLYLINE", 1}, {"SEQEND", 1}}));
        } else {
            EXPECT_EQ(outer->entities.size(), 1U);
            EXPECT_TRUE(read.result.report.unhandled.empty());
        }
    }
}

TEST(DwgRead, KeepsTheWholeDecodedInsertSequenceWhenAnyObjectIsUnreadable) {
    constexpr std::uint64_t kInsert = 0xDF;
    constexpr std::uint64_t kBlock = 0x40;
    constexpr std::uint64_t kEnd = 0xE5;
    const std::array<std::uint64_t, 3> members{0xE2, 0xE1, 0xE4};
    const std::array faults{std::uint64_t{0}, members[0], members[1], members[2], kEnd, kInsert};
    for (const auto type : {FixedType::Insert, FixedType::Minsert}) {
        auto types = std::vector<ObjectType>(sampleTypes().begin(), sampleTypes().end());
        std::erase_if(types, [](const ObjectType& item) {
            return item.fixed == FixedType::Insert || item.fixed == FixedType::Seqend;
        });
        types.push_back(fixedType<InsertEntity>(FixedType::Insert, DxfSection::Entities));
        types.push_back(fixedType<MinsertEntity>(FixedType::Minsert, DxfSection::Entities));
        types.push_back(fixedType<SeqendEntity>(FixedType::Seqend, DxfSection::Entities));
        for (const auto fault : faults) {
            SCOPED_TRACE(handleText(fault));
            DwgBuild file = emptyFile();
            addBlock(file, kBlock, "PIN");
            InsertEntity insert;
            insert.common = commonEntity(kInsert, kModel);
            insert.block = {5, kBlock};
            insert.hasAttributes = true;
            insert.attributes.count = static_cast<std::int32_t>(members.size());
            insert.attributes.end = {3, kEnd};
            for (const auto member : members) {
                insert.attributes.members.push_back({4, member});
                file.objects.push_back(fault == member ? unreadable(FixedType::Attrib, member)
                                                       : entity(FixedType::Attrib,
                                                                commonEntity(member, kInsert),
                                                                attribGroups(handleText(member))));
            }
            MinsertEntity multiple{insert};
            multiple.rows = 2;
            const auto parent = type == FixedType::Insert
                                    ? objectOf(kInsert, number(type), insert)
                                    : objectOf(kInsert, number(type), multiple);
            file.objects.push_back(fault == kInsert ? brokenEntity(type, insert.common) : parent);
            file.objects.push_back(fault == kEnd
                                       ? unreadable(FixedType::Seqend, kEnd)
                                       : objectOf(kEnd, number(FixedType::Seqend),
                                                  SeqendEntity{commonEntity(kEnd, kInsert)}));
            const auto result = readDwgFull(file.build(), types);
            ASSERT_TRUE(result.ok()) << result.error().message;
            const auto& read = result.value();
            expectEveryObject(file, read);
            if (fault == 0) {
                const auto& groups = read.groups.groups;
                auto position = std::ranges::find(groups, core::RawGroup{5, "DF"});
                ASSERT_NE(position, groups.end());
                for (const auto handle : {members[0], members[1], members[2], kEnd}) {
                    position =
                        std::find(position, groups.end(), core::RawGroup{5, handleText(handle)});
                    ASSERT_NE(position, groups.end());
                }
                EXPECT_TRUE(read.rawByOwner.empty());
            } else {
                const auto raw = read.result.document.rawEntities();
                ASSERT_EQ(raw.size(), 1U);
                EXPECT_EQ(raw.front().id.value, kInsert);
                EXPECT_EQ(raw.front().type, "INSERT");
                EXPECT_TRUE(raw.front().groups.empty());
                EXPECT_EQ(read.rawByOwner, (RawByOwner{{kModel, {{kInsert, "INSERT"}}}}));
                for (const auto handle : {kInsert, members[0], members[1], members[2], kEnd}) {
                    const auto* object = sourceOf(read).find(core::EntityId{handle});
                    ASSERT_NE(object, nullptr);
                    EXPECT_FALSE(object->decoded);
                }
            }
        }
    }
}

TEST(DwgRead, VertexWidthsFollowTheDecodedPolylineRegardlessOfHandleOrder) {
    auto types = std::vector<ObjectType>(sampleTypes().begin(), sampleTypes().end());
    types.push_back(fixedType<Polyline2dEntity>(FixedType::Polyline2d, DxfSection::Entities));
    types.push_back(fixedType<Vertex2dEntity>(FixedType::Vertex2d, DxfSection::Entities));

    struct WidthCase {
        double start;
        double end;
        core::RawGroups overrides;
    };

    const std::array cases{
        WidthCase{2, 3, {}},
        WidthCase{0, 3, {{40, "0.0"}}},
        WidthCase{2, 4, {{41, "4.0"}}},
        WidthCase{-4, 0, {{40, "4.0"}, {41, "4.0"}}},
    };
    for (const auto parent : {0x20U, 0x40U}) {
        for (const bool rawParent : {false, true}) {
            SCOPED_TRACE(::testing::Message()
                         << "parent=" << handleText(parent) << ", rawParent=" << rawParent);
            DwgBuild file = emptyFile();
            Polyline2dEntity polyline;
            polyline.common = commonEntity(parent, kModel, rawParent ? 0x77 : kLayerZero);
            polyline.startWidth = 2;
            polyline.endWidth = 3;
            auto handle = 0x30U;
            for (const auto& test : cases) {
                Vertex2dEntity vertex;
                vertex.common = commonEntity(handle, parent);
                vertex.startWidth = test.start;
                vertex.endWidth = test.end;
                file.objects.push_back(objectOf(handle, number(FixedType::Vertex2d), vertex));
                polyline.vertices.members.push_back({4, handle++});
            }
            polyline.vertices.count = static_cast<std::int32_t>(cases.size());
            // The group order follows the on-wire list, which need not follow handles.
            std::ranges::reverse(polyline.vertices.members);
            polyline.vertices.end = {3, handle};
            file.objects.push_back(entity(FixedType::Seqend, commonEntity(handle, parent), {}));
            file.objects.push_back(objectOf(parent, number(FixedType::Polyline2d), polyline));

            const std::string bytes = file.build();
            const auto read = readDwgFull(bytes, types);
            ASSERT_TRUE(read.ok()) << read.error().message;
            const auto raw = read.value().result.document.rawEntities();
            ASSERT_EQ(raw.size(), cases.size() + 2);
            EXPECT_EQ(raw[0].id.value, parent);
            // With a bits-only parent the DWG reader keeps its terminator in bits as well.
            EXPECT_EQ(raw[0].groups.empty(), rawParent);
            EXPECT_EQ(raw.back().groups.empty(), rawParent);
            for (std::size_t i = 0; i < cases.size(); ++i) {
                const auto& vertex = raw[i + 1];
                const auto& test = cases.at(cases.size() - i - 1);
                EXPECT_EQ(vertex.id.value, 0x33U - i);
                core::RawGroups widths;
                std::ranges::copy_if(vertex.groups, std::back_inserter(widths),
                                     [](const core::RawGroup& group) {
                                         return group.code == 40 || group.code == 41;
                                     });
                if (rawParent) {
                    const double start = test.start < 0 ? -test.start : test.start;
                    const double end = test.start < 0 ? start : test.end;
                    EXPECT_EQ(widths, (core::RawGroups{{40, formatNumber(start)},
                                                       {41, formatNumber(end)}}));
                } else {
                    EXPECT_EQ(widths, test.overrides);
                }
            }
            const auto recode = recodeDwg(bytes, {}, types);
            ASSERT_TRUE(recode.ok()) << recode.error().message;
            EXPECT_TRUE(recode.value().empty());
            const auto written = writeDxf(read.value().result.document, DxfVersion::R2018);
            ASSERT_TRUE(written.ok()) << written.error().message;
            const auto reread = readDxf(written.value());
            ASSERT_TRUE(reread.ok()) << reread.error().message;
            const auto sequence = reread.value().document.rawEntities();
            ASSERT_EQ(sequence.size(), rawParent ? cases.size() : raw.size());
            const auto offset = rawParent ? 1U : 0U;
            for (std::size_t i = 1 - offset; i < sequence.size(); ++i) {
                const auto& member = sequence[i];
                EXPECT_EQ(member.id, raw[i + offset].id);
                const auto owner = std::ranges::find(member.groups, 330, &core::RawGroup::code);
                ASSERT_NE(owner, member.groups.end()) << handleText(member.id.value);
                EXPECT_EQ(owner->value, handleText(parent)) << handleText(member.id.value);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// The fit data of a spline
// ---------------------------------------------------------------------------

TEST(DwgRead, ASplineTakesTheFitDataBesideItsGroups) {
    const Literals groups{
        {100, "AcDbSpline"}, {210, "0.0"}, {220, "0.0"}, {230, "1.0"}, {70, "8"},     {71, "2"},
        {72, "6"},           {73, "3"},    {74, "0"},    {42, "1e-9"}, {43, "1e-10"}, {40, "0.0"},
        {40, "0.0"},         {40, "0.0"},  {40, "1.0"},  {40, "1.0"},  {40, "1.0"},   {10, "0.0"},
        {20, "0.0"},         {30, "0.0"},  {10, "2.0"},  {20, "6.0"},  {30, "0.0"},   {10, "4.0"},
        {20, "0.0"},         {30, "0.0"}};
    const auto build = [&groups](bool fit) {
        DwgBuild file = emptyFile();
        addBlock(file, 0x40, "PIN");
        const auto add = [&](std::uint64_t handle, std::uint64_t owner, bool withFit) {
            file.objects.push_back(
                objectOf(handle, number(FixedType::Spline),
                         SampleEntity{commonEntity(handle, owner), groups, {}, withFit}));
        };
        add(0x20, kModel, fit);
        add(0x21, kModel, false);
        add(0x22, 0x40, fit);
        add(0x23, 0x40, false);
        return file;
    };
    const DwgRead read = readSample(build(true));
    const DwgRead plain = readSample(build(false));
    EXPECT_EQ(read.groups.groups, plain.groups.groups);

    const auto splineOf = [](const core::EntityRecord& each) {
        return std::get<core::Spline>(each.entity);
    };
    const auto& document = read.result.document;
    const core::BlockDefinition* pin = document.blocks().find("PIN");
    ASSERT_NE(pin, nullptr);
    ASSERT_EQ(document.entities().size(), 2U);
    ASSERT_EQ(plain.result.document.entities().size(), 2U);
    ASSERT_EQ(pin->entities.size(), 2U);
    const core::Spline without = splineOf(plain.result.document.entities()[0]);
    EXPECT_TRUE(without.fitPoints.empty());
    core::Spline with = without;
    with.fitPoints = fitData().fitPoints;
    with.startTangent = fitData().startTangent;
    with.endTangent = fitData().endTangent;
    with.fitTolerance = fitData().fitTolerance;
    with.flags |= core::kSplineFitMethod | core::kSplineKnotsChord;
    EXPECT_EQ(splineOf(document.entities()[0]), with);
    EXPECT_EQ(splineOf(document.entities()[1]), without);
    EXPECT_EQ(splineOf(pin->entities[0]), with);
    EXPECT_EQ(splineOf(pin->entities[1]), without);
}

// ---------------------------------------------------------------------------
// The texts and the names, up to the DXF
// ---------------------------------------------------------------------------

/// The values of the groups `code` of the objects `type`.
std::vector<std::string> valuesOf(const core::RawGroups& groups, std::string_view type, int code) {
    std::vector<std::string> values;
    bool inside = false;
    for (const auto& group : groups) {
        if (group.code == 0) {
            inside = group.value == type;
        } else if (inside && group.code == code) {
            values.push_back(group.value);
        }
    }
    return values;
}

TEST(DwgRead, LeaderTextExtentsRequireADecodedMtextInEitherOrder) {
    enum class Annotation : std::uint8_t { Readable, BrokenBits, MissingStyle, Missing, None };
    constexpr std::uint64_t kLeader = 0x30;
    constexpr std::uint64_t kTextStyle = 0x12;
    constexpr std::uint64_t kDimstyle = 0x13;

    for (const auto handle : {0x20U, 0x40U}) {
        for (const Annotation state :
             {Annotation::Readable, Annotation::BrokenBits, Annotation::MissingStyle,
              Annotation::Missing, Annotation::None}) {
            SCOPED_TRACE(::testing::Message{} << handle << ", state " << static_cast<int>(state));
            auto file = emptyFile();
            file.objects.push_back(record(FixedType::Style, kTextStyle, "Standard"));
            file.objects.push_back(record(FixedType::Dimstyle, kDimstyle, "ISO-25"));

            LeaderEntity leader;
            leader.common = commonEntity(kLeader, kModel);
            leader.dimstyle = {5, kDimstyle};
            leader.arrow = true;
            if (state != Annotation::None) {
                leader.annotationType = 0;
                leader.annotation = {2, handle};
            }
            file.objects.push_back(objectOf(kLeader, number(FixedType::Leader), leader));

            const auto common = commonEntity(handle, kModel);
            if (state == Annotation::BrokenBits) {
                file.objects.push_back(brokenEntity(FixedType::Mtext, common));
            } else if (state == Annotation::Readable || state == Annotation::MissingStyle) {
                MTextEntity text;
                text.common = common;
                text.text.value = "Annotation";
                text.text.style = {5, state == Annotation::Readable ? kTextStyle : 0x15};
                text.text.extentsHeight = 7.5;
                text.text.extentsWidth = 34.0;
                file.objects.push_back(objectOf(handle, number(FixedType::Mtext), text));
            }

            const auto result = readDwgFull(file.build(), sampleTypes());
            ASSERT_TRUE(result.ok()) << result.error().message;
            const auto& read = result.value();
            const auto* saved = sourceOf(read).find(core::EntityId{kLeader});
            ASSERT_NE(saved, nullptr);
            const auto& groups = read.groups.groups;
            if (state == Annotation::Readable) {
                EXPECT_TRUE(saved->decoded);
                EXPECT_EQ(valuesOf(groups, "LEADER", 340),
                          (std::vector<std::string>{handleText(handle)}));
                EXPECT_EQ(valuesOf(groups, "LEADER", 40), (std::vector<std::string>{"7.5"}));
                EXPECT_EQ(valuesOf(groups, "LEADER", 41), (std::vector<std::string>{"34.0"}));
            } else {
                EXPECT_EQ(saved->decoded, state == Annotation::None);
                EXPECT_TRUE(valuesOf(groups, "LEADER", 40).empty());
                EXPECT_TRUE(valuesOf(groups, "LEADER", 41).empty());
                if (state != Annotation::None) {
                    const auto warning = warningOf(read, "object 30 (LEADER) kept as DWG data: ");
                    EXPECT_FALSE(warning.empty());
                    const auto raw = read.result.document.rawEntities();
                    const auto found = std::ranges::find_if(
                        raw, [](const auto& item) { return item.id.value == kLeader; });
                    ASSERT_NE(found, raw.end());
                    EXPECT_TRUE(found->groups.empty());
                }
            }
        }
    }
}

TEST(DwgRead, ControlCharactersAndCaretsCanBeWrittenInTheDxf) {
    constexpr std::uint64_t kApplication = 0x11;
    constexpr std::uint64_t kStyle = 0x12;
    constexpr std::uint64_t kLayer = 0x13;
    DwgBuild file = emptyFile();
    AppidRecord application;
    application.common.object = commonObject(kApplication, 0);
    application.common.name = "APP^V1";
    file.objects.push_back(objectOf(kApplication, number(FixedType::Appid), application));
    file.objects.push_back(record(FixedType::Style, kStyle, "Standard"));
    file.objects.push_back(
        record(FixedType::Layer, kLayer, "LAYER^V1", {{70, "0"}, {62, "7"}, {6, "Continuous"}}));
    MTextEntity text;
    text.common = commonEntity(0x20, kModel, kLayer);
    XdataItem layer;
    layer.code = XdataItem::kLayer;
    layer.handle = kLayer;
    XdataItem note;
    note.text = "C\\U+000AD";
    text.common.object.xdata = {{{5, kApplication}, {layer, note}}};
    text.text.height = 2.5;
    text.text.value = "A\\U+000AB";
    text.text.style = {5, kStyle};
    file.objects.push_back(objectOf(0x20, number(FixedType::Mtext), text));

    const DwgRead read = readSample(file);
    EXPECT_EQ(read.result.report.warnings, Warnings{});
    const auto written = writeDxf(read.result.document, DxfVersion::R2018);
    ASSERT_TRUE(written.ok()) << written.error().message;
    const auto again = readGroups(written.value());
    ASSERT_TRUE(again.ok()) << again.error().message;
    for (const auto& groups : {read.groups.groups, again.value().groups}) {
        using Values = std::vector<std::string>;
        EXPECT_EQ(valuesOf(groups, "APPID", 2).back(), "APP^ V1");
        EXPECT_EQ(valuesOf(groups, "LAYER", 2).back(), "LAYER^ V1");
        EXPECT_EQ(valuesOf(groups, "MTEXT", 8), Values{"LAYER^ V1"});
        EXPECT_EQ(valuesOf(groups, "MTEXT", 1001), Values{"APP^ V1"});
        EXPECT_EQ(valuesOf(groups, "MTEXT", 1003), Values{"LAYER^ V1"});
        EXPECT_EQ(valuesOf(groups, "MTEXT", 1), Values{"A^JB"});
        EXPECT_EQ(valuesOf(groups, "MTEXT", 1000), Values{"C^JD"});
    }
}

// ---------------------------------------------------------------------------
// The whole file
// ---------------------------------------------------------------------------

/// The object C of the registered class.
SampleObject sampleObject(std::int16_t created = 0) {
    SampleObject sample;
    sample.common = commonObject(0xC, 0);
    sample.groups = {{100, "AcDbSample"}, {290, "1"}};
    sample.created = created;
    return sample;
}

/// An object of a registered class, one of another class and one broken.
DwgBuild threeObjects(std::int16_t created = 0) {
    DwgBuild file;
    file.maintenanceVersion = 4;
    DwgClass sample;
    sample.number = kSampleClass;
    sample.dxfName = "SAMPLE";
    DwgClass other;
    other.number = kUnknownClass;
    other.dxfName = "OTHER";
    file.classes = {sample, other};
    file.objects.push_back(objectOf(0xC, kSampleClass, sampleObject(created)));
    file.objects.push_back(objectOf(0xD, kUnknownClass, commonObject(0xD, 0)));
    file.objects.push_back(objectOf(0xE, kSampleClass, commonObject(0xE, 0)));
    file.otherSections = {{"AcDb:Preview", {1, 2, 3, 4}}};
    return file;
}

TEST(DwgRead, GivesTheGroupsAndTheBitsOfEveryObject) {
    const DwgBuild file = threeObjects();
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(read.result.report.raw, (Counts{{"OTHER", 1}, {"SAMPLE", 1}}));
    ASSERT_EQ(read.result.report.warnings.size(), 1U);
    const std::string& warning = read.result.report.warnings.front();
    EXPECT_TRUE(warning.starts_with("object E (SAMPLE) kept as DWG data: ")) << warning;
    EXPECT_EQ(warning.find("damaged DWG file"), std::string::npos) << warning;

    core::RawGroups expected{
        {0, "SECTION"},       {2, "HEADER"}, {9, "$ACADVER"},     {1, "AC1032"},
        {9, "$ACADMAINTVER"}, {90, "0"},     {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"},
        {9, "$HANDSEED"},     {5, "F"},      {0, "ENDSEC"},       {0, "SECTION"},
        {2, "CLASSES"},
    };
    const auto classes = classGroups(file.classes);
    expected.insert(expected.end(), classes.begin(), classes.end());
    const core::RawGroups rest{
        {0, "ENDSEC"},       {0, "SECTION"}, {2, "TABLES"},  {0, "ENDSEC"},   {0, "SECTION"},
        {2, "BLOCKS"},       {0, "ENDSEC"},  {0, "SECTION"}, {2, "ENTITIES"}, {0, "ENDSEC"},
        {0, "SECTION"},      {2, "OBJECTS"}, {0, "SAMPLE"},  {5, "C"},        {330, "0"},
        {100, "AcDbSample"}, {290, "1"},     {0, "ENDSEC"},  {0, "EOF"},
    };
    expected.insert(expected.end(), rest.begin(), rest.end());
    EXPECT_EQ(read.groups.groups, expected);
    EXPECT_EQ(read.groups.lines, std::vector<std::size_t>(expected.size(), 0));
    EXPECT_EQ(read.groups.version, "AC1032");
    EXPECT_EQ(read.groups.codePage, "ANSI_1252");

    const auto& raw = read.result.document.raw();
    EXPECT_EQ(raw.version, "AC1032");
    const core::DwgSource& dwg = sourceOf(read);
    EXPECT_EQ(dwg.version, "AC1032");
    EXPECT_EQ(dwg.maintenanceVersion, 4);
    EXPECT_EQ(dwg.header, file.header);
    EXPECT_EQ(dwg.classes, testing::classesSection(file.classes, true));
    EXPECT_EQ(dwg.sections, (std::vector<core::DwgSection>{{"AcDb:Preview", {1, 2, 3, 4}}}));
    EXPECT_EQ(dwg.objects[1].dxfName, "OTHER");
}

TEST(DwgRead, ReadsTheThreeVersions) {
    for (const auto& [name, version] :
         {std::pair{"AC1024", Version::AC1024}, std::pair{"AC1027", Version::AC1027},
          std::pair{"AC1032", Version::AC1032}}) {
        SCOPED_TRACE(name);
        DwgBuild file = threeObjects();
        file.version = name;
        file.objects = {objectOf(0xC, kSampleClass, sampleObject(), version)};
        const DwgRead read = readSample(file);
        EXPECT_EQ(read.groups.version, name);
        EXPECT_TRUE(read.result.report.raw.empty());
        EXPECT_TRUE(recodeSample(file).empty());
    }
}

TEST(DwgRead, TheObjectsOnlyOfTheDxfTakeNewHandles) {
    const DwgRead read = readSample(threeObjects(2));
    const auto& groups = read.groups.groups;
    const core::RawGroups expected{{0, "CREATED"}, {5, "F"},  {330, "0"},
                                   {0, "CREATED"}, {5, "10"}, {330, "0"}};
    const auto created = std::ranges::search(groups, expected);
    ASSERT_FALSE(created.empty());
    EXPECT_EQ(*(created.begin() - 1), (core::RawGroup{290, "1"}));  // after the object C
    const auto seed = std::ranges::find(groups, core::RawGroup{9, "$HANDSEED"});
    ASSERT_NE(seed, groups.end());
    EXPECT_EQ(*(seed + 1), (core::RawGroup{5, "11"}));
    EXPECT_GE(read.result.document.nextId(), 0x11U);
    EXPECT_EQ(sourceOf(read).objects.size(), 3U);
}

TEST(DwgRead, KeepsRawAnObjectWithTheHandleOfAnother) {
    DwgBuild file = emptyFile();
    file.objects.push_back(line(0x20, kModel));
    file.objects.back().handle = 0x21;
    const DwgRead read = readSample(file);
    EXPECT_EQ(read.result.report.warnings,
              (Warnings{"object 21 (LINE) kept as DWG data: its data have the handle 20"}));
    EXPECT_EQ(inOrder(read.result.document), "21 LINE");
}

TEST(DwgRead, FindsTheSpacesByNameWithoutTheirControl) {
    DwgBuild file = emptyFile();
    file.objects[0] = unreadable(FixedType::BlockControl, kBlockControl);
    file.objects.push_back(line(0x20, kModel));
    file.objects.push_back(brokenEntity(FixedType::Line, commonEntity(0x21, kPaper)));
    const DwgRead read = readSample(file);
    EXPECT_EQ(inOrder(read.result.document), "20, 21 LINE");
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{kPaper, {{0x21, "LINE"}}}}));
}

/// The two spaces and the layout 95, all without a control object that can be
/// read: 95 is the active one, and lists `active`; 6C lists `other`. Both
/// layouts are named *Paper_Space, as in the DWG, and the BLOCK and the ENDBLK
/// of the active one have its mode, as in the files of AutoCAD.
DwgBuild fileWithoutControl(Owned active, Owned other = {}) {
    DwgBuild file;
    file.objects.push_back(unreadable(FixedType::BlockControl, kBlockControl));
    file.objects.push_back(
        record(FixedType::Layer, kLayerZero, "0", {{70, "0"}, {62, "7"}, {6, "Continuous"}}));
    addBlock(file, kModel, "*Model_Space");
    addBlock(file, kPaper, "*Paper_Space", std::move(other));
    addBlock(file, kOtherLayout, "*Paper_Space", std::move(active));
    for (auto& object : file.objects) {
        if (object.handle == kOtherLayout + 1 || object.handle == kOtherLayout + 2) {
            object = brokenEntity(static_cast<FixedType>(object.type),
                                  commonEntity(object.handle, kPaper));
        }
    }
    return file;
}

/// A CIRCLE, which is not registered, of the layout `owner` that is not the
/// active one: with its handle, whatever the layout.
ObjectBuild circleOfLayout(std::uint64_t handle, std::uint64_t owner) {
    CommonEntity common = commonEntity(handle, owner);
    common.object.owner = {4, owner};
    common.mode = CommonEntity::kOwned;
    return brokenEntity(FixedType::Circle, common);
}

/// A CIRCLE with the mode of the active layout.
ObjectBuild circleOfActiveLayout(std::uint64_t handle) {
    return brokenEntity(FixedType::Circle, commonEntity(handle, kPaper));
}

TEST(DwgRead, TheListOfALayoutTellsTheActiveOneWithoutTheirControl) {
    DwgBuild file = fileWithoutControl({0x21});
    file.objects.push_back(circleOfLayout(0x20, kPaper));
    file.objects.push_back(circleOfActiveLayout(0x21));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(inOrder(read.result.document), "21 CIRCLE");
    EXPECT_EQ(read.result.report.unhandled, (Counts{{"CIRCLE", 1}}));
    EXPECT_EQ(read.rawByOwner,
              (RawByOwner{{kPaper, {{0x20, "CIRCLE"}}}, {kOtherLayout, {{0x21, "CIRCLE"}}}}));
}

TEST(DwgRead, TheListOfTheActiveLayoutIsEnoughAlone) {
    // Nothing else says that the first layout is not the active one.
    DwgBuild file = fileWithoutControl({0x21});
    file.objects.push_back(circleOfActiveLayout(0x21));
    const DwgRead read = readSample(file);
    EXPECT_EQ(inOrder(read.result.document), "21 CIRCLE");
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{kOtherLayout, {{0x21, "CIRCLE"}}}}));
}

TEST(DwgRead, ALayoutThatOwnsItsEntitiesIsNotTheActiveOne) {
    // No list, as while the block records are not decoded.
    DwgBuild file = fileWithoutControl({});
    file.objects.push_back(circleOfLayout(0x20, kPaper));
    file.objects.push_back(circleOfActiveLayout(0x21));
    const DwgRead read = readSample(file);
    EXPECT_EQ(inOrder(read.result.document), "21 CIRCLE");
    EXPECT_EQ(read.result.report.unhandled, (Counts{{"CIRCLE", 1}}));
    EXPECT_EQ(read.rawByOwner,
              (RawByOwner{{kPaper, {{0x20, "CIRCLE"}}}, {kOtherLayout, {{0x21, "CIRCLE"}}}}));
}

TEST(DwgRead, AListDoesNotTakeAnEntityFromTheLayoutThatItsDataName) {
    // The active layout lists 20 too, whose data name the other one; only the
    // list tells where 21 is.
    DwgBuild file = fileWithoutControl({0x20, 0x21});
    file.objects.push_back(circleOfLayout(0x20, kPaper));
    file.objects.push_back(unreadable(FixedType::Circle, 0x21));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(inOrder(read.result.document), "21 CIRCLE");
    EXPECT_EQ(read.result.report.unhandled, (Counts{{"CIRCLE", 1}}));
    EXPECT_EQ(read.rawByOwner,
              (RawByOwner{{kPaper, {{0x20, "CIRCLE"}}}, {kOtherLayout, {{0x21, "CIRCLE"}}}}));
}

TEST(DwgRead, AListDoesNotMakeActiveALayoutThatOwnsItsEntities) {
    // The other layout lists 21, of the active one; but the data of 20 name
    // the other layout as its owner.
    DwgBuild file = fileWithoutControl({0x22}, {0x20, 0x21});
    file.objects.push_back(circleOfLayout(0x20, kPaper));
    file.objects.push_back(circleOfActiveLayout(0x21));
    file.objects.push_back(unreadable(FixedType::Circle, 0x22));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    // 21, which the list of the active layout does not name, goes last.
    EXPECT_EQ(inOrder(read.result.document), "22 CIRCLE, 21 CIRCLE");
    EXPECT_EQ(read.result.report.unhandled, (Counts{{"CIRCLE", 2}}));
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{kPaper, {{0x20, "CIRCLE"}}},
                                           {kOtherLayout, {{0x22, "CIRCLE"}, {0x21, "CIRCLE"}}}}));
}

TEST(DwgRead, AListTellsTheLayoutOfAnEntityWhoseOwnerIsNotInTheFile) {
    // The list of the other layout stands in for the owner of 20.
    DwgBuild file = fileWithoutControl({0x21}, {0x20});
    file.objects.push_back(circleOfLayout(0x20, 0xFF));
    file.objects.push_back(unreadable(FixedType::Circle, 0x21));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(inOrder(read.result.document), "21 CIRCLE");
    EXPECT_EQ(read.rawByOwner,
              (RawByOwner{{kPaper, {{0x20, "CIRCLE"}}}, {kOtherLayout, {{0x21, "CIRCLE"}}}}));
}

// ---------------------------------------------------------------------------
// The place of the raw entities
// ---------------------------------------------------------------------------

TEST(DwgRead, TheRawEntitiesHaveTheirPlace) {
    DwgBuild file = emptyFile();
    addBlock(file, kOtherLayout, "*Paper_Space0");
    addBlock(file, 0x40, "PIN");
    // CIRCLE is not registered.
    const auto circle = [](std::uint64_t handle, std::uint64_t owner) {
        return brokenEntity(FixedType::Circle, commonEntity(handle, owner));
    };
    file.objects.push_back(line(0x20, kModel));
    file.objects.push_back(circle(0x21, kModel));
    file.objects.push_back(line(0x22, kModel));
    file.objects.push_back(circle(0x23, kPaper));
    file.objects.push_back(circle(0x24, kOtherLayout));
    file.objects.push_back(circle(0x25, 0x40));
    file.objects.push_back(unreadable(FixedType::Circle, 0x26));
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(inOrder(read.result.document), "20, 21 CIRCLE, 22, 23 CIRCLE");
    EXPECT_EQ(read.result.report.unhandled, (Counts{{"CIRCLE", 2}}));
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{0, {{0x26, "CIRCLE"}}},
                                           {0x40, {{0x25, "CIRCLE"}}},
                                           {kPaper, {{0x23, "CIRCLE"}}},
                                           {kModel, {{0x21, "CIRCLE"}}},
                                           {kOtherLayout, {{0x24, "CIRCLE"}}}}));
    EXPECT_EQ(read.result.report.warnings,
              (Warnings{"object 26 (CIRCLE) kept as DWG data: its owner cannot be read"}));
    // The model space, the two layouts and the unknown one.
    EXPECT_EQ(sourceOf(read).rawDwgLayers.size(), 4U);
}

TEST(DwgRead, TheListOfABlockTiesAnEntityThatCannotBeRead) {
    DwgBuild file = emptyFile({0x20, 0x21});
    file.objects.push_back(line(0x20, kModel));
    file.objects.push_back(unreadable(FixedType::Circle, 0x21));
    const DwgRead read = readSample(file);
    EXPECT_EQ(inOrder(read.result.document), "20, 21 CIRCLE");
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{kModel, {{0x21, "CIRCLE"}}}}));
    EXPECT_EQ(read.result.report.warnings, Warnings{});
}

TEST(DwgRead, TheEntitiesOfABlockWithoutItsEndStayRaw) {
    DwgBuild file = emptyFile();
    addBlock(file, 0x40, "PIN");
    file.objects.back() = brokenEntity(FixedType::Endblk, commonEntity(0x42, 0x40));
    file.objects.push_back(line(0x20, 0x40));
    addBlock(file, 0x50, "HEAD");
    file.objects.pop_back();  // no ENDBLK at all
    const DwgRead read = readSample(file);
    expectEveryObject(file, read);
    EXPECT_EQ(warningOf(read, "object 20 "),
              "object 20 (LINE) kept as DWG data: ENDBLK 42 cannot be read");
    EXPECT_EQ(warningOf(read, "object 41 "),
              "object 41 (BLOCK) kept as DWG data: ENDBLK 42 cannot be read");
    EXPECT_EQ(warningOf(read, "object 51 "),
              "object 51 (BLOCK) kept as DWG data: its block has no ENDBLK");
    EXPECT_EQ(read.rawByOwner, (RawByOwner{{0x40, {{0x20, "LINE"}}}}));
    EXPECT_EQ(read.result.document.blocks().find("PIN"), nullptr);
}

// ---------------------------------------------------------------------------
// The material of an entity (docs/tappe/0.8.3/PT14-blocchi.md, point 5)
// ---------------------------------------------------------------------------

/// What a MATERIAL begins with.
struct SampleMaterial {
    CommonObject common;
    std::string name;
};

template <class Io>
void describe(Io& io, SampleMaterial& material) {
    describe(io, material.common);
    io.text(material.name, kNoDxf);
}

TEST(DwgRead, TheMaterialNamedByLayerIsNotInTheDxf) {
    constexpr std::uint16_t kMaterialClass = 502;
    DwgBuild file = emptyFile();
    DwgClass material;
    material.number = kMaterialClass;
    material.dxfName = "MATERIAL";
    file.classes = {material};
    const auto add = [&file](std::uint64_t handle, const std::string& name) {
        file.objects.push_back(
            objectOf(handle, kMaterialClass, SampleMaterial{commonObject(handle, 0), name}));
    };
    add(0x97, "ByLayer");
    add(0x98, "BYLAYER");
    add(0x99, "Global");
    add(0x9A, "ByLayer2");
    // The name of 9B cannot be read, and 9C is not in the file.
    file.objects.push_back(objectOf(0x9B, kMaterialClass, commonObject(0x9B, 0)));
    for (std::uint64_t index = 0; index < 6; ++index) {
        CommonEntity common = commonEntity(0x20 + index, kModel);
        common.materialFlags = CommonEntity::kWithHandle;
        common.material = {5, 0x97 + index};
        file.objects.push_back(entity(FixedType::Line, common, lineGroups()));
    }
    const DwgRead read = readSample(file);
    EXPECT_EQ(inOrder(read.result.document), "20, 21, 22, 23, 24, 25");
    std::vector<std::string> materials;
    std::string line;
    for (const auto& group : read.groups.groups) {
        if (group.code == 5) {
            line = group.value;
        } else if (group.code == 347) {
            materials.push_back(line + " " + group.value);
        }
    }
    EXPECT_EQ(materials, (std::vector<std::string>{"22 99", "23 9A", "24 9B", "25 9C"}));
    // It is a rule of the groups alone: the bits stay, and so do the materials.
    EXPECT_TRUE(recodeSample(file).empty());
    EXPECT_EQ(read.result.report.raw, (Counts{{"MATERIAL", 5}, {"TABLE", 1}}));
}

// ---------------------------------------------------------------------------
// readDwg and recodeDwg
// ---------------------------------------------------------------------------

TEST(DwgRead, ReadDwgGivesTheResultOfReadDwgFull) {
    DwgBuild file = threeObjects();
    file.objects.push_back(brokenEntity(FixedType::Line, commonEntity(0x20, kModel)));
    const std::string bytes = file.build();
    const auto full = readDwgFull(bytes);
    const auto read = readDwg(bytes);
    ASSERT_TRUE(full.ok());
    ASSERT_TRUE(read.ok());
    const auto& a = full.value().result;
    const auto& b = read.value();
    EXPECT_EQ(a.document.raw(), b.document.raw());
    EXPECT_EQ(inOrder(a.document), "20 LINE");
    EXPECT_EQ(inOrder(b.document), "20 LINE");
    EXPECT_EQ(a.report.raw, b.report.raw);
    EXPECT_EQ(a.report.unhandled, b.report.unhandled);
    EXPECT_EQ(a.report.warnings, b.report.warnings);
    const DwgTimes& times = full.value().times;
    EXPECT_GT(times.container.count(), 0);
    EXPECT_GT(times.decoding.count(), 0);
    EXPECT_GT(times.groups.count(), 0);
    EXPECT_GT(times.assembly.count(), 0);
}

TEST(DwgRead, RecodeFindsTheBitThatDiffers) {
    DwgBuild file = threeObjects();
    EXPECT_TRUE(recodeSample(file).empty());
    // The owner with a byte of zeros that its handle does not need: 4.2.0000
    // instead of 4.0.
    BitWriter handles;
    handles.writeRC(0x42);
    handles.writeRC(0);
    handles.writeRC(0);
    file.objects[0].handles = handles;
    const std::vector<RecodeDifference> expected{{0xC, "SAMPLE", "handles", 6}};
    EXPECT_EQ(recodeSample(file), expected);
    const std::array<std::string, 2> asked{"LINE", "SAMPLE"};
    EXPECT_EQ(recodeSample(file, asked), expected);
    EXPECT_TRUE(recodeSample(file, std::span{asked}.first(1)).empty());
    // A bit of the data after what the description reads.
    file = threeObjects();
    const std::uint64_t end = file.objects[0].data.position();
    file.objects[0].data.writeB(true);
    EXPECT_EQ(recodeSample(file), (std::vector<RecodeDifference>{{0xC, "SAMPLE", "data", end}}));
}

TEST(DwgRead, RecodeTriesTheObjectsWithoutGroupsToo) {
    // The line 20 can be read, the layer that it names cannot.
    DwgBuild file = emptyFile();
    file.objects.push_back(brokenRecord(FixedType::Layer, 0x12));
    ObjectBuild built = line(0x20, kModel, 0x12);
    const std::uint64_t end = built.data.position();
    built.data.writeB(false);
    file.objects.push_back(std::move(built));
    EXPECT_EQ(recodeSample(file), (std::vector<RecodeDifference>{{0x20, "LINE", "data", end}}));
}

TEST(DwgRead, RefusesAFileWithoutItsSections) {
    const DwgBuild file;
    const auto without = [&file](std::string_view missing) {
        auto [objects, map] = file.objectSections();
        std::vector<std::pair<std::string, testing::Bytes>> sections{
            {"AcDb:Header", file.header},
            {"AcDb:Classes", testing::classesSection({}, true)},
            {"AcDb:Handles", std::move(map)},
            {"AcDb:AcDbObjects", std::move(objects)}};
        std::erase_if(sections,
                      [missing](const auto& section) { return section.first == missing; });
        return file.container(sections);
    };
    EXPECT_TRUE(readDwg(without("")).ok());
    for (const std::string name :
         {"AcDb:Header", "AcDb:Classes", "AcDb:Handles", "AcDb:AcDbObjects"}) {
        const Error expected{Error::Kind::Malformed, 0,
                             "damaged DWG file: section " + name + " is missing"};
        const auto read = readDwg(without(name));
        ASSERT_FALSE(read.ok()) << name;
        EXPECT_EQ(read.error(), expected);
        const auto recoded = tg::io::recodeDwg(without(name), {});
        ASSERT_FALSE(recoded.ok()) << name;
        EXPECT_EQ(recoded.error(), expected);
    }
}

TEST(DwgRead, RefusesAHandleWithoutRoomAfterIt) {
    DwgBuild file;
    file.objects.push_back(unreadable(FixedType::Line, std::uint64_t{1} << 63U));
    const auto read = readDwg(file.build());
    ASSERT_FALSE(read.ok());
    EXPECT_EQ(read.error().message, "damaged DWG file: the handle map is damaged");
}

TEST(DwgHeader, NamesTheCodePages) {
    constexpr auto kNames = std::to_array<std::string_view>({
        "ascii",     "iso8859-1", "iso8859-2", "iso8859-3", "iso8859-4",  // 5
        "iso8859-5", "iso8859-6", "iso8859-7", "iso8859-8", "iso8859-9",  // 10
        "dos437",    "dos850",    "dos852",    "dos855",    "dos857",     // 15
        "dos860",    "dos861",    "dos863",    "dos864",    "dos865",     // 20
        "dos869",    "dos932",    "mac-roman", "big5",      "ksc5601",    // 25
        "johab",     "dos866",    "ANSI_1250", "ANSI_1251", "ANSI_1252",  // 30
        "gb2312",    "ANSI_1253", "ANSI_1254", "ANSI_1255", "ANSI_1256",  // 35
        "ANSI_1257", "ANSI_874",  "ANSI_932",  "ANSI_936",  "ANSI_949",   // 40
        "ANSI_950",  "ANSI_1361", "ANSI_1200", "ANSI_1258",               // 44
    });
    std::uint16_t number = 0;
    for (const std::string_view name : kNames) {
        ++number;
        EXPECT_EQ(codePageName(number), name) << number;
    }
    // 0 and the numbers after the last one are no code page.
    EXPECT_EQ(codePageName(0), "ANSI_1252");
    EXPECT_EQ(codePageName(45), "ANSI_1252");
    EXPECT_EQ(codePageName(0xFFFF), "ANSI_1252");
}

}  // namespace
}  // namespace tg::io::dwg
