// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// The objects that hold the drawing together and the order of OBJECTS
// (docs/tappe/0.8.3/PT20-oggetti-di-struttura.md, "Test richiesti"). The
// expected groups are those of AutoCAD's twins (dwg-vuoto, dwg-layout and
// dwg-non-gestiti of Matleyx78/dxf-test-file at 7cd064d) where one has them.

#include "dwg/dwg_objects.hpp"

#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_header_vars.hpp"
#include "dwg/dwg_io.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg_build.hpp"
#include "tg/core/raw_group.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using core::RawGroups;
using testing::DwgBuild;
using testing::ObjectBuild;
using testing::objectOf;

CommonObject commonObject(std::uint64_t handle, std::uint64_t owner) {
    CommonObject common;
    common.handle = {0, handle};
    common.owner = {4, owner};
    return common;
}

struct Streams {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
};

template <class T>
Streams write(T object, Version version) {
    Streams streams;
    BitOut out(version, object.common.handle.value, streams.data, streams.strings, streams.handles);
    describe(out, object);
    return streams;
}

template <class T>
Result<T> read(const Streams& streams, std::uint64_t handle, Version version) {
    BitReader data{streams.data.bytes(), 0, streams.data.position()};
    BitReader strings{streams.strings.bytes(), 0, streams.strings.position()};
    BitReader handles{streams.handles.bytes(), 0, streams.handles.position()};
    auto object = decodeObject<T>(version, handle, data, strings, handles);
    EXPECT_EQ(data.remaining(), 0U);
    EXPECT_EQ(strings.remaining(), 0U);
    EXPECT_EQ(handles.remaining(), 0U);
    return object;
}

/// The object comes back from its bits in the three versions.
template <class T>
void expectRoundTrip(const T& object) {
    for (const Version version : {Version::AC1024, Version::AC1027, Version::AC1032}) {
        const auto again = read<T>(write(object, version), object.common.handle.value, version);
        ASSERT_TRUE(again.ok()) << again.error().message;
        EXPECT_EQ(again.value(), object);
    }
}

/// The groups after the common ones, which are 5 and 330 here.
template <class T>
RawGroups groupsOf(const T& object) {
    const GroupsContext context{[](std::uint64_t handle) -> std::optional<std::string> {
                                    return handle == 0xAB ? std::optional<std::string>{"VISTA"}
                                                          : std::nullopt;
                                },
                                0,
                                0,
                                {}};
    const auto described = objectGroups(object, Version::AC1032, context);
    EXPECT_FALSE(described.unreadableName.has_value());
    constexpr std::size_t kCommonGroups = 2;
    if (described.groups.size() < kCommonGroups) {
        ADD_FAILURE() << "no common groups";
        return {};
    }
    return {described.groups.begin() + kCommonGroups, described.groups.end()};
}

DictionaryEntries entriesOf(std::initializer_list<std::pair<std::string, std::uint64_t>> list) {
    DictionaryEntries entries;
    entries.count = static_cast<std::int32_t>(list.size());
    for (const auto& [name, handle] : list) {
        entries.names.push_back(name);
        entries.objects.push_back({2, handle});
    }
    return entries;
}

// ---------------------------------------------------------------------------
// The types
// ---------------------------------------------------------------------------

TEST(DwgObjects, DictionaryGivesEachNameBeforeItsObject) {
    const DictionaryObject dictionary{commonObject(0x62, 0xC),
                                      entriesOf({{"Layout1", 0x6F}, {"Model", 0x73}})};
    expectRoundTrip(dictionary);
    EXPECT_EQ(groupsOf(dictionary), (RawGroups{{100, "AcDbDictionary"},
                                               {281, "1"},
                                               {3, "Layout1"},
                                               {350, "6F"},
                                               {3, "Model"},
                                               {350, "73"}}));
    EXPECT_EQ(listedObjects(dictionary), (std::vector<std::uint64_t>{0x6F, 0x73}));
}

TEST(DwgObjects, DictionaryThatOwnsItsObjectsHas280And360) {
    // 8F of dwg-vuoto-2018.
    DictionaryObject dictionary{commonObject(0x8F, 2), entriesOf({{"ACAD_LAYERSTATES", 0x90}})};
    dictionary.entries.hardOwner = 1;
    expectRoundTrip(dictionary);
    EXPECT_EQ(groupsOf(dictionary), (RawGroups{{100, "AcDbDictionary"},
                                               {280, "1"},
                                               {281, "1"},
                                               {3, "ACAD_LAYERSTATES"},
                                               {360, "90"}}));
}

