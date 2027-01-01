// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_groups_in.hpp"

#include "dwg/dwg_entities_simple.hpp"
#include "dwg/dwg_objects.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/math.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Filling DWG objects from DXF groups (PT5).
namespace tg::io::dwg {
namespace {

using core::RawGroup;
using core::RawGroups;
using testing::objectOf;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};

// ---------------------------------------------------------------------------
// The drawing around the objects
// ---------------------------------------------------------------------------

struct Record {
    std::string_view table;
    std::string_view name;
};

constexpr std::uint64_t kModelSpace = 0x1F;
constexpr std::uint64_t kPaperSpace = 0x1E;

const std::map<std::uint64_t, Record>& records() {
    static const std::map<std::uint64_t, Record> kRecords{
        {0x10, {"LAYER", "0"}},
        {0x11, {"LAYER", "Muri"}},
        {0x12, {"APPID", "ACAD"}},
        {0x13, {"APPID", "TECNIGRAFO"}},
        {0x15, {"LTYPE", "Continuous"}},
        {0x16, {"LTYPE", "Tratteggio"}},
        {0x17, {"STYLE", "Standard"}},
        {0x18, {"STYLE", "Titoli"}},
        {kPaperSpace, {"BLOCK_RECORD", "*Paper_Space"}},
        {kModelSpace, {"BLOCK_RECORD", "*Model_Space"}},
        {0x21, {"BLOCK_RECORD", "Vite"}},
    };
    return kRecords;
}

GroupsContext namesOut() {
    GroupsContext context;
    context.nameOf = [](std::uint64_t handle) -> std::optional<std::string> {
        const auto found = records().find(handle);
        return found == records().end() ? std::nullopt
                                        : std::optional{std::string{found->second.name}};
    };
    context.modelSpace = kModelSpace;
    context.paperSpace = kPaperSpace;
    return context;
}

GroupsInContext namesIn() {
    GroupsInContext context;
    context.handleOf = [](std::string_view table,
                          std::string_view name) -> std::optional<std::uint64_t> {
        for (const auto& [handle, record] : records()) {
            if (record.table == table && core::sameTableName(record.name, name)) {
                return handle;
            }
        }
        return std::nullopt;
    };
    context.groupsOf = [](std::uint64_t) -> const RawGroups* {
        return nullptr;
    };
    return context;
}

template <class T>
RawGroups groupsOf(const T& object, Version version = Version::AC1032) {
    return objectGroups(object, version, namesOut()).groups;
}

template <class T>
std::optional<std::string> fill(T& object, const RawGroups& groups,
                                Version version = Version::AC1032) {
    const GroupsInContext context = namesIn();
    return fillFields(detail::describedFields(object), groups, version, context);
}

/// The position of the `nth` group with this code.
std::size_t positionOf(const RawGroups& groups, int code, int nth = 1) {
    for (std::size_t index = 0; index < groups.size(); ++index) {
        if (groups[index].code == code && --nth == 0) {
            return index;
        }
    }
    ADD_FAILURE() << "no group " << code;
    return 0;
}

RawGroups with(RawGroups groups, int code, std::string value, int nth = 1) {
    groups[positionOf(groups, code, nth)].value = std::move(value);
    return groups;
}

RawGroups without(RawGroups groups, int code, int nth = 1) {
    groups.erase(groups.begin() + static_cast<std::ptrdiff_t>(positionOf(groups, code, nth)));
    return groups;
}

RawGroups withAfter(RawGroups groups, int code, RawGroup added, int nth = 1) {
    groups.insert(groups.begin() + static_cast<std::ptrdiff_t>(positionOf(groups, code, nth)) + 1,
                  std::move(added));
    return groups;
}

bool sameBits(const EncodedObject& left, const EncodedObject& right) {
    const auto same = [](const BitWriter& a, const BitWriter& b) {
        return a.position() == b.position() && std::ranges::equal(a.bytes(), b.bytes());
    };
    return same(left.data, right.data) && same(left.strings, right.strings) &&
           same(left.handles, right.handles);
}

template <class T>
EncodedObject encoded(T object, Version version = Version::AC1032) {
    EncodedObject bits;
    BitOut out(version, 0x30, bits.data, bits.strings, bits.handles);
    describe(out, object);
    return bits;
}

ObjectStreams streamsOf(const EncodedObject& bits) {
    const auto reader = [](const BitWriter& stream) {
        return BitReader(stream.bytes(), 0, stream.position());
    };
    return {0, 0, reader(bits.data), reader(bits.strings), reader(bits.handles), {}};
}

/// The extended data of ACAD, a text.
Xdata acadText(std::string text) {
    XdataItem item;
    item.code = XdataItem::kString;
    item.text = std::move(text);
    return {{{5, 0x12}, {std::move(item)}}};
}

// ---------------------------------------------------------------------------
// The match
// ---------------------------------------------------------------------------

/// A made-up type: codes that come back, ranks, a group left out, a list, and
/// two subclasses with the same code.
struct Sample {
    CommonObject common;
    std::int16_t dwgOnly{0};
    double second{2.0};
    double first{1.0};
    double optional{0.0};
    std::int16_t one{0};
    Point3 point{0.0, 0.0, 5.0};
    Handle style{5, 0x17};
    std::string text;
    std::int16_t two{0};
    std::int32_t count{0};
    std::vector<double> list;
    std::vector<std::uint8_t> bytes;
    std::int32_t byteCount{0};
    CmColor color{0, 0xc0000000, 0, std::nullopt, std::nullopt};

