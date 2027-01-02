// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs
// (readText, readMText, readAttribute, readAttributeDefinition).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/dwg.spec (TEXT, MTEXT, ATTRIB, ATTDEF).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

// TEXT, MTEXT, ATTDEF and ATTRIB (docs/tappe/0.8.3/PT16-testi.md). The order
// and the values of the groups are those of the AutoCAD twins of
// Matleyx78/dxf-test-file at 7cd064d. Only AC1024 and later.

#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_tables.hpp"
#include "tg/core/document.hpp"
#include "tg/core/math.hpp"
#include "tg/io/dxf_groups.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {

/// The DXF leaves out the group 7 of this style.
inline constexpr std::string_view kDefaultTextStyle = "Standard";

/// The normal that the DXF leaves out.
inline constexpr Point3 kDefaultNormal{0.0, 0.0, 1.0};

namespace text_groups {

inline constexpr std::string_view kText = "AcDbText";
inline constexpr std::string_view kMText = "AcDbMText";
inline constexpr std::uint8_t kHardPointer = 5;

/// One DXF text section. An attribute and its embedded MTEXT repeat group codes.
struct Section {
    GroupsReader& groups;
    std::string_view subclass;
    int embedded{0};

    [[nodiscard]] const core::RawGroup* first(Dxf code) const {
        return groups.first(code, subclass, embedded);
    }

    [[nodiscard]] std::vector<const core::RawGroup*> all(Dxf code) const {
        return groups.all(code, subclass, embedded);
    }

    [[nodiscard]] double real(Dxf code, double fallback = 0.0) const {
        const auto* group = first(code);
        return group == nullptr ? fallback : groups.real(*group);
    }

    template <class Integer>
    [[nodiscard]] Integer integer(Dxf code, Integer fallback = 0) const {
        const auto* group = first(code);
        return group == nullptr ? fallback
                                : static_cast<Integer>(
                                      groups.integer(*group, std::numeric_limits<Integer>::min(),
                                                     std::numeric_limits<Integer>::max()));
    }

    [[nodiscard]] bool flag(Dxf code) const {
        const auto* group = first(code);
        return group != nullptr && groups.integer(*group, 0, 1) != 0;
    }
};

inline void defaultStyle(Handle& style, const Section& section) {
    if (section.first(7) == nullptr) {
        const auto standard = section.groups.handleOf("STYLE", kDefaultTextStyle);
        if (style.value != standard) {
            style = {kHardPointer, standard};
        }
        section.groups.keep(style);
    }
}

inline void setReal(double& field, double value) {
    if (field != value) {
        field = value;
    }
}

inline void setPoint(Point3& point, Point3 value) {
    if (point != value) {
        point = value;
    }
}

}  // namespace text_groups

// ---------------------------------------------------------------------------
// The text of TEXT, ATTDEF and ATTRIB
// ---------------------------------------------------------------------------

struct TextData {
    /// The bits of `omitted`: each says that a field is not in the bits, and
    /// has the value of its initializer.
    static constexpr std::uint8_t kNoElevation = 0x01;
    static constexpr std::uint8_t kNoAlignment = 0x02;
    static constexpr std::uint8_t kNoOblique = 0x04;
    static constexpr std::uint8_t kNoRotation = 0x08;
    static constexpr std::uint8_t kNoWidthFactor = 0x10;
    static constexpr std::uint8_t kNoGeneration = 0x20;
    static constexpr std::uint8_t kNoHorizontal = 0x40;
    static constexpr std::uint8_t kNoVertical = 0x80;

    std::uint8_t omitted{0xff};
    double elevation{0.0};  ///< 30, and 31
    Point2 insertion{};     ///< 10
    Point2 alignment{};     ///< 11, only when the text is not left on the baseline
    /// The normal is a BE, but AutoCAD writes the default one in full in the
    /// texts of one line and with the short form in the multiline attributes.
    bool shortNormal{true};
    Point3 normal{kDefaultNormal};  ///< not in the bits when short
    double thickness{0.0};
    double oblique{0.0};   ///< in radians
    double rotation{0.0};  ///< in radians
    double height{0.0};
    double widthFactor{1.0};
    std::string value;
    std::int16_t generation{0};
    std::int16_t horizontal{0};
    std::int16_t vertical{0};  ///< 73 of TEXT, 74 of the attributes
    Handle style;

    [[nodiscard]] bool aligned() const;

    friend bool operator==(const TextData&, const TextData&) = default;
};

/// The DXF order of the groups of AcDbText. The twins do not have the
/// thickness, whose place is that of the DXF reference.
inline constexpr auto kTextOrder =
    std::to_array<Dxf>({39, 10, 40, 1, 50, 41, 51, 7, 71, 72, 11, 210});