TEST(DwgObjects, DictionaryWithAWrongCountIsNotRead) {
    DictionaryObject dictionary{commonObject(0x62, 0xC), {}};
    dictionary.entries.count = 1000000;
    // Its names and objects are missing.
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
    BitOut out(Version::AC1032, 0x62, data, strings, handles);
    describe(out, dictionary.common);
    out.bl(dictionary.entries.count, kNoDxf);
    out.bs(dictionary.entries.cloning, kNoDxf);
    out.rc(dictionary.entries.hardOwner, kNoDxf);
    BitReader dataIn{data.bytes(), 0, data.position()};
    BitReader stringsIn{strings.bytes(), 0, strings.position()};
    BitReader handlesIn{handles.bytes(), 0, handles.position()};
    EXPECT_FALSE(
        decodeObject<DictionaryObject>(Version::AC1032, 0x62, dataIn, stringsIn, handlesIn).ok());
}

TEST(DwgObjects, SmallObjects) {
    // E, F, 83 and 43 of dwg-vuoto-2018.
    const DictionaryWithDefaultObject styles{
        commonObject(0xE, 0xC), entriesOf({{"Normal", 0xF}}), {5, 0xF}};
    expectRoundTrip(styles);
    EXPECT_EQ(groupsOf(styles), (RawGroups{{100, "AcDbDictionary"},
                                           {281, "1"},
                                           {3, "Normal"},
                                           {350, "F"},
                                           {100, "AcDbDictionaryWithDefault"},
                                           {340, "F"}}));

    const PlaceholderObject placeholder{commonObject(0xF, 0xE)};
    expectRoundTrip(placeholder);
    EXPECT_EQ(groupsOf(placeholder), RawGroups{});

    const DictionaryVarObject variable{commonObject(0x83, 0x78), 0, "1:1"};
    expectRoundTrip(variable);
    EXPECT_EQ(groupsOf(variable),
              (RawGroups{{100, "DictionaryVariables"}, {280, "0"}, {1, "1:1"}}));

    const ScaleObject scale{commonObject(0x44, 0x42), 0, "1:2", 1.0, 2.0, false};
    expectRoundTrip(scale);
    EXPECT_EQ(
        groupsOf(scale),
        (RawGroups{
            {100, "AcDbScale"}, {70, "0"}, {300, "1:2"}, {140, "1.0"}, {141, "2.0"}, {290, "0"}}));
}

TEST(DwgObjects, Group) {
    // 9F of dwg-non-gestiti-2018.
    const GroupObject group{commonObject(0x9F, 0xD), "group of a line and a circle", 0, 1, 2,
                            {{5, 0x9D}, {5, 0x9E}}};
    expectRoundTrip(group);
    EXPECT_EQ(groupsOf(group), (RawGroups{{100, "AcDbGroup"},
                                          {300, "group of a line and a circle"},
                                          {70, "0"},
                                          {71, "1"},
                                          {340, "9D"},
                                          {340, "9E"}}));
}

TEST(DwgObjects, SortentsTableGivesEachEntityBeforeItsPlace) {
    const SortentsTableObject table{
        commonObject(0x9C, 0x9B), 2, {{0, 0x91}, {0, 0x90}}, {4, 0x70}, {{4, 0x90}, {4, 0x91}}};
    expectRoundTrip(table);
    EXPECT_EQ(groupsOf(table), (RawGroups{{100, "AcDbSortentsTable"},
                                          {330, "70"},
                                          {331, "90"},
                                          {5, "91"},
                                          {331, "91"},
                                          {5, "90"}}));
    const SortentsTableObject empty{commonObject(0x9C, 0x9B), 0, {}, {4, 0x70}, {}};
    expectRoundTrip(empty);
    EXPECT_EQ(groupsOf(empty), (RawGroups{{100, "AcDbSortentsTable"}, {330, "70"}}));
}

