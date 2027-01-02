// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: DwgObjectReader.cs and DwgObjectReader.Objects.cs.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/dwg.spec, src/dwg2.spec and
// src/dwg_spec_shared.h (VIEWPORT, FIELD, FIELDLIST, DIMASSOC, TEXTOBJECTCONTEXTDATA).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

// PT26: descriptions for DWG 2010 and later. The order and values of the DXF
// groups follow the AutoCAD twins of Matleyx78/dxf-test-file at 7cd064d.

#include "../dxf_entities.hpp"
#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"
#include "dwg_tables.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {

struct ViewportEntity {
    static constexpr std::int32_t kOff = 0x20000;  ///< VIEWPORT status flag (DXF 90).

    CommonEntity common;
    Point3 center{};
    double width{0.0};
    double height{0.0};
    Point3 target{};
    Point3 direction{0.0, 0.0, 1.0};
    double twist{0.0};
    double viewHeight{0.0};
    double lensLength{50.0};
    double frontClip{0.0};
    double backClip{0.0};
    double snapAngle{0.0};
    Point2 viewCenter{};
    Point2 snapBase{};
    Point2 snapSpacing{};
    Point2 gridSpacing{};
    std::int16_t circleZoom{1000};
    std::int16_t gridMajor{5};
    std::int32_t frozenCount{0};
    std::int32_t status{0};
    std::string styleSheet;
    std::uint8_t renderMode{0};
    bool ucsAtOrigin{false};
    bool ucsPerViewport{true};
    Point3 ucsOrigin{};
    Point3 ucsX{1.0, 0.0, 0.0};
    Point3 ucsY{0.0, 1.0, 0.0};
    double ucsElevation{0.0};
    std::int16_t ucsOrthographic{0};
    std::int16_t shadePlotMode{0};
    bool defaultLights{true};
    std::uint8_t lightingType{1};
    double brightness{0.0};
    double contrast{0.0};
    // The same true grey as the VIEWPORTs of dwg-layout.
    CmColor ambient{0, VportRecord::kDefaultAmbient, 0, {}, {}};
    std::vector<Handle> frozenLayers;
    // Reference codes from VIEWPORT A4 in dwg-layout-2018.
    Handle clipBoundary{5, 0};
    Handle namedUcs{5, 0};
    Handle baseUcs{5, 0};
    Handle background{4, 0};
    Handle visualStyle{5, 0};
    Handle shadePlot{4, 0};
    Handle sun{3, 0};

    [[nodiscard]] bool isOn() const { return (status & kOff) == 0; }
};

inline constexpr std::array<Dxf, 44> kViewportOrder{
    10, 40,  41,  68,  69,  12,  13,  14,  15,  16,  17,  42,  43,  44,  45,
    50, 51,  72,  331, 90,  340, 1,   281, 71,  74,  110, 111, 112, 345, 346,
    79, 146, 170, 61,  332, 333, 361, 348, 292, 282, 141, 142, 63,  421};