/// The groups of AcDbText, without the vertical alignment, which each type
/// gives in its own place. Precondition: an order is open.
template <class Io>
void describe(Io& io, TextData& text) {
    const auto rank = [&io](Dxf code) {
        io.rank(rankIn(kTextOrder, code));
    };
    const auto angle = [&io, &rank](double& radians, Dxf code) {
        rank(code);
        io.rd(radians, kNoDxf);
        io.onlyIf(radians != 0.0);
        io.dxfOnly(code, [&radians] { return toDegrees(radians); });
    };
    const auto stored = [&text](std::uint8_t bit) {
        return (text.omitted & bit) == 0;
    };

    io.rc(text.omitted, kNoDxf);
    if (stored(TextData::kNoElevation)) {
        io.rd(text.elevation, kNoDxf);
    }
    rank(10);
    io.rd2(text.insertion, 10);
    io.dxfOnly(30, text.elevation);
    if (stored(TextData::kNoAlignment)) {
        io.dd(text.alignment[0], text.insertion[0], kNoDxf);
        io.dd(text.alignment[1], text.insertion[1], kNoDxf);
    }
    io.b(text.shortNormal, kNoDxf);
    if (!text.shortNormal) {
        rank(210);
        io.onlyIf(text.normal != kDefaultNormal);
        io.bd3(text.normal, 210);
    }
    rank(39);
    io.onlyIf(text.thickness != 0.0);
    io.bt(text.thickness, 39);
    if (stored(TextData::kNoOblique)) {
        angle(text.oblique, 51);
    }
    if (stored(TextData::kNoRotation)) {
        angle(text.rotation, 50);
    }
    rank(40);
    io.rd(text.height, 40);
    if (stored(TextData::kNoWidthFactor)) {
        rank(41);
        io.onlyIf(text.widthFactor != 1.0);
        io.rd(text.widthFactor, 41);
    }
    rank(1);
    io.text(text.value, 1);
    if (stored(TextData::kNoGeneration)) {
        rank(71);
        io.onlyIf(text.generation != 0);
        io.bs(text.generation, 71);
    }
    if (stored(TextData::kNoHorizontal)) {
        rank(72);
        io.onlyIf(text.horizontal != 0);
        io.bs(text.horizontal, 72);
    }
    if (stored(TextData::kNoVertical)) {
        io.bs(text.vertical, kNoDxf);
    }
    rank(11);
    for (const auto& [code, value] : {std::pair<Dxf, double>{11, text.alignment[0]},
                                      std::pair<Dxf, double>{21, text.alignment[1]},
                                      std::pair<Dxf, double>{31, text.elevation}}) {
        io.onlyIf(text.aligned());
        io.dxfOnly(code, value);
    }
    rank(7);
    io.nameUnless(text.style, kDefaultTextStyle, 7);
}

struct TextEntity {
    CommonEntity common;
    TextData text;

    friend bool operator==(const TextEntity&, const TextEntity&) = default;
};

template <class Io>
void describe(Io& io, TextEntity& entity) {
    describe(io, entity.common);
    io.subclass("AcDbText");
    io.beginOrder();
    describe(io, entity.text);
    io.endOrder();
    io.subclass("AcDbText");
    io.onlyIf(entity.text.vertical != 0);
    io.dxfOnly(73, entity.text.vertical);
}

namespace text_groups {

inline void readElevation(TextData& text, const Section& section, const core::RawGroup* alignedZ) {
    const auto* insertionZ = section.first(30);
    setReal(text.elevation, insertionZ == nullptr
                                ? (alignedZ == nullptr ? 0.0 : section.groups.real(*alignedZ))
                                : section.groups.real(*insertionZ));
    if (alignedZ != nullptr && section.groups.real(*alignedZ) != text.elevation) {
        section.groups.fail("the insertion and alignment of a text must have the same elevation");
    }
}

inline void readAlignment(TextData& text, const Section& section, const Section& attribute,
                          bool multiline) {
    const auto* x = section.first(11);
    const auto* y = section.first(21);
    const auto* z = section.first(31);
    if (multiline) {
        // The extra point in the attribute subclass is the same alignment point.
        // If both copies are present the checker verifies the second one.
        x = x == nullptr ? attribute.first(11) : x;
        y = y == nullptr ? attribute.first(21) : y;
        z = z == nullptr ? attribute.first(31) : z;
    }
    readElevation(text, section, z);
    if (text.aligned() || multiline || x != nullptr || y != nullptr) {
        setReal(text.alignment[0], x == nullptr ? section.real(10) : section.groups.real(*x));
        setReal(text.alignment[1], y == nullptr ? section.real(20) : section.groups.real(*y));
    }
}

inline void readText(TextData& text, const Section& vertical, Dxf verticalCode, bool multiline,
                     bool hasOriginal) {
    const Section section{vertical.groups, kText};
    text.horizontal = section.integer<std::int16_t>(72);
    text.vertical = vertical.integer<std::int16_t>(verticalCode);
    readAlignment(text, section, vertical, multiline);
    section.groups.setAngle(text.rotation, section.first(50));
    section.groups.setAngle(text.oblique, section.first(51));
    setReal(text.widthFactor, section.real(41, 1.0));
    text.generation = section.integer<std::int16_t>(71);

    // The omission bits follow the DXF defaults, as in A4 and 9A of
    // dwg-testi and dwg-blocchi. E9 still stores the multiline alignment.
    const auto omit = [&text](bool when, std::uint8_t bit) {
        if (when) {
            text.omitted |= bit;
        }
    };
    text.omitted = 0;
    omit(text.elevation == 0.0, TextData::kNoElevation);
    omit(!text.aligned() && !multiline, TextData::kNoAlignment);
    omit(text.oblique == 0.0, TextData::kNoOblique);
    omit(text.rotation == 0.0, TextData::kNoRotation);
    omit(text.widthFactor == 1.0, TextData::kNoWidthFactor);
    omit(text.generation == 0, TextData::kNoGeneration);
    omit(text.horizontal == 0, TextData::kNoHorizontal);
    omit(text.vertical == 0, TextData::kNoVertical);

    if (section.first(210) != nullptr || section.first(220) != nullptr ||
        section.first(230) != nullptr) {
        setPoint(text.normal, {section.real(210), section.real(220), section.real(230, 1.0)});
        text.shortNormal = false;
        for (const double& component : text.normal) {
            section.groups.keep(component);
        }
    } else {
        text.normal = kDefaultNormal;
        if (!hasOriginal) {
            // Full normal for TEXT and single-line attributes (9A and E2);
            // short normal for multiline attributes (E9 of dwg-blocchi-2018).
            text.shortNormal = multiline;
        }
    }
    defaultStyle(text.style, section);
}

}  // namespace text_groups