/// 73 of dwg-vuoto-2018, the layout of the model space, with other values
/// where the twin has equal ones, so that two swapped fields show.
LayoutObject modelLayout() {
    LayoutObject layout;
    layout.common = commonObject(0x73, 0x62);
    layout.plot.printer = "none_device";
    layout.plot.paperSize = "A4";
    layout.plot.flags = 1712;
    layout.plot.marginLeft = 1.5;
    layout.plot.marginBottom = 2.5;
    layout.plot.marginRight = 3.5;
    layout.plot.marginTop = 4.5;
    layout.plot.paperWidth = 297.0;
    layout.plot.paperHeight = 210.0;
    layout.plot.originX = 5.5;
    layout.plot.originY = 6.5;
    layout.plot.units = 1;
    layout.plot.rotation = 2;
    layout.plot.plotType = 5;
    layout.plot.styleSheet = "acad.ctb";
    layout.plot.standardScale = 16;
    layout.plot.shadeResolution = 2;
    layout.name = "Model";
    layout.flags = 1;
    layout.tabOrder = 3;
    layout.limitsMax = {12.0, 9.0};
    layout.extentsMin = {1e20, 1e20, 1e20};
    layout.extentsMax = {-1e20, -1e20, -1e20};
    layout.viewportCount = 1;
    layout.viewports = {{4, 0x57}};
    layout.blockRecord = {4, 0x70};
    layout.activeViewport = {4, 0x57};
    return layout;
}

std::vector<std::string> valuesOf(const RawGroups& groups, int code) {
    std::vector<std::string> values;
    for (const auto& group : groups) {
        if (group.code == code) {
            values.push_back(group.value);
        }
    }
    return values;
}

TEST(DwgObjects, LayoutKeepsTheEmptyNameOfThePlotView) {
    const LayoutObject layout = modelLayout();
    expectRoundTrip(layout);
    const RawGroups groups = groupsOf(layout);
    std::vector<int> codes;
    codes.reserve(groups.size());
    for (const auto& group : groups) {
        codes.push_back(group.code);
    }
    EXPECT_EQ(codes, (std::vector<int>{100, 1,  2,   4,   6,   40,  41, 42,  43, 44,  45, 46, 47,
                                       48,  49, 140, 141, 142, 143, 70, 72,  73, 74,  7,  75, 147,
                                       76,  77, 78,  148, 149, 100, 1,  70,  71, 10,  20, 11, 21,
                                       12,  22, 32,  14,  24,  34,  15, 25,  35, 146, 13, 23, 33,
                                       16,  26, 36,  17,  27,  37,  76, 330, 331}));
    EXPECT_EQ(valuesOf(groups, 6), (std::vector<std::string>{""}));
    EXPECT_EQ(valuesOf(groups, 1), (std::vector<std::string>{"", "Model"}));
    EXPECT_EQ(valuesOf(groups, 70), (std::vector<std::string>{"1712", "1"}));
    EXPECT_EQ(valuesOf(groups, 71), (std::vector<std::string>{"3"}));
    EXPECT_EQ(valuesOf(groups, 43), (std::vector<std::string>{"4.5"}));
    EXPECT_EQ(valuesOf(groups, 46), (std::vector<std::string>{"5.5"}));
    EXPECT_EQ(valuesOf(groups, 330), (std::vector<std::string>{"70"}));
    EXPECT_EQ(valuesOf(groups, 331), (std::vector<std::string>{"57"}));
}

TEST(DwgObjects, LayoutWithoutAnActiveViewportGivesThatOfTheSheet) {
    LayoutObject layout = modelLayout();
    layout.viewportCount = 2;
    layout.viewports = {{4, 0x57}, {4, 0x58}};
    layout.activeViewport = {4, 0};
    layout.baseUcs = {5, 0x91};
    expectRoundTrip(layout);
    const RawGroups groups = groupsOf(layout);
    ASSERT_GE(groups.size(), 3U);
    EXPECT_EQ((RawGroups{groups.end() - 3, groups.end()}),
              (RawGroups{{330, "70"}, {331, "57"}, {346, "91"}}));

    // The active viewport comes before the list.
    layout.activeViewport = {4, 0x58};
    EXPECT_EQ(valuesOf(groupsOf(layout), 331), (std::vector<std::string>{"58"}));

    // Neither the list nor its first handle.
    layout.activeViewport = {4, 0};
    layout.viewports.front().value = 0;
    expectRoundTrip(layout);
    EXPECT_TRUE(valuesOf(groupsOf(layout), 331).empty());
    layout.viewportCount = 0;
    layout.viewports.clear();
    expectRoundTrip(layout);
    EXPECT_TRUE(valuesOf(groupsOf(layout), 331).empty());
}

