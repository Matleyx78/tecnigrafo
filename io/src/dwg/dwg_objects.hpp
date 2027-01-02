// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs
// (readDictionary, readDictionaryWithDefault, readPlaceHolder, readXRecord, readDictionaryVar,
// readPlotSettings, readLayout, readScale, readGroup, readSortentsTable).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/dwg.spec (DICTIONARY, DICTIONARYWDFLT, GROUP,
// DICTIONARYVAR, PLOTSETTINGS, LAYOUT).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).
// Fields from LibreDWG 0.15 (a8f182c): src/dwg2.spec (SORTENTSTABLE, XRECORD, PLACEHOLDER, SCALE).
// Copyright (C) 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

// The objects that hold the drawing together (docs/tappe/0.8.3,
// PT20-oggetti-di-struttura.md): the dictionaries and what every drawing has
// in them. One description for each type (dwg_describe.hpp), only AC1024 and
// later; the order of the groups is the one of AutoCAD's twins.

#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_io.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace tg::io::dwg {

class GroupsReader;

// ---------------------------------------------------------------------------
// Dictionaries
// ---------------------------------------------------------------------------

/// What DICTIONARY and ACDBDICTIONARYWDFLT share: names and objects.
struct DictionaryEntries {
    std::int32_t count{0};
    std::int16_t cloning{1};         ///< 281: what happens to duplicate records
    std::uint8_t hardOwner{0};       ///< 280 when it is not 0
    std::vector<std::string> names;  ///< 3
    std::vector<Handle> objects;     ///< 350, or 360 with hardOwner

    friend bool operator==(const DictionaryEntries&, const DictionaryEntries&) = default;
};

template <class Io>
void describe(Io& io, DictionaryEntries& entries) {
    constexpr std::size_t kMinTextBits = 2;  // the shortest length of a string
    constexpr Dxf kSoftOwner = 350;
    constexpr Dxf kHardOwner = 360;
    io.subclass("AcDbDictionary");
    io.bl(entries.count, kNoDxf);
    // 280 comes before 281, and each name before its object.
    io.beginOrder();
    io.rank(1);
    io.bs(entries.cloning, 281);
    io.rank(0);
    io.onlyIf(entries.hardOwner != 0);
    io.rc(entries.hardOwner, 280);
    constexpr int kFirstEntry = 2;
    io.resize(entries.names, entries.count, Stream::Strings, kMinTextBits);
    int rank = kFirstEntry;
    for (auto& name : entries.names) {
        io.rank(rank++);
        io.text(name, 3);
    }
    io.resize(entries.objects, entries.count, Stream::Handles, kMinHandleBits);
    rank = kFirstEntry;
    for (auto& object : entries.objects) {
        io.rank(rank++);
        io.handle(object, entries.hardOwner != 0 ? kHardOwner : kSoftOwner);
    }
    io.endOrder();
}

/// The handles of the entries, in their order.
[[nodiscard]] std::vector<std::uint64_t> listedObjects(const DictionaryEntries& entries);

struct DictionaryObject {
    CommonObject common;
    DictionaryEntries entries;

    friend bool operator==(const DictionaryObject&, const DictionaryObject&) = default;
};

template <class Io>
void describe(Io& io, DictionaryObject& dictionary) {
    describe(io, dictionary.common);
    describe(io, dictionary.entries);
}

[[nodiscard]] inline std::vector<std::uint64_t> listedObjects(const DictionaryObject& dictionary) {
    return listedObjects(dictionary.entries);
}

/// ACDBDICTIONARYWDFLT: a dictionary with an object for the names it lacks.
struct DictionaryWithDefaultObject {
    CommonObject common;
    DictionaryEntries entries;
    Handle defaultObject;  ///< 340

    friend bool operator==(const DictionaryWithDefaultObject&,
                           const DictionaryWithDefaultObject&) = default;
};