inline void fromGroups(TextEntity& entity, GroupsReader& groups) {
    text_groups::readText(entity.text, {groups, text_groups::kText}, 73, false,
                          entity.common.object.handle.value != 0 || entity.text.style.value != 0);
}

// ---------------------------------------------------------------------------
// MTEXT
// ---------------------------------------------------------------------------

/// The background of an MTEXT, in the bits when its flags ask for it.
struct MTextBackground {
    double scale{1.5};             ///< 45
    CmColor color;                 ///< 63, 421, 431
    std::int32_t transparency{0};  ///< 441

    friend bool operator==(const MTextBackground&, const MTextBackground&) = default;
};

/// The part of an MTEXT that AC1032 has when it is not annotative. The DXF
/// has it, as an embedded object, only when there are columns.
struct MTextLayout {
    static constexpr std::int16_t kNoColumns = 0;
    static constexpr std::int16_t kDynamicColumns = 2;

    std::int16_t version{0};
    bool isDefault{true};
    Handle application;
    std::int32_t attachment{1};           ///< 70
    Point3 direction{1.0, 0.0, 0.0};      ///< 10
    Point3 insertion{};                   ///< 11
    double width{0.0};                    ///< 40
    double height{0.0};                   ///< 41
    double extentsWidth{0.0};             ///< 42
    double extentsHeight{0.0};            ///< 43
    std::int16_t columnType{kNoColumns};  ///< 71: 0 none, 1 static, 2 dynamic
    // The rest is there only with columns.
    std::int32_t columnCount{0};  ///< 72
    double columnWidth{0.0};      ///< 44
    double gutter{0.0};           ///< 45
    bool autoHeight{false};       ///< 73
    bool reversed{false};         ///< 74
    /// 46: one for each dynamic column without automatic height.
    std::vector<double> columnHeights;

    friend bool operator==(const MTextLayout&, const MTextLayout&) = default;
};

/// The groups of a point that is not at its place in the bits.
template <class Io>
void pointGroups(Io& io, const Point3& point, Dxf group) {
    constexpr int kAxisStep = 10;
    for (std::size_t axis = 0; axis < point.size(); ++axis) {
        io.dxfOnly(static_cast<Dxf>(group + kAxisStep * static_cast<int>(axis)), point[axis]);
    }
}

/// Precondition: in an order, whose current rank is that of all its groups.
template <class Io>
void describe(Io& io, MTextLayout& layout) {
    constexpr std::size_t kMinRealBits = 2;

    // The type of the columns, which decides whether there are groups, comes
    // after the first fields: the groups follow the bits.
    io.bs(layout.version, kNoDxf);
    io.b(layout.isDefault, kNoDxf);
    io.handle(layout.application, kNoDxf);
    io.bl(layout.attachment, kNoDxf);
    io.bd3(layout.direction, kNoDxf);
    io.bd3(layout.insertion, kNoDxf);
    io.bd(layout.width, kNoDxf);
    io.bd(layout.height, kNoDxf);
    io.bd(layout.extentsWidth, kNoDxf);
    io.bd(layout.extentsHeight, kNoDxf);
    io.bs(layout.columnType, kNoDxf);
    if (layout.columnType == MTextLayout::kNoColumns) {
        return;
    }
    io.bl(layout.columnCount, kNoDxf);
    io.bd(layout.columnWidth, kNoDxf);
    io.bd(layout.gutter, kNoDxf);
    io.b(layout.autoHeight, kNoDxf);
    io.b(layout.reversed, kNoDxf);

    io.dxfOnly(101, kEmbeddedObject);
    io.dxfOnly(70, layout.attachment);
    pointGroups(io, layout.direction, 10);
    pointGroups(io, layout.insertion, 11);
    io.dxfOnly(40, layout.width);
    io.dxfOnly(41, layout.height);
    io.dxfOnly(42, layout.extentsWidth);
    io.dxfOnly(43, layout.extentsHeight);
    io.dxfOnly(71, layout.columnType);
    io.dxfOnly(72, layout.columnCount);
    io.dxfOnly(44, layout.columnWidth);
    io.dxfOnly(45, layout.gutter);
    io.dxfOnly(73, layout.autoHeight ? 1 : 0);
    io.dxfOnly(74, layout.reversed ? 1 : 0);
    if (layout.columnType == MTextLayout::kDynamicColumns && !layout.autoHeight) {
        io.resize(layout.columnHeights, layout.columnCount, Stream::Data, kMinRealBits);
        for (double& height : layout.columnHeights) {
            io.bd(height, 46);
        }
    }
}

/// An MTEXT without the common data of the entity.
struct MTextData {
    /// The bits of `backgroundFlags`. The frame, new in AC1032, brings the
    /// fields of the background too.
    static constexpr std::int32_t kFill = 0x01;
    static constexpr std::int32_t kFrame = 0x10;