TEST(DwgObjects, LayoutNamesItsPlotViewAndItsUcs) {
    LayoutObject layout = modelLayout();
    layout.plot.plotView = {5, 0xAB};
    layout.plot.shadeStyle = {4, 0x2F};
    layout.baseUcs = {5, 0x91};
    layout.namedUcs = {5, 0x92};
    expectRoundTrip(layout);
    const RawGroups groups = groupsOf(layout);
    EXPECT_EQ(valuesOf(groups, 6), (std::vector<std::string>{"VISTA"}));
    EXPECT_EQ(valuesOf(groups, 333), (std::vector<std::string>{"2F"}));
    EXPECT_EQ(valuesOf(groups, 346), (std::vector<std::string>{"91"}));
    EXPECT_EQ(valuesOf(groups, 345), (std::vector<std::string>{"92"}));
}

// ---------------------------------------------------------------------------
// XRECORD
// ---------------------------------------------------------------------------

XrecordItem itemOf(std::int16_t code) {
    XrecordItem item;
    item.code = code;
    return item;
}

XrecordObject recordOf(std::vector<XrecordItem> items) {
    XrecordObject record;
    record.common = commonObject(0x15A, 0xC);
    record.items = std::move(items);
    std::size_t size = 0;
    for (const auto& item : record.items) {
        size += item.fileBytes();
    }
    record.size = static_cast<std::int32_t>(size);
    return record;
}

TEST(DwgObjects, XrecordHasTheGroupsOfEveryKind) {
    XrecordItem text = itemOf(1);
    text.text = "Città";
    XrecordItem point = itemOf(10);
    point.point = {1.0, 2.5, -3.0};
    XrecordItem real = itemOf(40);
    real.real = 0.5;
    XrecordItem shortItem = itemOf(70);
    shortItem.shortValue = -7;
    XrecordItem longItem = itemOf(90);
    longItem.longValue = -100000;
    XrecordItem wide = itemOf(160);
    wide.longValue = 1;
    wide.highValue = 1;
    XrecordItem byte = itemOf(280);
    byte.byte = 3;
    XrecordItem flag = itemOf(290);
    flag.byte = 1;
    XrecordItem binary = itemOf(310);
    binary.data = {0x0A, 0xFF};
    XrecordItem handle = itemOf(330);
    handle.longValue = 0x65;
    XrecordObject record =
        recordOf({text, point, real, shortItem, longItem, wide, byte, flag, binary, handle});
    record.objects = {{4, 0x65}};
    expectRoundTrip(record);
    EXPECT_EQ(groupsOf(record), (RawGroups{{100, "AcDbXrecord"},
                                           {280, "1"},
                                           {1, "Città"},
                                           {10, "1.0"},
                                           {20, "2.5"},
                                           {30, "-3.0"},
                                           {40, "0.5"},
                                           {70, "-7"},
                                           {90, "-100000"},
                                           {160, "4294967297"},
                                           {280, "3"},
                                           {290, "1"},
                                           {310, "0AFF"},
                                           {330, "65"}}));
}

TEST(DwgObjects, XrecordHasTheRealsFrom38) {
    XrecordItem elevation = itemOf(38);
    elevation.real = -1.25;
    XrecordItem thickness = itemOf(39);
    thickness.real = 2.5;
    const XrecordObject record = recordOf({elevation, thickness});
    EXPECT_EQ(record.size, 20);
    expectRoundTrip(record);
    EXPECT_EQ(groupsOf(record),
              (RawGroups{{100, "AcDbXrecord"}, {280, "1"}, {38, "-1.25"}, {39, "2.5"}}));
    // 37 is the Z of a point, which has no value of its own.
    EXPECT_EQ(xrecordValue(37), XrecordValue::Unknown);
}

TEST(DwgObjects, XrecordKeepsItsEmptyTexts) {
    // 7E of dwg-vuoto-2018.
    const XrecordObject record = recordOf({itemOf(300), itemOf(300), itemOf(300)});
    expectRoundTrip(record);
    EXPECT_EQ(groupsOf(record),
              (RawGroups{{100, "AcDbXrecord"}, {280, "1"}, {300, ""}, {300, ""}, {300, ""}}));
}