template <class Io>
void describe(Io& io, DictionaryWithDefaultObject& dictionary) {
    describe(io, dictionary.common);
    describe(io, dictionary.entries);
    io.subclass("AcDbDictionaryWithDefault");
    io.handle(dictionary.defaultObject, 340);
}

[[nodiscard]] inline std::vector<std::uint64_t> listedObjects(
    const DictionaryWithDefaultObject& dictionary) {
    return listedObjects(dictionary.entries);
}

/// DICTIONARYVAR: a variable of the drawing kept in a dictionary.
struct DictionaryVarObject {
    CommonObject common;
    std::uint8_t schema{0};  ///< 280
    std::string value;       ///< 1

    friend bool operator==(const DictionaryVarObject&, const DictionaryVarObject&) = default;
};

template <class Io>
void describe(Io& io, DictionaryVarObject& variable) {
    describe(io, variable.common);
    io.subclass("DictionaryVariables");
    io.rc(variable.schema, 280);
    io.text(variable.value, 1);
}

/// ACDBPLACEHOLDER: nothing but its common data.
struct PlaceholderObject {
    CommonObject common;

    friend bool operator==(const PlaceholderObject&, const PlaceholderObject&) = default;
};

template <class Io>
void describe(Io& io, PlaceholderObject& placeholder) {
    describe(io, placeholder.common);
}

// ---------------------------------------------------------------------------
// XRECORD
// ---------------------------------------------------------------------------

/// How the data of an XRECORD keep the value of a group.
enum class XrecordValue : std::uint8_t {
    Unknown,    ///< the object stays raw
    Text,       ///< RS units, then UTF-16
    Real,       ///< RD
    Point,      ///< three RD
    Byte,       ///< RC
    Short,      ///< RS
    Long,       ///< RL
    Long64,     ///< two RL, the low one first
    Binary,     ///< RC bytes, then the bytes
    Reference,  ///< eight bytes, the lowest first
};

/// The kind of value of a DXF group code.
[[nodiscard]] XrecordValue xrecordValue(Dxf code);

/// One group of an XRECORD; only the member of the kind of its code is used.
struct XrecordItem {
    std::int16_t code{0};
    std::string text;
    double real{0.0};
    Point3 point{};
    std::uint8_t byte{0};
    std::int16_t shortValue{0};
    std::int32_t longValue{0};       ///< Long, and the low half of Long64 and Reference
    std::int32_t highValue{0};       ///< the high half of Long64 and Reference
    std::vector<std::uint8_t> data;  ///< Binary, at most 255

    /// Long64 and Reference.
    [[nodiscard]] std::uint64_t wide() const;
    /// The bytes it takes in the file, with those of its code.
    [[nodiscard]] std::size_t fileBytes() const;

    friend bool operator==(const XrecordItem&, const XrecordItem&) = default;
};

/// The hexadecimal text of a handle, as in the DXF.
[[nodiscard]] std::string xrecordHandle(const XrecordItem& item);

template <class Io>
void describe(Io& io, XrecordItem& item) {
    io.rs(item.code, kNoDxf);
    switch (xrecordValue(item.code)) {
        case XrecordValue::Text:
            io.dataText(item.text, item.code);
            return;
        case XrecordValue::Real:
            io.rd(item.real, item.code);
            return;
        case XrecordValue::Point:
            io.rd3(item.point, item.code);
            return;
        case XrecordValue::Byte:
            io.rc(item.byte, item.code);
            return;
        case XrecordValue::Short:
            io.rs(item.shortValue, item.code);
            return;
        case XrecordValue::Long:
            io.rl(item.longValue, item.code);
            return;
        case XrecordValue::Long64:
            io.rl(item.longValue, kNoDxf);
            io.rl(item.highValue, kNoDxf);
            io.dxfOnly(item.code, [&item] { return static_cast<std::int64_t>(item.wide()); });
            return;
        case XrecordValue::Binary: {
            auto size = static_cast<std::uint8_t>(item.data.size());
            io.rc(size, kNoDxf);
            io.resize(item.data, size, Stream::Data, 8);
            io.binary(item.data, item.code);
            return;
        }
        case XrecordValue::Reference:
            io.rl(item.longValue, kNoDxf);
            io.rl(item.highValue, kNoDxf);
            io.dxfOnly(item.code, [&item] { return xrecordHandle(item); });
            return;
        case XrecordValue::Unknown:
            break;
    }
    static_cast<void>(io.require(false, "XRECORD group code that is not known"));
}

