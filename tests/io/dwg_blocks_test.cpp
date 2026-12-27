// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// DIMSTYLE, BLOCK_RECORD, BLOCK and ENDBLK of the DWG, and the order of the
// blocks and of the entities (docs/tappe/0.8.3/PT14-blocchi.md, "Test
// richiesti"). The values are those of the AutoCAD twins of
// Matleyx78/dxf-test-file at 7cd064d.

#include "dwg/dwg_blocks.hpp"

#include "dwg/dwg_common.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_header_vars.hpp"
#include "dwg/dwg_io.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg/dwg_tables.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "dxf_entities.hpp"
#include "tg/core/document.hpp"
#include "tg/core/dwg_source.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using testing::DwgBuild;
using testing::ObjectBuild;
using testing::objectOf;
using Groups = core::RawGroups;
using Names = std::map<std::uint64_t, std::string>;

struct VersionCase {
    std::string_view name;
    Version version;
    DxfVersion dxf;
};

constexpr std::array<VersionCase, 3> kVersions{{{"AC1024", Version::AC1024, DxfVersion::R2010},
                                                {"AC1027", Version::AC1027, DxfVersion::R2013},
                                                {"AC1032", Version::AC1032, DxfVersion::R2018}}};
constexpr std::uint8_t kSoftOwner = 2;
constexpr std::uint8_t kHardOwner = 3;
constexpr std::uint8_t kSoftPointer = 4;
constexpr std::uint8_t kHardPointer = 5;

std::string num(double value) {
    return formatNumber(value);
}

GroupsContext contextWith(Names names) {
    GroupsContext context;
    context.nameOf = [names = std::move(names)](std::uint64_t handle) {
        const auto found = names.find(handle);
        return found == names.end() ? std::nullopt : std::optional{found->second};
    };
    return context;
}

/// Writes the object in each version, reads it again and checks that nothing
/// changes and nothing is left.
template <class T>
void expectRoundTrip(const T& object, std::uint64_t handle) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        const auto built = objectOf(handle, 0, object, each.version);
        const ObjectBits bits{{built.data.bytes(), 0, built.data.position()},
                              {built.strings.bytes(), 0, built.strings.position()},
                              {built.handles.bytes(), 0, built.handles.position()}};
        BitReader data{built.data.bytes(), 0, built.data.position()};
        BitReader strings{built.strings.bytes(), 0, built.strings.position()};
        BitReader handles{built.handles.bytes(), 0, built.handles.position()};
        const auto read = decodeObject<T>(each.version, handle, data, strings, handles);
        ASSERT_TRUE(read.ok()) << read.error().message;
        EXPECT_EQ(read.value(), object);
        EXPECT_EQ(data.remaining() + strings.remaining() + handles.remaining(), 0U);
        EXPECT_EQ(recodeObject(read.value(), each.version, handle, bits), std::nullopt);
    }
}

/// The object has these groups in each version.
template <class T>
void expectGroups(const T& object, const GroupsContext& context, const Groups& expected) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        const auto described = objectGroups(object, each.version, context);
        EXPECT_EQ(described.unreadableName, std::nullopt);
        EXPECT_EQ(described.groups, expected);
    }
}

CommonTableRecord record(std::uint64_t handle, std::uint64_t owner, std::string name) {
    CommonTableRecord common;
    common.object.handle = {0, handle};
    common.object.owner = {kSoftPointer, owner};
    common.name = std::move(name);
    common.xref = {kHardPointer, 0};
    return common;
}

// ---------------------------------------------------------------------------
// DIMSTYLE
// ---------------------------------------------------------------------------

/// The DIMSTYLE 59 of dwg-quote-2018.
DimStyleRecord iso25() {
    DimStyleRecord style;
    style.common = record(0x59, 0xA, "ISO-25");
    style.dimasz = 2.5;
    style.dimexo = 0.625;
    style.dimdli = 3.75;
    style.dimexe = 1.25;
    style.dimjogang = std::numbers::pi / 2;
    style.dimtih = false;
    style.dimtoh = false;
    style.dimtad = 1;
    style.dimzin = 8;
    style.dimtxt = 2.5;
    style.dimcen = 2.5;
    style.dimaltf = 0.03937007874016;
    style.dimgap = 0.625;
    style.dimaltd = 3;
    style.dimtofl = true;
    style.dimdec = 2;
    style.dimtdec = 2;
    style.dimalttd = 3;
    style.dimdsep = ',';
    style.dimtolj = 0;
    style.dimtzin = 8;
    style.dimtxsty = {kHardPointer, 0x55};
    return style;
}