    friend bool operator==(const Sample&, const Sample&) = default;
};

template <class Io>
void describe(Io& io, Sample& sample) {
    describe(io, sample.common);
    io.subclass("AcDbOne");
    io.bs(sample.dwgOnly, kNoDxf);
    io.beginOrder();
    io.rank(2);
    io.bd(sample.second, 40);
    io.rank(1);
    io.bd(sample.first, 40);
    io.rank(0);
    io.onlyIf(sample.optional != 0.0);
    io.bd(sample.optional, 40);
    io.endOrder();
    io.bs(sample.one, 70);
    io.bd3(sample.point, 10);
    io.nameUnless(sample.style, "Standard", 7);
    io.longText(sample.text, 1, 3);
    io.subclass("AcDbTwo");
    io.bs(sample.two, 70);
    io.bl(sample.count, 90);
    io.resize(sample.list, sample.count, Stream::Data, 2);
    for (auto& value : sample.list) {
        io.bd(value, 43);
    }
    io.bl(sample.byteCount, kNoDxf);
    io.resize(sample.bytes, sample.byteCount, Stream::Data, 8);
    io.binary(sample.bytes, 310);
    io.color(sample.color, ColorGroups{62, 420, 430, kNoDxf});
}

void fromGroups(Sample& sample, GroupsReader& groups) {
    sample.list.resize(groups.all(43, "AcDbTwo").size());
    sample.byteCount = 0;
    for (const auto* chunk : groups.all(310)) {
        sample.byteCount += static_cast<std::int32_t>(chunk->value.size() / 2);
    }
}

Sample sample() {
    Sample object;
    object.common.handle = {0, 0x30};
    object.common.owner = {4, 0xC};
    object.dwgOnly = 77;
    object.first = 10.5;
    object.second = 20.5;
    object.one = 1;
    object.point = {1.0, 2.0, 3.0};
    object.text = "Quota";
    object.two = 2;
    object.count = 3;
    object.list = {0.1, 0.2, 0.3};
    return object;
}

TEST(DwgGroupsIn, TheGroupsOfAnObjectDoNotChangeIt) {
    for (const Version version : kVersions) {
        Sample object = sample();
        object.style = {5, 0x18};
        object.text = std::string(600, 'x') + "^\t\\U+00B0";
        object.bytes.assign(300, 0xAB);
        object.byteCount = 300;
        object.common.reactorCount = 2;
        object.common.reactors = {{4, 0xA}, {8, 0x2F}};
        object.common.noXdictionary = false;
        object.common.xdictionary = {3, 0x99};
        const Sample before = object;
        EXPECT_EQ(fill(object, groupsOf(object, version), version), std::nullopt);
        EXPECT_EQ(object, before);
    }
}

TEST(DwgGroupsIn, RepeatedCodesFollowTheOrderOfTheDxf) {
    const RawGroups groups = groupsOf(sample());
    ASSERT_EQ(groups[positionOf(groups, 40)].value, "10.5");  // the rank of `first` is lower
    Sample object = sample();
    ASSERT_EQ(fill(object, with(groups, 40, "11.0")), std::nullopt);
    Sample expected = sample();
    expected.first = 11.0;
    EXPECT_EQ(object, expected);
}

TEST(DwgGroupsIn, AGroupLeftOutComesBackAndGoes) {
    const RawGroups short40 = groupsOf(sample());
    Sample object = sample();
    ASSERT_EQ(fill(object, withAfter(short40, 100, {40, "7.0"})), std::nullopt);
    Sample expected = sample();
    expected.optional = 7.0;
    EXPECT_EQ(object, expected);
    ASSERT_EQ(fill(object, without(groupsOf(object), 40, 1)), std::nullopt);
    // Of three equal codes the last one misses: the order is all there is.
    expected.optional = 10.5;
    expected.first = 20.5;
    expected.second = 2.0;  // the default of Sample
    EXPECT_EQ(object, expected);
}

TEST(DwgGroupsIn, AMissingGroupGivesTheDefaultOfTheType) {
    Sample object = sample();
    ASSERT_EQ(fill(object, without(groupsOf(object), 30)), std::nullopt);
    Sample expected = sample();
    expected.point = {1.0, 2.0, 5.0};
    EXPECT_EQ(object, expected);
}

TEST(DwgGroupsIn, AListGrowsAndShrinks) {
    Sample object = sample();
    RawGroups longer = with(groupsOf(object), 90, "5");
    longer = withAfter(std::move(longer), 43, {43, "0.4"}, 3);
    longer = withAfter(std::move(longer), 43, {43, "0.5"}, 4);
    ASSERT_EQ(fill(object, longer), std::nullopt);
    EXPECT_EQ(object.count, 5);
    EXPECT_EQ(object.list, (std::vector{0.1, 0.2, 0.3, 0.4, 0.5}));

    RawGroups shorter = with(groupsOf(sample()), 90, "1");
    shorter = without(without(std::move(shorter), 43, 3), 43, 1);
    ASSERT_EQ(fill(object, shorter), std::nullopt);
    EXPECT_EQ(object.count, 1);
    EXPECT_EQ(object.list, std::vector{0.2});
    EXPECT_EQ(object.dwgOnly, 77);
}

TEST(DwgGroupsIn, AListThatDoesNotAgreeWithItsCountIsAnError) {
    Sample object = sample();
    EXPECT_EQ(fill(object, with(groupsOf(object), 90, "4")), "a list of 3 items has the count 4");
}

TEST(DwgGroupsIn, TwoSubclassesHaveTheSameCode) {
    const RawGroups groups = groupsOf(sample());
    Sample object = sample();
    ASSERT_EQ(fill(object, with(groups, 70, "8", 2)), std::nullopt);
    EXPECT_EQ(object.one, 1);
    EXPECT_EQ(object.two, 8);
    // The 70 of the first subclass misses: that of the second one stays there.
    object = sample();
    ASSERT_EQ(fill(object, without(groups, 70, 1)), std::nullopt);
    EXPECT_EQ(object.one, 0);
    EXPECT_EQ(object.two, 2);
}

TEST(DwgGroupsIn, TextsAndBytesInMoreGroups) {
    Sample source = sample();
    source.text = std::string(250, 'a') + std::string(250, 'b') + "c\n^";
    source.bytes.assign(200, 0x5A);
    source.byteCount = 200;
    Sample object = sample();
    ASSERT_EQ(fill(object, groupsOf(source)), std::nullopt);
    EXPECT_EQ(object, source);
    ASSERT_EQ(fill(object, groupsOf(sample())), std::nullopt);
    EXPECT_EQ(object, sample());
}

/// Fields whose group codes are data, one after the other, as in an XRECORD.
struct Items {
    CommonObject common;
    std::vector<XrecordItem> items;
};

template <class Io>
void describe(Io& io, Items& object) {
    describe(io, object.common);
    io.subclass("AcDbItems");
    for (XrecordItem& item : object.items) {
        describe(io, item);
    }
}

void fromGroups(Items& object, GroupsReader& groups) {
    constexpr std::array<std::size_t, 2> kSizes{200, 10};
    object.items.clear();
    std::size_t binaries = 0;
    for (const int code : {102, 310, 310, 102, 70}) {
        XrecordItem item;
        item.code = static_cast<std::int16_t>(code);
        if (code == 310) {
            item.data.resize(kSizes.at(binaries++));
        } else if (code == 102) {
            item.text = binaries == 0 ? "{MIO" : "}";
        }
        object.items.push_back(std::move(item));
    }
    EXPECT_EQ(groups.all(310, "{MIO").size(), 3U);  // 127 + 73 and 10 bytes
}

TEST(DwgGroupsIn, BinariesWithTheSameCodeTakeTheGroupsOfTheirSize) {
    Items source;
    source.common.handle = {0, 0x30};
    source.items.resize(5);
    source.items[0].code = 102;
    source.items[0].text = "{MIO";
    source.items[1].code = 310;
    source.items[1].data.assign(200, 0x5A);
    source.items[2].code = 310;
    source.items[2].data.assign(10, 0xA5);
    source.items[3].code = 102;
    source.items[3].text = "}";
    source.items[4].code = 70;
    source.items[4].shortValue = 9;
    Items object;
    ASSERT_EQ(fill(object, groupsOf(source)), std::nullopt);
    EXPECT_EQ(object.items, source.items);
}

TEST(DwgGroupsIn, TheColorOfARecord) {
    struct Case {
        RawGroups groups;
        CmColor color;
    };

    const std::array cases{
        Case{{{62, "7"}}, {0, 0xc3000007, 0, {}, {}}},
        Case{{{62, "0"}}, {0, 0xc1000000, 0, {}, {}}},
        Case{{{62, "257"}}, {0, 0xc8000000, 0, {}, {}}},
        Case{{{62, "1"}, {420, "16711680"}}, {0, 0xc2ff0000, 0, {}, {}}},
        Case{{{62, "15"}, {420, "16711680"}}, {15, 0xc2ff0000, 0, {}, {}}},
        Case{{{62, "1"}, {420, "16711680"}, {430, "RAL$Rosso"}},
             {0, 0xc2ff0000, 0, u"Rosso", u"RAL"}},
    };
    for (const Case& each : cases) {
        Sample object = sample();
        RawGroups groups = without(groupsOf(object), 62);
        groups.insert(groups.end(), each.groups.begin(), each.groups.end());
        ASSERT_EQ(fill(object, groups), std::nullopt);
        EXPECT_EQ(object.color, each.color) << each.groups.front().value;
        EXPECT_EQ(groupsOf(object), groups);
        ASSERT_EQ(fill(object, groupsOf(sample())), std::nullopt);
        EXPECT_EQ(object.color, sample().color);
    }
}

TEST(DwgGroupsIn, ANameIsFoundWhateverItsCase) {
    Sample object = sample();
    ASSERT_EQ(fill(object, withAfter(groupsOf(object), 30, {7, "TITOLI"})), std::nullopt);
    EXPECT_EQ(object.style, (Handle{5, 0x18}));
    // Without the group it is the record that the DXF leaves out.
    ASSERT_EQ(fill(object, groupsOf(sample())), std::nullopt);
    EXPECT_EQ(object.style, (Handle{5, 0x17}));
    EXPECT_EQ(fill(object, withAfter(groupsOf(object), 30, {7, "Assente"})),
              "there is no text style named \"Assente\"");
}

TEST(DwgGroupsIn, NothingIsLostInSilence) {
    const RawGroups groups = groupsOf(sample());
    Sample object = sample();
    EXPECT_EQ(fill(object, withAfter(groups, 90, {91, "3"})),
              "there is no place for group 91 \"3\"");
    EXPECT_EQ(fill(object, with(groups, 70, "40000")), "group 70 has the wrong value \"40000\"");
    EXPECT_EQ(fill(object, with(groups, 40, "nan")), "group 40 has the wrong value \"nan\"");
    EXPECT_EQ(fill(object, with(groups, 100, "AcDbThree", 2)),
              "there is no place for group 100 \"AcDbThree\"");
    EXPECT_EQ(fill(object, with(groups, 5, "31")), "its groups have the handle 31");
    EXPECT_EQ(object.common.handle.value, 0x30U);
}

TEST(DwgGroupsIn, ExtendedDataAreReadWhole) {
    Sample object = sample();
    object.common.xdata = acadText("uno");
    RawGroups groups = groupsOf(object);
    const RawGroups added{{1001, "tecnigrafo"}, {1002, "{"},   {1003, "MURI"},  {1004, "0AFF"},
                          {1005, "2F"},         {1010, "1.0"}, {1020, "2.0"},   {1030, "3.0"},
                          {1040, "0.5"},        {1070, "-3"},  {1071, "70000"}, {1002, "}"}};
    groups.insert(groups.end(), added.begin(), added.end());
    ASSERT_EQ(fill(object, groups), std::nullopt);
    ASSERT_EQ(object.common.xdata.size(), 2U);
    EXPECT_EQ(object.common.xdata[0].items[0].text, "uno");
    const XdataApp& app = object.common.xdata[1];
    EXPECT_EQ(app.application, (Handle{5, 0x13}));
    ASSERT_EQ(app.items.size(), 9U);
    EXPECT_EQ(app.items[1].handle, 0x11U);
    EXPECT_EQ(app.items[2].bytes, (std::vector<std::uint8_t>{0x0A, 0xFF}));
    EXPECT_EQ(app.items[4].point, (Point3{1.0, 2.0, 3.0}));
    EXPECT_TRUE(app.items[8].closing);
    ASSERT_EQ(fill(object, groupsOf(sample())), std::nullopt);
    EXPECT_TRUE(object.common.xdata.empty());

    RawGroups wrong = groupsOf(sample());
    wrong.push_back({1001, "ALTRO"});
    EXPECT_EQ(fill(object, wrong), "there is no application named \"ALTRO\"");
    // In the DWG an application without data would end the list.
    wrong.back() = {1001, "ACAD"};
    EXPECT_EQ(fill(object, wrong),
              "the application \"ACAD\" has no extended data, and the DWG cannot hold it");
    wrong.insert(wrong.end(), 3, {1000, std::string(6000, 'x')});
    EXPECT_EQ(fill(object, wrong), "the extended data of \"ACAD\" are longer than 32767 bytes");
}

/// Computed groups that fromGroups() does not read.
struct Computed {
    CommonObject common;
    double real{0.5};
};

template <class Io>
void describe(Io& io, Computed& object) {
    describe(io, object.common);
    io.subclass("AcDbComputed");
    io.dxfOnly(1, "001");
    io.bd(object.real, kNoDxf);
    io.dxfOnly(40, object.real);
    io.dxfOnly(70, 3);
    io.dxfOnly(160, "10000000000000000");
    io.dxfOnly(331, "2F");
}

void fromGroups(Computed& /*object*/, GroupsReader& /*groups*/) {}

TEST(DwgGroupsIn, AComputedGroupIsComparedAsItsCodeSays) {
    Computed object;
    object.common.handle = {0, 0x30};
    const RawGroups groups = groupsOf(object);
    EXPECT_EQ(fill(object, groups), std::nullopt);
    // Other spellings of the same number and of the same handle.
    EXPECT_EQ(fill(object, with(groups, 40, "5e-1")), std::nullopt);
    EXPECT_EQ(fill(object, with(groups, 70, "     3")), std::nullopt);
    EXPECT_EQ(fill(object, with(groups, 331, "02f")), std::nullopt);
    // A text that is a number is a text.
    EXPECT_EQ(fill(object, with(groups, 1, "1")), "the value \"1\" of group 1 cannot be kept");
    // The tolerance of the computed reals is only for rebuild.
    EXPECT_EQ(fill(object, with(groups, 40, "0.5000000001")),
              "the value \"0.5000000001\" of group 40 cannot be kept");
    EXPECT_EQ(fill(object, with(groups, 70, "4")), "the value \"4\" of group 70 cannot be kept");
    EXPECT_EQ(fill(object, with(groups, 331, "30")),
              "the value \"30\" of group 331 cannot be kept");
    // An integer of 64 bits is exact: the next one is the same double.
    EXPECT_EQ(fill(object, with(groups, 160, "+10000000000000000")), std::nullopt);
    EXPECT_EQ(fill(object, with(groups, 160, " 010000000000000000")), std::nullopt);
    EXPECT_EQ(fill(object, with(groups, 160, "10000000000000001")),
              "the value \"10000000000000001\" of group 160 cannot be kept");
}

TEST(DwgGroupsIn, TheIntegersOf64BitsAreExact) {
    constexpr std::int64_t kLowest = std::numeric_limits<std::int64_t>::min();
    constexpr std::int64_t kHighest = std::numeric_limits<std::int64_t>::max();
    const GroupsInContext context = namesIn();
    const auto read = [&context](std::string value) -> std::optional<std::int64_t> {
        const RawGroups groups{{160, std::move(value)}};
        GroupsReader reader(groups, Version::AC1032, context);
        const std::int64_t number = reader.integer(groups.front(), kLowest, kHighest);
        return reader.failure() ? std::nullopt : std::optional{number};
    };
    EXPECT_EQ(read("10000000000000001"), 10'000'000'000'000'001);
    EXPECT_EQ(read(" +10000000000000001"), 10'000'000'000'000'001);
    EXPECT_EQ(read("+9223372036854775807"), kHighest);
    EXPECT_EQ(read("-9223372036854775808"), kLowest);
    EXPECT_EQ(read("+3"), 3);
    EXPECT_EQ(read("3.0"), 3);
    for (const char* const wrong : {"9223372036854775808", "+", "+-3", "-+3", "++3", "3.5", ""}) {
        EXPECT_EQ(read(wrong), std::nullopt) << wrong;
    }
}

TEST(DwgGroupsIn, WithoutGroupsOnlyTheDwgFieldsStay) {
    const Sample object = sample();
    const GroupsInContext context = namesIn();
    const Sample cleared = withoutGroups(object, Version::AC1032, context);
    Sample expected;
    expected.common.reactorCount = 0;
    expected.dwgOnly = 77;
    expected.list = {0.0, 0.0, 0.0};
    EXPECT_EQ(cleared, expected);
}

// ---------------------------------------------------------------------------
// LINE, CIRCLE and ARC
// ---------------------------------------------------------------------------

const ObjectType& rowOf(std::string_view name) {
    const ObjectType* const row = typeToWrite(objectTypes(), name, {});
    EXPECT_NE(row, nullptr) << name;
    return *row;
}

template <class T>
T plainEntity() {
    T entity;
    entity.common.object.handle = {0, 0x30};
    entity.common.layer = {5, 0x10};
    return entity;
}

/// Groups that only the DWG has, not at their default.
template <class T>
T withDwgOnly(T entity) {
    entity.common.shadowFlags = 0;
    entity.common.materialFlags = CommonEntity::kByBlock;
    entity.common.hasFaceVisualStyle = true;
    entity.common.faceVisualStyle = {5, 0x77};
    entity.common.invisible = 4;
    entity.common.lineweight = CommonEntity::kLineweightByLayerToo;
    return entity;
}

LineEntity line() {
    LineEntity entity = withDwgOnly(plainEntity<LineEntity>());
    entity.start = {1.0, 2.0, 0.0};
    entity.end = {3.0, 4.0, 0.0};
    return entity;
}

TEST(DwgGroupsIn, TheThicknessOfALineComesAndGoes) {
    LineEntity thick = line();
    thick.thickness = 2.0;
    LineEntity object = thick;
    ASSERT_EQ(fill(object, groupsOf(line())), std::nullopt);  // the 39 disappears
    EXPECT_EQ(object, line());
    ASSERT_EQ(fill(object, groupsOf(thick)), std::nullopt);
    EXPECT_EQ(object, thick);
    object = {};
    ASSERT_EQ(fill(object, groupsOf(line())), std::nullopt);
    EXPECT_EQ(object.thickness, 0.0);
    EXPECT_EQ(groupsOf(object), groupsOf(line()));
}

TEST(DwgGroupsIn, TheNormalOfALineComesAndGoes) {
    LineEntity turned = line();
    turned.normal = {0.0, 0.0, -1.0};
    LineEntity object = turned;
    ASSERT_EQ(fill(object, groupsOf(line())), std::nullopt);
    EXPECT_EQ(object, line());
    ASSERT_EQ(fill(object, groupsOf(turned)), std::nullopt);
    EXPECT_EQ(object, turned);
    object = {};
    ASSERT_EQ(fill(object, groupsOf(line())), std::nullopt);
    EXPECT_EQ(object.normal, (Point3{0.0, 0.0, 1.0}));
}

TEST(DwgGroupsIn, TheZOfALineComesAndGoes) {
    LineEntity raised = line();
    raised.zeroZ = false;
    raised.end[2] = 7.0;
    LineEntity object = line();
    ASSERT_EQ(fill(object, groupsOf(raised)), std::nullopt);
    EXPECT_EQ(object, raised);
    ASSERT_EQ(fill(object, groupsOf(line())), std::nullopt);
    EXPECT_EQ(groupsOf(object), groupsOf(line()));
}

TEST(DwgGroupsIn, TheAnglesOfAnArcKeepTheirBits) {
    auto arc = plainEntity<ArcEntity>();
    arc.startAngle = 1.0 / 3.0;
    arc.endAngle = 2.5;
    ArcEntity object = arc;
    ASSERT_EQ(fill(object, with(groupsOf(arc), 51, "90.0")), std::nullopt);
    arc.endAngle = core::degreesToRadians(90.0);
    EXPECT_EQ(object, arc);
}

TEST(DwgGroupsIn, AReferenceWithTheSameHandleKeepsItsCode) {
    const GroupsInContext context = namesIn();
    for (const Version version : kVersions) {
        LineEntity entity = line();
        entity.common.mode = CommonEntity::kOwned;
        entity.common.object.owner = {0, 0x21};
        entity.common.object.reactorCount = 2;
        entity.common.object.reactors = {{0, 0xA}, {0, 0}};
        entity.common.layer = {0, 0x11};
        const EncodedObject bits = encoded(entity, version);
        const auto object = rowOf("LINE").decode(version, 0x30, streamsOf(bits));
        ASSERT_TRUE(object.ok());
        const RawGroups groups = groupsOf(entity, version);
        ASSERT_EQ(object.value()->update(groups, version, context), std::nullopt);
        EXPECT_TRUE(sameBits(object.value()->encode(version, 0x30), bits));
        // Another handle takes the kind of its group.
        ASSERT_EQ(object.value()->update(with(groups, 8, "0"), version, context), std::nullopt);
        entity.common.layer = {5, 0x10};
        EXPECT_TRUE(sameBits(object.value()->encode(version, 0x30), encoded(entity, version)));
    }
}

/// Every common property with a group that is not the default.
template <class T>
T withEveryProperty(Version version) {
    T entity = withDwgOnly(plainEntity<T>());
    CommonObject& object = entity.common.object;
    object.owner = {4, 0x21};
    object.reactorCount = 2;
    object.reactors = {{4, 0xA}, {4, 0xB}};
    object.noXdictionary = false;
    object.xdictionary = {3, 0x99};
    object.hasDsData = version >= Version::AC1027;
    object.xdata = acadText("due");
    CommonEntity& common = entity.common;
    common.mode = CommonEntity::kOwned;
    common.hasGraphics = true;
    common.graphics = {1, 2, 3};
    common.graphicsSize = 3;
    common.color = {EnColor::kHasRgb | EnColor::kHasTransparency | 30, 0xc2ff8000, 0x0200007F};
    common.linetypeScale = 2.5;
    common.layer = {5, 0x11};
    common.linetypeFlags = CommonEntity::kWithHandle;
    common.linetype = {5, 0x16};
    common.materialFlags = CommonEntity::kWithHandle;
    common.material = {5, 0x40};
    common.shadowFlags = 2;
    common.plotStyleFlags = CommonEntity::kWithHandle;
    common.plotStyle = {5, 0x41};
    common.hasFullVisualStyle = true;
    common.fullVisualStyle = {5, 0x42};
    common.invisible = 5;
    common.lineweight = 7;
    return entity;
}

/// With and without every property, over an object that has them, over one
/// that does not and over a new one.
template <class T>
void expectEveryProperty(std::string_view name) {
    const ObjectType& row = rowOf(name);
    const GroupsInContext context = namesIn();
    for (const Version version : kVersions) {
        SCOPED_TRACE(std::string{name} + " " + std::to_string(static_cast<int>(version)));
        const T full = withEveryProperty<T>(version);
        const T plain = withDwgOnly(plainEntity<T>());
        for (const T& from : {full, plain, T{}}) {
            for (const T& to : {full, plain}) {
                const RawGroups groups = groupsOf(to, version);
                const EncodedObject bits = encoded(from, version);
                auto object = row.decode(version, 0x30, streamsOf(bits));
                ASSERT_TRUE(object.ok());
                if (from.common.object.handle.value == 0) {
                    object = row.create();
                }
                const auto error = object.value()->update(groups, version, context);
                ASSERT_FALSE(error.has_value()) << (error ? error->message : std::string{});
                EXPECT_EQ(object.value()->groups(version, namesOut()).groups, groups);
                const auto again =
                    row.decode(version, 0x30, streamsOf(object.value()->encode(version, 0x30)));
                ASSERT_TRUE(again.ok());
                EXPECT_EQ(again.value()->groups(version, namesOut()).groups, groups);
            }
        }
        // The same groups give back the same bits.
        const EncodedObject bits = encoded(full, version);
        const auto object = row.decode(version, 0x30, streamsOf(bits));
        ASSERT_TRUE(object.ok());
        ASSERT_EQ(object.value()->update(groupsOf(full, version), version, context), std::nullopt);
        EXPECT_TRUE(sameBits(object.value()->encode(version, 0x30), bits));
    }
}

TEST(DwgGroupsIn, EveryCommonPropertyOfALine) {
    expectEveryProperty<LineEntity>("LINE");
}

TEST(DwgGroupsIn, EveryCommonPropertyOfACircle) {
    expectEveryProperty<CircleEntity>("CIRCLE");
}

TEST(DwgGroupsIn, EveryCommonPropertyOfAnArc) {
    expectEveryProperty<ArcEntity>("ARC");
}

TEST(DwgGroupsIn, TheCommonPropertiesChangeOneByOne) {
    const LineEntity plain = line();
    const auto changed = [&plain](const RawGroup& group, int after) {
        LineEntity object = plain;
        EXPECT_EQ(fill(object, withAfter(groupsOf(plain), after, group)), std::nullopt);
        EXPECT_EQ(groupsOf(object), withAfter(groupsOf(plain), after, group));
        return object;
    };
    LineEntity expected = plain;
    expected.common.linetypeFlags = CommonEntity::kByBlock;
    EXPECT_EQ(changed({6, "ByBlock"}, 8), expected);
    expected.common.linetypeFlags = CommonEntity::kContinuous;
    EXPECT_EQ(changed({6, "Continuous"}, 8), expected);
    expected = plain;
    expected.common.color.colorNumber = 0;
    EXPECT_EQ(changed({62, "0"}, 8), expected);
    expected = plain;
    expected.common.invisible = 5;
    EXPECT_EQ(changed({60, "1"}, 8), expected);
    expected = plain;
    expected.common.lineweight = 31;
    EXPECT_EQ(changed({370, "-3"}, 8), expected);
    expected = plain;
    expected.common.plotStyleFlags = CommonEntity::kByBlock;
    EXPECT_EQ(changed({380, "1"}, 8), expected);

    // What another program writes, and says nothing.
    for (const RawGroup& group : {RawGroup{6, "BYLAYER"}, RawGroup{62, "256"}, RawGroup{48, "1.0"},
                                  RawGroup{60, "0"}, RawGroup{370, "-1"}, RawGroup{67, "0"}}) {
        LineEntity object = plain;
        EXPECT_EQ(fill(object, withAfter(groupsOf(plain), 8, group)), std::nullopt);
        EXPECT_EQ(object, plain) << group.code;
    }
    LineEntity object = plain;
    EXPECT_EQ(fill(object, withAfter(groupsOf(plain), 8, {370, "17"})),
              "there is no lineweight 17");
    EXPECT_EQ(fill(object, withAfter(groupsOf(plain), 8, {430, "RAL$Rosso"})),
              "there is no book colour named \"RAL$Rosso\"");
}

TEST(DwgGroupsIn, TheOwnerSaysTheSpace) {
    LineEntity object = line();
    const RawGroups groups = groupsOf(object);
    ASSERT_EQ(fill(object, with(groups, 330, "1E")), std::nullopt);
    EXPECT_EQ(object.common.mode, CommonEntity::kPaperSpace);
    ASSERT_EQ(fill(object, with(groups, 330, "21")), std::nullopt);
    EXPECT_EQ(object.common.mode, CommonEntity::kOwned);
    EXPECT_EQ(object.common.object.owner, (Handle{4, 0x21}));
    ASSERT_EQ(fill(object, groups), std::nullopt);
    EXPECT_EQ(object.common.mode, CommonEntity::kModelSpace);

    // Without an owner the 67 tells it, as for a new object.
    const RawGroups model = without(groups, 330);
    const RawGroups paper = withAfter(model, 100, {67, "1"});
    LineEntity expected = line();
    expected.common.mode = CommonEntity::kPaperSpace;
    object = line();
    ASSERT_EQ(fill(object, paper), std::nullopt);
    EXPECT_EQ(object, expected);
    ASSERT_EQ(fill(object, paper), std::nullopt);
    EXPECT_EQ(object, expected);
    LineEntity created;
    ASSERT_EQ(fill(created, paper), std::nullopt);
    EXPECT_EQ(created.common.mode, CommonEntity::kPaperSpace);
    // The 67 that disappears is a 0.
    ASSERT_EQ(fill(object, model), std::nullopt);
    EXPECT_EQ(object, line());
    // An owner 0 is no owner.
    ASSERT_EQ(fill(object, withAfter(with(groups, 330, "0"), 100, {67, "1"})), std::nullopt);
    EXPECT_EQ(object, expected);
}

TEST(DwgGroupsIn, TheSpaceThatIsNotOfTheOwnerIsAnError) {
    constexpr std::uint64_t kBlock = 0x21;
    constexpr std::uint64_t kOtherLayout = 0x22;
    constexpr std::uint64_t kInsertInPaper = 0x23;
    constexpr std::uint64_t kUnknown = 0x24;
    const std::map<std::uint64_t, RawGroups> others{
        {kBlock, {{0, "BLOCK_RECORD"}, {2, "Vite"}}},
        {kOtherLayout, {{0, "BLOCK_RECORD"}, {2, "*PAPER_SPACE0"}}},
        {kInsertInPaper, {{0, "INSERT"}, {100, "AcDbEntity"}, {67, "1"}}}};
    GroupsInContext context = namesIn();
    context.groupsOf = [&others](std::uint64_t handle) -> const RawGroups* {
        const auto found = others.find(handle);
        return found == others.end() ? nullptr : &found->second;
    };
    const auto update = [&context](std::uint64_t owner, std::string flag, bool named) {
        LineEntity object = line();
        object.common.mode = CommonEntity::kOwned;
        object.common.object.owner = {4, owner};
        const LineEntity before = object;
        RawGroups groups = withAfter(groupsOf(object), 100, {67, std::move(flag)});
        if (!named) {
            groups = without(std::move(groups), 330);
        }
        auto failure =
            fillFields(detail::describedFields(object), groups, Version::AC1032, context);
        EXPECT_TRUE(failure || object == before);
        return failure;
    };
    const std::string wrong1 = "the value \"1\" of group 67 is not that of its owner";
    const std::string wrong0 = "the value \"0\" of group 67 is not that of its owner";
    for (const bool named : {true, false}) {
        EXPECT_EQ(update(kBlock, "1", named), wrong1);
        EXPECT_EQ(update(kBlock, "0", named), std::nullopt);
        EXPECT_EQ(update(kOtherLayout, "1", named), std::nullopt);
        EXPECT_EQ(update(kOtherLayout, "0", named), wrong0);
        EXPECT_EQ(update(kInsertInPaper, "1", named), std::nullopt);
    }
    // Nothing tells where the owner is: the groups must at least name it.
    EXPECT_EQ(update(kUnknown, "1", true), std::nullopt);
    EXPECT_EQ(update(kUnknown, "1", false), wrong1);

    LineEntity object = line();
    EXPECT_EQ(fill(object, withAfter(groupsOf(line()), 100, {67, "1"})), wrong1);
}

TEST(DwgGroupsIn, AnEntityThatLosesItsOwnerGoesToTheSpaceOfThe67) {
    constexpr std::uint64_t kOtherLayout = 0x22;
    const RawGroups layout{{0, "BLOCK_RECORD"}, {2, "*PAPER_SPACE0"}};
    GroupsInContext context = namesIn();
    context.groupsOf = [&layout](std::uint64_t handle) -> const RawGroups* {
        return handle == kOtherLayout ? &layout : nullptr;
    };
    GroupsContext names = namesOut();
    names.inPaperSpace = [](std::uint64_t owner) {
        return owner == kOtherLayout;
    };
    const auto owned = [](std::uint64_t owner) {
        LineEntity entity = line();
        entity.common.mode = CommonEntity::kOwned;
        entity.common.object.owner = {4, owner};
        return entity;
    };
    for (const Version version : kVersions) {
        // The groups after the update of a line with this owner, written and
        // read again.
        const auto updated = [&](std::uint64_t owner, const RawGroups& groups) {
            const EncodedObject bits = encoded(owned(owner), version);
            const auto object = rowOf("LINE").decode(version, 0x30, streamsOf(bits));
            EXPECT_TRUE(object.ok());
            EXPECT_EQ(object.value()->update(groups, version, context), std::nullopt);
            const EncodedObject written = object.value()->encode(version, 0x30);
            const auto again = rowOf("LINE").decode(version, 0x30, streamsOf(written));
            EXPECT_TRUE(again.ok());
            return again.value()->groups(version, names).groups;
        };
        const RawGroups model = groupsOf(line(), version);
        const RawGroups paper = withAfter(with(model, 330, "1E"), 100, {67, "1"});
        const RawGroups none = with(model, 330, "0");
        for (const std::uint64_t owner : {std::uint64_t{0x21}, kOtherLayout}) {
            EXPECT_EQ(updated(owner, withAfter(none, 100, {67, "1"})), paper);
            EXPECT_EQ(updated(owner, withAfter(none, 100, {67, "0"})), model);
            EXPECT_EQ(updated(owner, none), model);
        }
        // An owner that was already 0 is the same value, unless the 67 moves it.
        EXPECT_EQ(updated(0, none), none);
        EXPECT_EQ(updated(0, withAfter(none, 100, {67, "1"})), paper);
        EXPECT_EQ(updated(0, withAfter(without(none, 330), 100, {67, "1"})), paper);
    }
}

TEST(DwgGroupsIn, AnObjectGoesToAnotherVersion) {
    const GroupsInContext context = namesIn();
    for (const auto& [from, to] : {std::pair{Version::AC1024, Version::AC1032},
                                   std::pair{Version::AC1032, Version::AC1024}}) {
        auto entity = withEveryProperty<LineEntity>(from);
        const EncodedObject bits = encoded(entity, from);
        const auto object = rowOf("LINE").decode(from, 0x30, streamsOf(bits));
        ASSERT_TRUE(object.ok());
        ASSERT_EQ(object.value()->update(groupsOf(entity, from), to, context), std::nullopt);
        // The bit of AC1027 and later has its default, or is not there.
        entity.common.object.hasDsData = false;
        if (to == Version::AC1024) {
            EXPECT_TRUE(sameBits(object.value()->encode(to, 0x30), encoded(entity, to)));
            continue;
        }
        EXPECT_TRUE(sameBits(object.value()->encode(to, 0x30), encoded(entity, to)));
        const auto again = rowOf("LINE").decode(to, 0x30, streamsOf(encoded(entity, to)));
        ASSERT_TRUE(again.ok());
        EXPECT_FALSE(again.value()->common().hasDsData);
    }
}

TEST(DwgGroupsIn, AFailureTellsTheTypeAndTheHandle) {
    const GroupsInContext context = namesIn();
    const auto expected = [](std::string message) {
        return Error{Error::Kind::Unsupported, 0, std::move(message)};
    };
    const auto created = rowOf("LINE").create();
    EXPECT_EQ(created->update(with(groupsOf(line()), 8, "Assente"), Version::AC1032, context),
              expected("LINE 30: there is no layer named \"Assente\""));
    EXPECT_EQ(rowOf("CIRCLE").create()->update({{5, "2A4"}, {999, "x"}}, Version::AC1032, context),
              expected("CIRCLE 2A4: there is no place for group 999 \"x\""));
    // The handle is that of the object, not the one of the groups.
    const EncodedObject bits = encoded(line());
    const auto read = rowOf("LINE").decode(Version::AC1032, 0x30, streamsOf(bits));
    ASSERT_TRUE(read.ok());
    EXPECT_EQ(read.value()->update(with(groupsOf(line()), 5, "31"), Version::AC1032, context),
              expected("LINE 30: its groups have the handle 31"));
}

// ---------------------------------------------------------------------------
// The registry
// ---------------------------------------------------------------------------

/// Two types with the same DXF name, which the 70 tells apart.
struct Flat : Sample {};

struct Curved : Sample {};

/// A type without fromGroups(), like its base would be without its own.
struct NotReady : Sample {};

void fromGroups(Flat& object, GroupsReader& groups) {
    fromGroups(static_cast<Sample&>(object), groups);
}

void fromGroups(Curved& object, GroupsReader& groups) {
    fromGroups(static_cast<Sample&>(object), groups);
}

bool isTypeOf(const Curved* /*type*/, const RawGroups& groups) {
    return std::ranges::find(groups, RawGroup{70, "1"}) != groups.end();
}

TEST(DwgGroupsIn, TheTypeToWrite) {
    const std::vector types{classType<Flat>("SHAPED", DxfSection::Entities),
                            classType<Curved>("SHAPED", DxfSection::Entities),
                            classType<NotReady>("LATER", DxfSection::Entities)};
    EXPECT_EQ(typeToWrite(types, "SHAPED", {{70, "0"}}), types.data());
    EXPECT_EQ(typeToWrite(types, "SHAPED", {{70, "1"}}), types.data() + 1);
    EXPECT_FALSE(types[2].ready);
    EXPECT_EQ(typeToWrite(types, "LATER", {}), nullptr);
    EXPECT_EQ(typeToWrite(types, "UNKNOWN", {}), nullptr);
    const GroupsInContext context = namesIn();
    EXPECT_EQ(types[2].create()->update({{5, "7"}}, Version::AC1032, context),
              (Error{Error::Kind::Unsupported, 0,
                     "LATER 7: objects of this type cannot be written yet"}));
}

// ---------------------------------------------------------------------------
// rebuildDwg
// ---------------------------------------------------------------------------

/// A type whose fromGroups() is wrong for some handles.
struct Fallible {
    CommonObject common;
    double angle{0.0};
    bool marked{false};
    double stored{0.0};
    double shown{0.0};  ///< what the bits say in `stored`
    double far{0.0};

    static constexpr std::uint64_t kRight = 0x31;
    static constexpr std::uint64_t kWrongValue = 0x32;
    static constexpr std::uint64_t kMissingGroup = 0x33;
    static constexpr std::uint64_t kWrongBits = 0x34;
    static constexpr std::uint64_t kFarPoint = 0x35;
};

template <class Io>
void describe(Io& io, Fallible& object) {
    describe(io, object.common);
    io.subclass("AcDbFallible");
    io.bd(object.angle, kNoDxf);
    io.dxfOnly(50, [&object] { return core::radiansToDegrees(object.angle); });
    io.b(object.marked, kNoDxf);
    io.onlyIf(object.marked);
    io.dxfOnly(290, 1);
    io.bd(object.stored, kNoDxf);
    if constexpr (std::same_as<Io, BitIn>) {
        object.shown = object.stored;
    }
    io.dxfOnly(44, object.shown);
    io.bd(object.far, kNoDxf);
    io.dxfOnly(10, object.far);
}

void fromGroups(Fallible& object, GroupsReader& groups) {
    const std::uint64_t handle = groups.handle(*groups.first(5));
    groups.setAngle(object.angle, groups.first(50));
    object.angle += handle == Fallible::kWrongValue ? 1e-6 : 0.0;
    object.marked = groups.first(290) != nullptr && handle != Fallible::kMissingGroup;
    object.shown = groups.real(*groups.first(44));
    object.stored = object.shown + (handle == Fallible::kWrongBits ? 1.0 : 0.0);
    object.far = groups.real(*groups.first(10)) + (handle == Fallible::kFarPoint ? 1e-4 : 0.0);
}

constexpr std::uint16_t kClass = 500;
constexpr std::uint16_t kOtherClass = 501;

std::string fallibleDrawing() {
    testing::DwgBuild build;
    DwgClass fallible;
    fallible.number = kClass;
    fallible.dxfName = "FALLIBLE";
    DwgClass later = fallible;
    later.number = kOtherClass;
    later.dxfName = "LATER";
    build.classes = {fallible, later};
    for (std::uint64_t handle = Fallible::kRight; handle <= Fallible::kFarPoint; ++handle) {
        Fallible object;
        object.common.handle = {0, handle};
        object.common.owner = {4, 0xC};
        object.angle = 0.7;
        object.marked = true;
        object.stored = 3.0;
        object.far = 1'000'000.0;
        build.objects.push_back(objectOf(handle, kClass, object));
    }
    for (const std::uint64_t handle : {0x41U, 0x42U}) {
        NotReady object;
        object.common.handle = {0, handle};
        build.objects.push_back(objectOf(handle, kOtherClass, object));
    }
    return build.build();
}

TEST(DwgRebuild, FindsTheInversesThatAreWrong) {
    const std::vector types{classType<Fallible>("FALLIBLE", DxfSection::Objects),
                            classType<NotReady>("LATER", DxfSection::Objects)};
    const auto report = rebuildDwg(fallibleDrawing(), {}, types);
    ASSERT_TRUE(report.ok()) << report.error().message;
    std::vector<std::pair<std::uint64_t, int>> differences;
    for (const RebuildDifference& difference : report.value().differences) {
        EXPECT_EQ(difference.dxfName, "FALLIBLE");
        differences.emplace_back(difference.handle, difference.code);
    }
    const std::vector<std::pair<std::uint64_t, int>> expected{{Fallible::kWrongValue, 50},
                                                              {Fallible::kMissingGroup, 0},
                                                              {Fallible::kWrongBits, 44},
                                                              {Fallible::kFarPoint, 10}};
    EXPECT_EQ(differences, expected);
    EXPECT_EQ(report.value().compared, (std::map<std::string, int>{{"FALLIBLE", 5}}));
    EXPECT_EQ(report.value().missing, (std::map<std::string, int>{{"HEADER", 1}, {"LATER", 2}}));

    const std::array<std::string, 1> later{"LATER"};
    const auto only = rebuildDwg(fallibleDrawing(), later, types);
    ASSERT_TRUE(only.ok());
    EXPECT_TRUE(only.value().compared.empty());
    EXPECT_EQ(only.value().missing, (std::map<std::string, int>{{"LATER", 2}}));
}

TEST(DwgRebuild, AFileThatCannotBeReadIsAnError) {
    const auto report = io::rebuildDwg("AC1032", {});
    ASSERT_FALSE(report.ok());
    EXPECT_EQ(report.error(), io::readDwg("AC1032").error());
}

class DwgRebuildDrawing : public ::testing::TestWithParam<const char*> {};

TEST_P(DwgRebuildDrawing, LinesCirclesAndArcsAreTheSame) {
    const std::filesystem::path path =
        std::filesystem::path{TG_DWG_WRITE_TEST_SOURCES} / GetParam();
    const std::ifstream input{path, std::ios::binary};
    if (!input) {
        GTEST_SKIP() << "the drawings of the cases are not downloaded";
    }
    // Not std::istreambuf_iterator: see cadx_test.cpp.
    std::ostringstream stream;
    stream << input.rdbuf();
    const std::string bytes = std::move(stream).str();
    const std::array<std::string, 3> types{"LINE", "CIRCLE", "ARC"};
    const auto report = io::rebuildDwg(bytes, types);
    ASSERT_TRUE(report.ok()) << report.error().message;
    for (const RebuildDifference& difference : report.value().differences) {
        ADD_FAILURE() << difference.dxfName << " " << std::hex << difference.handle << " "
                      << std::dec << difference.code;
    }
    EXPECT_TRUE(report.value().missing.empty());
    // The mirrored entities are circles and arcs, without lines.
    const bool hasLines = std::string_view{GetParam()}.starts_with("dwg-entita-base");
    for (const std::string& type : types) {
        EXPECT_EQ(report.value().compared.contains(type), type != "LINE" || hasLines) << type;
    }
}

INSTANTIATE_TEST_SUITE_P(Versions, DwgRebuildDrawing,
                         ::testing::Values("dwg-entita-base-2010", "dwg-entita-base-2013",
                                           "dwg-entita-base-2018", "dwg-specchiati-2010",
                                           "dwg-specchiati-2013", "dwg-specchiati-2018"));

}  // namespace
}  // namespace tg::io::dwg
