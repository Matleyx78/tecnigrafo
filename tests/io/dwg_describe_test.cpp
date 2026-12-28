// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The groups of the twin LINE 94 come from dwg-entita-base-2018.dxf of
// Matleyx78/dxf-test-file at 7cd064d (AutoCAD's DXF of the DWG).

#include "dwg/dwg_describe.hpp"

#include "dwg/dwg_bits.hpp"
#include "dwg/dwg_common.hpp"
#include "dwg/dwg_io.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/core/spline.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/result.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

constexpr std::array<Version, 3> kVersions{Version::AC1024, Version::AC1027, Version::AC1032};

// Handle codes as on the wire: 0 the object itself, 3 hard owner, 4 soft
// pointer, 5 hard pointer, 6 the next handle, 8 the previous, 0xA and 0xC an
// offset added or subtracted.
constexpr std::uint8_t kOwnCode = 0;
constexpr std::uint8_t kHardOwner = 3;
constexpr std::uint8_t kSoftPointer = 4;
constexpr std::uint8_t kHardPointer = 5;
constexpr std::uint8_t kNextCode = 6;
constexpr std::uint8_t kPreviousCode = 8;
constexpr std::uint8_t kAddCode = 0xa;
constexpr std::uint8_t kSubtractCode = 0xc;

constexpr std::uint64_t kModelSpace = 0x70;
constexpr std::uint64_t kPaperSpace = 0x6c;
constexpr std::uint64_t kOtherLayout = 0x95;

using Groups = core::RawGroups;
using Names = std::map<std::uint64_t, std::string>;

GroupsContext contextWith(Names names) {
    GroupsContext context;
    context.nameOf = [names =
                          std::move(names)](std::uint64_t handle) -> std::optional<std::string> {
        const auto found = names.find(handle);
        if (found == names.end()) {
            return std::nullopt;
        }
        return found->second;
    };
    context.modelSpace = kModelSpace;
    context.paperSpace = kPaperSpace;
    context.inPaperSpace = [](std::uint64_t owner) {
        return owner == kPaperSpace || owner == kOtherLayout;
    };
    return context;
}

std::string num(double value) {
    return formatNumber(value);
}

/// The three streams of one object, written.
struct Written {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;

    [[nodiscard]] ObjectBits bits() const {
        return {{data.bytes(), 0, data.position()},
                {strings.bytes(), 0, strings.position()},
                {handles.bytes(), 0, handles.position()}};
    }
};

template <class T>
Written write(T object, Version version, std::uint64_t handle) {
    Written written;
    BitOut out(version, handle, written.data, written.strings, written.handles);
    describe(out, object);
    return written;
}

template <class T>
Result<T> read(const Written& written, Version version, std::uint64_t handle) {
    BitReader data(written.data.bytes(), 0, written.data.position());
    BitReader strings(written.strings.bytes(), 0, written.strings.position());
    BitReader handles(written.handles.bytes(), 0, written.handles.position());
    return decodeObject<T>(version, handle, data, strings, handles);
}

// ---------------------------------------------------------------------------
// A probe type with a field of every encoding
// ---------------------------------------------------------------------------

struct Probe {
    CommonObject common;
    bool flag{};
    std::uint8_t twoBits{};
    std::uint8_t threeBits{};
    std::int16_t bitShort{};
    std::int32_t bitLong{};
    std::uint64_t bitLongLong{};
    double bitDouble{};
    std::uint8_t rawChar{};
    std::int16_t rawShort{};
    std::int32_t rawLong{};
    double rawDouble{};
    Point2 raw2{};
    Point3 raw3{};
    Point2 bit2{};
    Point3 bit3{};
    std::int64_t modular{};
    std::uint32_t modularShort{};
    std::uint64_t unsignedModular{};
    double withDefault{};
    double thickness{};
    Point3 extrusion{0.0, 0.0, 1.0};
    std::uint16_t objectType{};
    std::string label;
    Handle reference;
    Handle layer;
    CmColor color;
    std::int16_t dwgOnly{};
    std::int16_t since2013{};
    Point2 start{};
    Point2 end{};
    std::int32_t count{};
    std::vector<double> values;
    Sentinel mark{};
    std::int32_t tail{};

    friend bool operator==(const Probe&, const Probe&) = default;
};

template <class Io>
void describe(Io& io, Probe& probe) {
    describe(io, probe.common);
    io.subclass("AcDbProbe");
    io.b(probe.flag, 290);
    io.bb(probe.twoBits, 280);
    io.b3(probe.threeBits, 281);
    io.bs(probe.bitShort, 70);
    io.bl(probe.bitLong, 90);
    io.bll(probe.bitLongLong, 160);
    io.bd(probe.bitDouble, 40);
    io.rc(probe.rawChar, 282);
    io.rs(probe.rawShort, 71);
    io.rl(probe.rawLong, 91);
    io.rd(probe.rawDouble, 41);
    io.rd2(probe.raw2, 12);
    io.rd3(probe.raw3, 13);
    io.bd2(probe.bit2, 14);
    io.bd3(probe.bit3, 15);
    io.mc(probe.modular, 92);
    io.ms(probe.modularShort, 93);
    io.umc(probe.unsignedModular, 94);
    io.dd(probe.withDefault, 2.5, 42);
    io.bt(probe.thickness, 39);
    io.be(probe.extrusion, 210);
    io.ot(probe.objectType, 72);
    io.text(probe.label, 1);
    io.handle(probe.reference, 340);
    io.name(probe.layer, 8);
    io.color(probe.color, ColorGroups{});
    io.bs(probe.dwgOnly, kNoDxf);
    if (io.since(Version::AC1027)) {
        io.bs(probe.since2013, 73);
    }
    io.dxfOnly(74, [&probe] { return probe.bitShort + 1; });
    // X and Y interleaved in the bits, as a LINE; 10 20 11 21 in the DXF.
    io.beginOrder();
    io.rank(0);
    io.rd(probe.start[0], 10);
    io.rank(2);
    io.dd(probe.end[0], probe.start[0], 11);
    io.rank(1);
    io.rd(probe.start[1], 20);
    io.rank(3);
    io.dd(probe.end[1], probe.start[1], 21);
    io.endOrder();
    io.bl(probe.count, kNoDxf);
    io.resize(probe.values, probe.count, Stream::Data, 2);
    for (auto& value : probe.values) {
        io.bd(value, 43);
    }
    io.sn(probe.mark, kNoDxf);
    io.rl(probe.tail, 95);
}

constexpr std::uint64_t kProbeHandle = 0x2a;

