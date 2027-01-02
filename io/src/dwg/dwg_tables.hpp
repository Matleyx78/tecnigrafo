// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs
// (readVPort, readLType, readLayer, readTextStyle, readUCS, readAppId, readDocumentTable).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/dwg.spec (VPORT, LTYPE, LAYER, STYLE, UCS, APPID and
// their *_CONTROL).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

// The table records VPORT, LTYPE, LAYER, STYLE, UCS and APPID and the control
// objects of the nine tables (docs/tappe/0.8.3/PT13-tabelle.md). The order
// and the values of the groups are those of the AutoCAD twins of
// Matleyx78/dxf-test-file at 7cd064d. Only AC1024 and later.

#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_fixed_types.hpp"
#include "dwg_groups_in.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {

/// The place of a group code in the DXF order `codes`, for io.rank().
/// Precondition: `code` is in `codes`.
[[nodiscard]] int rankIn(std::span<const Dxf> codes, Dxf code);

/// The bits of group 70 that the common data of a record give: 16 for a record
/// that depends on an xref, and 32 with it when the xref is found, that is when
/// the record names its block (48 in dwg-xref).
[[nodiscard]] int recordFlags(const CommonTableRecord& record);

/// An angle of the DWG, in radians, as the degrees of the DXF.
[[nodiscard]] constexpr double toDegrees(double radians) {
    constexpr double kHalfTurn = 180.0;
    return radians * (kHalfTurn / std::numbers::pi);
}

// Handle kinds of dwg-solid-2018, also for null table references.
inline constexpr std::uint8_t kTableSoftPointer = 4;
inline constexpr std::uint8_t kTableHardPointer = 5;
inline constexpr std::uint8_t kTableHardOwner = 3;

[[nodiscard]] inline CommonTableRecord tableRecordDefaults() {
    CommonTableRecord defaults;
    defaults.object.owner.code = kTableSoftPointer;
    defaults.xref.code = kTableHardPointer;
    return defaults;
}

// ---------------------------------------------------------------------------
// Control objects
// ---------------------------------------------------------------------------

/// The control object of the table whose control has the type `Kind`: the
/// TABLE of the DXF.
template <FixedType Kind>
struct TableControl {
    CommonObject common{.handle = {},
                        .xdata = {},
                        .owner = {kTableSoftPointer, 0},
                        .reactors = {},
                        .xdictionary = {}};
    std::int32_t recordCount{0};  ///< as in the bits; 70 is count70()
    std::vector<Handle> records;  ///< null handles included
    /// The two records out of the list: ByBlock and ByLayer of LTYPE,
    /// *Model_Space and *Paper_Space of BLOCK_RECORD.
    // The LTYPE and BLOCK_RECORD controls of dwg-solid-2018 use hard owners.
    std::array<Handle, 2> fixedRecords{{{kTableHardOwner, 0}, {kTableHardOwner, 0}}};
    std::uint8_t extraCount{0};  ///< 71 of DIMSTYLE
    std::vector<Handle> extra;   ///< 340 of DIMSTYLE

    /// Group 70: the count of the DWG. AutoCAD writes one less for a VIEW table
    /// whose list has only null handles, as in all the twins; none has a view.
    [[nodiscard]] std::int32_t count70() const {
        const bool noView =
            Kind == FixedType::ViewControl && recordCount > 0 &&
            std::ranges::all_of(records, [](const Handle& record) { return record.value == 0; });
        return noView ? recordCount - 1 : recordCount;
    }

    friend bool operator==(const TableControl&, const TableControl&) = default;
};

/// The name (group 2) of the table of a control object, "" for another type.
[[nodiscard]] std::string_view tableName(FixedType control);