struct XrecordObject {
    CommonObject common;
    std::int32_t size{0};  ///< the bytes of the items
    std::vector<XrecordItem> items;
    std::int16_t cloning{1};  ///< 280
    /// The objects that the items name, again in the handle stream: DWG only.
    std::vector<Handle> objects;

    friend bool operator==(const XrecordObject&, const XrecordObject&) = default;
};

template <class Io>
void describe(Io& io, XrecordObject& record) {
    describe(io, record.common);
    io.subclass("AcDbXrecord");
    // 280 comes before the items.
    io.beginOrder();
    io.rank(1);
    io.bl(record.size, kNoDxf);
    if constexpr (std::same_as<Io, BitIn>) {
        record.items.clear();
        bool reading = io.require(record.size >= 0, "negative XRECORD size");
        auto left = reading ? static_cast<std::size_t>(record.size) : 0;
        while (reading && left > 0) {
            // Every item takes bits of the stream, so that a wrong size
            // cannot reserve memory.
            auto& item = record.items.emplace_back();
            describe(io, item);
            const auto bytes = item.fileBytes();
            reading = io.require(bytes <= left, "XRECORD item larger than its data");
            left -= reading ? bytes : 0;
        }
    } else {
        // GroupsIn may clear a variable-length item during its visit. The
        // stored byte count then no longer tells how many items to visit.
        for (auto& item : record.items) {
            describe(io, item);
        }
    }
    io.rank(0);
    io.bs(record.cloning, 280);
    io.endOrder();
    io.handlesToEnd(record.objects);
}

// ---------------------------------------------------------------------------
// LAYOUT
// ---------------------------------------------------------------------------

/// The plot settings, which in a LAYOUT come before its own data.
struct PlotSettings {
    std::string pageSetup;             ///< 1
    std::string printer;               ///< 2
    std::int16_t flags{0};             ///< 70
    double marginLeft{0.0};            ///< 40
    double marginBottom{0.0};          ///< 41
    double marginRight{0.0};           ///< 42
    double marginTop{0.0};             ///< 43
    double paperWidth{0.0};            ///< 44
    double paperHeight{0.0};           ///< 45
    std::string paperSize;             ///< 4
    double originX{0.0};               ///< 46
    double originY{0.0};               ///< 47
    std::int16_t units{0};             ///< 72
    std::int16_t rotation{0};          ///< 73
    std::int16_t plotType{0};          ///< 74
    double windowMinX{0.0};            ///< 48
    double windowMinY{0.0};            ///< 49
    double windowMaxX{0.0};            ///< 140
    double windowMaxY{0.0};            ///< 141
    double scaleNumerator{1.0};        ///< 142
    double scaleDenominator{1.0};      ///< 143
    std::string styleSheet;            ///< 7
    std::int16_t standardScale{0};     ///< 75
    double scaleFactor{1.0};           ///< 147
    double imageOriginX{0.0};          ///< 148
    double imageOriginY{0.0};          ///< 149
    std::int16_t shadePlotMode{0};     ///< 76
    std::int16_t shadeResolution{0};   ///< 77
    std::int16_t shadeCustomDpi{300};  ///< 78, as in dwg-vuoto
    // Null pointers use the same reference kinds as the layouts of dwg-vuoto.
    Handle plotView{5, 0};    ///< 6 is its name, "" for none
    Handle shadeStyle{4, 0};  ///< 333 when there is one