template <class Io>
void describe(Io& io, ViewportEntity& viewport) {
    const auto rank = [&io](Dxf code) {
        io.rank(rankIn(kViewportOrder, code));
    };
    const auto reference = [&io, &rank](Handle& handle, Dxf code) {
        rank(code);
        io.onlyIf(handle.value != 0);
        io.handle(handle, code);
    };
    describe(io, viewport.common);
    io.subclass("AcDbViewport");
    io.beginOrder();
    rank(10);
    io.bd3(viewport.center, 10);
    rank(40);
    io.bd(viewport.width, 40);
    rank(41);
    io.bd(viewport.height, 41);

    ViewportNumbers numbers;
    if constexpr (std::same_as<Io, GroupsOut>) {
        numbers = io.viewportNumbers(viewport.common.object.handle.value);
    }
    rank(68);
    io.dxfOnly(68, numbers.stack);
    rank(69);
    io.dxfOnly(69, numbers.id);

    rank(17);
    io.bd3(viewport.target, 17);
    rank(16);
    io.bd3(viewport.direction, 16);
    rank(51);
    io.bd(viewport.twist, kNoDxf);
    io.dxfOnly(51, [&viewport] { return toDegrees(viewport.twist); });
    rank(45);
    io.bd(viewport.viewHeight, 45);
    rank(42);
    io.bd(viewport.lensLength, 42);
    rank(43);
    io.bd(viewport.frontClip, 43);
    rank(44);
    io.bd(viewport.backClip, 44);
    rank(50);
    io.bd(viewport.snapAngle, kNoDxf);
    io.dxfOnly(50, [&viewport] { return toDegrees(viewport.snapAngle); });
    rank(12);
    io.rd2(viewport.viewCenter, 12);
    rank(13);
    io.rd2(viewport.snapBase, 13);
    rank(14);
    io.rd2(viewport.snapSpacing, 14);
    rank(15);
    io.rd2(viewport.gridSpacing, 15);
    rank(72);
    io.bs(viewport.circleZoom, 72);
    rank(61);
    io.bs(viewport.gridMajor, 61);
    io.bl(viewport.frozenCount, kNoDxf);
    rank(90);
    io.bl(viewport.status, 90);
    rank(1);
    io.text(viewport.styleSheet, 1);
    rank(281);
    io.rc(viewport.renderMode, 281);
    rank(74);
    io.b(viewport.ucsAtOrigin, 74);
    rank(71);
    io.b(viewport.ucsPerViewport, 71);
    rank(110);
    io.bd3(viewport.ucsOrigin, 110);
    rank(111);
    io.bd3(viewport.ucsX, 111);
    rank(112);
    io.bd3(viewport.ucsY, 112);
    rank(146);
    io.bd(viewport.ucsElevation, 146);
    rank(79);
    io.bs(viewport.ucsOrthographic, 79);
    rank(170);
    io.bs(viewport.shadePlotMode, 170);
    rank(292);
    io.b(viewport.defaultLights, 292);
    rank(282);
    io.rc(viewport.lightingType, 282);
    rank(141);
    io.bd(viewport.brightness, 141);
    rank(142);
    io.bd(viewport.contrast, 142);
    rank(63);
    io.dxfOnly(63, [&viewport] { return ambientColorIndex(viewport.ambient); });
    io.color(viewport.ambient, ColorGroups{kNoDxf, 421, 431, kNoDxf});

    io.resize(viewport.frozenLayers, viewport.frozenCount, Stream::Handles, kMinHandleBits);
    rank(331);
    for (auto& layer : viewport.frozenLayers) {
        io.handle(layer, 331);
    }
    reference(viewport.clipBoundary, 340);
    reference(viewport.namedUcs, 345);
    reference(viewport.baseUcs, 346);
    reference(viewport.background, 332);
    rank(348);
    io.onlyIf(numbers.stack != 0 && viewport.visualStyle.value != 0);
    io.handle(viewport.visualStyle, 348);
    reference(viewport.shadePlot, 333);
    reference(viewport.sun, 361);
    io.endOrder();
}

enum class FieldValueType : std::int32_t {
    Unknown = 0,
    Integer = 1,
    Real = 2,
    String = 4,
    Date = 8,
    Point2d = 16,
    Point3d = 32,
    Object = 64,
    General = 512,
};

/// Without DXF twins, use LibreDWG's group 92 byte count for 2D and 3D points.
/// An object value's handle comes after the child and object lists, as in ACadSharp.
/// A non-empty buffer or result buffer (128 or 256) leaves the whole FIELD as
/// raw DWG because its payload layout is unsupported.
struct FieldValue {
    static constexpr std::int32_t kEmpty = 1;
    static constexpr std::int32_t kNoFormattedValue = 12;  ///< unit flags with no string in DWG.

    std::int32_t flags{0};
    std::int32_t type{0};
    std::int32_t integer{0};
    double real{0.0};
    std::int32_t byteCount{0};
    std::vector<std::uint8_t> bytes;
    Point2 point2{};
    Point3 point3{};
    Handle object;
    std::int32_t units{0};
    std::string format;
    std::string formatted;
};