template <class Io, FixedType Kind>
void describe(Io& io, TableControl<Kind>& control) {
    io.dxfOnly(2, tableName(Kind));
    describe(io, control.common);
    io.subclass("AcDbSymbolTable");
    io.bl(control.recordCount, kNoDxf);
    io.dxfOnly(70, [&control] { return control.count70(); });
    if constexpr (Kind == FixedType::DimstyleControl) {
        io.subclass("AcDbDimStyleTable");
        io.rc(control.extraCount, 71);
    }
    io.resize(control.records, control.recordCount, Stream::Handles, kMinHandleBits);
    for (auto& record : control.records) {
        io.handle(record, kNoDxf);
    }
    if constexpr (Kind == FixedType::LtypeControl || Kind == FixedType::BlockControl) {
        for (auto& record : control.fixedRecords) {
            io.handle(record, kNoDxf);
        }
    }
    if constexpr (Kind == FixedType::DimstyleControl) {
        io.resize(control.extra, control.extraCount, Stream::Handles, kMinHandleBits);
        for (auto& style : control.extra) {
            io.handle(style, 340);
        }
    }
}

/// Tests the name of the table in the header, before the records.
[[nodiscard]] bool isTableControlOf(FixedType kind, const core::RawGroups& groups);
void readTableControlHeader(FixedType kind, GroupsReader& groups);

template <FixedType Kind>
[[nodiscard]] bool isTypeOf(const TableControl<Kind>* /*type*/, const core::RawGroups& groups) {
    return isTableControlOf(Kind, groups);
}

template <FixedType Kind>
void fromGroups(TableControl<Kind>& control, GroupsReader& groups) {
    // The DXF counts are only declarations. PT21 supplies the owned records
    // including the out-of-list records of LTYPE and BLOCK_RECORD.
    readTableControlHeader(Kind, groups);
    if (control.records.size() >
        static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
        groups.fail("too many table records");
        return;
    }
    control.recordCount = static_cast<std::int32_t>(control.records.size());
    if constexpr (Kind == FixedType::DimstyleControl) {
        constexpr std::string_view kSubclass = "AcDbDimStyleTable";
        constexpr auto kMaxExtraCount = std::numeric_limits<std::uint8_t>::max();
        if (const auto* const declaredCount = groups.first(71, kSubclass)) {
            static_cast<void>(groups.integer(*declaredCount, 0, kMaxExtraCount));
        }
        const auto count = groups.all(340, kSubclass).size();
        if (count > kMaxExtraCount) {
            groups.fail("too many dimension style references");
            return;
        }
        control.extraCount = static_cast<std::uint8_t>(count);
        control.extra.resize(count);
        groups.filled(control.extraCount);
    }
}

/// The records of the table, in the order of the DXF: the two out of the
/// list first.
template <FixedType Kind>
[[nodiscard]] std::vector<std::uint64_t> ownedObjects(const TableControl<Kind>& control) {
    std::vector<std::uint64_t> handles;
    handles.reserve(control.fixedRecords.size() + control.records.size());
    for (const Handle& record : control.fixedRecords) {
        handles.push_back(record.value);
    }
    for (const Handle& record : control.records) {
        handles.push_back(record.value);
    }
    std::erase(handles, 0);
    return handles;
}

// ---------------------------------------------------------------------------
// VPORT
// ---------------------------------------------------------------------------

struct VportRecord {
    // The true colour of the ambient light of *Active in dwg-solid-2018.
    static constexpr std::uint32_t kDefaultAmbient = 0xc2333333;