    friend bool operator==(const PlotSettings&, const PlotSettings&) = default;
};

struct LayoutObject {
    CommonObject common;
    PlotSettings plot;
    std::string name;                ///< 1
    std::int32_t tabOrder{0};        ///< 71
    std::int16_t flags{0};           ///< 70
    Point3 ucsOrigin{};              ///< 13
    Point2 limitsMin{};              ///< 10
    Point2 limitsMax{};              ///< 11
    Point3 insertionBase{};          ///< 12
    Point3 ucsXAxis{1.0, 0.0, 0.0};  ///< 16
    Point3 ucsYAxis{0.0, 1.0, 0.0};  ///< 17
    double elevation{0.0};           ///< 146
    std::int16_t orthographic{0};    ///< 76
    Point3 extentsMin{};             ///< 14
    Point3 extentsMax{};             ///< 15
    std::int32_t viewportCount{0};   ///< DWG only
    Handle blockRecord{4, 0};        ///< 330
    Handle activeViewport{4, 0};     ///< 331, or else the first of viewports
    Handle baseUcs{5, 0};            ///< 346 when there is one
    Handle namedUcs{5, 0};           ///< 345 when there is one
    /// The first one is the viewport of the sheet. DWG only, but for the 331
    /// of a layout without its active viewport.
    std::vector<Handle> viewports;

    friend bool operator==(const LayoutObject&, const LayoutObject&) = default;
};

/// Sets the caller's ordered sheet viewports before update(). Existing
/// references keep their wire codes. An empty list is valid.
void setLayoutViewports(LayoutObject& layout, std::span<const std::uint64_t> viewports);

/// The hexadecimal text of the first viewport of the list, as in the DXF.
/// Precondition: the list is not empty.
[[nodiscard]] std::string layoutViewport(const LayoutObject& layout);

namespace layout_rank {
// The groups of a LAYOUT that the DXF does not give in the order of the bits.
// Equal ranks keep the order of the bits.
inline constexpr int kNames = 0;      // 100, 1, 2
inline constexpr int kPaperSize = 1;  // 4
inline constexpr int kPlotView = 2;   // 6
inline constexpr int kMargins = 3;    // 40 to 47
inline constexpr int kWindow = 4;     // 48 to 143
inline constexpr int kFlags = 5;      // 70
inline constexpr int kUnits = 6;      // 72 to 74
inline constexpr int kScale = 7;      // 7 to 147
inline constexpr int kShade = 8;      // 76 to 78
inline constexpr int kImage = 9;      // 148, 149
inline constexpr int kShadeStyle = 10;
inline constexpr int kLayoutName = 11;  // 100, 1
inline constexpr int kLayoutFlags = 12;
inline constexpr int kTabOrder = 13;
inline constexpr int kLimits = 14;
inline constexpr int kBase = 15;
inline constexpr int kExtents = 16;
inline constexpr int kElevation = 17;
inline constexpr int kUcs = 18;
inline constexpr int kUcsAxes = 19;
inline constexpr int kHandles = 20;  // 76, 330 to 346
}  // namespace layout_rank