Probe probe() {
    Probe probe;
    probe.common.handle = {kOwnCode, kProbeHandle};
    probe.common.owner = {kSoftPointer, 0x1f};
    probe.common.reactorCount = 1;
    probe.common.reactors = {{kSoftPointer, 0x1f}};
    probe.flag = true;
    probe.twoBits = 2;
    probe.threeBits = 5;
    probe.bitShort = -300;
    probe.bitLong = 123456;
    probe.bitLongLong = 0x123456789a;
    probe.bitDouble = 1.5;
    probe.rawChar = 200;
    probe.rawShort = -2;
    probe.rawLong = -70000;
    probe.rawDouble = 0.25;
    probe.raw2 = {1.0, 2.0};
    probe.raw3 = {3.0, 4.0, 5.0};
    probe.bit2 = {0.0, 1.0};
    probe.bit3 = {1.0, 1.0, 1.0};
    probe.modular = -1234567;
    probe.modularShort = 40000;
    probe.unsignedModular = 0x1ffffffff;
    probe.withDefault = 2.5;
    probe.thickness = 0.75;
    probe.objectType = 0x1f2;
    probe.label = "Probe \xE2\x9C\x93";
    probe.reference = {kHardPointer, 0x99};
    probe.layer = {kHardPointer, 0x10};
    probe.color.index = 5;
    probe.color.rgb = 0xc2112233;
    probe.color.name = u"RED";
    probe.color.bookName = u"RAL";
    probe.dwgOnly = 7;
    probe.since2013 = 9;
    probe.start = {1.0, 2.0};
    probe.end = {3.0, 4.0};
    probe.count = 2;
    probe.values = {0.5, 2.0};
    probe.mark = {0x95, 0xa0, 0x4e, 0x28, 0x99, 0x82, 0x1a, 0xe5,
                  0x5e, 0x41, 0xe0, 0x5f, 0x9d, 0x3a, 0x4d, 0x00};
    return probe;
}

Groups probeGroups(Version version) {
    Groups groups{
        {5, "2A"},
        {102, "{ACAD_REACTORS"},
        {330, "1F"},
        {102, "}"},
        {330, "1F"},
        {100, "AcDbProbe"},
        {290, "1"},
        {280, "2"},
        {281, "5"},
        {70, "-300"},
        {90, "123456"},
        {160, std::to_string(0x123456789aULL)},
        {40, num(1.5)},
        {282, "200"},
        {71, "-2"},
        {91, "-70000"},
        {41, num(0.25)},
        {12, num(1.0)},
        {22, num(2.0)},
        {13, num(3.0)},
        {23, num(4.0)},
        {33, num(5.0)},
        {14, num(0.0)},
        {24, num(1.0)},
        {15, num(1.0)},
        {25, num(1.0)},
        {35, num(1.0)},
        {92, "-1234567"},
        {93, "40000"},
        {94, std::to_string(0x1ffffffffULL)},
        {42, num(2.5)},
        {39, num(0.75)},
        {210, num(0.0)},
        {220, num(0.0)},
        {230, num(1.0)},
        {72, "498"},
        {1, "Probe \xE2\x9C\x93"},
        {340, "99"},
        {8, "Walls"},
        {62, "5"},
        {420, std::to_string(0x112233)},
        {430, "RAL$RED"},
    };
    if (version != Version::AC1024) {
        groups.push_back({73, "9"});
    }
    const Groups rest{
        {74, "-299"},   {10, num(1.0)}, {20, num(2.0)}, {11, num(3.0)},
        {21, num(4.0)}, {43, num(0.5)}, {43, num(2.0)}, {95, "0"},
    };
    groups.insert(groups.end(), rest.begin(), rest.end());
    return groups;
}

TEST(DwgDescribe, BitOutThenBitInGivesTheSameFieldsInTheThreeVersions) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        auto expected = probe();
        const auto written = write(expected, version, kProbeHandle);
        const auto decoded = read<Probe>(written, version, kProbeHandle);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        if (version == Version::AC1024) {
            expected.since2013 = 0;  // only since AC1027
        }
        EXPECT_EQ(decoded.value(), expected);
    }
}

TEST(DwgDescribe, TheVersionConditionChangesTheBits) {
    const auto old = write(probe(), Version::AC1024, kProbeHandle);
    const auto recent = write(probe(), Version::AC1027, kProbeHandle);
    // AC1027 adds has_ds_data (B) to the common data and the BS 9 (8 + 2 bits).
    EXPECT_EQ(recent.data.position(), old.data.position() + 1 + 10);
}

TEST(DwgDescribe, GroupsOutGivesTheGroupsInTheDeclaredOrder) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        const auto result = objectGroups(probe(), version, contextWith({{0x10, "Walls"}}));
        EXPECT_FALSE(result.unreadableName.has_value());
        EXPECT_TRUE(result.droppedUnits.empty());
        EXPECT_FALSE(result.spline.has_value());
        EXPECT_EQ(result.groups, probeGroups(version));
    }
}

TEST(DwgDescribe, RecodeObjectFindsNoDifferenceOnTheBitsItRead) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        const auto written = write(probe(), version, kProbeHandle);
        const auto decoded = read<Probe>(written, version, kProbeHandle);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        EXPECT_EQ(recodeObject(decoded.value(), version, kProbeHandle, written.bits()),
                  std::nullopt);
    }
}

TEST(DwgDescribe, RecodeObjectGivesTheFirstBitThatDiffers) {
    const auto version = Version::AC1032;
    const auto written = write(probe(), version, kProbeHandle);
    const auto bits = written.bits();

    // The tail is the last RL of the data stream; 0 against 256 differs in
    // the last bit of its second byte (little-endian).
    auto changed = probe();
    changed.tail = 256;
    EXPECT_EQ(recodeObject(changed, version, kProbeHandle, bits),
              (BitDifference{Stream::Data, written.data.position() - 32 + 15}));

    // The label is first in the string stream: after its BS length, 'P'
    // (0x50) against 'Q' (0x51) differs in the last bit of the first unit.
    changed = probe();
    changed.label = "Qrobe \xE2\x9C\x93";
    BitWriter length;
    length.writeBS(7);
    EXPECT_EQ(recodeObject(changed, version, kProbeHandle, bits),
              (BitDifference{Stream::Strings, length.position() + 7}));

    // The reference comes after the owner and the reactor in the handle
    // stream; 0x99 against 0x98 differs in the last bit of its value.
    changed = probe();
    changed.reference.value = 0x98;
    BitWriter before;
    before.writeH(probe().common.owner, kProbeHandle);
    before.writeH(probe().common.reactors.front(), kProbeHandle);
    EXPECT_EQ(recodeObject(changed, version, kProbeHandle, bits),
              (BitDifference{Stream::Handles, before.position() + 8 + 7}));

    // A stream longer than the one read differs where the read one ends.
    changed = probe();
    changed.count = 3;
    changed.values.push_back(1.0);
    changed.tail = 0;
    const auto difference = recodeObject(changed, version, kProbeHandle, bits);
    ASSERT_TRUE(difference.has_value());
    EXPECT_EQ(difference.value_or(BitDifference{Stream::Handles, 0}).stream, Stream::Data);
}

TEST(DwgDescribe, TextKeepsALoneSurrogateInTheBits) {
    auto object = probe();
    const std::u16string lone{u'a', char16_t{0xd800}, u'b'};
    object.label = toWtf8(lone);
    const auto written = write(object, Version::AC1032, kProbeHandle);
    const auto decoded = read<Probe>(written, Version::AC1032, kProbeHandle);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    EXPECT_EQ(fromWtf8(decoded.value().label), lone);
    EXPECT_EQ(recodeObject(decoded.value(), Version::AC1032, kProbeHandle, written.bits()),
              std::nullopt);
    // In the groups the lone surrogate becomes U+FFFD.
    const auto groups =
        objectGroups(object, Version::AC1032, contextWith({{0x10, "Walls"}})).groups;
    EXPECT_NE(std::ranges::find(groups, core::RawGroup{1,
                                                       "a\xEF\xBF\xBD"
                                                       "b"}),
              groups.end());
}