    CommonTableRecord common{tableRecordDefaults()};
    double height{1.0};  ///< 40
    double width{1.0};   ///< the DXF has the ratio width / height, 41
    Point2 viewCenter{};
    Point3 target{};
    Point3 direction{0.0, 0.0, 1.0};
    double twist{0.0};  ///< 51, in radians
    double lensLength{50.0};
    double frontClip{0.0};
    double backClip{0.0};
    // The bits of 71 (VIEWMODE).
    bool perspective{false};
    bool frontClipping{false};
    bool backClipping{false};
    bool frontClipAtEye{true};  ///< the inverse of the bit 16
    std::uint8_t renderMode{0};
    bool defaultLights{true};
    std::uint8_t defaultLighting{1};
    double brightness{0.0};
    double contrast{0.0};
    CmColor ambient{0, kDefaultAmbient, 0, {}, {}};  ///< 63, 421, 431
    Point2 lowerLeft{};
    Point2 upperRight{1.0, 1.0};
    bool ucsFollow{false};          ///< the bit 8 of 71
    std::int16_t circleZoom{1000};  ///< 72 of *Active in dwg-vuoto-2018
    bool fastZoom{true};
    bool ucsIconOn{true};        ///< the bit 1 of 74
    bool ucsIconAtOrigin{true};  ///< the bit 2 of 74
    bool gridOn{false};
    Point2 gridSpacing{};
    bool snapOn{false};
    bool isometricSnap{false};
    std::int16_t snapIsoPair{0};
    double snapRotation{0.0};  ///< 50, in radians
    Point2 snapBase{};
    Point2 snapSpacing{};
    bool unknown{false};  ///< DWG only
    bool ucsPerViewport{true};
    Point3 ucsOrigin{};
    Point3 ucsXAxis{1.0, 0.0, 0.0};
    Point3 ucsYAxis{0.0, 1.0, 0.0};
    double ucsElevation{0.0};
    std::int16_t ucsOrthographic{0};
    std::int16_t gridFlags{0};
    std::int16_t gridMajor{0};
    // Null references keep their kinds, as in the *Active VPORT of dwg-solid-2018.
    Handle background{kTableSoftPointer, 0};
    Handle visualStyle{kTableHardPointer, 0};
    Handle sun{kTableHardOwner, 0};
    Handle namedUcs{kTableHardPointer, 0};
    Handle baseUcs{kTableHardPointer, 0};

    /// Group 41. A viewport without a height, which no drawing has, gives 0.
    [[nodiscard]] double aspectRatio() const { return height == 0.0 ? 0.0 : width / height; }

    /// Group 71.
    [[nodiscard]] int viewMode() const;

    friend bool operator==(const VportRecord&, const VportRecord&) = default;
};

/// Group 63 for both VPORT records and VIEWPORT entities (PT13 and PT26).
[[nodiscard]] std::string ambientColorIndex(const CmColor& ambient);

/// The DXF order of the groups of VPORT. The twins do not have 345, 346, 332
/// and 361, whose place follows the DXF reference.
inline constexpr std::array<Dxf, 43> kVportOrder{
    70,  10, 11,  12,  13,  14,  15, 16, 17,  40,  41,  42,  43,  44,  50,
    51,  71, 72,  73,  74,  75,  76, 77, 78,  281, 65,  110, 111, 112, 345,
    346, 79, 146, 332, 361, 348, 60, 61, 292, 282, 141, 142, 63};