    Point3 insertion{};
    Point3 normal{kDefaultNormal};
    Point3 direction{1.0, 0.0, 0.0};
    double width{0.0};
    double columnHeight{0.0};
    double height{0.0};
    std::int16_t attachment{1};
    std::int16_t flow{1};
    /// The size of the text as AutoCAD drew it: the 40 and the 41 of the
    /// LEADER it annotates (PT25).
    double extentsHeight{0.0};
    double extentsWidth{0.0};
    std::string value;  ///< with its formatting codes
    Handle style;
    std::int16_t spacingStyle{1};
    double spacing{1.0};
    bool unknown{false};
    std::int32_t backgroundFlags{0};
    MTextBackground background;
    bool notAnnotative{true};  ///< since AC1032, as is `layout`
    MTextLayout layout;
    /// Only set on the copy used by rebuild; the original text was cleared.
    bool rebuilding{false};

    [[nodiscard]] bool hasBackground(Version version) const;

    friend bool operator==(const MTextData&, const MTextData&) = default;
};

/// The DXF order of the groups of AcDbMText; 101 is the first group of the
/// layout. The twins do not have the normal nor the background, whose places
/// are those of the DXF reference.
inline constexpr auto kMTextOrder =
    std::to_array<Dxf>({10, 40, 41, 46, 71, 72, 1, 7, 210, 11, 73, 44, 90, 63, 45, 441, 101});

/// The groups of AcDbMText, ranked from `firstRank` on. Precondition: an
/// order is open.
template <class Io>
void describe(Io& io, MTextData& text, int firstRank) {
    const auto rank = [&io, firstRank](Dxf code) {
        io.rank(firstRank + rankIn(kMTextOrder, code));
    };
    rank(10);
    io.bd3(text.insertion, 10);
    rank(210);
    io.onlyIf(text.normal != kDefaultNormal);
    io.bd3(text.normal, 210);
    rank(11);
    io.onlyIf(text.direction != Point3{1.0, 0.0, 0.0});
    io.bd3(text.direction, 11);
    rank(41);
    io.bd(text.width, 41);
    rank(46);
    io.bd(text.columnHeight, 46);
    rank(40);
    io.bd(text.height, 40);
    rank(71);
    io.bs(text.attachment, 71);
    rank(72);
    io.bs(text.flow, 72);
    io.bd(text.extentsHeight, kNoDxf);
    io.bd(text.extentsWidth, kNoDxf);
    rank(1);
    io.longText(text.value, 1, 3);
    rank(7);
    io.nameUnless(text.style, kDefaultTextStyle, 7);
    rank(73);
    io.bs(text.spacingStyle, 73);
    rank(44);
    io.bd(text.spacing, 44);
    io.b(text.unknown, kNoDxf);
    rank(90);
    io.onlyIf(text.backgroundFlags != 0);
    io.bl(text.backgroundFlags, 90);
    if (text.hasBackground(io.version())) {
        rank(45);
        io.bd(text.background.scale, 45);
        rank(63);
        io.color(text.background.color, ColorGroups{63, 421, 431, kNoDxf});
        rank(441);
        io.bl(text.background.transparency, 441);
    }
    if (io.since(Version::AC1032)) {
        io.b(text.notAnnotative, kNoDxf);
        if (text.notAnnotative) {
            rank(101);
            describe(io, text.layout);
        }
    }
}

struct MTextEntity {
    CommonEntity common;
    MTextData text;

    friend bool operator==(const MTextEntity&, const MTextEntity&) = default;
};

template <class Io>
void describe(Io& io, MTextEntity& entity) {
    describe(io, entity.common);
    io.subclass("AcDbMText");
    io.beginOrder();
    describe(io, entity.text, 0);
    io.endOrder();
}