TEST(DwgBlocks, TheIso25Style) {
    const DimStyleRecord style = iso25();
    expectRoundTrip(style, 0x59);
    expectGroups(style, contextWith({}),
                 {{105, "59"},
                  {330, "A"},
                  {100, "AcDbSymbolTableRecord"},
                  {100, "AcDbDimStyleTableRecord"},
                  {2, "ISO-25"},
                  {70, "0"},
                  {41, num(2.5)},
                  {42, num(0.625)},
                  {43, num(3.75)},
                  {44, num(1.25)},
                  {50, num(90.0)},
                  {73, "0"},
                  {74, "0"},
                  {77, "1"},
                  {78, "8"},
                  {140, num(2.5)},
                  {141, num(2.5)},
                  {143, num(0.03937007874016)},
                  {147, num(0.625)},
                  {171, "3"},
                  {172, "1"},
                  {271, "2"},
                  {272, "2"},
                  {274, "3"},
                  {278, "44"},
                  {283, "0"},
                  {284, "8"},
                  {340, "55"}});
}

CmColor indexColor(std::uint32_t index) {
    constexpr std::uint32_t kByIndex = 0xc3000000;
    CmColor color;
    color.rgb = kByIndex + index;
    return color;
}

TEST(DwgBlocks, AStyleWithItsOwnValues) {
    // The DIMSTYLE 27A of dwg-quote-2018, without its reactors: other
    // colours, another arrow, no decimal comma.
    DimStyleRecord style = iso25();
    style.common = record(0x27A, 0xA, "DQ-ARCH");
    style.dimscale = 1.15;
    style.dimasz = 2.35;
    style.dimexo = 0.95;
    style.dimexe = 1.65;
    style.dimtad = 0;
    style.dimtxt = 2.85;
    style.dimlfac = 1.25;
    style.dimgap = 0.55;
    style.dimclrd = indexColor(3);
    style.dimclre = indexColor(4);
    style.dimclrt = indexColor(6);
    style.dimdec = 3;
    style.dimdsep = '.';
    style.dimtxsty = {kHardPointer, 0x8E};
    style.dimblk = {kHardPointer, 0x276};
    expectRoundTrip(style, 0x27A);
    expectGroups(style, contextWith({}),
                 {{105, "27A"},
                  {330, "A"},
                  {100, "AcDbSymbolTableRecord"},
                  {100, "AcDbDimStyleTableRecord"},
                  {2, "DQ-ARCH"},
                  {70, "0"},
                  {40, num(1.15)},
                  {41, num(2.35)},
                  {42, num(0.95)},
                  {43, num(3.75)},
                  {44, num(1.65)},
                  {50, num(90.0)},
                  {73, "0"},
                  {74, "0"},
                  {78, "8"},
                  {140, num(2.85)},
                  {141, num(2.5)},
                  {143, num(0.03937007874016)},
                  {144, num(1.25)},
                  {147, num(0.55)},
                  {171, "3"},
                  {172, "1"},
                  {176, "3"},
                  {177, "4"},
                  {178, "6"},
                  {271, "3"},
                  {272, "2"},
                  {274, "3"},
                  {283, "0"},
                  {284, "8"},
                  {340, "8E"},
                  {342, "276"}});
}

/// The AcDb:Header section with these variables. PT12 reads the CRC, which is
/// left at 0.
testing::Bytes headerSection(HeaderVars vars, Version version, std::uint8_t maintenanceVersion) {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
    BitOut out(version, 0, data, strings, handles);
    describe(out, vars);
    testing::appendStrings(data, strings);
    BitWriter body;
    body.writeRL(static_cast<std::int32_t>(data.position()) + 32);
    testing::appendBits(body, data);
    testing::appendBits(body, handles);
    testing::pad(body);
    BitWriter section;
    section.writeSN({0xCF, 0x7B, 0x1F, 0x23, 0xFD, 0xDE, 0x38, 0xA9, 0x5F, 0x7C, 0x68, 0xB8, 0x4E,
                     0x6D, 0x33, 0x5F});
    section.writeRL(static_cast<std::int32_t>(body.bytes().size()));
    if (version == Version::AC1032 || maintenanceVersion > 3) {
        section.writeRL(0);
    }
    testing::appendBits(section, body);
    section.writeRS(0);
    section.writeSN({0x30, 0x84, 0xE0, 0xDC, 0x02, 0x21, 0xC7, 0x56, 0xA0, 0x83, 0x97, 0x47, 0xB1,
                     0x92, 0xCC, 0xA0});
    return {section.bytes().begin(), section.bytes().end()};
}