TEST(DwgDescribe, WtfEightRoundTrips) {
    const std::u16string pair{char16_t{0xd83d}, char16_t{0xde00}};
    const std::u16string units = u"x" + pair + u"y" + char16_t{0xdc00} + char16_t{0xd800};
    EXPECT_EQ(fromWtf8(toWtf8(units)), units);
    EXPECT_EQ(toWtf8(pair), "\xF0\x9F\x98\x80");
    EXPECT_EQ(fromWtf8("\xFF"
                       "a"),
              (std::u16string{char16_t{0xfffd}, u'a'}));
}

// ---------------------------------------------------------------------------
// Counts and sizes read from the file
// ---------------------------------------------------------------------------

struct Counted {
    std::int32_t count{};
    std::vector<double> values;

    friend bool operator==(const Counted&, const Counted&) = default;
};

template <class Io>
void describe(Io& io, Counted& counted) {
    io.bl(counted.count, kNoDxf);
    io.resize(counted.values, counted.count, Stream::Data, 2);
    for (auto& value : counted.values) {
        io.bd(value, 40);
    }
}

TEST(DwgDescribe, ACountLargerThanTheBitsLeftFailsWithoutReserving) {
    for (const std::int32_t count : {1'000'000, -1}) {
        SCOPED_TRACE(count);
        BitWriter data;
        data.writeBL(count);
        data.writeBD(1.0);
        const BitWriter none;
        BitReader dataReader(data.bytes(), 0, data.position());
        BitReader strings(none.bytes(), 0, 0);
        BitReader handles(none.bytes(), 0, 0);
        Counted counted;
        BitIn in(Version::AC1032, 1, dataReader, strings, handles);
        describe(in, counted);
        ASSERT_FALSE(in.ok());
        EXPECT_EQ(in.error().kind, Error::Kind::Malformed);
        EXPECT_TRUE(in.error().message.starts_with("damaged DWG file: "));
        EXPECT_EQ(counted.values.capacity(), 0U);
    }
}

TEST(DwgDescribe, ACountThatFitsIsRead) {
    const Counted counted{3, {1.0, 0.0, 2.5}};
    const auto written = write(counted, Version::AC1024, 1);
    const auto decoded = read<Counted>(written, Version::AC1024, 1);
    ASSERT_TRUE(decoded.ok()) << decoded.error().message;
    EXPECT_EQ(decoded.value(), counted);
}

TEST(DwgDescribe, TooManyReactorsFailWithoutReserving) {
    BitWriter data;
    data.writeH({kOwnCode, 0x2a});
    data.writeBS(0);          // no extended data
    data.writeBL(1'000'000);  // reactors
    data.writeB(true);
    BitWriter handles;
    handles.writeH({kSoftPointer, 1});
    const BitWriter none;
    BitReader dataReader(data.bytes(), 0, data.position());
    BitReader strings(none.bytes(), 0, 0);
    BitReader handleReader(handles.bytes(), 0, handles.position());
    CommonObject object;
    BitIn in(Version::AC1024, 0x2a, dataReader, strings, handleReader);
    describe(in, object);
    ASSERT_FALSE(in.ok());
    EXPECT_TRUE(in.error().message.starts_with("damaged DWG file: "));
    EXPECT_EQ(object.reactors.capacity(), 0U);
}

TEST(DwgDescribe, ExtendedDataLargerThanTheObjectFails) {
    BitWriter data;
    data.writeBS(1000);
    data.writeH({kHardPointer, 0x12});
    data.writeRC(70);
    BitReader reader(data.bytes(), 0, data.position());
    const auto xdata = readXdata(reader, 1);
    ASSERT_FALSE(xdata.ok());
    EXPECT_TRUE(xdata.error().message.starts_with("damaged DWG file: "));
}

TEST(DwgDescribe, ExtendedDataItemsMustFillTheirSize) {
    // A 1070 (three bytes with its code) in a size of two.
    BitWriter data;
    data.writeBS(2);
    data.writeH({kHardPointer, 0x12});
    data.writeRC(70);
    data.writeRS(5);
    data.writeBS(0);
    BitReader reader(data.bytes(), 0, data.position());
    EXPECT_FALSE(readXdata(reader, 1).ok());

    // An unknown code.
    BitWriter unknown;
    unknown.writeBS(1);
    unknown.writeH({kHardPointer, 0x12});
    unknown.writeRC(99);
    unknown.writeBS(0);
    BitReader unknownReader(unknown.bytes(), 0, unknown.position());
    EXPECT_FALSE(readXdata(unknownReader, 1).ok());
}

// ---------------------------------------------------------------------------
// The common data of an entity
// ---------------------------------------------------------------------------

constexpr std::uint64_t kEntityHandle = 0x94;

/// An entity with XDATA, reactors, an extension dictionary, a book colour
/// with its name and a transparency, in a paper space layout.
CommonEntity richEntity() {
    CommonEntity entity;
    auto& object = entity.object;
    object.handle = {kOwnCode, kEntityHandle};
    object.owner = {kSoftPointer, kPaperSpace};
    object.reactorCount = 5;
    object.reactors = {{kSoftPointer, 0x50},
                       {kNextCode, kEntityHandle + 1},
                       {kPreviousCode, kEntityHandle - 1},
                       {kAddCode, kEntityHandle + 0x10},
                       {kSubtractCode, kEntityHandle - 0x20}};
    object.noXdictionary = false;
    object.xdictionary = {kHardOwner, 0xa0};

    XdataApp app;
    app.application = {kHardPointer, 0x11};
    XdataItem text;
    text.code = XdataItem::kString;
    text.text = "Nota \xC3\xA8";
    XdataItem open;
    open.code = XdataItem::kBrace;
    XdataItem layer;
    layer.code = XdataItem::kLayer;
    layer.handle = 0x10;
    XdataItem binary;
    binary.code = XdataItem::kBinary;
    binary.bytes = {0x01, 0xab};
    XdataItem handle;
    handle.code = XdataItem::kHandle;
    handle.handle = 0x1f;
    XdataItem point;
    point.code = XdataItem::kWorldPoint;
    point.point = {1.0, 2.0, 3.0};
    XdataItem real;
    real.code = XdataItem::kScale;
    real.real = 0.5;
    XdataItem shortItem;
    shortItem.code = XdataItem::kShort;
    shortItem.shortValue = -3;
    XdataItem longItem;
    longItem.code = XdataItem::kLong;
    longItem.longValue = 100000;
    XdataItem close;
    close.code = XdataItem::kBrace;
    close.closing = true;
    app.items = {text, open, layer, binary, handle, point, real, shortItem, longItem, close};
    object.xdata = {app};

    entity.hasGraphics = true;
    entity.graphicsSize = 130;
    entity.graphics.assign(130, 0x5a);
    entity.mode = CommonEntity::kOwned;
    // A book colour has the true colour flag too (ACadSharp, ReadEnColor).
    entity.color.colorNumber =
        EnColor::kHasRgb | EnColor::kHasBookColor | EnColor::kHasTransparency | 5;
    entity.color.transparency = 0x0200007f;
    entity.colorBook = {kHardPointer, 0xc0};
    entity.linetypeScale = 2.0;
    entity.layer = {kHardPointer, 0x10};
    entity.linetypeFlags = CommonEntity::kWithHandle;
    entity.linetype = {kHardPointer, 0x14};
    entity.materialFlags = CommonEntity::kWithHandle;
    entity.material = {kHardPointer, 0x99};
    entity.shadowFlags = 2;
    entity.plotStyleFlags = CommonEntity::kWithHandle;
    entity.plotStyle = {kHardPointer, 0x0f};
    entity.hasFullVisualStyle = true;
    entity.fullVisualStyle = {kHardPointer, 0x2f};
    entity.hasEdgeVisualStyle = true;
    entity.edgeVisualStyle = {kHardPointer, 0x30};
    entity.invisible = 1;
    entity.lineweight = 30;  // ByBlock
    return entity;
}