namespace text_groups {

/// Joins the DXF chunks before decoding escapes, as GroupsIn::fillValue does.
inline std::string mtextValue(const Section& section) {
    const auto parts = section.all(3);
    const auto* last = section.first(1);
    if (last == nullptr) {
        section.groups.fail("MTEXT has no group 1");
        return {};
    }
    core::RawGroup joined{1, {}};
    for (std::size_t index = 0; index < parts.size(); ++index) {
        if (parts[index] + 1 != (index + 1 == parts.size() ? last : parts[index + 1])) {
            section.groups.fail("the MTEXT groups 3 must immediately precede group 1");
            return {};
        }
        joined.value += parts[index]->value;
    }
    joined.value += last->value;
    return joined.value;
}

inline void readDirection(MTextData& text, const Section& section) {
    constexpr Point3 kDefaultDirection{1.0, 0.0, 0.0};
    const auto* rotation = section.first(50);
    const auto* x = section.first(11);
    const auto* y = section.first(21);
    const auto* z = section.first(31);
    if (rotation != nullptr && x == nullptr && y == nullptr && z == nullptr) {
        const auto angle = core::sinCos(core::degreesToRadians(section.groups.real(*rotation)));
        setPoint(text.direction, {angle.cosine, angle.sine, 0.0});
        for (const double& component : text.direction) {
            section.groups.keep(component);
        }
    } else {
        const auto real = [&](const core::RawGroup* group, double fallback) {
            return group == nullptr ? fallback : section.groups.real(*group);
        };
        setPoint(text.direction, {real(x, kDefaultDirection[0]), real(y, 0.0), real(z, 0.0)});
        if (x != nullptr || y != nullptr || z != nullptr) {
            for (const double& component : text.direction) {
                section.groups.keep(component);
            }
        }
    }
}

inline void readColumns(MTextLayout& layout, const Section& section) {
    layout.columnType = section.integer<std::int16_t>(71);
    if (layout.columnType != 1 && layout.columnType != MTextLayout::kDynamicColumns) {
        section.groups.fail("an embedded MTEXT layout must have static or dynamic columns");
        return;
    }
    layout.attachment = section.integer<std::int32_t>(70, 1);
    setPoint(layout.direction, {section.real(10, 1.0), section.real(20), section.real(30)});
    setPoint(layout.insertion, {section.real(11), section.real(21), section.real(31)});
    setReal(layout.width, section.real(40));
    setReal(layout.height, section.real(41));
    setReal(layout.extentsWidth, section.real(42));
    setReal(layout.extentsHeight, section.real(43));
    layout.columnCount = section.integer<std::int32_t>(72);
    setReal(layout.columnWidth, section.real(44));
    setReal(layout.gutter, section.real(45));
    layout.autoHeight = section.flag(73);
    layout.reversed = section.flag(74);
    const bool manual = layout.columnType == MTextLayout::kDynamicColumns && !layout.autoHeight;
    layout.columnHeights.resize(manual ? section.all(46).size() : 0);
    if (layout.columnCount < 0) {
        section.groups.fail("MTEXT has a negative column count");
    }
}

inline void setMeasureStyle(core::Document& document, const Section& section) {
    const auto& context = section.groups.context();
    const auto* name = section.first(7);
    if (!context.groupsOf || !context.handleOf) {
        return;
    }
    const auto handle =
        context.handleOf("STYLE", name == nullptr ? kDefaultTextStyle : name->value);
    const auto* source = handle ? context.groupsOf(*handle) : nullptr;
    if (source == nullptr) {
        return;
    }
    GroupsReader styleGroups{*source, section.groups.version(), context};
    const Section styleSection{styleGroups, "AcDbTextStyleTableRecord"};
    core::TextStyle style;
    style.name = kDefaultTextStyle;
    style.widthFactor = styleSection.real(41, 1.0);
    styleGroups.setAngle(style.oblique, styleSection.first(50));
    if (style.widthFactor > 0.0 && !styleGroups.failure()) {
        core::TextStyleTable styles = document.textStyles();
        styles.put(std::move(style), document);
        document.replaceTextStyles(std::move(styles));
    }
}

inline void measureMText(MTextData& text, const Section& section, std::string value) {
    const double height = section.real(40);
    if (!(height > 0.0)) {
        section.groups.fail("MTEXT needs a positive text height");
        return;
    }
    if (text.layout.columnType != MTextLayout::kNoColumns) {
        // AutoCAD writes the same extents in both places for B7 of
        // dwg-testi-2018. The document keeps the embedded 42/43 pair as raw groups.
        text.extentsWidth = text.layout.extentsWidth;
        text.extentsHeight = text.layout.extentsHeight;
        if (!(text.extentsWidth > 0.0 && text.extentsHeight > 0.0)) {
            section.groups.fail("MTEXT column extents must be positive");
        }
        return;
    }

    // Measure the document's unrotated layout, in the same units as the DWG.
    core::MText mtext;
    mtext.value = std::move(value);
    mtext.height = height;
    mtext.width = section.real(41);
    mtext.exactSpacing = section.integer<std::int16_t>(73, 1) == 2;
    mtext.lineSpacing = section.real(44, 1.0);
    mtext.directionByStyle = section.integer<std::int16_t>(72, 1) == 5;
    core::Document document;
    setMeasureStyle(document, section);
    const auto bounds = core::extentOf(document, core::EntityRecord{}, mtext);
    // An empty layout has no ink. Use one nominal character in that case.
    text.extentsWidth =
        std::isfinite(bounds.width()) && bounds.width() > 0.0 ? bounds.width() : height;
    text.extentsHeight =
        std::isfinite(bounds.height()) && bounds.height() > 0.0 ? bounds.height() : height;
}

inline bool sameMTextGeometry(const MTextData& text, const Section& section) {
    const auto* style = section.first(7);
    return text.height == section.real(40) && text.width == section.real(41) &&
           text.spacing == section.real(44, 1.0) &&
           text.spacingStyle == section.integer<std::int16_t>(73, 1) &&
           text.style.value == section.groups.handleOf(
                                   "STYLE", style == nullptr ? kDefaultTextStyle : style->value);
}

inline void readMTextLayout(MTextData& text, const Section& section, bool hasOriginal) {
    if (section.groups.version() < Version::AC1032) {
        text.layout.columnType = MTextLayout::kNoColumns;
        return;
    }
    const Section layout{section.groups, section.subclass, section.embedded + 1};
    if (!hasOriginal || (text.layout.version == 0 && text.layout.application == Handle{})) {
        // B2 and B7 of dwg-testi-2018: no application and the default context.
        constexpr std::int16_t kDefaultContextVersion = 4;
        text.layout.version = kDefaultContextVersion;
        text.layout.application = {kHardPointer, 0};
    }
    if (layout.first(101) != nullptr) {
        text.notAnnotative = true;
        readColumns(text.layout, layout);
    } else {
        // In the default context B2 repeats the entity's placement and box.
        text.layout.columnType = MTextLayout::kNoColumns;
        text.layout.columnCount = 0;
        text.layout.columnWidth = 0.0;
        text.layout.gutter = 0.0;
        text.layout.autoHeight = false;
        text.layout.reversed = false;
        text.layout.columnHeights.clear();
        text.layout.attachment = section.integer<std::int16_t>(71, 1);
        setPoint(text.layout.direction, text.direction);
        setPoint(text.layout.insertion, {section.real(10), section.real(20), section.real(30)});
        setReal(text.layout.width, section.real(41));
        setReal(text.layout.height, section.real(46));
    }
}

inline void readMText(MTextData& text, const Section& section, bool hasOriginal) {
    readDirection(text, section);
    text.backgroundFlags = section.integer<std::int32_t>(90);
    if (text.hasBackground(section.groups.version())) {
        // AutoCAD's default fill scale, also used when only the frame is set.
        setReal(text.background.scale, section.real(45, MTextBackground{}.scale));
        section.groups.keep(text.background.scale);
    }
    const bool hadColumns = text.layout.columnType != MTextLayout::kNoColumns;
    readMTextLayout(text, section, hasOriginal || text.rebuilding);
    const bool hasColumns = text.layout.columnType != MTextLayout::kNoColumns;

    // These optional outer DXF groups are read-only dimensions. The stored
    // extents come from the document layout or from the original DWG.
    static_cast<void>(section.real(42));
    static_cast<void>(section.real(43));
    const std::string value = mtextValue(section);
    const bool sameText = hasOriginal && dxfValue(text.value) == value;
    // Rigid placement changes leave the extents of the unrotated layout alone.
    const bool keepExtents =
        sameText && hadColumns == hasColumns && (hasColumns || sameMTextGeometry(text, section));
    if (!text.rebuilding && !keepExtents) {
        measureMText(text, section, section.groups.text({1, value}));
    }
    if (section.groups.version() >= Version::AC1032 && text.notAnnotative && !hasColumns) {
        // In B2 and B6 the default context repeats the entity's extents.
        setReal(text.layout.extentsWidth, text.extentsWidth);
        setReal(text.layout.extentsHeight, text.extentsHeight);
    }
    defaultStyle(text.style, section);
    text.rebuilding = false;
}

}  // namespace text_groups