/// The drawing of the test below: ISO-25, which $DIMSTYLE names, and
/// Annotative, as in dwg-entita-base.
DwgBuild fileWithStyles(const VersionCase& version) {
    const auto add = [&version](DwgBuild& file, FixedType type, const auto& object) {
        file.objects.push_back(objectOf(object.common.object.handle.value,
                                        static_cast<std::uint16_t>(type), object, version.version));
    };
    DwgBuild file;
    file.version = version.name;
    LtypeRecord linetype;
    linetype.common = record(0x5D, 0x5, "Continuous");
    add(file, FixedType::Ltype, linetype);
    LayerRecord layer;
    layer.common = record(0x10, 0x2, "0");
    layer.color = indexColor(7);
    layer.linetype = {kHardPointer, 0x5D};
    add(file, FixedType::Layer, layer);
    StyleRecord text;
    text.common = record(0x55, 0x3, "Standard");
    text.font = "txt";
    add(file, FixedType::Style, text);
    add(file, FixedType::Dimstyle, iso25());
    DimStyleRecord annotative;
    annotative.common = record(0x5A, 0xA, "Annotative");
    annotative.dimtxsty = {kHardPointer, 0x55};
    add(file, FixedType::Dimstyle, annotative);

    TableControl<FixedType::DimstyleControl> table;
    table.common.handle = {0, 0xA};
    table.common.owner = {kSoftPointer, 0};
    table.recordCount = 2;
    table.records = {{kSoftOwner, 0x59}, {kSoftOwner, 0x5A}};
    file.objects.push_back(objectOf(0xA, static_cast<std::uint16_t>(FixedType::DimstyleControl),
                                    table, version.version));

    HeaderVars vars;
    vars.first.clayer = {kHardPointer, 0x10};
    vars.first.celtype = {kHardPointer, 0x5D};
    vars.first.textstyle = {kHardPointer, 0x55};
    vars.first.dimstyle = {kHardPointer, 0x59};
    file.header = headerSection(vars, version.version, file.maintenanceVersion);
    return file;
}

/// The names of the records of a table, after its group 70: "2: A, B".
std::string tableOf(const Groups& groups, std::string_view name) {
    const Groups head{{0, "TABLE"}, {2, std::string{name}}};
    auto at = std::ranges::search(groups, head).end();
    std::string text;
    for (; at != groups.end() && *at != core::RawGroup{0, "ENDTAB"}; ++at) {
        if (at->code == 70 && text.empty()) {
            text = std::to_string(parseNumber(at->value).value_or(-1.0));
            text.erase(text.find('.'));
            text += ":";
        } else if (at->code == 2) {
            text += " " + at->value;
        }
    }
    return text;
}

TEST(DwgBlocks, NoStyleIsAddedToThoseOfTheDrawing) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        const auto read = readDwgFull(fileWithStyles(each).build());
        ASSERT_TRUE(read.ok()) << read.error().message;
        EXPECT_EQ(tableOf(read.value().groups.groups, "DIMSTYLE"), "2: ISO-25 Annotative");
        const core::Document& document = read.value().result.document;
        std::vector<std::string> names;
        for (const auto& style : document.dimStyles().styles()) {
            names.push_back(style.name);
        }
        EXPECT_EQ(names, (std::vector<std::string>{"ISO-25", "Annotative"}));
        EXPECT_EQ(document.dimStyles().current(), "ISO-25");

        const auto written = writeDxf(document, each.dxf);
        ASSERT_TRUE(written.ok()) << written.error().message;
        const auto groups = readGroups(written.value());
        ASSERT_TRUE(groups.ok()) << groups.error().message;
        EXPECT_EQ(tableOf(groups.value().groups, "DIMSTYLE"), "2: ISO-25 Annotative");
    }
}

// ---------------------------------------------------------------------------
// BLOCK_RECORD, BLOCK and ENDBLK
// ---------------------------------------------------------------------------

/// The BLOCK_RECORD 99 of dwg-xref-2018.
BlockRecord xrefRecord() {
    BlockRecord block;
    block.common = record(0x99, 0x1, "dwg-xref-parte-2018");
    block.xref = true;
    block.basePoint = {2.35, 1.45, 0.0};
    block.path = "dwg-xref-parte-2018.dwg";
    block.insertMarks = {1, 1, 0};
    block.units = 4;
    block.begin = {kHardOwner, 0x9A};
    block.end = {kHardOwner, 0x9B};
    block.inserts = {{kSoftPointer, 0xA0}, {kSoftPointer, 0xA1}};
    block.layout = {kHardPointer, 0};
    return block;
}