[[nodiscard]] std::string fieldValueText(const FieldValue& value);

template <class Io>
void describe(Io& io, FieldValue& value) {
    io.bl(value.flags, 93);
    io.bl(value.type, 90);
    if ((value.flags & FieldValue::kEmpty) == 0) {
        switch (static_cast<FieldValueType>(value.type)) {
            case FieldValueType::Unknown:
            case FieldValueType::Integer:
                io.bl(value.integer, 91);
                break;
            case FieldValueType::Real:
                io.bd(value.real, 140);
                break;
            case FieldValueType::String:
            case FieldValueType::Date:
            case FieldValueType::General: {
                const bool string = value.type == static_cast<std::int32_t>(FieldValueType::String);
                io.bl(value.byteCount, string ? kNoDxf : 92);
                io.resize(value.bytes, value.byteCount, Stream::Data, 8);
                io.binary(value.bytes, string ? kNoDxf : 310);
                if constexpr (std::same_as<Io, GroupsOut>) {
                    if (string) {
                        auto text = fieldValueText(value);
                        io.text(text, 1);
                    }
                }
                break;
            }
            case FieldValueType::Point2d:
                io.bl(value.byteCount, 92);
                io.rd2(value.point2, 11);
                break;
            case FieldValueType::Point3d:
                io.bl(value.byteCount, 92);
                io.rd3(value.point3, 11);
                break;
            case FieldValueType::Object:
                io.handle(value.object, 330);
                break;
            default:
                static_cast<void>(io.require(false, "unsupported FIELD value type"));
                return;
        }
    }
    io.bl(value.units, 94);
    io.text(value.format, 300);
    if (value.units != FieldValue::kNoFormattedValue) {
        io.text(value.formatted, 302);
    }
    io.dxfOnly(304, "ACVALUE_END");
}

struct FieldEntry {
    std::string key;
    FieldValue value;
};

struct FieldObject {
    CommonObject common;
    std::string evaluator;
    std::string code;
    std::int32_t childCount{0};
    std::vector<Handle> children;
    std::int32_t objectCount{0};
    std::vector<Handle> objects;
    std::int32_t evaluationOptions{0};
    std::int32_t filingOptions{0};
    std::int32_t state{0};
    std::int32_t evaluationStatus{0};
    std::int32_t errorCode{0};
    std::string errorMessage;
    FieldValue value;
    std::string valueString;
    std::int32_t valueStringLength{0};
    std::int32_t entryCount{0};
    std::vector<FieldEntry> entries;
};

template <class Io>
void describe(Io& io, FieldObject& field) {
    describe(io, field.common);
    io.subclass("AcDbField");
    io.text(field.evaluator, 1);
    io.longText(field.code, 2, 3);
    io.bl(field.childCount, 90);
    io.resize(field.children, field.childCount, Stream::Handles, kMinHandleBits);
    for (auto& child : field.children) {
        io.handle(child, 360);
    }
    io.bl(field.objectCount, 97);
    io.resize(field.objects, field.objectCount, Stream::Handles, kMinHandleBits);
    for (auto& object : field.objects) {
        io.handle(object, 331);
    }
    io.bl(field.evaluationOptions, 91);
    io.bl(field.filingOptions, 92);
    io.bl(field.state, 94);
    io.bl(field.evaluationStatus, 95);
    io.bl(field.errorCode, 96);
    io.text(field.errorMessage, 300);

    // In the DWG the cached value precedes the named entries.
    io.beginOrder();
    io.rank(1);
    io.dxfOnly(7, "ACFD_FIELD_VALUE");
    describe(io, field.value);
    io.longText(field.valueString, 301, 9);
    io.bl(field.valueStringLength, 98);
    io.rank(0);
    io.bl(field.entryCount, 93);
    // Each entry needs at least a key length in the string stream.
    io.resize(field.entries, field.entryCount, Stream::Strings, 2);
    for (auto& entry : field.entries) {
        io.text(entry.key, 6);
        describe(io, entry.value);
    }
    io.endOrder();
}