/// Reads an XRECORD of `size` bytes with these data.
Result<XrecordObject> readRecord(std::int32_t size, const BitWriter& items) {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
    BitOut out(Version::AC1032, 0x15A, data, strings, handles);
    CommonObject common = commonObject(0x15A, 0xC);
    describe(out, common);
    data.writeBL(size);
    testing::appendBits(data, items);
    data.writeBS(1);
    BitReader dataIn{data.bytes(), 0, data.position()};
    BitReader stringsIn{strings.bytes(), 0, strings.position()};
    BitReader handlesIn{handles.bytes(), 0, handles.position()};
    return decodeObject<XrecordObject>(Version::AC1032, 0x15A, dataIn, stringsIn, handlesIn);
}

TEST(DwgObjects, DamagedXrecordsAreNotRead) {
    BitWriter shortItem;
    shortItem.writeRS(70);
    shortItem.writeRS(5);
    ASSERT_TRUE(readRecord(4, shortItem).ok());
    // The item does not end where the data do.
    const auto larger = readRecord(3, shortItem);
    ASSERT_FALSE(larger.ok());
    EXPECT_TRUE(larger.error().message.starts_with(
        "damaged DWG file: XRECORD item larger than its data before bit "));
    EXPECT_FALSE(readRecord(-1, shortItem).ok());
    EXPECT_FALSE(readRecord(2000000000, shortItem).ok());

    BitWriter unknown;
    unknown.writeRS(20);
    unknown.writeRD(1.0);
    const auto notKnown = readRecord(10, unknown);
    ASSERT_FALSE(notKnown.ok());
    EXPECT_TRUE(notKnown.error().message.starts_with(
        "damaged DWG file: XRECORD group code that is not known before bit "));

    BitWriter text;
    text.writeRS(1);
    text.writeRS(30000);
    EXPECT_FALSE(readRecord(60004, text).ok());
}

// ---------------------------------------------------------------------------
// The order of OBJECTS
// ---------------------------------------------------------------------------

constexpr std::uint16_t number(FixedType type) {
    return static_cast<std::uint16_t>(type);
}

constexpr std::uint16_t kMaterialClass = 500;

ObjectBuild dictionary(std::uint64_t handle, std::uint64_t owner,
                       std::initializer_list<std::pair<std::string, std::uint64_t>> entries,
                       std::uint64_t extension = 0) {
    DictionaryObject object{commonObject(handle, owner), entriesOf(entries)};
    if (extension != 0) {
        object.common.noXdictionary = false;
        object.common.xdictionary = {3, extension};
    }
    return objectOf(handle, number(FixedType::Dictionary), object);
}

/// An object of a type that is not decoded.
ObjectBuild rawObject(std::uint64_t handle, std::uint16_t type) {
    return objectOf(handle, type, commonObject(handle, 0));
}

ObjectBuild rawLine(std::uint64_t handle, std::uint8_t mode) {
    CommonEntity common;
    common.object.handle = {0, handle};
    common.mode = mode;
    return objectOf(handle, number(FixedType::Line), common);
}

/// The handles of the OBJECTS section, in order.
std::vector<std::string> objectsOf(const DwgBuild& file) {
    const auto read = readDwgFull(file.build());
    if (!read.ok()) {
        ADD_FAILURE() << read.error().message;
        return {};
    }
    const RawGroups& groups = read.value().groups.groups;
    const auto section = std::ranges::find(groups, core::RawGroup{2, "OBJECTS"});
    std::vector<std::string> handles;
    bool wanted = false;
    for (auto group = section; group != groups.end(); ++group) {
        if (group->code == 0) {
            wanted = true;
        } else if (group->code == 5 && wanted) {
            handles.push_back(group->value);
            wanted = false;
        }
    }
    return handles;
}

using Handles = std::vector<std::string>;

TEST(DwgObjectOrder, VisitsTheDictionariesBreadthFirst) {
    DwgBuild file;
    file.objects = {
        dictionary(0xC, 0, {{"A", 0x40}, {"B", 0x20}, {"C", 0x30}}),
        dictionary(0x20, 0xC, {{"B1", 0x21}}),
        dictionary(0x21, 0x20, {{"B2", 0x22}}),
        dictionary(0x22, 0x21, {}),
        dictionary(0x30, 0xC, {{"C1", 0x31}}),
        dictionary(0x31, 0x30, {}),
        // Its extension dictionary comes before its entries.
        dictionary(0x40, 0xC, {{"A2", 0x42}, {"A1", 0x41}}, 0x43),
        dictionary(0x41, 0x40, {}),
        dictionary(0x42, 0x40, {}),
        dictionary(0x43, 0x40, {}),
    };
    EXPECT_EQ(objectsOf(file),
              (Handles{"C", "40", "20", "30", "43", "42", "41", "21", "31", "22"}));
}