const Names kRichNames{
    {0x10, "Walls"}, {0x11, "TECNIGRAFO"}, {0x14, "DASHED"}, {0xc0, "RAL CLASSIC$RAL 1000"}};

TEST(DwgDescribe, EntityCommonDataRoundTripInTheThreeVersions) {
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        auto entity = richEntity();
        entity.object.hasDsData = version != Version::AC1024;
        const auto written = write(entity, version, kEntityHandle);
        const auto decoded = read<CommonEntity>(written, version, kEntityHandle);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        EXPECT_EQ(decoded.value(), entity);
        EXPECT_EQ(recodeObject(decoded.value(), version, kEntityHandle, written.bits()),
                  std::nullopt);
    }
}

TEST(DwgDescribe, EntityCommonDataGivesAutoCadsGroups) {
    const auto result = objectGroups(richEntity(), Version::AC1032, contextWith(kRichNames));
    ASSERT_FALSE(result.unreadableName.has_value());
    Groups expected{
        {5, "94"},
        {102, "{ACAD_XDICTIONARY"},
        {360, "A0"},
        {102, "}"},
        {102, "{ACAD_REACTORS"},
        {330, "50"},
        {330, "95"},
        {330, "93"},
        {330, "A4"},
        {330, "74"},
        {102, "}"},
        {330, "6C"},
        {100, "AcDbEntity"},
        {67, "1"},
        {8, "Walls"},
        {6, "DASHED"},
        {347, "99"},
        {62, "5"},
        {430, "RAL CLASSIC$RAL 1000"},
        {440, std::to_string(0x0200007f)},
        {390, "F"},
        {48, num(2.0)},
        {60, "1"},
        {160, "130"},
    };
    // 130 bytes 0x5A: a chunk of 127 bytes and one of 3.
    std::string chunk;
    for (int index = 0; index < 127; ++index) {
        chunk += "5A";
    }
    expected.push_back({310, chunk});
    expected.push_back({310, "5A5A5A"});
    const Groups rest{
        {370, "-2"},
        {284, "2"},
        {348, "2F"},
        {1001, "TECNIGRAFO"},
        {1000, "Nota \xC3\xA8"},
        {1002, "{"},
        {1003, "Walls"},
        {1004, "01AB"},
        {1005, "1F"},
        {1011, num(1.0)},
        {1021, num(2.0)},
        {1031, num(3.0)},
        {1042, num(0.5)},
        {1070, "-3"},
        {1071, "100000"},
        {1002, "}"},
    };
    expected.insert(expected.end(), rest.begin(), rest.end());
    EXPECT_EQ(result.groups, expected);
}

TEST(DwgDescribe, TheTwinLine94OfEntitaBase) {
    // LINE 94 of dwg-entita-base-2018: a true colour with a transparency, a
    // linetype, a linetype scale and a lineweight, in the model space.
    CommonEntity entity;
    entity.object.handle = {kOwnCode, kEntityHandle};
    entity.mode = CommonEntity::kModelSpace;
    entity.color.colorNumber = EnColor::kHasRgb | EnColor::kHasTransparency | 142;
    entity.color.rgb = 0xc2000000 | 1544649;
    entity.color.transparency = 33554582;
    entity.layer = {kHardPointer, 0x8c};
    entity.linetypeFlags = CommonEntity::kWithHandle;
    entity.linetype = {kHardPointer, 0x5d};
    entity.linetypeScale = 1.7;
    entity.lineweight = 11;  // 0.50 mm
    const auto result = objectGroups(entity, Version::AC1032,
                                     contextWith({{0x8c, "EB-NASCOSTO"}, {0x5d, "DASHED"}}));
    const Groups expected{
        {5, "94"},   {330, "70"},      {100, "AcDbEntity"}, {8, "EB-NASCOSTO"}, {6, "DASHED"},
        {62, "142"}, {420, "1544649"}, {440, "33554582"},   {48, num(1.7)},     {370, "50"},
    };
    EXPECT_EQ(result.groups, expected);

    // ByBlock linetype and colour, transparency ByBlock and lineweight
    // ByBlock, as LINE 95.
    entity.color = {EnColor::kHasTransparency, 0, 16777216};
    entity.linetypeFlags = CommonEntity::kByBlock;
    entity.linetypeScale = 1.0;
    entity.lineweight = 30;
    entity.object.handle.value = 0x95;
    const auto byBlock = objectGroups(entity, Version::AC1032, contextWith({{0x8c, "EB-VERO"}}));
    const Groups expectedByBlock{
        {5, "95"},      {330, "70"}, {100, "AcDbEntity"}, {8, "EB-VERO"},
        {6, "ByBlock"}, {62, "0"},   {440, "16777216"},   {370, "-2"},
    };
    EXPECT_EQ(byBlock.groups, expectedByBlock);
}

TEST(DwgDescribe, PaperSpaceEntitiesHaveTheirOwnerAnd67) {
    CommonEntity entity;
    entity.object.handle = {kOwnCode, 0xac};
    entity.layer = {kHardPointer, 0x10};
    entity.mode = CommonEntity::kPaperSpace;
    const auto context = contextWith({{0x10, "0"}});
    const Groups paper{{5, "AC"}, {330, "6C"}, {100, "AcDbEntity"}, {67, "1"}, {8, "0"}};
    EXPECT_EQ(objectGroups(entity, Version::AC1032, context).groups, paper);

    // An entity of another layout has its block record as owner (mode 0).
    entity.mode = CommonEntity::kOwned;
    entity.object.owner = {kSoftPointer, kOtherLayout};
    const Groups layout{{5, "AC"}, {330, "95"}, {100, "AcDbEntity"}, {67, "1"}, {8, "0"}};
    EXPECT_EQ(objectGroups(entity, Version::AC1032, context).groups, layout);

    // In a block, no 67.
    entity.object.owner = {kSoftPointer, 0x200};
    const Groups block{{5, "AC"}, {330, "200"}, {100, "AcDbEntity"}, {8, "0"}};
    EXPECT_EQ(objectGroups(entity, Version::AC1032, context).groups, block);
}