template <class Io>
void describe(Io& io, VportRecord& vport) {
    const auto rank = [&io](Dxf code) {
        io.rank(rankIn(kVportOrder, code));
    };
    const auto reference = [&io, &rank](Handle& handle, Dxf code) {
        rank(code);
        io.onlyIf(handle.value != 0);
        io.handle(handle, code);
    };
    describe(io, vport.common, "AcDbViewportTableRecord");
    io.beginOrder();
    rank(70);
    io.dxfOnly(70, recordFlags(vport.common));
    rank(40);
    io.bd(vport.height, 40);
    rank(41);
    io.bd(vport.width, kNoDxf);
    io.dxfOnly(41, [&vport] { return vport.aspectRatio(); });
    rank(12);
    io.rd2(vport.viewCenter, 12);
    rank(17);
    io.bd3(vport.target, 17);
    rank(16);
    io.bd3(vport.direction, 16);
    rank(51);
    io.bd(vport.twist, kNoDxf);
    io.dxfOnly(51, [&vport] { return toDegrees(vport.twist); });
    rank(42);
    io.bd(vport.lensLength, 42);
    rank(43);
    io.bd(vport.frontClip, 43);
    rank(44);
    io.bd(vport.backClip, 44);
    io.b(vport.perspective, kNoDxf);
    io.b(vport.frontClipping, kNoDxf);
    io.b(vport.backClipping, kNoDxf);
    io.b(vport.frontClipAtEye, kNoDxf);
    rank(281);
    io.rc(vport.renderMode, 281);
    rank(292);
    io.b(vport.defaultLights, 292);
    rank(282);
    io.rc(vport.defaultLighting, 282);
    rank(141);
    io.bd(vport.brightness, 141);
    rank(142);
    io.bd(vport.contrast, 142);
    rank(63);
    io.dxfOnly(63, [&vport] { return ambientColorIndex(vport.ambient); });
    io.color(vport.ambient, ColorGroups{kNoDxf, 421, 431, kNoDxf});
    rank(10);
    io.rd2(vport.lowerLeft, 10);
    rank(11);
    io.rd2(vport.upperRight, 11);
    rank(71);
    io.b(vport.ucsFollow, kNoDxf);
    io.dxfOnly(71, [&vport] { return vport.viewMode(); });
    rank(72);
    io.bs(vport.circleZoom, 72);
    rank(73);
    io.b(vport.fastZoom, 73);
    rank(74);
    io.b(vport.ucsIconOn, kNoDxf);
    io.b(vport.ucsIconAtOrigin, kNoDxf);
    io.dxfOnly(74, (vport.ucsIconOn ? 1 : 0) + (vport.ucsIconAtOrigin ? 2 : 0));
    rank(76);
    io.b(vport.gridOn, 76);
    rank(15);
    io.rd2(vport.gridSpacing, 15);
    rank(75);
    io.b(vport.snapOn, 75);
    rank(77);
    io.b(vport.isometricSnap, 77);
    rank(78);
    io.bs(vport.snapIsoPair, 78);
    rank(50);
    io.bd(vport.snapRotation, kNoDxf);
    io.dxfOnly(50, [&vport] { return toDegrees(vport.snapRotation); });
    rank(13);
    io.rd2(vport.snapBase, 13);
    rank(14);
    io.rd2(vport.snapSpacing, 14);
    io.b(vport.unknown, kNoDxf);
    rank(65);
    io.b(vport.ucsPerViewport, 65);
    rank(110);
    io.bd3(vport.ucsOrigin, 110);
    rank(111);
    io.bd3(vport.ucsXAxis, 111);
    rank(112);
    io.bd3(vport.ucsYAxis, 112);
    rank(146);
    io.bd(vport.ucsElevation, 146);
    rank(79);
    io.bs(vport.ucsOrthographic, 79);
    rank(60);
    io.bs(vport.gridFlags, 60);
    rank(61);
    io.bs(vport.gridMajor, 61);
    reference(vport.background, 332);
    reference(vport.visualStyle, 348);
    reference(vport.sun, 361);
    reference(vport.namedUcs, 345);
    reference(vport.baseUcs, 346);
    io.endOrder();
}

// ---------------------------------------------------------------------------
// LTYPE
// ---------------------------------------------------------------------------

/// One element of a linetype.
struct LinetypeDash {
    static constexpr unsigned kText = 2;  ///< bit of `flags`: a text

    double length{0.0};                  ///< 49
    std::int16_t shapeCode{0};           ///< 75 of a shape; of a text, its byte in the texts
    double offsetX{0.0};                 ///< 44
    double offsetY{0.0};                 ///< 45
    double scale{0.0};                   ///< 46
    double rotation{0.0};                ///< 50, in radians
    std::int16_t flags{0};               ///< 74
    Handle style{kTableHardPointer, 0};  ///< 340; null hard pointer in the same dashes

    [[nodiscard]] bool isText() const { return (static_cast<unsigned>(flags) & kText) != 0; }

    friend bool operator==(const LinetypeDash&, const LinetypeDash&) = default;
};

struct LtypeRecord {
    static constexpr std::size_t kTextsSize = 512;  ///< the DWG UTF-16LE buffer