/// The part in the data and string streams.
template <class Io>
void describe(Io& io, PlotSettings& plot) {
    io.rank(layout_rank::kNames);
    io.subclass("AcDbPlotSettings");
    io.text(plot.pageSetup, 1);
    io.text(plot.printer, 2);
    io.rank(layout_rank::kFlags);
    io.bs(plot.flags, 70);
    io.rank(layout_rank::kMargins);
    io.bd(plot.marginLeft, 40);
    io.bd(plot.marginBottom, 41);
    io.bd(plot.marginRight, 42);
    io.bd(plot.marginTop, 43);
    io.bd(plot.paperWidth, 44);
    io.bd(plot.paperHeight, 45);
    io.rank(layout_rank::kPaperSize);
    io.text(plot.paperSize, 4);
    io.rank(layout_rank::kMargins);
    io.bd(plot.originX, 46);
    io.bd(plot.originY, 47);
    io.rank(layout_rank::kUnits);
    io.bs(plot.units, 72);
    io.bs(plot.rotation, 73);
    io.bs(plot.plotType, 74);
    io.rank(layout_rank::kWindow);
    io.bd(plot.windowMinX, 48);
    io.bd(plot.windowMinY, 49);
    io.bd(plot.windowMaxX, 140);
    io.bd(plot.windowMaxY, 141);
    io.bd(plot.scaleNumerator, 142);
    io.bd(plot.scaleDenominator, 143);
    io.rank(layout_rank::kScale);
    io.text(plot.styleSheet, 7);
    io.bs(plot.standardScale, 75);
    io.bd(plot.scaleFactor, 147);
    io.rank(layout_rank::kImage);
    io.bd(plot.imageOriginX, 148);
    io.bd(plot.imageOriginY, 149);
    io.rank(layout_rank::kShade);
    io.bs(plot.shadePlotMode, 76);
    io.bs(plot.shadeResolution, 77);
    io.bs(plot.shadeCustomDpi, 78);
}

template <class Io>
void describe(Io& io, LayoutObject& layout) {
    describe(io, layout.common);
    io.beginOrder();
    describe(io, layout.plot);
    io.rank(layout_rank::kLayoutName);
    io.subclass("AcDbLayout");
    io.text(layout.name, 1);
    io.rank(layout_rank::kTabOrder);
    io.bl(layout.tabOrder, 71);
    io.rank(layout_rank::kLayoutFlags);
    io.bs(layout.flags, 70);
    io.rank(layout_rank::kUcs);
    io.bd3(layout.ucsOrigin, 13);
    io.rank(layout_rank::kLimits);
    io.rd2(layout.limitsMin, 10);
    io.rd2(layout.limitsMax, 11);
    io.rank(layout_rank::kBase);
    io.bd3(layout.insertionBase, 12);
    io.rank(layout_rank::kUcsAxes);
    io.bd3(layout.ucsXAxis, 16);
    io.bd3(layout.ucsYAxis, 17);
    io.rank(layout_rank::kElevation);
    io.bd(layout.elevation, 146);
    io.rank(layout_rank::kHandles);
    io.bs(layout.orthographic, 76);
    io.rank(layout_rank::kExtents);
    io.bd3(layout.extentsMin, 14);
    io.bd3(layout.extentsMax, 15);
    io.bl(layout.viewportCount, kNoDxf);

    // The name of the plot view is there even when there is no view.
    io.rank(layout_rank::kPlotView);
    const bool hasView = layout.plot.plotView.value != 0;
    io.onlyIf(!hasView);
    io.dxfOnly(6, "");
    io.onlyIf(hasView);
    io.name(layout.plot.plotView, 6);
    io.rank(layout_rank::kShadeStyle);
    io.onlyIf(layout.plot.shadeStyle.value != 0);
    io.handle(layout.plot.shadeStyle, 333);
    io.rank(layout_rank::kHandles);
    io.handle(layout.blockRecord, 330);
    io.onlyIf(layout.activeViewport.value != 0);
    io.handle(layout.activeViewport, 331);
    // Without an active viewport AutoCAD gives that of the sheet, the first of
    // the list, which comes last in the bits (LibreDWG, on files of 2013 and
    // 2018).
    io.onlyIf(layout.activeViewport.value == 0 && !layout.viewports.empty() &&
              layout.viewports.front().value != 0);
    io.dxfOnly(331, [&layout] { return layoutViewport(layout); });
    io.onlyIf(layout.baseUcs.value != 0);
    io.handle(layout.baseUcs, 346);
    io.onlyIf(layout.namedUcs.value != 0);
    io.handle(layout.namedUcs, 345);
    io.endOrder();
    io.resize(layout.viewports, layout.viewportCount, Stream::Handles, kMinHandleBits);
    for (auto& viewport : layout.viewports) {
        io.handle(viewport, kNoDxf);
    }
}