/// The common data of a table record and a CMC colour with its name, as a
/// LAYER.
struct LayerProbe {
    CommonTableRecord common;
    CmColor color;

    friend bool operator==(const LayerProbe&, const LayerProbe&) = default;
};

template <class Io>
void describe(Io& io, LayerProbe& layer) {
    describe(io, layer.common, "AcDbLayerTableRecord");
    io.dxfOnly(70, layer.common.flags70());
    io.color(layer.color, ColorGroups{});
}

TEST(DwgDescribe, TableRecordCommonData) {
    LayerProbe layer;
    auto& record = layer.common;
    record.object.handle = {kOwnCode, 0x8c};
    record.object.owner = {kSoftPointer, 0x2};
    record.object.reactorCount = 1;
    record.object.reactors = {{kSoftPointer, 0x2}};
    record.name = "EB-NASCOSTO";
    record.xrefIndex = CommonTableRecord::kXrefDependentIndexBit;
    record.xref = {kHardPointer, 0};
    layer.color.index = 5;
    layer.color.rgb = 0xc2ff0000;
    layer.color.name = u"RAL 3020";
    layer.color.bookName = u"RAL CLASSIC";
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        const auto written = write(layer, version, 0x8c);
        const auto decoded = read<LayerProbe>(written, version, 0x8c);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        EXPECT_EQ(decoded.value(), layer);
        EXPECT_EQ(recodeObject(decoded.value(), version, 0x8c, written.bits()), std::nullopt);
    }
    const Groups expected{
        {5, "8C"},
        {102, "{ACAD_REACTORS"},
        {330, "2"},
        {102, "}"},
        {330, "2"},
        {100, "AcDbSymbolTableRecord"},
        {100, "AcDbLayerTableRecord"},
        {2, "EB-NASCOSTO"},
        {70, "16"},
        {62, "5"},
        {420, std::to_string(0xff0000)},
        {430, "RAL CLASSIC$RAL 3020"},
    };
    EXPECT_EQ(objectGroups(layer, Version::AC1032, contextWith({})).groups, expected);
}

TEST(DwgDescribe, Dimstyle105IsTheHandleGroup) {
    CommonTableRecord record;
    record.object.handle = {kOwnCode, 0x27};
    record.object.owner = {kSoftPointer, 0xa};
    record.name = "Standard";
    GroupsOut out(Version::AC1032, contextWith({}));
    describe(out, record, "AcDbDimStyleTableRecord", 105);
    const Groups expected{{105, "27"},
                          {330, "A"},
                          {100, "AcDbSymbolTableRecord"},
                          {100, "AcDbDimStyleTableRecord"},
                          {2, "Standard"}};
    EXPECT_EQ(std::move(out).finish().groups, expected);
}

// ---------------------------------------------------------------------------
// Names
// ---------------------------------------------------------------------------

struct LineObject {
    CommonEntity common;
    Point3 start{};
    Point3 end{};
};

template <class Io>
void describe(Io& io, LineObject& line) {
    describe(io, line.common);
    io.subclass("AcDbLine");
    io.bd3(line.start, 10);
    io.bd3(line.end, 11);
}

/// LINE 20 on LAYER 12.
LineObject line20() {
    LineObject line;
    line.common.object.handle = {kOwnCode, 0x20};
    line.common.layer = {kHardPointer, 0x12};
    line.end = {1.0, 0.0, 0.0};
    return line;
}

struct TextObject {
    CommonEntity common;
    Handle style;
};

template <class Io>
void describe(Io& io, TextObject& text) {
    describe(io, text.common);
    io.subclass("AcDbText");
    io.name(text.style, 7);
}

struct DimensionObject {
    CommonEntity common;
    Handle style;
};

template <class Io>
void describe(Io& io, DimensionObject& dimension) {
    describe(io, dimension.common);
    io.subclass("AcDbDimension");
    io.name(dimension.style, 3);
}

TEST(DwgDescribe, APresentEmptyNameGivesAnEmptyGroup) {
    const auto result = objectGroups(line20(), Version::AC1032, contextWith({{0x12, ""}}));
    EXPECT_FALSE(result.unreadableName.has_value());
    EXPECT_NE(std::ranges::find(result.groups, core::RawGroup{8, ""}), result.groups.end());
}

TEST(DwgDescribe, ARawLayerLeavesTheLineWithoutGroups) {
    const auto result = objectGroups(line20(), Version::AC1032, contextWith({}));
    EXPECT_EQ(result.unreadableName, 0x12U);
    EXPECT_TRUE(result.groups.empty());
}

TEST(DwgDescribe, ARawLinetypeTextStyleDimensionStyleOrApplication) {
    const Names layer12{{0x12, "Walls"}};
    auto line = line20();
    line.common.linetypeFlags = CommonEntity::kWithHandle;
    line.common.linetype = {kHardPointer, 0x14};
    auto result = objectGroups(line, Version::AC1032, contextWith(layer12));
    EXPECT_EQ(result.unreadableName, 0x14U);
    EXPECT_TRUE(result.groups.empty());

    const TextObject text{line20().common, {kHardPointer, 0x15}};
    result = objectGroups(text, Version::AC1032, contextWith(layer12));
    EXPECT_EQ(result.unreadableName, 0x15U);
    EXPECT_TRUE(result.groups.empty());

    const DimensionObject dimension{line20().common, {kHardPointer, 0x16}};
    result = objectGroups(dimension, Version::AC1032, contextWith(layer12));
    EXPECT_EQ(result.unreadableName, 0x16U);
    EXPECT_TRUE(result.groups.empty());

    line = line20();
    XdataItem item;
    item.code = XdataItem::kShort;
    line.common.object.xdata = {{{kHardPointer, 0x17}, {item}}};
    result = objectGroups(line, Version::AC1032, contextWith(layer12));
    EXPECT_EQ(result.unreadableName, 0x17U);
    EXPECT_TRUE(result.groups.empty());

    // An XDATA layer (1003) asks for the name too.
    item.code = XdataItem::kLayer;
    item.handle = 0x18;
    line.common.object.xdata = {{{kHardPointer, 0x17}, {item}}};
    result = objectGroups(line, Version::AC1032, contextWith({{0x12, "Walls"}, {0x17, "APP"}}));
    EXPECT_EQ(result.unreadableName, 0x18U);
    EXPECT_TRUE(result.groups.empty());
}