struct FieldListObject {
    CommonObject common;
    std::int32_t fieldCount{0};
    bool flag{false};  ///< DWG only, clear on A7 of dwg-non-gestiti-2018.
    std::vector<Handle> fields;
};

template <class Io>
void describe(Io& io, FieldListObject& list) {
    describe(io, list.common);
    io.subclass("AcDbIdSet");
    io.bl(list.fieldCount, 90);
    io.b(list.flag, kNoDxf);
    io.resize(list.fields, list.fieldCount, Stream::Handles, kMinHandleBits);
    for (auto& field : list.fields) {
        io.handle(field, 330);
    }
    io.subclass("AcDbFieldList");
}

struct OsnapReference {
    static constexpr std::uint8_t kIntersection = 6;
    static constexpr std::uint8_t kApparentIntersection = 11;

    std::string className;
    std::uint8_t snapType{0};
    std::int16_t mainCount{0};
    std::vector<Handle> mainObjects;
    std::int16_t mainSubentity{0};
    std::int32_t mainMarker{0};
    std::int16_t mainPathCount{0};
    std::vector<std::string> mainPaths;
    double parameter{0.0};
    Point3 point{};
    std::int32_t intersectionCount{0};
    std::vector<Handle> intersectionObjects;
    std::int16_t intersectionSubentity{0};
    std::int32_t intersectionMarker{0};
    std::int16_t intersectionPathCount{0};
    std::vector<std::string> intersectionPaths;
    bool hasLastPoint{false};
};

template <class Io>
void describe(Io& io, OsnapReference& ref) {
    io.text(ref.className, 1);
    io.rc(ref.snapType, 72);
    io.bs(ref.mainCount, kNoDxf);
    io.resize(ref.mainObjects, ref.mainCount, Stream::Handles, kMinHandleBits);
    for (auto& object : ref.mainObjects) {
        io.handle(object, 331);
    }
    if (ref.snapType != 0 && ref.mainCount > 0) {
        io.bs(ref.mainSubentity, 73);
        io.bl(ref.mainMarker, 91);
        io.bs(ref.mainPathCount, kNoDxf);
        io.resize(ref.mainPaths, ref.mainPathCount, Stream::Strings, 2);
        for (auto& path : ref.mainPaths) {
            io.text(path, 301);
        }
    }
    io.bd(ref.parameter, 40);
    io.bd3(ref.point, 10);
    if (ref.snapType == OsnapReference::kIntersection ||
        ref.snapType == OsnapReference::kApparentIntersection) {
        io.bl(ref.intersectionCount, kNoDxf);
        io.resize(ref.intersectionObjects, ref.intersectionCount, Stream::Handles, kMinHandleBits);
        for (auto& object : ref.intersectionObjects) {
            io.handle(object, 332);
        }
        io.bs(ref.intersectionSubentity, 74);
        io.bl(ref.intersectionMarker, 92);
        io.bs(ref.intersectionPathCount, kNoDxf);
        io.resize(ref.intersectionPaths, ref.intersectionPathCount, Stream::Strings, 2);
        for (auto& path : ref.intersectionPaths) {
            io.text(path, 302);
        }
    }
    io.b(ref.hasLastPoint, 75);
}

struct DimAssocObject {
    static constexpr unsigned kPointMask = 0x3f;

    CommonObject common;
    Handle dimension;
    std::int32_t associativity{0};
    bool transSpace{false};
    std::uint8_t rotatedType{0};
    std::array<OsnapReference, 6> points;
};

template <class Io>
void describe(Io& io, DimAssocObject& assoc) {
    describe(io, assoc.common);
    io.subclass("AcDbDimAssoc");
    io.handle(assoc.dimension, 330);
    io.bl(assoc.associativity, 90);
    io.b(assoc.transSpace, 70);
    io.rc(assoc.rotatedType, 71);
    int remaining =
        std::popcount(static_cast<unsigned>(assoc.associativity) & DimAssocObject::kPointMask);
    // A companion of a last-point reference consumes no associativity bit.
    bool companion = false;
    for (auto& point : assoc.points) {
        if (remaining == 0 && !companion) {
            break;
        }
        if (!companion) {
            --remaining;
        }
        describe(io, point);
        companion = point.hasLastPoint;
    }
    static_cast<void>(io.require(remaining == 0 && !companion, "too many DIMASSOC references"));
}