// ---------------------------------------------------------------------------
// SCALE, GROUP, SORTENTSTABLE
// ---------------------------------------------------------------------------

/// SCALE: one scale of the annotations.
struct ScaleObject {
    CommonObject common;
    std::int16_t flags{0};     ///< 70
    std::string name;          ///< 300
    double paperUnits{1.0};    ///< 140
    double drawingUnits{1.0};  ///< 141
    bool isUnit{false};        ///< 290: 1:1

    friend bool operator==(const ScaleObject&, const ScaleObject&) = default;
};

template <class Io>
void describe(Io& io, ScaleObject& scale) {
    describe(io, scale.common);
    io.subclass("AcDbScale");
    io.bs(scale.flags, 70);
    io.text(scale.name, 300);
    io.bd(scale.paperUnits, 140);
    io.bd(scale.drawingUnits, 141);
    io.b(scale.isUnit, 290);
}

struct GroupObject {
    CommonObject common;
    std::string description;     ///< 300
    std::int16_t unnamed{0};     ///< 70
    std::int16_t selectable{1};  ///< 71
    std::int32_t count{0};
    std::vector<Handle> entities;  ///< 340

    friend bool operator==(const GroupObject&, const GroupObject&) = default;
};

template <class Io>
void describe(Io& io, GroupObject& group) {
    describe(io, group.common);
    io.subclass("AcDbGroup");
    io.text(group.description, 300);
    io.bs(group.unnamed, 70);
    io.bs(group.selectable, 71);
    io.bl(group.count, kNoDxf);
    io.resize(group.entities, group.count, Stream::Handles, kMinHandleBits);
    for (auto& entity : group.entities) {
        io.handle(entity, 340);
    }
}

/// SORTENTSTABLE: the draw order of the entities of a block, each one drawn
/// in the place of the handle beside it.
struct SortentsTableObject {
    CommonObject common;
    std::int32_t count{0};
    std::vector<Handle> places;    ///< 5, in the data stream
    Handle blockRecord;            ///< 330
    std::vector<Handle> entities;  ///< 331

    friend bool operator==(const SortentsTableObject&, const SortentsTableObject&) = default;
};

template <class Io>
void describe(Io& io, SortentsTableObject& table) {
    describe(io, table.common);
    io.subclass("AcDbSortentsTable");
    io.beginOrder();
    io.bl(table.count, kNoDxf);
    io.resize(table.places, table.count, Stream::Data, kMinHandleBits);
    // The 330 first, then each entity before its place.
    int rank = 2;
    for (auto& place : table.places) {
        io.rank(rank);
        io.objectHandle(place, 5);
        rank += 2;
    }
    io.rank(0);
    io.handle(table.blockRecord, 330);
    io.resize(table.entities, table.count, Stream::Handles, kMinHandleBits);
    rank = 1;
    for (auto& entity : table.entities) {
        io.rank(rank);
        io.handle(entity, 331);
        rank += 2;
    }
    io.endOrder();
}

void fromGroups(DictionaryObject& dictionary, GroupsReader& groups);
void fromGroups(DictionaryWithDefaultObject& dictionary, GroupsReader& groups);

inline void fromGroups(DictionaryVarObject& /*variable*/, GroupsReader& /*groups*/) {}

inline void fromGroups(PlaceholderObject& /*placeholder*/, GroupsReader& /*groups*/) {}

void fromGroups(XrecordObject& record, GroupsReader& groups);
void fromGroups(LayoutObject& layout, GroupsReader& groups);

inline void fromGroups(ScaleObject& /*scale*/, GroupsReader& /*groups*/) {}

void fromGroups(GroupObject& group, GroupsReader& groups);
void fromGroups(SortentsTableObject& table, GroupsReader& groups);

}  // namespace tg::io::dwg