TEST(DwgDescribe, EveryReferenceHasTheNameOfItsDefinition) {
    // The caret, the control characters and the escapes change in the DXF.
    const std::string stored = "A^V1\t\\U+00B0\\U+000A";
    CommonTableRecord record;
    record.object.handle = {kOwnCode, 0x12};
    record.name = stored;
    GroupsOut out(Version::AC1032, contextWith({}));
    describe(out, record, "AcDbLayerTableRecord");
    const Groups definition = std::move(out).finish().groups;
    const auto name = std::ranges::find(definition, 2, &core::RawGroup::code);
    ASSERT_NE(name, definition.end());
    EXPECT_EQ(name->value, "A^ V1^I\xC2\xB0^J");

    auto line = line20();
    line.common.color.colorNumber = EnColor::kHasBookColor;
    line.common.colorBook = {kHardPointer, 0x12};
    line.common.linetypeFlags = CommonEntity::kWithHandle;
    line.common.linetype = {kHardPointer, 0x12};
    XdataItem layer;
    layer.code = XdataItem::kLayer;
    layer.handle = 0x12;
    line.common.object.xdata = {{{kHardPointer, 0x12}, {layer}}};
    const auto result = objectGroups(line, Version::AC1032, contextWith({{0x12, stored}}));
    for (const int code : {8, 6, 430, 1001, 1003}) {
        SCOPED_TRACE(code);
        const auto reference = std::ranges::find(result.groups, code, &core::RawGroup::code);
        ASSERT_NE(reference, result.groups.end());
        EXPECT_EQ(reference->value, name->value);
    }
}

TEST(DwgDescribe, WithTwoUnreadableNamesTheFirstCounts) {
    auto line = line20();
    line.common.linetypeFlags = CommonEntity::kWithHandle;
    line.common.linetype = {kHardPointer, 0x14};
    const auto result = objectGroups(line, Version::AC1032, contextWith({}));
    EXPECT_EQ(result.unreadableName, 0x12U);
}

TEST(DwgDescribe, AHandleReferenceAsksForNoName) {
    auto line = line20();
    line.common.materialFlags = CommonEntity::kWithHandle;
    line.common.material = {kHardPointer, 0x99};
    line.common.mode = CommonEntity::kOwned;
    line.common.object.owner = {kSoftPointer, 0x77};
    const auto result = objectGroups(line, Version::AC1032, contextWith({{0x12, "Walls"}}));
    EXPECT_FALSE(result.unreadableName.has_value());
    const Groups expected{{5, "20"},      {330, "77"},       {100, "AcDbEntity"}, {8, "Walls"},
                          {347, "99"},    {100, "AcDbLine"}, {10, num(0.0)},      {20, num(0.0)},
                          {30, num(0.0)}, {11, num(1.0)},    {21, num(0.0)},      {31, num(0.0)}};
    EXPECT_EQ(result.groups, expected);
}

TEST(DwgDescribe, TheByLayerMaterialIsNotInTheDxf) {
    auto line = line20();
    line.common.materialFlags = CommonEntity::kWithHandle;
    auto context = contextWith({{0x12, "Walls"}});
    context.isByLayerMaterial = [](std::uint64_t material) {
        return material == 0x98;
    };
    const auto withMaterial = [&line, &context](std::uint64_t material) {
        line.common.material = {kHardPointer, material};
        return objectGroups(line, Version::AC1032, context).groups;
    };
    const Groups byLayer = withMaterial(0x98);
    EXPECT_EQ(std::ranges::find(byLayer, 347, &core::RawGroup::code), byLayer.end());
    Groups other = withMaterial(0x99);
    const auto material = std::ranges::find(other, 347, &core::RawGroup::code);
    ASSERT_NE(material, other.end());
    EXPECT_EQ(material->value, "99");
    // Nothing else changes.
    other.erase(material);
    EXPECT_EQ(byLayer, other);
}

/// Three variables of HEADER, each a unit.
struct HeaderProbe {
    Handle layer;
    Handle linetype;
    double linetypeScale{1.0};
};

template <class Io>
void describe(Io& io, HeaderProbe& header) {
    io.beginUnit();
    io.dxfOnly(9, "$CLAYER");
    io.name(header.layer, 8);
    io.endUnit();
    io.beginUnit();
    io.dxfOnly(9, "$CELTYPE");
    io.name(header.linetype, 6);
    io.endUnit();
    io.beginUnit();
    io.dxfOnly(9, "$LTSCALE");
    io.bd(header.linetypeScale, 40);
    io.endUnit();
}

TEST(DwgDescribe, InAUnitOnlyTheVariableIsLeftOut) {
    const HeaderProbe header{{kHardPointer, 0x10}, {kHardPointer, 0x14}, 2.0};
    const auto result = objectGroups(header, Version::AC1032, contextWith({{0x10, "0"}}));
    EXPECT_FALSE(result.unreadableName.has_value());
    EXPECT_EQ(result.droppedUnits, std::vector<std::uint64_t>{0x14});
    const Groups expected{{9, "$CLAYER"}, {8, "0"}, {9, "$LTSCALE"}, {40, num(2.0)}};
    EXPECT_EQ(result.groups, expected);
}

// ---------------------------------------------------------------------------
// The common data that PT10 needs for every entity
// ---------------------------------------------------------------------------

TEST(DwgDescribe, OwnerAndLayerOfAnEntityWithABrokenBody) {
    auto line = line20();
    line.common.mode = CommonEntity::kOwned;
    line.common.object.owner = {kSoftPointer, 0x70};
    line.common.layer = {kHardPointer, 0x10};
    const auto written = write(line, Version::AC1032, 0x20);
    const auto common = write(line.common, Version::AC1032, 0x20);
    // The data stream ends right after the common data: the body is lost.
    const BitReader data(written.data.bytes(), 0, common.data.position());
    const BitReader strings(written.strings.bytes(), 0, written.strings.position());
    const BitReader handles(written.handles.bytes(), 0, written.handles.position());
    auto bodyData = data;
    auto bodyStrings = strings;
    auto bodyHandles = handles;
    EXPECT_FALSE(
        decodeObject<LineObject>(Version::AC1032, 0x20, bodyData, bodyStrings, bodyHandles).ok());

    const auto header = readEntityHeader(Version::AC1032, 0x20, data, strings, handles);
    EXPECT_EQ(header.mode, CommonEntity::kOwned);
    EXPECT_EQ(header.owner, 0x70U);
    EXPECT_EQ(header.layer, 0x10U);
}

TEST(DwgDescribe, AnEntityHeaderGivesWhatWasRead) {
    auto line = line20();
    const auto written = write(line, Version::AC1032, 0x20);
    const BitReader data(written.data.bytes(), 0, written.data.position());
    const BitReader strings(written.strings.bytes(), 0, written.strings.position());
    const BitReader noHandles(written.handles.bytes(), 0, 0);
    // In the model space there is no owner handle; without the handle
    // stream the layer is missing.
    const auto header = readEntityHeader(Version::AC1032, 0x20, data, strings, noHandles);
    EXPECT_EQ(header.mode, CommonEntity::kModelSpace);
    EXPECT_FALSE(header.owner.has_value());
    EXPECT_FALSE(header.layer.has_value());

    const BitReader noData(written.data.bytes(), 0, 0);
    const BitReader handles(written.handles.bytes(), 0, written.handles.position());
    const auto nothing = readEntityHeader(Version::AC1032, 0x20, noData, strings, handles);
    EXPECT_FALSE(nothing.mode.has_value());
    EXPECT_FALSE(nothing.owner.has_value());
    EXPECT_FALSE(nothing.layer.has_value());
}