CommonEntity entityOf(std::uint64_t handle, std::uint64_t owner) {
    CommonEntity common;
    common.object.handle = {0, handle};
    common.object.owner = {kSoftPointer, owner};
    common.mode = CommonEntity::kOwned;
    common.layer = {kHardPointer, 0x10};
    return common;
}

TEST(DwgBlocks, TheRecordOfAnXref) {
    const BlockRecord block = xrefRecord();
    expectRoundTrip(block, 0x99);
    expectGroups(block, contextWith({}),
                 {{5, "99"},
                  {330, "1"},
                  {100, "AcDbSymbolTableRecord"},
                  {100, "AcDbBlockTableRecord"},
                  {2, "dwg-xref-parte-2018"},
                  {340, "0"},
                  {102, "{BLKREFS"},
                  {331, "A0"},
                  {331, "A1"},
                  {102, "}"},
                  {70, "4"},
                  {280, "1"},
                  {281, "0"}});
}

TEST(DwgBlocks, ARecordWithEntitiesAndAPreview) {
    BlockRecord block;
    block.common = record(0x40, 0x1, "PIN");
    block.hasAttributes = true;
    block.entityCount = 2;
    block.entities = {{kHardOwner, 0x43}, {kHardOwner, 0x42}};
    block.description = "A pin";
    block.previewSize = 3;
    block.preview = {0x01, 0xAB, 0xFF};
    block.explodable = false;
    block.scaling = 1;
    expectRoundTrip(block, 0x40);
    expectGroups(block, contextWith({}),
                 {{5, "40"},
                  {330, "1"},
                  {100, "AcDbSymbolTableRecord"},
                  {100, "AcDbBlockTableRecord"},
                  {2, "PIN"},
                  {340, "0"},
                  {310, "01ABFF"},
                  {70, "0"},
                  {280, "0"},
                  {281, "1"}});
    EXPECT_EQ(ownedObjects(block), (std::vector<std::uint64_t>{0x43, 0x42}));
}

TEST(DwgBlocks, TheFlagsOfABlock) {
    BlockRecord block;
    EXPECT_EQ(block.blockFlags(), 0);
    block.anonymous = true;
    EXPECT_EQ(block.blockFlags(), 1);
    block.hasAttributes = true;
    EXPECT_EQ(block.blockFlags(), 3);
    block = xrefRecord();
    EXPECT_EQ(block.blockFlags(), 36);
    block.unloaded = true;
    EXPECT_EQ(block.blockFlags(), 4);
    block.unloaded = false;
    block.overlay = true;  // the A2 of dwg-xref-2018
    EXPECT_EQ(block.blockFlags(), 44);
}

TEST(DwgBlocks, TheFlagsOfABlockThatDependsOnAnXref) {
    BlockRecord block;
    block.common.xrefIndex = 0x100;
    EXPECT_EQ(block.blockFlags(), 16);
    block.hasAttributes = true;
    EXPECT_EQ(block.blockFlags(), 18);
    // With the xref that it comes from, as the records of the other tables.
    block.common.xref = {kHardPointer, 0x99};
    EXPECT_EQ(block.blockFlags(), 50);
    // An xref inside an xref: the bit 32 is there once.
    block = xrefRecord();
    block.common.xrefIndex = 0x100;
    EXPECT_EQ(block.blockFlags(), 52);
    block.common.xref = {kHardPointer, 0x99};
    EXPECT_EQ(block.blockFlags(), 52);
}

TEST(DwgBlocks, TheBlockOfAnXref) {
    BlockBegin begin{entityOf(0x9A, 0x99), "dwg-xref-parte-2018"};
    expectRoundTrip(begin, 0x9A);
    BlockRecord block = xrefRecord();
    GroupsContext context = contextWith({{0x10, "0"}, {0x99, begin.name}});
    context.blockData = [&block](std::uint64_t record) {
        return record == 0x99 ? std::optional{blockData(block)} : std::nullopt;
    };
    Groups expected{{5, "9A"},
                    {330, "99"},
                    {100, "AcDbEntity"},
                    {8, "0"},
                    {100, "AcDbBlockBegin"},
                    {2, "dwg-xref-parte-2018"},
                    {70, "36"},
                    {10, num(2.35)},
                    {20, num(1.45)},
                    {30, num(0.0)},
                    {3, "dwg-xref-parte-2018"},
                    {1, "dwg-xref-parte-2018.dwg"}};
    expectGroups(begin, context, expected);
    // Only a description that is not empty has its group.
    block.description = "A part";
    expected.push_back({4, "A part"});
    expectGroups(begin, context, expected);

    const BlockEnd end{entityOf(0x9B, 0x99)};
    expectRoundTrip(end, 0x9B);
    expectGroups(end, context,
                 {{5, "9B"}, {330, "99"}, {100, "AcDbEntity"}, {8, "0"}, {100, "AcDbBlockEnd"}});

    // Without its record there is no BLOCK.
    begin.common.object.owner.value = 0x98;
    EXPECT_EQ(objectGroups(begin, Version::AC1032, context).unreadableName, 0x98U);
}