struct TextContextObject {
    CommonObject common;
    std::int16_t classVersion{0};
    bool isDefault{false};
    Handle scale;
    std::int16_t horizontalMode{0};
    double rotation{0.0};
    Point2 insertion{};
    Point2 alignment{};
};

template <class Io>
void describe(Io& io, TextContextObject& context) {
    describe(io, context.common);
    io.subclass("AcDbObjectContextData");
    io.bs(context.classVersion, 70);
    io.b(context.isDefault, 290);
    io.subclass("AcDbAnnotScaleObjectContextData");
    io.handle(context.scale, 340);
    io.bs(context.horizontalMode, 70);
    io.bd(context.rotation, kNoDxf);
    io.dxfOnly(50, [&context] { return toDegrees(context.rotation); });
    io.rd2(context.insertion, 10);
    io.rd2(context.alignment, 11);
}

namespace detail {

/// A repeated FIELD value or DIMASSOC reference occupies only part of its subclass.
struct AnnotationGroups {
    GroupsReader& reader;
    std::span<const core::RawGroup> values;

    [[nodiscard]] std::size_t count(Dxf code) const {
        return static_cast<std::size_t>(std::ranges::count(values, code, &core::RawGroup::code));
    }

    template <class Integer>
    [[nodiscard]] Integer integer(Dxf code) const {
        const auto found = std::ranges::find(values, code, &core::RawGroup::code);
        if (found == values.end()) {
            return 0;
        }
        return static_cast<Integer>(reader.integer(*found, std::numeric_limits<Integer>::min(),
                                                   std::numeric_limits<Integer>::max()));
    }
};

inline void readViewportAmbient(ViewportEntity& viewport, GroupsReader& groups) {
    constexpr std::string_view kSubclass = "AcDbViewport";
    constexpr int kLastIndex = 255;
    constexpr int kByLayer = 256;
    constexpr int kNoColor = 257;
    constexpr std::uint32_t kRgbMask = 0xffffff;
    constexpr std::uint32_t kTrueColor = 0xc2000000;
    constexpr std::uint32_t kAciColor = 0xc3000000;
    constexpr std::uint32_t kByLayerColor = 0xc0000000;
    constexpr std::uint32_t kByBlockColor = 0xc1000000;
    constexpr std::uint32_t kNoColorWord = 0xc8000000;
    const auto* const aci = groups.first(63, kSubclass);
    const auto* const rgb = groups.first(421, kSubclass);
    if (aci == nullptr && rgb == nullptr) {
        return;
    }
    auto& color = viewport.ambient;
    const auto index = aci == nullptr ? 0 : groups.integer(*aci, 0, kNoColor);
    if (rgb == nullptr) {
        if ((color.rgb & ~kRgbMask) != kTrueColor &&
            ambientColorIndex(color) == std::to_string(index)) {
            return;
        }
        color.index = 0;
        switch (index) {
            case 0:
                color.rgb = kByBlockColor;
                break;
            case kByLayer:
                color.rgb = kByLayerColor;
                break;
            case kNoColor:
                color.rgb = kNoColorWord;
                break;
            default:
                color.rgb = kAciColor | static_cast<std::uint32_t>(index);
                break;
        }
        return;
    }
    const auto word = kTrueColor | static_cast<std::uint32_t>(groups.integer(*rgb, 0, kRgbMask));
    if (word == color.rgb &&
        (aci == nullptr || ambientColorIndex(color) == std::to_string(index))) {
        return;
    }
    color.rgb = word;
    color.index = 0;
    if (aci == nullptr || ambientColorIndex(color) == std::to_string(index)) {
        return;
    }
    if (index >= 1 && index <= kLastIndex) {
        color.index = static_cast<std::int16_t>(index);
    } else {
        groups.fail("invalid VIEWPORT fallback index for a true colour");
    }
}

inline void readFieldString(FieldValue& value, const AnnotationGroups& input) {
    if (input.count(1) != 1) {
        input.reader.fail("a string FIELD value needs one text group");
        return;
    }
    // The string value in dwg-non-gestiti uses UTF-16LE with a zero terminator.
    // Preserve the original buffer if the text still agrees, including its padding.
    const auto& group = *std::ranges::find(input.values, 1, &core::RawGroup::code);
    if (dxfValue(fieldValueText(value)) != group.value || value.bytes.empty()) {
        auto units = fromWtf8(input.reader.text(group));
        units.push_back(u'\0');
        constexpr unsigned kByteBits = 8;
        value.bytes.clear();
        for (const auto unit : units) {
            value.bytes.push_back(static_cast<std::uint8_t>(unit));
            value.bytes.push_back(static_cast<std::uint8_t>(unit >> kByteBits));
        }
    }
    value.byteCount = static_cast<std::int32_t>(value.bytes.size());
    input.reader.filled(group);
}

inline void readFieldValue(FieldValue& value, const AnnotationGroups& input) {
    value.flags = input.integer<std::int32_t>(93);
    value.type = input.integer<std::int32_t>(90);
    value.units = input.integer<std::int32_t>(94);
    if ((value.flags & FieldValue::kEmpty) != 0) {
        return;
    }
    switch (static_cast<FieldValueType>(value.type)) {
        case FieldValueType::String:
            readFieldString(value, input);
            break;
        case FieldValueType::Date:
        case FieldValueType::General: {
            std::size_t size = 0;
            for (const auto& group : input.values) {
                constexpr std::size_t kHexDigitsPerByte = 2;
                if (group.code == 310) {
                    size += trimDxf(group.value).size() / kHexDigitsPerByte;
                }
            }
            if (size > std::numeric_limits<std::int32_t>::max()) {
                input.reader.fail("FIELD value buffer is too large");
                return;
            }
            // GroupsIn checks the DXF count against this buffer's size.
            value.byteCount = static_cast<std::int32_t>(size);
            value.bytes.resize(size);
            break;
        }
        default:
            break;  // Fixed-sized values are filled by GroupsIn.
    }
}

inline void readOsnapReference(OsnapReference& point, const AnnotationGroups& input) {
    point.snapType = input.integer<std::uint8_t>(72);
    point.hasLastPoint = input.integer<std::uint8_t>(75) != 0;
    const auto main = input.count(331);
    const auto paths = input.count(301);
    const auto intersection = input.count(332);
    const auto otherPaths = input.count(302);
    constexpr auto kMaxShort = std::numeric_limits<std::int16_t>::max();
    if (main > kMaxShort || paths > kMaxShort || otherPaths > kMaxShort) {
        input.reader.fail("too many DIMASSOC objects or paths");
        return;
    }
    if (paths != 0 && (point.snapType == 0 || main == 0)) {
        input.reader.fail("DIMASSOC path without a main object snap");
        return;
    }
    if ((intersection != 0 || otherPaths != 0) && point.snapType != OsnapReference::kIntersection &&
        point.snapType != OsnapReference::kApparentIntersection) {
        input.reader.fail("intersection objects require an intersection snap");
        return;
    }
    point.mainCount = static_cast<std::int16_t>(main);
    point.mainObjects.resize(main);
    point.mainPathCount = static_cast<std::int16_t>(paths);
    point.mainPaths.resize(paths);
    point.intersectionCount = static_cast<std::int32_t>(intersection);
    point.intersectionObjects.resize(intersection);
    point.intersectionPathCount = static_cast<std::int16_t>(otherPaths);
    point.intersectionPaths.resize(otherPaths);
}

}  // namespace detail