inline void fromGroups(MTextEntity& entity, GroupsReader& groups) {
    text_groups::readMText(entity.text, {groups, text_groups::kMText},
                           entity.common.object.handle.value != 0);
}

inline MTextEntity withoutGroups(const MTextEntity& entity, Version version,
                                 const GroupsInContext& context) {
    MTextEntity result = withoutGroups<MTextEntity>(entity, version, context);
    result.text.rebuilding = true;
    return result;
}

// ---------------------------------------------------------------------------
// ATTDEF and ATTRIB
// ---------------------------------------------------------------------------

/// The MTEXT inside a multiline attribute (AC1032).
struct EmbeddedMText {
    /// Only what describeEmbedded() reads: the embedded MTEXT has no handle,
    /// no extended data and no graphics.
    CommonEntity common;
    MTextData text;
    std::int16_t annotativeSize{0};
    // The rest is there only when the size is not 0.
    std::vector<std::uint8_t> annotativeData;
    Handle annotativeApplication;
    std::int16_t annotativeUnknown{0};

    friend bool operator==(const EmbeddedMText&, const EmbeddedMText&) = default;
};

/// The common data of an embedded entity: those of describe(CommonEntity)
/// from the mode on, in the same order. None is in the DXF.
template <class Io>
void describeEmbedded(Io& io, CommonEntity& entity) {
    constexpr ColorGroups kNoGroups{kNoDxf, kNoDxf, kNoDxf, kNoDxf};
    CommonObject& object = entity.object;
    io.bb(entity.mode, kNoDxf);
    io.bl(object.reactorCount, kNoDxf);
    io.b(object.noXdictionary, kNoDxf);
    io.b(object.hasDsData, kNoDxf);
    if (entity.mode == CommonEntity::kOwned) {
        io.handle(object.owner, kNoDxf);
    }
    io.resize(object.reactors, object.reactorCount, Stream::Handles, kMinHandleBits);
    for (Handle& reactor : object.reactors) {
        io.handle(reactor, kNoDxf);
    }
    if (!object.noXdictionary) {
        io.handle(object.xdictionary, kNoDxf);
    }
    io.color(entity.color, entity.colorBook, kNoGroups);
    io.bd(entity.linetypeScale, kNoDxf);
    io.handle(entity.layer, kNoDxf);
    io.bb(entity.linetypeFlags, kNoDxf);
    if (entity.linetypeFlags == CommonEntity::kWithHandle) {
        io.handle(entity.linetype, kNoDxf);
    }
    io.bb(entity.materialFlags, kNoDxf);
    if (entity.materialFlags == CommonEntity::kWithHandle) {
        io.handle(entity.material, kNoDxf);
    }
    io.rc(entity.shadowFlags, kNoDxf);
    io.bb(entity.plotStyleFlags, kNoDxf);
    if (entity.plotStyleFlags == CommonEntity::kWithHandle) {
        io.handle(entity.plotStyle, kNoDxf);
    }
    io.b(entity.hasFullVisualStyle, kNoDxf);
    io.b(entity.hasFaceVisualStyle, kNoDxf);
    io.b(entity.hasEdgeVisualStyle, kNoDxf);
    for (const auto& [present, style] :
         {std::pair{entity.hasFullVisualStyle, &entity.fullVisualStyle},
          std::pair{entity.hasFaceVisualStyle, &entity.faceVisualStyle},
          std::pair{entity.hasEdgeVisualStyle, &entity.edgeVisualStyle}}) {
        if (present) {
            io.handle(*style, kNoDxf);
        }
    }
    io.bs(entity.invisible, kNoDxf);
    io.rc(entity.lineweight, kNoDxf);
}