// ---------------------------------------------------------------------------
// The order
// ---------------------------------------------------------------------------

/// A LINE, which is not in the registry yet; CIRCLE stays raw.
struct SampleLine {
    CommonEntity common;
    Point3 start{};
    Point3 end{1.0, 0.0, 0.0};
};

template <class Io>
void describe(Io& io, SampleLine& line) {
    describe(io, line.common);
    io.subclass("AcDbLine");
    io.bd3(line.start, 10);
    io.bd3(line.end, 11);
}

std::span<const ObjectType> typesWithLine() {
    static const std::vector<ObjectType> kTypes = [] {
        std::vector<ObjectType> types(objectTypes().begin(), objectTypes().end());
        std::erase_if(types, [](const ObjectType& type) { return type.fixed == FixedType::Line; });
        types.push_back(fixedType<SampleLine>(FixedType::Line, DxfSection::Entities));
        return types;
    }();
    return kTypes;
}

constexpr std::uint64_t kModel = 0x70;
constexpr std::uint64_t kPaper = 0x6C;
constexpr std::uint64_t kOtherLayout = 0x74;
constexpr std::uint64_t kOuter = 0x50;
constexpr std::uint64_t kDimension = 0x40;

class OrderedFile {
public:
    template <class T>
    void add(std::uint64_t handle, FixedType type, T object) {
        file.objects.push_back(
            objectOf(handle, static_cast<std::uint16_t>(type), std::move(object)));
    }

    /// The common data of an entity: the two spaces are in the mode.
    static CommonEntity common(std::uint64_t handle, std::uint64_t owner) {
        CommonEntity result = entityOf(handle, owner);
        if (owner == kModel || owner == kPaper) {
            result.object.owner = {};
            result.mode = owner == kModel ? CommonEntity::kModelSpace : CommonEntity::kPaperSpace;
        }
        return result;
    }

    /// The BLOCK_RECORD `owner` named `stored`, its BLOCK owner + 1 named
    /// `name` and its ENDBLK owner + 2; and its entities, those of `raw` as
    /// CIRCLE.
    void addBlock(std::uint64_t owner, std::string stored, std::string name,
                  const std::vector<std::uint64_t>& entities,
                  const std::vector<std::uint64_t>& raw = {}) {
        BlockRecord block;
        block.common = record(owner, 0x1, std::move(stored));
        block.entityCount = static_cast<std::int32_t>(entities.size());
        for (const std::uint64_t entity : entities) {
            block.entities.push_back({kHardOwner, entity});
            if (std::ranges::find(raw, entity) == raw.end()) {
                add(entity, FixedType::Line, SampleLine{common(entity, owner)});
            } else {
                add(entity, FixedType::Circle, common(entity, owner));
            }
        }
        add(owner, FixedType::BlockHeader, block);
        add(owner + 1, FixedType::Block, BlockBegin{common(owner + 1, owner), std::move(name)});
        add(owner + 2, FixedType::Endblk, BlockEnd{common(owner + 2, owner)});
    }

    DwgBuild file;
};

/// Two spaces, another layout, a block and the block of a dimension: no list
/// is in the order of the handles.
DwgBuild orderedFile() {
    OrderedFile drawing;
    TableControl<FixedType::BlockControl> table;
    table.common.handle = {0, 0x1};
    table.common.owner = {kSoftPointer, 0};
    table.recordCount = 3;
    table.records = {{kSoftOwner, kOtherLayout}, {kSoftOwner, kOuter}, {kSoftOwner, kDimension}};
    table.fixedRecords = {Handle{kHardOwner, kModel}, Handle{kHardOwner, kPaper}};
    drawing.add(0x1, FixedType::BlockControl, table);
    LtypeRecord linetype;
    linetype.common = record(0x5D, 0x5, "Continuous");
    drawing.add(0x5D, FixedType::Ltype, linetype);
    LayerRecord layer;
    layer.common = record(0x10, 0x2, "0");
    layer.linetype = {kHardPointer, 0x5D};
    drawing.add(0x10, FixedType::Layer, layer);
    drawing.addBlock(kDimension, "*D", "*D1", {0x81, 0x80});
    drawing.addBlock(kOuter, "OUTER", "OUTER", {0x86, 0x85, 0x84}, {0x85});
    drawing.addBlock(kPaper, "*Paper_Space", "*Paper_Space", {0x91, 0x90});
    drawing.addBlock(kModel, "*Model_Space", "*Model_Space", {0x22, 0x21, 0x20}, {0x21});
    drawing.addBlock(kOtherLayout, "*Paper_Space", "*Paper_Space0", {0x34, 0x33});
    return drawing.file;
}