inline void fromGroups(ViewportEntity& viewport, GroupsReader& groups) {
    constexpr std::string_view kSubclass = "AcDbViewport";
    // Stack and ID are computed from the layout's ordered viewport references.
    for (const auto code : {Dxf{68}, Dxf{69}}) {
        if (const auto* group = groups.first(code, kSubclass)) {
            static_cast<void>(groups.integer(*group, std::numeric_limits<std::int16_t>::min(),
                                             std::numeric_limits<std::int16_t>::max()));
        }
    }
    groups.setAngle(viewport.twist, groups.first(51, kSubclass));
    groups.setAngle(viewport.snapAngle, groups.first(50, kSubclass));
    const auto layers = groups.all(331, kSubclass).size();
    viewport.frozenCount = static_cast<std::int32_t>(layers);
    viewport.frozenLayers.resize(layers);
    detail::readViewportAmbient(viewport, groups);
}

inline void fromGroups(FieldObject& field, GroupsReader& groups) {
    constexpr std::string_view kSubclass = "AcDbField";
    field.children.resize(groups.all(360, kSubclass).size());
    field.childCount = static_cast<std::int32_t>(field.children.size());
    field.objects.resize(groups.all(331, kSubclass).size());
    field.objectCount = static_cast<std::int32_t>(field.objects.size());

    const auto names = groups.all(6, kSubclass);
    const auto* const cache = groups.first(7, kSubclass);
    const auto ends = groups.all(304, kSubclass);
    if (cache == nullptr || cache->value != "ACFD_FIELD_VALUE" || ends.size() != names.size() + 1) {
        groups.fail("the FIELD cache and named values need their delimiters");
        return;
    }
    field.entries.resize(names.size());
    field.entryCount = static_cast<std::int32_t>(names.size());
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (names[index] >= ends[index] || ends[index] >= cache ||
            (index != 0 && ends[index - 1] >= names[index]) ||
            ends[index]->value != "ACVALUE_END") {
            groups.fail("invalid named FIELD value delimiters");
            return;
        }
        detail::readFieldValue(field.entries[index].value,
                               {groups, {names[index] + 1, ends[index]}});
    }
    if (cache >= ends.back() || ends.back()->value != "ACVALUE_END") {
        groups.fail("invalid cached FIELD value delimiter");
        return;
    }
    detail::readFieldValue(field.value, {groups, {cache + 1, ends.back()}});
}