template <class Io>
void describe(Io& io, EmbeddedMText& embedded, int firstRank) {
    constexpr std::size_t kByteBits = 8;
    describeEmbedded(io, embedded.common);
    describe(io, embedded.text, firstRank);
    io.bs(embedded.annotativeSize, kNoDxf);
    if (embedded.annotativeSize != 0) {
        io.resize(embedded.annotativeData, embedded.annotativeSize, Stream::Data, kByteBits);
        io.binary(embedded.annotativeData, kNoDxf);
        io.handle(embedded.annotativeApplication, kNoDxf);
        io.bs(embedded.annotativeUnknown, kNoDxf);
    }
}

/// What ATTDEF and ATTRIB have in common after the data of the entity.
struct AttributeData {
    /// The value of `type` for a single line; 2 is a multiline ATTRIB and 4 a
    /// multiline ATTDEF.
    static constexpr std::uint8_t kSingleLine = 1;

    TextData text;
    std::uint8_t version{0};         ///< 280 of ATTRIB
    std::uint8_t type{kSingleLine};  ///< since AC1032: 71, when multiline
    EmbeddedMText lines;             ///< only when multiline
    std::string tag;                 ///< 2
    std::int16_t fieldLength{0};     ///< 73
    std::uint8_t flags{0};           ///< 70
    bool lockedPosition{false};      ///< the second 280

    [[nodiscard]] bool multiline() const { return type > kSingleLine; }

    friend bool operator==(const AttributeData&, const AttributeData&) = default;
};

namespace attribute_rank {
// The order of the groups after those of AcDbText.
inline constexpr int kSubclass = static_cast<int>(kTextOrder.size());
inline constexpr int kVersion = kSubclass + 1;
inline constexpr int kPrompt = kVersion + 1;
inline constexpr int kTag = kPrompt + 1;
inline constexpr int kFlags = kTag + 1;
inline constexpr int kFieldLength = kFlags + 1;
inline constexpr int kVertical = kFieldLength + 1;
inline constexpr int kLocked = kVertical + 1;
inline constexpr int kLines = kLocked + 1;
inline constexpr int kEmbedded = kLines + 1;
}  // namespace attribute_rank

/// The groups of the attribute, from the first of AcDbText on; `marker` is
/// the subclass of the type and `versionGroup` the group of `version`.
/// Precondition: an order is open.
template <class Io>
void describe(Io& io, AttributeData& attribute, std::string_view marker, Dxf versionGroup) {
    describe(io, attribute.text);
    io.rank(attribute_rank::kSubclass);
    io.subclass(marker);
    io.rank(attribute_rank::kVertical);
    io.onlyIf(attribute.text.vertical != 0);
    io.dxfOnly(74, attribute.text.vertical);
    io.rank(attribute_rank::kVersion);
    io.rc(attribute.version, versionGroup);
    if (io.since(Version::AC1032)) {
        io.rc(attribute.type, kNoDxf);
        if (attribute.multiline()) {
            io.rank(attribute_rank::kLines);
            io.dxfOnly(71, attribute.type);
            // The number of the attributes under this one: AutoCAD splits the
            // lines into them only in the older versions.
            io.dxfOnly(72, 0);
            const Point2& alignment = attribute.text.alignment;
            pointGroups(io, {alignment[0], alignment[1], attribute.text.elevation}, 11);
            io.dxfOnly(101, kEmbeddedObject);
            describe(io, attribute.lines, attribute_rank::kEmbedded);
        }
    }
    io.rank(attribute_rank::kTag);
    io.text(attribute.tag, 2);
    io.rank(attribute_rank::kFieldLength);
    io.onlyIf(attribute.fieldLength != 0);
    io.bs(attribute.fieldLength, 73);
    io.rank(attribute_rank::kFlags);
    io.rc(attribute.flags, 70);
    io.rank(attribute_rank::kLocked);
    io.b(attribute.lockedPosition, 280);
}

struct AttribEntity {
    CommonEntity common;
    AttributeData attribute;

    friend bool operator==(const AttribEntity&, const AttribEntity&) = default;
};

template <class Io>
void describe(Io& io, AttribEntity& entity) {
    describe(io, entity.common);
    io.subclass("AcDbText");
    io.beginOrder();
    describe(io, entity.attribute, "AcDbAttribute", 280);
    io.endOrder();
}

struct AttdefEntity {
    CommonEntity common;
    AttributeData attribute;
    std::uint8_t version{0};  ///< 280; that of `attribute` is DWG only
    std::string prompt;       ///< 3

    friend bool operator==(const AttdefEntity&, const AttdefEntity&) = default;
};

template <class Io>
void describe(Io& io, AttdefEntity& entity) {
    describe(io, entity.common);
    io.subclass("AcDbText");
    io.beginOrder();
    describe(io, entity.attribute, "AcDbAttributeDefinition", kNoDxf);
    io.rank(attribute_rank::kVersion);
    io.rc(entity.version, 280);
    io.rank(attribute_rank::kPrompt);
    io.text(entity.prompt, 3);
    io.endOrder();
}