DwgRead readOrdered(const DwgBuild& file) {
    auto read = readDwgFull(file.build(), typesWithLine());
    if (!read.ok()) {
        ADD_FAILURE() << read.error().message;
        return {};
    }
    return std::move(read).value();
}

/// The objects of a section: "BLOCK 71 *Model_Space, LINE 24 67".
std::string sectionOf(const Groups& groups, std::string_view name) {
    const Groups head{{0, "SECTION"}, {2, std::string{name}}};
    auto at = std::ranges::search(groups, head).end();
    std::string text;
    for (; at != groups.end() && *at != core::RawGroup{0, "ENDSEC"}; ++at) {
        if (at->code == 0) {
            text += (text.empty() ? "" : ", ") + at->value;
        } else if (at->code == 5 || at->code == 2) {
            text += " " + at->value;
        } else if (at->code == 67) {
            text += " 67";
        }
    }
    return text;
}

/// The entities of the document in the order of the drawing.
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

TEST(DwgBlocks, TheBlocksAndTheEntitiesAreInTheOrderOfTheLists) {
    // The objects stand in the file in one order, and backwards.
    for (const bool backwards : {false, true}) {
        SCOPED_TRACE(backwards);
        DwgBuild file = orderedFile();
        if (backwards) {
            std::ranges::reverse(file.objects);
        }
        const DwgRead read = readOrdered(file);
        const Groups& groups = read.groups.groups;
        EXPECT_EQ(tableOf(groups, "BLOCK_RECORD"),
                  "3: *Model_Space *Paper_Space *Paper_Space0 OUTER *D1");
        EXPECT_EQ(sectionOf(groups, "BLOCKS"),
                  "BLOCK 71 *Model_Space, ENDBLK 72, "
                  "BLOCK 6D 67 *Paper_Space, ENDBLK 6E 67, "
                  "BLOCK 75 67 *Paper_Space0, LINE 34 67, LINE 33 67, ENDBLK 76 67, "
                  "BLOCK 51 OUTER, LINE 86, LINE 84, ENDBLK 52, "
                  "BLOCK 41 *D1, LINE 81, LINE 80, ENDBLK 42");
        EXPECT_EQ(sectionOf(groups, "ENTITIES"), "LINE 22, LINE 20, LINE 91 67, LINE 90 67");
        // The raw CIRCLE has its place between the two lines, and is of no
        // section. The document does not handle the lines of a layout.
        EXPECT_EQ(inOrder(read.result.document), "22, 21 CIRCLE, 20, 91 LINE, 90 LINE");
        const std::map<std::uint64_t, std::vector<RawDwgEntity>> raw{{kOuter, {{0x85, "CIRCLE"}}},
                                                                     {kModel, {{0x21, "CIRCLE"}}}};
        EXPECT_EQ(read.rawByOwner, raw);
    }
}

TEST(DwgBlocks, ABlockWhoseRecordCannotBeReadStaysRaw) {
    DwgBuild file = orderedFile();
    const auto broken = std::ranges::find(file.objects, kOuter, &ObjectBuild::handle);
    ASSERT_NE(broken, file.objects.end());
    // The record without what comes after its name.
    *broken = objectOf(kOuter, static_cast<std::uint16_t>(FixedType::BlockHeader),
                       record(kOuter, 0x1, "OUTER").object);
    const DwgRead read = readOrdered(file);
    const auto& warnings = read.result.report.warnings;
    EXPECT_NE(std::ranges::find(
                  warnings, "object 51 (BLOCK) kept as DWG data: BLOCK_RECORD 50 cannot be read"),
              warnings.end());
    EXPECT_EQ(read.result.document.blocks().find("OUTER"), nullptr);
    EXPECT_EQ(sectionOf(read.groups.groups, "BLOCKS").find("BLOCK 51"), std::string::npos);
    // The other blocks do not change.
    EXPECT_NE(sectionOf(read.groups.groups, "BLOCKS").find("BLOCK 41 *D1, LINE 81, LINE 80"),
              std::string::npos);
}