    CommonTableRecord common{tableRecordDefaults()};
    std::string description;
    double patternLength{0.0};
    std::uint8_t alignment{'A'};
    std::uint8_t dashCount{0};
    std::vector<LinetypeDash> dashes;
    /// The texts of the dashes, UTF-16 with a 0 at the end of each; only when
    /// a dash has a text.
    std::vector<std::uint8_t> texts;

    [[nodiscard]] bool hasTexts() const {
        return std::ranges::any_of(dashes, &LinetypeDash::isText);
    }

    /// The text of a dash (group 9).
    [[nodiscard]] std::string textOf(const LinetypeDash& dash) const;

    friend bool operator==(const LtypeRecord&, const LtypeRecord&) = default;
};

/// The DXF orders of LTYPE: of the record, then of each dash. The groups of a
/// dash with a text or a shape follow the DXF reference: no twin has one.
inline constexpr std::array<Dxf, 5> kLtypeOrder{70, 3, 72, 73, 40};
inline constexpr std::array<Dxf, 9> kDashOrder{49, 74, 75, 340, 46, 50, 44, 45, 9};

template <class Io>
void describe(Io& io, LtypeRecord& ltype) {
    constexpr std::size_t kByteBits = 8;
    // Two RD, and three BD and two BS of two bits at least.
    constexpr std::size_t kMinDashBits = 138;
    const auto rank = [&io](Dxf code) {
        io.rank(rankIn(kLtypeOrder, code));
    };
    const auto dashRank = [&io](std::size_t dash, Dxf code) {
        io.rank(static_cast<int>(kLtypeOrder.size() + dash * kDashOrder.size()) +
                rankIn(kDashOrder, code));
    };
    describe(io, ltype.common, "AcDbLinetypeTableRecord");
    io.beginOrder();
    rank(70);
    io.dxfOnly(70, recordFlags(ltype.common));
    rank(3);
    io.text(ltype.description, 3);
    rank(40);
    io.bd(ltype.patternLength, 40);
    rank(72);
    io.rc(ltype.alignment, 72);
    rank(73);
    io.rc(ltype.dashCount, 73);
    io.resize(ltype.dashes, ltype.dashCount, Stream::Data, kMinDashBits);
    for (std::size_t index = 0; index < ltype.dashes.size(); ++index) {
        LinetypeDash& dash = ltype.dashes[index];
        dashRank(index, 49);
        io.bd(dash.length, 49);
        io.bs(dash.shapeCode, kNoDxf);
        dashRank(index, 44);
        io.onlyIf(dash.flags != 0);
        io.rd(dash.offsetX, 44);
        dashRank(index, 45);
        io.onlyIf(dash.flags != 0);
        io.rd(dash.offsetY, 45);
        dashRank(index, 46);
        io.onlyIf(dash.flags != 0);
        io.bd(dash.scale, 46);
        dashRank(index, 50);
        io.bd(dash.rotation, kNoDxf);
        io.onlyIf(dash.flags != 0);
        io.dxfOnly(50, [&dash] { return toDegrees(dash.rotation); });
        dashRank(index, 74);
        io.bs(dash.flags, 74);
        dashRank(index, 75);
        io.onlyIf(dash.flags != 0);
        io.dxfOnly(75, dash.isText() ? 0 : int{dash.shapeCode});
    }
    if (ltype.hasTexts()) {
        io.resize(ltype.texts, LtypeRecord::kTextsSize, Stream::Data, kByteBits);
        io.binary(ltype.texts, kNoDxf);
    }
    for (std::size_t index = 0; index < ltype.dashes.size(); ++index) {
        LinetypeDash& dash = ltype.dashes[index];
        dashRank(index, 340);
        io.onlyIf(dash.flags != 0);
        io.handle(dash.style, 340);
        dashRank(index, 9);
        io.onlyIf(dash.isText());
        io.dxfOnly(9, [&ltype, &dash] { return ltype.textOf(dash); });
    }
    io.endOrder();
}

// ---------------------------------------------------------------------------
// LAYER
// ---------------------------------------------------------------------------