inline void fromGroups(FieldListObject& list, GroupsReader& groups) {
    list.fields.resize(groups.all(330, "AcDbIdSet").size());
    list.fieldCount = static_cast<std::int32_t>(list.fields.size());
}

inline void fromGroups(DimAssocObject& assoc, GroupsReader& groups) {
    constexpr std::string_view kSubclass = "AcDbDimAssoc";
    const auto* const mask = groups.first(90, kSubclass);
    assoc.associativity = mask == nullptr ? 0
                                          : static_cast<std::int32_t>(groups.integer(
                                                *mask, std::numeric_limits<std::int32_t>::min(),
                                                std::numeric_limits<std::int32_t>::max()));
    const auto refs = groups.all(1, kSubclass);
    const auto ends = groups.all(75, kSubclass);
    int remaining =
        std::popcount(static_cast<unsigned>(assoc.associativity) & DimAssocObject::kPointMask);
    if (refs.size() > assoc.points.size() || ends.size() != refs.size()) {
        groups.fail("invalid DIMASSOC reference count or terminators");
        return;
    }
    bool companion = false;
    for (std::size_t index = 0; index < refs.size(); ++index) {
        if (!companion && remaining-- == 0) {
            groups.fail("too many DIMASSOC references for its associativity mask");
            return;
        }
        if (ends[index] <= refs[index] ||
            (index + 1 < refs.size() && ends[index] >= refs[index + 1])) {
            groups.fail("invalid DIMASSOC reference terminator");
            return;
        }
        auto& point = assoc.points[index];
        detail::readOsnapReference(point, {groups, {refs[index] + 1, ends[index] + 1}});
        companion = point.hasLastPoint;
    }
    if (remaining != 0 || companion) {
        groups.fail("missing DIMASSOC references");
    }
}

inline void fromGroups(TextContextObject& context, GroupsReader& groups) {
    groups.setAngle(context.rotation, groups.first(50, "AcDbAnnotScaleObjectContextData"));
}

}  // namespace tg::io::dwg