/// The groups of one CMC colour.
Groups colorGroups(CmColor color) {
    GroupsOut out(Version::AC1032, contextWith({}));
    out.color(color, ColorGroups{});
    return std::move(out).finish().groups;
}

TEST(DwgDescribe, TheIndexOfACmcColourComesFromItsMethod) {
    // The raw index is 0 in the files of AutoCAD: LAYER 0, EB-ACI and
    // EB-VERO of dwg-entita-base-2018.
    const auto color = [](std::uint32_t rgb, std::int16_t index = 0) {
        CmColor value;
        value.index = index;
        value.rgb = rgb;
        return value;
    };
    EXPECT_EQ(colorGroups(color(0xc3000007)), (Groups{{62, "7"}}));
    EXPECT_EQ(colorGroups(color(0xc300005e)), (Groups{{62, "94"}}));
    EXPECT_EQ(colorGroups(color(0xc0000000)), (Groups{{62, "256"}}));
    EXPECT_EQ(colorGroups(color(0xc1000000)), (Groups{{62, "0"}}));
    EXPECT_EQ(colorGroups(color(0xc8000000)), (Groups{{62, "257"}}));
    // The method wins over a raw index that says another colour.
    EXPECT_EQ(colorGroups(color(0xc3000007, 5)), (Groups{{62, "7"}}));
    EXPECT_EQ(colorGroups(color(0xc0000000, 5)), (Groups{{62, "256"}}));
    // A true colour: the raw index if there is one, else the nearest one,
    // never the 0 of ByBlock.
    EXPECT_EQ(colorGroups(color(0xc2ad2943, 15)), (Groups{{62, "15"}, {420, "11348291"}}));
    EXPECT_EQ(colorGroups(color(0xc2ad2943)), (Groups{{62, "13"}, {420, "11348291"}}));
    // Without a method, the raw index.
    EXPECT_EQ(colorGroups(color(0, 5)), (Groups{{62, "5"}}));
}

TEST(DwgDescribe, ACmcColourKeepsItsRawFieldsInTheBits) {
    for (const std::uint32_t rgb : {0xc3000007U, 0xc0000000U, 0xc2ad2943U}) {
        SCOPED_TRACE(rgb);
        LayerProbe layer;
        layer.common.object.handle = {kOwnCode, 0x54};
        layer.common.name = "0";
        layer.color.rgb = rgb;
        const auto written = write(layer, Version::AC1032, 0x54);
        const auto decoded = read<LayerProbe>(written, Version::AC1032, 0x54);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        EXPECT_EQ(decoded.value(), layer);
        EXPECT_EQ(recodeObject(decoded.value(), Version::AC1032, 0x54, written.bits()),
                  std::nullopt);
    }
}

TEST(DwgDescribe, OnlyTheFirstBitOfTheVisibilityHidesAnEntity) {
    for (const auto invisible : std::array<std::int16_t, 4>{0, 1, 2, 3}) {
        SCOPED_TRACE(invisible);
        CommonEntity entity;
        entity.object.handle = {kOwnCode, 0x20};
        entity.layer = {kHardPointer, 0x10};
        entity.invisible = invisible;
        const auto groups =
            objectGroups(entity, Version::AC1032, contextWith({{0x10, "0"}})).groups;
        Groups expected{{5, "20"}, {330, "70"}, {100, "AcDbEntity"}, {8, "0"}};
        if (invisible == 1 || invisible == 3) {
            expected.push_back({60, "1"});
        }
        EXPECT_EQ(groups, expected);

        // The whole BS stays in the bits.
        const auto written = write(entity, Version::AC1032, 0x20);
        const auto decoded = read<CommonEntity>(written, Version::AC1032, 0x20);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        EXPECT_EQ(decoded.value().invisible, invisible);
        EXPECT_EQ(recodeObject(decoded.value(), Version::AC1032, 0x20, written.bits()),
                  std::nullopt);
    }
}

// ---------------------------------------------------------------------------
// The order of the entity flags, with bits that no description wrote
// ---------------------------------------------------------------------------

/// SEQEND 41B of a drawing saved by AutoCAD: the whole object after its size.
struct RealSeqend {
    Version version;
    std::vector<std::uint8_t> bytes;
    std::size_t handleBits;
};

TEST(DwgDescribe, ThePlotStyleFlagsFollowTheShadowInAutoCadsBits) {
    // test/test-data/example_2010.dwg and example_2013.dwg of LibreDWG
    // a8f182c. In example_2004.dwg, the same drawing, the format has no
    // shadow and this SEQEND has plot style flags 3 with the same handles:
    // the owner, the layer 8A and a null plot style.
    const std::array<RealSeqend, 2> files{
        {{Version::AC1024,
          {0x01, 0x80, 0x81, 0x06, 0xe1, 0x74, 0x00, 0x31, 0x0e, 0xa0, 0x14, 0x62, 0x94, 0x3f},
          38},
         {Version::AC1027,
          {0x01, 0x80, 0x81, 0x06, 0xe1, 0x5a, 0x00, 0x18, 0x87, 0x50, 0x0a, 0x31, 0x4a, 0x1f},
          37}}};
    for (const auto& file : files) {
        SCOPED_TRACE(static_cast<int>(file.version));
        const std::size_t split = 8 * file.bytes.size() - file.handleBits;
        BitReader data(file.bytes, 0, split);
        BitReader strings(file.bytes, split, split);
        BitReader handles(file.bytes, split);
        const auto type = data.readOT();
        ASSERT_TRUE(type.ok());
        EXPECT_EQ(type.value(), 6);  // SEQEND
        const std::size_t begin = data.position();

        const auto decoded =
            decodeObject<CommonEntity>(file.version, 0x41b, data, strings, handles);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        CommonEntity expected;
        expected.object.handle = {kOwnCode, 0x41b};
        expected.object.owner = {kPreviousCode, 0x41a};
        expected.mode = CommonEntity::kOwned;
        expected.layer = {kHardPointer, 0x8a};
        expected.shadowFlags = 0;
        expected.plotStyleFlags = CommonEntity::kWithHandle;
        expected.plotStyle = {kHardPointer, 0};
        EXPECT_EQ(decoded.value(), expected);
        // Only the bit "has strings" and the padding are left.
        EXPECT_EQ(data.remaining(), 1U);
        EXPECT_LT(handles.remaining(), 8U);

        const ObjectBits bits{{file.bytes, begin, data.position()},
                              {file.bytes, split, split},
                              {file.bytes, split, handles.position()}};
        EXPECT_EQ(recodeObject(decoded.value(), file.version, 0x41b, bits), std::nullopt);
    }
}