/// Leaves the BLOCK `handle` of the block `owner` without its name.
void breakName(DwgBuild& file, std::uint64_t handle, std::uint64_t owner) {
    const auto block = std::ranges::find(file.objects, handle, &ObjectBuild::handle);
    ASSERT_NE(block, file.objects.end());
    *block = objectOf(handle, static_cast<std::uint16_t>(FixedType::Block),
                      OrderedFile::common(handle, owner));
}

bool hasWarning(const DwgRead& read, std::string_view text) {
    const auto& warnings = read.result.report.warnings;
    return std::ranges::find(warnings, text) != warnings.end();
}

/// The object stays in the document with the bits of the file.
void expectRawBits(const DwgRead& read, const DwgBuild& file, std::uint64_t handle) {
    SCOPED_TRACE(handle);
    const auto& dwg = read.result.document.raw().dwg;
    if (!dwg) {
        FAIL() << "the document has no DWG";
    }
    const auto built = std::ranges::find(file.objects, handle, &ObjectBuild::handle);
    ASSERT_NE(built, file.objects.end());
    const core::DwgObject* object = dwg->find(core::EntityId{handle});
    ASSERT_NE(object, nullptr);
    EXPECT_FALSE(object->decoded);
    EXPECT_EQ(object->bytes, testing::storedBytes(*built));
}

TEST(DwgBlocks, AnonymousBlocksWithoutTheirWholeNameStayRaw) {
    constexpr std::uint64_t kSecond = 0x44;
    OrderedFile drawing{orderedFile()};
    drawing.addBlock(kSecond, "*D", "*D2", {0x87});
    EXPECT_EQ(tableOf(readOrdered(drawing.file).groups.groups, "BLOCK_RECORD"),
              "3: *Model_Space *Paper_Space *Paper_Space0 OUTER *D1 *D2");

    // One of them, then both: their records are both "*D".
    breakName(drawing.file, kDimension + 1, kDimension);
    DwgRead read = readOrdered(drawing.file);
    EXPECT_EQ(tableOf(read.groups.groups, "BLOCK_RECORD"),
              "3: *Model_Space *Paper_Space *Paper_Space0 OUTER *D2");
    breakName(drawing.file, kSecond + 1, kSecond);
    read = readOrdered(drawing.file);
    EXPECT_EQ(tableOf(read.groups.groups, "BLOCK_RECORD"),
              "3: *Model_Space *Paper_Space *Paper_Space0 OUTER");
    EXPECT_TRUE(
        hasWarning(read, "object 40 (BLOCK_RECORD) kept as DWG data: BLOCK 41 cannot be read"));
    EXPECT_TRUE(
        hasWarning(read, "object 44 (BLOCK_RECORD) kept as DWG data: BLOCK 45 cannot be read"));
    // Their bits stay in the document, and the other blocks do not change.
    for (const std::uint64_t handle : {kDimension, kSecond}) {
        expectRawBits(read, drawing.file, handle);
    }
    EXPECT_EQ(sectionOf(read.groups.groups, "BLOCKS"),
              "BLOCK 71 *Model_Space, ENDBLK 72, "
              "BLOCK 6D 67 *Paper_Space, ENDBLK 6E 67, "
              "BLOCK 75 67 *Paper_Space0, LINE 34 67, LINE 33 67, ENDBLK 76 67, "
              "BLOCK 51 OUTER, LINE 86, LINE 84, ENDBLK 52");
}

TEST(DwgBlocks, ARecordKeepsANameThatIsWholeWithoutItsBlock) {
    // The name of the other layout lacks its number; those of the active one
    // and of a named block do not.
    DwgBuild file = orderedFile();
    breakName(file, kPaper + 1, kPaper);
    breakName(file, kOuter + 1, kOuter);
    breakName(file, kOtherLayout + 1, kOtherLayout);
    const DwgRead read = readOrdered(file);
    EXPECT_EQ(tableOf(read.groups.groups, "BLOCK_RECORD"),
              "3: *Model_Space *Paper_Space OUTER *D1");
    EXPECT_TRUE(
        hasWarning(read, "object 74 (BLOCK_RECORD) kept as DWG data: BLOCK 75 cannot be read"));

    // And without any BLOCK.
    std::erase_if(file.objects,
                  [](const ObjectBuild& object) { return object.handle == kOtherLayout + 1; });
    EXPECT_TRUE(hasWarning(readOrdered(file),
                           "object 74 (BLOCK_RECORD) kept as DWG data: its block has no BLOCK"));
}