struct LayerRecord {
    // The bits of `flags`; the lineweight index is in the five bits after them.
    static constexpr unsigned kFrozen = 0x01;
    static constexpr unsigned kOff = 0x02;
    static constexpr unsigned kFrozenInNew = 0x04;
    static constexpr unsigned kLocked = 0x08;
    static constexpr unsigned kPlotted = 0x10;
    static constexpr unsigned kLineweightShift = 5;
    static constexpr unsigned kLineweightMask = 0x1f;

    CommonTableRecord common{tableRecordDefaults()};
    std::int16_t flags{kPlotted};
    CmColor color;
    // Handle kinds of dwg-entita-base-2018; F14 permits a null plot style.
    Handle plotStyle{kTableHardPointer, 0};
    Handle material{kTableHardPointer, 0};
    Handle linetype{kTableHardPointer, 0};
    Handle visualStyle;  ///< since AC1027

    [[nodiscard]] bool has(unsigned bit) const { return (static_cast<unsigned>(flags) & bit) != 0; }

    /// Group 70.
    [[nodiscard]] int flags70() const;
    /// Group 62: negative for a layer that is off.
    [[nodiscard]] std::string colorIndex() const;

    /// The index of lineweightValue().
    [[nodiscard]] std::uint8_t lineweight() const {
        return static_cast<std::uint8_t>((static_cast<unsigned>(flags) >> kLineweightShift) &
                                         kLineweightMask);
    }

    friend bool operator==(const LayerRecord&, const LayerRecord&) = default;
};

inline constexpr std::array<Dxf, 8> kLayerOrder{70, 62, 6, 290, 370, 390, 347, 348};

template <class Io>
void describe(Io& io, LayerRecord& layer) {
    const auto rank = [&io](Dxf code) {
        io.rank(rankIn(kLayerOrder, code));
    };
    describe(io, layer.common, "AcDbLayerTableRecord");
    io.beginOrder();
    rank(70);
    io.bs(layer.flags, kNoDxf);
    io.dxfOnly(70, [&layer] { return layer.flags70(); });
    rank(290);
    io.onlyIf(!layer.has(LayerRecord::kPlotted));
    io.dxfOnly(290, 0);
    rank(370);
    io.dxfOnly(370, [&layer] { return lineweightValue(layer.lineweight()); });
    rank(62);
    io.dxfOnly(62, [&layer] { return layer.colorIndex(); });
    io.color(layer.color, ColorGroups{kNoDxf, 420, 430, kNoDxf});
    rank(390);
    io.handle(layer.plotStyle, 390);
    rank(347);
    io.handle(layer.material, 347);
    rank(6);
    io.name(layer.linetype, 6);
    if (io.since(Version::AC1027)) {
        rank(348);
        io.handle(layer.visualStyle, 348);
    }
    io.endOrder();
}

// ---------------------------------------------------------------------------
// STYLE
// ---------------------------------------------------------------------------

struct StyleRecord {
    static constexpr int kShapeFileFlag = 1;  ///< bits of 70
    static constexpr int kVerticalFlag = 4;

    CommonTableRecord common{tableRecordDefaults()};
    bool shapeFile{false};
    bool vertical{false};
    double height{0.0};
    double widthFactor{1.0};
    double oblique{0.0};         ///< 50, in radians
    std::uint8_t generation{0};  ///< 71: 2 backwards, 4 upside down
    double lastHeight{0.0};
    std::string font;
    std::string bigFont;

    /// Group 70.
    [[nodiscard]] int flags70() const {
        return recordFlags(common) + (shapeFile ? kShapeFileFlag : 0) +
               (vertical ? kVerticalFlag : 0);
    }

    friend bool operator==(const StyleRecord&, const StyleRecord&) = default;
};