TEST(DwgDescribe, TheHandlesOfTheEntityFlagsLeaveTheNextOneInPlace) {
    // Written by hand, field by field: material, shadow and plot style flags
    // all set, then a full visual style and the text style of the type.
    for (const auto version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        Written written;
        auto& data = written.data;
        data.writeH({kOwnCode, 0x20});
        data.writeBS(0);     // no extended data
        data.writeB(false);  // no graphics
        data.writeBB(2);     // in the model space
        data.writeBL(0);     // no reactors
        data.writeB(true);   // no extension dictionary
        if (version != Version::AC1024) {
            data.writeB(false);  // no binary data
        }
        data.writeBS(256);   // colour ByLayer
        data.writeBD(1.0);   // linetype scale
        data.writeBB(0);     // linetype ByLayer
        data.writeBB(3);     // material by handle
        data.writeRC(1);     // shadow
        data.writeBB(3);     // plot style by handle
        data.writeB(true);   // full visual style
        data.writeB(false);  // face
        data.writeB(false);  // edge
        data.writeBS(0);     // visible
        data.writeRC(29);    // lineweight ByLayer
        for (const std::uint64_t handle : {0x12U, 0x99U, 0x0fU, 0x2fU, 0x15U}) {
            written.handles.writeH({kHardPointer, handle}, 0x20);
        }
        const auto decoded = read<TextObject>(written, version, 0x20);
        ASSERT_TRUE(decoded.ok()) << decoded.error().message;
        const auto& common = decoded.value().common;
        EXPECT_EQ(common.layer.value, 0x12U);
        EXPECT_EQ(common.material.value, 0x99U);
        EXPECT_EQ(common.shadowFlags, 1);
        EXPECT_EQ(common.plotStyle.value, 0x0fU);
        EXPECT_EQ(common.fullVisualStyle.value, 0x2fU);
        EXPECT_EQ(decoded.value().style.value, 0x15U);
        EXPECT_EQ(recodeObject(decoded.value(), version, 0x20, written.bits()), std::nullopt);
    }
}

// ---------------------------------------------------------------------------
// Reals that are not finite
// ---------------------------------------------------------------------------

/// A field of every encoding that holds reals.
struct RealsProbe {
    double bitDouble{0.5};
    double rawDouble{0.5};
    Point2 raw2{0.5, 0.5};
    Point3 raw3{0.5, 0.5, 0.5};
    Point2 bit2{0.5, 0.5};
    Point3 bit3{0.5, 0.5, 0.5};
    double withDefault{0.5};
    double thickness{0.5};
    Point3 extrusion{0.5, 0.5, 0.5};
    std::int32_t tail{7};
};

template <class Io>
void describe(Io& io, RealsProbe& reals) {
    io.bd(reals.bitDouble, 40);
    io.rd(reals.rawDouble, 41);
    io.rd2(reals.raw2, 10);
    io.rd3(reals.raw3, 11);
    io.bd2(reals.bit2, 12);
    io.bd3(reals.bit3, 13);
    io.dd(reals.withDefault, 1.0, 42);
    io.bt(reals.thickness, 39);
    io.be(reals.extrusion, 210);
    io.rl(reals.tail, 90);
}

constexpr std::array<double, 3> kNotFinite{std::numeric_limits<double>::quiet_NaN(),
                                           std::numeric_limits<double>::infinity(),
                                           -std::numeric_limits<double>::infinity()};

TEST(DwgDescribe, ARealThatIsNotFiniteFailsInEveryEncoding) {
    ASSERT_TRUE(read<RealsProbe>(write(RealsProbe{}, Version::AC1032, 1), Version::AC1032, 1).ok());
    for (const double value : kNotFinite) {
        std::array<RealsProbe, 9> probes{};
        probes[0].bitDouble = value;
        probes[1].rawDouble = value;
        probes[2].raw2[1] = value;
        probes[3].raw3[2] = value;
        probes[4].bit2[1] = value;
        probes[5].bit3[2] = value;
        probes[6].withDefault = value;
        probes[7].thickness = value;
        probes[8].extrusion[2] = value;
        for (std::size_t index = 0; index < probes.size(); ++index) {
            SCOPED_TRACE(index);
            const auto written = write(probes.at(index), Version::AC1032, 1);
            const auto decoded = read<RealsProbe>(written, Version::AC1032, 1);
            ASSERT_FALSE(decoded.ok());
            EXPECT_EQ(decoded.error().kind, Error::Kind::Malformed);
            EXPECT_TRUE(decoded.error().message.starts_with("damaged DWG file: "));
        }
    }
}

TEST(DwgDescribe, CommonDataThatAreNotFiniteStillGiveOwnerAndLayer) {
    XdataItem real;
    real.code = XdataItem::kReal;
    XdataItem point;
    point.code = XdataItem::kPoint;
    for (const double value : kNotFinite) {
        std::array<LineObject, 3> lines{line20(), line20(), line20()};
        lines[0].common.linetypeScale = value;
        real.real = value;
        lines[1].common.object.xdata = {{{kHardPointer, 0x17}, {real}}};
        point.point = {0.0, value, 0.0};
        lines[2].common.object.xdata = {{{kHardPointer, 0x17}, {point}}};
        for (auto& line : lines) {
            line.common.mode = CommonEntity::kOwned;
            line.common.object.owner = {kSoftPointer, 0x70};
            const auto written = write(line, Version::AC1032, 0x20);
            const auto decoded = read<LineObject>(written, Version::AC1032, 0x20);
            ASSERT_FALSE(decoded.ok());
            EXPECT_TRUE(decoded.error().message.starts_with("damaged DWG file: "));

            const auto bits = written.bits();
            const auto header = readEntityHeader(
                Version::AC1032, 0x20, BitReader(bits.data.bytes, 0, bits.data.end),
                BitReader(bits.strings.bytes, 0, bits.strings.end),
                BitReader(bits.handles.bytes, 0, bits.handles.end));
            EXPECT_EQ(header.mode, CommonEntity::kOwned);
            EXPECT_EQ(header.owner, 0x70U);
            EXPECT_EQ(header.layer, 0x12U);
        }
    }
}

// ---------------------------------------------------------------------------
// The spline beside the groups
// ---------------------------------------------------------------------------

struct SplineProbe {
    bool withFit{false};  // not a field: which description to use
    double knot{0.0};
    Point2 fit{};
};

template <class Io>
void describe(Io& io, SplineProbe& spline) {
    io.bd(spline.knot, 40);
    io.rd2(spline.fit, 11);
    if (spline.withFit) {
        io.spline([&spline] {
            core::Spline fitted;
            fitted.fitPoints = {{spline.fit[0], spline.fit[1]}};
            return fitted;
        });
    }
}

TEST(DwgDescribe, TheSplineComesBesideTheGroups) {
    const SplineProbe plain{false, 0.5, {1.0, 2.0}};
    const SplineProbe fitted{true, 0.5, {1.0, 2.0}};
    const auto plainGroups = objectGroups(plain, Version::AC1032, contextWith({}));
    const auto fittedGroups = objectGroups(fitted, Version::AC1032, contextWith({}));
    EXPECT_EQ(fittedGroups.groups, plainGroups.groups);
    EXPECT_FALSE(plainGroups.spline.has_value());
    ASSERT_TRUE(fittedGroups.spline.has_value());
    EXPECT_EQ(fittedGroups.spline.value_or(core::Spline{}).fitPoints.size(), 1U);

    const auto written = write(plain, Version::AC1032, 1);
    EXPECT_EQ(recodeObject(fitted, Version::AC1032, 1, written.bits()), std::nullopt);
}

}  // namespace
}  // namespace tg::io::dwg