/// Gives another name to the BLOCK `handle` of the block `owner`.
void renameBlock(DwgBuild& file, std::uint64_t handle, std::uint64_t owner, std::string name) {
    const auto block = std::ranges::find(file.objects, handle, &ObjectBuild::handle);
    ASSERT_NE(block, file.objects.end());
    *block = objectOf(handle, static_cast<std::uint16_t>(FixedType::Block),
                      BlockBegin{OrderedFile::common(handle, owner), std::move(name)});
}

TEST(DwgBlocks, AnonymousBlocksWhoseBlockHasNoWholeNameStayRaw) {
    constexpr std::uint64_t kSecond = 0x44;
    // The BLOCK can be read, but its name is empty or lacks its number too.
    for (const std::string_view name : {"", "*D"}) {
        SCOPED_TRACE(name);
        OrderedFile drawing{orderedFile()};
        drawing.addBlock(kSecond, "*D", "*D2", {0x87});
        renameBlock(drawing.file, kDimension + 1, kDimension, std::string{name});
        EXPECT_EQ(tableOf(readOrdered(drawing.file).groups.groups, "BLOCK_RECORD"),
                  "3: *Model_Space *Paper_Space *Paper_Space0 OUTER *D2");
        renameBlock(drawing.file, kSecond + 1, kSecond, std::string{name});
        const DwgRead read = readOrdered(drawing.file);
        EXPECT_EQ(tableOf(read.groups.groups, "BLOCK_RECORD"),
                  "3: *Model_Space *Paper_Space *Paper_Space0 OUTER");
        for (const std::string_view warning :
             {"object 40 (BLOCK_RECORD) kept as DWG data: BLOCK 41 has no whole name",
              "object 41 (BLOCK) kept as DWG data: BLOCK_RECORD 40 cannot be read",
              "object 44 (BLOCK_RECORD) kept as DWG data: BLOCK 45 has no whole name",
              "object 45 (BLOCK) kept as DWG data: BLOCK_RECORD 44 cannot be read"}) {
            EXPECT_TRUE(hasWarning(read, warning)) << warning;
        }
        // Their bits stay in the document, and the other blocks do not change.
        for (const std::uint64_t handle : {kDimension, kDimension + 1, kSecond, kSecond + 1}) {
            expectRawBits(read, drawing.file, handle);
        }
        EXPECT_EQ(sectionOf(read.groups.groups, "BLOCKS"),
                  "BLOCK 71 *Model_Space, ENDBLK 72, "
                  "BLOCK 6D 67 *Paper_Space, ENDBLK 6E 67, "
                  "BLOCK 75 67 *Paper_Space0, LINE 34 67, LINE 33 67, ENDBLK 76 67, "
                  "BLOCK 51 OUTER, LINE 86, LINE 84, ENDBLK 52");
    }
}

TEST(DwgBlocks, ABlockWithAnEmptyNameHasThatOfItsRecord) {
    // Only the name of the other layout is not whole in its record.
    DwgBuild file = orderedFile();
    renameBlock(file, kModel + 1, kModel, "");
    renameBlock(file, kPaper + 1, kPaper, "");
    renameBlock(file, kOuter + 1, kOuter, "");
    renameBlock(file, kOtherLayout + 1, kOtherLayout, "");
    const DwgRead read = readOrdered(file);
    EXPECT_EQ(tableOf(read.groups.groups, "BLOCK_RECORD"),
              "3: *Model_Space *Paper_Space OUTER *D1");
    EXPECT_EQ(sectionOf(read.groups.groups, "BLOCKS"),
              "BLOCK 71 *Model_Space, ENDBLK 72, "
              "BLOCK 6D 67 *Paper_Space, ENDBLK 6E 67, "
              "BLOCK 51 OUTER, LINE 86, LINE 84, ENDBLK 52, "
              "BLOCK 41 *D1, LINE 81, LINE 80, ENDBLK 42");
    EXPECT_NE(read.result.document.blocks().find("OUTER"), nullptr);
}

TEST(DwgBlocks, ARecordWithoutAnyNameStaysRaw) {
    OrderedFile drawing{orderedFile()};
    drawing.addBlock(0x44, "", "", {});
    const DwgRead read = readOrdered(drawing.file);
    EXPECT_EQ(tableOf(read.groups.groups, "BLOCK_RECORD"),
              "3: *Model_Space *Paper_Space *Paper_Space0 OUTER *D1");
    EXPECT_TRUE(
        hasWarning(read, "object 44 (BLOCK_RECORD) kept as DWG data: BLOCK 45 has no whole name"));
}

}  // namespace
}  // namespace tg::io::dwg