namespace text_groups {

inline void readEmbeddedMText(EmbeddedMText& embedded, const CommonEntity& parent,
                              const Section& section, bool hasOriginal) {
    CommonEntity& common = embedded.common;
    if (!hasOriginal) {
        // E9 of dwg-blocchi-2018 has a null owner, the attribute's layer,
        // ByLayer linetype and material, and no annotative payload.
        constexpr std::uint8_t kSoftPointer = 4;
        common = {};
        common.mode = CommonEntity::kOwned;
        common.object.owner = {kSoftPointer, 0};
        const auto* layer = section.groups.first(8, "AcDbEntity");
        const auto layerHandle =
            layer != nullptr ? section.groups.handleOf("LAYER", layer->value) : parent.layer.value;
        common.layer = {kHardPointer,
                        layerHandle != 0 ? layerHandle : section.groups.handleOf("LAYER", "0")};
        const auto& handleOf = section.groups.context().handleOf;
        if (const auto byLayer = handleOf ? handleOf("LTYPE", "ByLayer") : std::nullopt) {
            common.linetypeFlags = CommonEntity::kWithHandle;
            common.linetype = {kHardPointer, *byLayer};
        }
    }

    const auto* plotFlags = section.first(380);
    if (const auto* plotStyle = section.first(390)) {
        if (plotFlags != nullptr) {
            static_cast<void>(section.groups.integer(*plotFlags, CommonEntity::kWithHandle,
                                                     CommonEntity::kWithHandle));
        }
        const auto handle = section.groups.handle(*plotStyle);
        common.plotStyleFlags = CommonEntity::kWithHandle;
        if (common.plotStyle.value != handle) {
            common.plotStyle = {handleCode(390), handle};
        }
    } else if (plotFlags != nullptr) {
        common.plotStyleFlags = static_cast<std::uint8_t>(
            section.groups.integer(*plotFlags, CommonEntity::kByLayer, CommonEntity::kContinuous));
    }
    readMText(embedded.text, section, hasOriginal);
}

inline void readAttributeLock(AttributeData& attribute, std::uint8_t& version,
                              const Section& section) {
    const auto fields = section.all(280);
    if (fields.size() > 2) {
        section.groups.fail("an attribute has at most two groups 280");
        return;
    }
    // The version precedes the tag. A lone 280 after the tag is the lock.
    const auto* tag = section.first(2);
    const bool versionFirst =
        !fields.empty() && (fields.size() == 2 || tag == nullptr || fields.front() < tag);
    const bool hasLock = fields.size() == 2 || (!fields.empty() && !versionFirst);
    version = versionFirst ? static_cast<std::uint8_t>(section.groups.integer(
                                 *fields.front(), 0, std::numeric_limits<std::uint8_t>::max()))
                           : 0;
    attribute.lockedPosition = hasLock && section.groups.integer(*fields.back(), 0, 1) != 0;
    for (const auto* group : fields) {
        section.groups.filled(*group);
    }
    section.groups.keep(version);
    section.groups.keep(attribute.lockedPosition);
}

inline void readAttribute(AttributeData& attribute, std::uint8_t& version,
                          const CommonEntity& common, const Section& section,
                          std::uint8_t multilineType) {
    const bool hasOriginal = common.object.handle.value != 0 || attribute.lines.text.rebuilding;
    const bool hadEmbedded = hasOriginal && attribute.multiline();
    if (section.groups.version() >= Version::AC1032) {
        attribute.type = section.integer<std::uint8_t>(71, AttributeData::kSingleLine);
        if (attribute.type != AttributeData::kSingleLine && attribute.type != multilineType) {
            section.groups.fail("invalid multiline attribute type");
            return;
        }
    } else {
        attribute.type = AttributeData::kSingleLine;
    }
    readText(attribute.text, section, 74, attribute.multiline(), hasOriginal);
    readAttributeLock(attribute, version, section);
    if (attribute.multiline()) {
        const Section embedded{section.groups, section.subclass, 1};
        if (embedded.first(101) == nullptr) {
            section.groups.fail("a multiline attribute has no embedded MTEXT");
            return;
        }
        readEmbeddedMText(attribute.lines, common, embedded, hadEmbedded);
    } else if (hadEmbedded) {
        attribute.lines = {};
    }
    attribute.lines.text.rebuilding = false;
}

}  // namespace text_groups

inline void fromGroups(AttribEntity& entity, GroupsReader& groups) {
    constexpr std::uint8_t kMultilineAttrib = 2;
    text_groups::readAttribute(entity.attribute, entity.attribute.version, entity.common,
                               {groups, "AcDbAttribute"}, kMultilineAttrib);
}

inline void fromGroups(AttdefEntity& entity, GroupsReader& groups) {
    constexpr std::uint8_t kMultilineAttdef = 4;
    text_groups::readAttribute(entity.attribute, entity.version, entity.common,
                               {groups, "AcDbAttributeDefinition"}, kMultilineAttdef);
}

inline AttribEntity withoutGroups(const AttribEntity& entity, Version version,
                                  const GroupsInContext& context) {
    AttribEntity result = withoutGroups<AttribEntity>(entity, version, context);
    result.attribute.lines.text.rebuilding = true;
    return result;
}

inline AttdefEntity withoutGroups(const AttdefEntity& entity, Version version,
                                  const GroupsInContext& context) {
    AttdefEntity result = withoutGroups<AttdefEntity>(entity, version, context);
    result.attribute.lines.text.rebuilding = true;
    return result;
}

}  // namespace tg::io::dwg
