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
#include "dwg_tables.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {

/// The DXF leaves out the group 7 of this style.
inline constexpr std::string_view kDefaultTextStyle = "Standard";

/// The normal that the DXF leaves out.
inline constexpr Point3 kDefaultNormal{0.0, 0.0, 1.0};

/// The marker of the groups 101.
inline constexpr std::string_view kEmbeddedObject = "Embedded Object";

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

}  // namespace tg::io::dwg