template <class Io>
void describe(Io& io, StyleRecord& style) {
    describe(io, style.common, "AcDbTextStyleTableRecord");
    io.b(style.shapeFile, kNoDxf);
    io.b(style.vertical, kNoDxf);
    io.dxfOnly(70, style.flags70());
    io.bd(style.height, 40);
    io.bd(style.widthFactor, 41);
    io.bd(style.oblique, kNoDxf);
    io.dxfOnly(50, [&style] { return toDegrees(style.oblique); });
    io.rc(style.generation, 71);
    io.bd(style.lastHeight, 42);
    io.text(style.font, 3);
    io.text(style.bigFont, 4);
}

// ---------------------------------------------------------------------------
// UCS
// ---------------------------------------------------------------------------

/// The origin of an orthographic view of a UCS.
struct OrthographicOrigin {
    std::int16_t view{0};  ///< 71
    Point3 origin{};       ///< 13

    friend bool operator==(const OrthographicOrigin&, const OrthographicOrigin&) = default;
};

struct UcsRecord {
    CommonTableRecord common{tableRecordDefaults()};
    Point3 origin{};
    Point3 xAxis{1.0, 0.0, 0.0};
    Point3 yAxis{0.0, 1.0, 0.0};
    double elevation{0.0};
    std::int16_t orthographic{0};
    std::int16_t originCount{0};
    std::vector<OrthographicOrigin> origins;
    // Null hard pointers in the UCS record of dwg-solid-2018.
    Handle baseUcs{kTableHardPointer, 0};
    Handle namedUcs{kTableHardPointer, 0};  ///< DWG only

    friend bool operator==(const UcsRecord&, const UcsRecord&) = default;
};

/// The DXF order of UCS; the 71 and 13 of the origins go last. The twins do
/// not have them nor 346, whose place follows the DXF reference.
inline constexpr std::array<Dxf, 8> kUcsOrder{70, 10, 11, 12, 79, 146, 346, 71};

template <class Io>
void describe(Io& io, UcsRecord& ucs) {
    // A BS and three BD of two bits at least.
    constexpr std::size_t kMinOriginBits = 8;
    const auto rank = [&io](Dxf code) {
        io.rank(rankIn(kUcsOrder, code));
    };
    describe(io, ucs.common, "AcDbUCSTableRecord");
    io.beginOrder();
    rank(70);
    io.dxfOnly(70, recordFlags(ucs.common));
    rank(10);
    io.bd3(ucs.origin, 10);
    rank(11);
    io.bd3(ucs.xAxis, 11);
    rank(12);
    io.bd3(ucs.yAxis, 12);
    rank(146);
    io.bd(ucs.elevation, 146);
    rank(79);
    io.bs(ucs.orthographic, 79);
    rank(71);
    io.bs(ucs.originCount, kNoDxf);
    io.resize(ucs.origins, ucs.originCount, Stream::Data, kMinOriginBits);
    for (auto& each : ucs.origins) {
        io.bs(each.view, 71);
        io.bd3(each.origin, 13);
    }
    rank(346);
    io.onlyIf(ucs.baseUcs.value != 0);
    io.handle(ucs.baseUcs, 346);
    io.handle(ucs.namedUcs, kNoDxf);
    io.endOrder();
}

// ---------------------------------------------------------------------------
// APPID
// ---------------------------------------------------------------------------

struct AppidRecord {
    CommonTableRecord common{tableRecordDefaults()};
    std::uint8_t unknown{0};  ///< DWG only

    friend bool operator==(const AppidRecord&, const AppidRecord&) = default;
};

template <class Io>
void describe(Io& io, AppidRecord& application) {
    describe(io, application.common, "AcDbRegAppTableRecord");
    io.dxfOnly(70, recordFlags(application.common));
    io.rc(application.unknown, kNoDxf);
}

void fromGroups(VportRecord& vport, GroupsReader& groups);
void fromGroups(LtypeRecord& ltype, GroupsReader& groups);
void fromGroups(LayerRecord& layer, GroupsReader& groups);
void fromGroups(StyleRecord& style, GroupsReader& groups);
void fromGroups(UcsRecord& ucs, GroupsReader& groups);
void fromGroups(AppidRecord& application, GroupsReader& groups);

}  // namespace tg::io::dwg