TEST(DwgObjectOrder, TheDictionariesOfTablesAndEntitiesFollowTheRoot) {
    DwgBuild file;
    file.objects = {
        rawObject(0x1, number(FixedType::BlockControl)),
        rawObject(0x2, number(FixedType::LayerControl)),
        rawObject(0x9, number(FixedType::Layer)),
        dictionary(0xC, 0, {{"A", 0x40}}),
        // By the order of the owner in the DXF, not by handle.
        dictionary(0x20, 0x50, {}),
        dictionary(0x21, 0x51, {}),
        dictionary(0x22, 0x1, {}),
        dictionary(0x23, 0x9, {{"L", 0x25}}),
        dictionary(0x24, 0x2, {}),
        dictionary(0x25, 0x23, {}),
        dictionary(0x40, 0xC, {}),
        rawLine(0x50, CommonEntity::kPaperSpace),
        rawLine(0x51, CommonEntity::kModelSpace),
    };
    EXPECT_EQ(objectsOf(file), (Handles{"C", "24", "23", "22", "21", "20", "40", "25"}));
}

TEST(DwgObjectOrder, GoesThroughARawObjectAndPutsTheUnreachedLast) {
    DwgBuild file;
    DwgClass material;
    material.number = kMaterialClass;
    material.cppName = "AcDbMaterial";
    material.dxfName = "MATERIAL";
    file.classes = {material};
    file.objects = {
        dictionary(0x5, 0x6, {}),  // nothing names it, and its owner is not there
        dictionary(0xC, 0, {{"A", 0x40}, {"B", 0x30}}),
        rawObject(0x19, kMaterialClass),
        dictionary(0x1A, 0x19, {}),  // the extension dictionary of the raw one
        dictionary(0x30, 0xC, {{"B1", 0x31}}),
        dictionary(0x31, 0x30, {}),
        dictionary(0x40, 0xC, {{"A1", 0x19}, {"A2", 0x41}, {"again", 0x30}, {"gone", 0x99}}),
        dictionary(0x41, 0x40, {{"A3", 0x42}}),
        dictionary(0x42, 0x41, {}),
        dictionary(0x60, 0, {}),  // a second dictionary without an owner
    };
    EXPECT_EQ(objectsOf(file), (Handles{"C", "40", "30", "41", "31", "1A", "42", "5", "60"}));
}

TEST(DwgObjectOrder, BeginsWithTheRootOfTheHeader) {
    DwgBuild file;
    file.objects = {
        dictionary(0x5, 0, {{"other", 0x6}}),  // it has no owner, and comes before the root
        dictionary(0x6, 0x5, {}),
        dictionary(0xC, 0, {{"A", 0x40}, {"B", 0x30}}),
        rawLine(0x20, CommonEntity::kModelSpace),
        dictionary(0x30, 0xC, {}),
        dictionary(0x40, 0xC, {}),
    };
    const auto withRoot = [&file](std::uint64_t root) {
        HeaderVars vars;
        vars.root.rootDictionary = {5, root};
        file.header = testing::headerSection(vars, Version::AC1032);
        return objectsOf(file);
    };
    EXPECT_EQ(withRoot(0xC), (Handles{"C", "40", "30", "5", "6"}));
    // No root, a handle that is not in the file, and one of an entity: the
    // first dictionary without an owner.
    const Handles first{"5", "6", "C", "30", "40"};
    EXPECT_EQ(withRoot(0), first);
    EXPECT_EQ(withRoot(0x99), first);
    EXPECT_EQ(withRoot(0x20), first);
}

TEST(DwgObjectOrder, ARootThatCannotBeReadLeavesTheVariables) {
    HeaderVars vars;
    vars.first.ltscale = 2.5;
    vars.root.rootDictionary = {5, 0xC};
    DwgBuild file;
    file.header = testing::headerSection(vars, Version::AC1032);
    // The default 2018 suffix has fifteen null handles after the two-byte root.
    testing::cutHeaderHandles(file.header, 17);
    file.objects = {dictionary(0x5, 0, {}), dictionary(0xC, 0, {})};
    EXPECT_EQ(objectsOf(file), (Handles{"5", "C"}));
    const auto read = readDwgFull(file.build());
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_EQ(read.value().result.document.ltscale(), 2.5);
}

}  // namespace
}  // namespace tg::io::dwg
