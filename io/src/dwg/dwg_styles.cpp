// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a, DwgObjectReader.cs (readMultiLeaderStyle, readMLineStyle).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c), dwg.spec and dwg2.spec, checked against the RT22 twins.
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_styles.hpp"

#include "../dxf_entities.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"
#include "tg/core/layer.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <string_view>
#include <type_traits>

namespace tg::io::dwg {
namespace {

constexpr int kTextAngleVersion = 2;
// In DWG 2010 and 2013 these two indices are outside the LTYPE_CONTROL list.
constexpr std::int16_t kMlineByLayer = 32767;
constexpr std::int16_t kMlineByBlock = 32766;

template <class Io>
void leaderColor(Io& io, CmColor& color, Dxf group) {
    // MLEADERSTYLE uses the signed DWG color word, including its method byte.
    io.color(color, {kNoDxf, kNoDxf, kNoDxf, kNoDxf});
    io.dxfOnly(group, [&color] { return std::bit_cast<std::int32_t>(color.rgb); });
}

int mlineFlags(int flags) {
    // Follow ACadSharp's mapping for fill, miters and arc caps. LibreDWG's
    // dwg.spec emits the DWG flags unchanged. The RT22 twins only have flags 0.
    constexpr int kDwgFillAndInnerToDxf = 2 | 64 | 1024;
    constexpr int kDwgMitersAndOuterToDxf = 1 | 32 | 512;
    return (flags & ~(kDwgFillAndInnerToDxf | kDwgMitersAndOuterToDxf)) |
           ((flags & kDwgFillAndInnerToDxf) >> 1) | ((flags & kDwgMitersAndOuterToDxf) << 1);
}

template <class Io>
void describeModelDoc(Io& io, ModelDocViewStyle& view) {
    io.subclass("AcDbModelDocViewStyle");
    io.bs(view.version, 70);
    io.text(view.description, 3);
    io.b(view.modifiedForRecompute, 290);
    if (io.since(Version::AC1032)) {
        io.text(view.displayName, 300);
        io.bl(view.flags, 90);
    }
}

template <class Io>
void describeIdentifier(Io& io, ViewStyleIdentifier& identifier) {
    io.dxfOnly(71, 1);
    io.handle(identifier.textStyle, 340);
    io.color(identifier.color, {});
    io.bd(identifier.height, 40);
}

template <class Io>
void describeLabel(Io& io, ViewStyleLabel& label) {
    io.dxfOnly(71, 3);
    io.handle(label.textStyle, 340);
    io.color(label.color, {});
    io.bd(label.height, 40);
    io.bl(label.attachment, 90);
    io.bd(label.offset, 40);
    io.bl(label.alignment, 90);
    io.text(label.pattern, 300);
}

template <class Io>
void describeLine(Io& io, ViewStyleLine& line) {
    io.handle(line.linetype, 340);
    io.bl(line.lineweight, 90);
    io.color(line.color, {});
}

// Every CMC gives an index, but only some give a true colour or a book name.
// Make those slots match the record they belong to before GroupsIn pairs them.
void prepareStyleColors(std::span<CmColor* const> colors, std::string_view subclass,
                        GroupsReader& groups) {
    const auto indices = groups.all(62, subclass);
    if (indices.size() != colors.size()) {
        return;
    }
    const auto trueColors = groups.all(420, subclass);
    const auto names = groups.all(430, subclass);
    const auto hasPiece = [&](const auto& pieces, std::size_t index) {
        const auto first = std::ranges::upper_bound(pieces, indices[index]);
        const auto last = index + 1 == indices.size()
                              ? pieces.end()
                              : std::ranges::lower_bound(pieces, indices[index + 1]);
        if (last - first > 1) {
            groups.fail("style colour has more than one group of the same kind");
        }
        return first != last;
    };
    constexpr std::uint32_t kMethodMask = 0xff000000;
    constexpr std::uint32_t kTrueColor = 0xc2000000;
    for (std::size_t index = 0; index < colors.size(); ++index) {
        auto& color = *colors[index];
        const bool hasRgb = (color.rgb & kMethodMask) == kTrueColor;
        const bool wantsRgb = hasPiece(trueColors, index);
        if (hasRgb != wantsRgb) {
            color.rgb = wantsRgb ? kTrueColor : 0;
            color.index = 0;
        }
        if (hasPiece(names, index)) {
            if (!color.name) {
                color.name.emplace();
            }
        } else {
            color.name.reset();
            color.bookName.reset();
        }
    }
}

}  // namespace

template <class Io>
void describe(Io& io, MleaderStyleObject& style) {
    describe(io, style.common);
    io.subclass("AcDbMLeaderStyle");
    io.bs(style.version, 179);
    io.bs(style.contentType, 170);
    io.bs(style.multileaderOrder, 171);
    io.bs(style.leaderOrder, 172);
    io.bl(style.maxPoints, 90);
    io.bd(style.firstSegmentAngle, 40);
    io.bd(style.secondSegmentAngle, 41);
    io.bs(style.leaderType, 173);
    leaderColor(io, style.lineColor, 91);
    io.handle(style.linetype, 340);
    io.bl(style.lineweight, 92);
    io.b(style.landing, 290);
    io.bd(style.landingGap, 42);
    io.b(style.dogleg, 291);
    io.bd(style.doglegLength, 43);
    io.text(style.description, 3);
    io.onlyIf(style.arrowhead.value != 0);
    io.handle(style.arrowhead, 341);
    io.bd(style.arrowheadSize, 44);
    io.text(style.defaultText, 300);
    io.handle(style.textStyle, 342);
    io.bs(style.leftAttachment, 174);
    io.bs(style.rightAttachment, 178);
    if (style.version >= kTextAngleVersion) {
        io.bs(style.textAngleType, 175);
    }
    io.bs(style.textAlignment, 176);
    leaderColor(io, style.textColor, 93);
    io.bd(style.textHeight, 45);
    io.b(style.textFrame, 292);
    if (style.version >= kTextAngleVersion) {
        io.b(style.alwaysAlignLeft, 297);
    } else {
        io.dxfOnly(297, false);
    }
    io.bd(style.alignmentSpace, 46);
    io.onlyIf(style.block.value != 0);
    io.handle(style.block, 343);
    leaderColor(io, style.blockColor, 94);
    io.bd(style.blockScaleX, 47);
    io.bd(style.blockScaleY, 49);
    io.bd(style.blockScaleZ, 140);
    io.b(style.useBlockScale, 293);
    io.bd(style.blockRotation, 141);
    io.b(style.useBlockRotation, 294);
    io.bs(style.blockConnection, 177);
    io.bd(style.scale, 142);
    io.b(style.changed, 295);
    io.b(style.annotative, 296);
    io.bd(style.breakSize, 143);
    io.bs(style.attachmentDirection, 271);
    io.beginOrder();
    io.rank(1);
    io.bs(style.topAttachment, 273);
    io.rank(0);
    io.bs(style.bottomAttachment, 272);
    io.endOrder();
    if (io.since(Version::AC1027)) {
        io.b(style.extendedText, 298);
    }
}

template <class Io>
void describe(Io& io, MlineStyleObject& style) {
    describe(io, style.common);
    io.subclass("AcDbMlineStyle");
    io.text(style.name, 2);
    // The string stream is independent of the flag in the data stream.
    io.bs(style.flags, kNoDxf);
    io.dxfOnly(70, [&style] { return mlineFlags(style.flags); });
    io.text(style.description, 3);
    io.color(style.fillColor, {});
    io.bd(style.startAngle, kNoDxf);
    io.bd(style.endAngle, kNoDxf);
    constexpr double kDegreesPerRadian = 180.0 / std::numbers::pi;
    io.dxfOnly(51, [&style] { return style.startAngle * kDegreesPerRadian; });
    io.dxfOnly(52, [&style] { return style.endAngle * kDegreesPerRadian; });
    io.rc(style.elementCount, 71);
    // At least the two-bit BD selector and the CMC index selector.
    constexpr std::size_t kMinElementBits = 4;
    io.resize(style.elements, style.elementCount, Stream::Data, kMinElementBits);
    for (auto& element : style.elements) {
        io.bd(element.offset, 49);
        io.color(element.color, {});
        const bool indexed = io.before(Version::AC1032);
        if (indexed) {
            io.bs(element.linetypeIndex, kNoDxf);
        } else {
            io.handle(element.linetype, kNoDxf);
        }
        if constexpr (std::is_same_v<Io, GroupsOut>) {
            io.linetypeName(element.linetype,
                            indexed ? std::optional{element.linetypeIndex} : std::nullopt, 6);
        }
    }
}

template <class Io>
void describe(Io& io, DetailViewStyleObject& style) {
    describe(io, style.common);
    describeModelDoc(io, style.modelDoc);
    io.subclass("AcDbDetailViewStyle");
    io.bs(style.version, 70);
    io.dxfOnly(71, 0);
    io.bl(style.flags, 90);
    describeIdentifier(io, style.identifier);
    // AutoCAD puts the arrow fields before the rest of the identifier settings.
    io.beginOrder();
    io.rank(1);
    io.text(style.excludedCharacters, 300);
    io.bd(style.identifierOffset, 40);
    io.rc(style.identifierPlacement, 280);
    io.rank(0);
    io.handle(style.arrowSymbol, 340);
    io.color(style.arrowColor, {});
    io.bd(style.arrowSize, 40);
    io.endOrder();
    io.dxfOnly(71, 2);
    describeLine(io, style.boundary);
    describeLabel(io, style.label);
    io.dxfOnly(71, 4);
    describeLine(io, style.connection);
    describeLine(io, style.border);
    io.rc(style.modelEdge, 280);
}

template <class Io>
void describe(Io& io, SectionViewStyleObject& style) {
    describe(io, style.common);
    describeModelDoc(io, style.modelDoc);
    io.subclass("AcDbSectionViewStyle");
    io.bs(style.version, 70);
    io.dxfOnly(71, 0);
    io.bl(style.flags, 90);
    describeIdentifier(io, style.identifier);
    io.handle(style.startArrow, 340);
    io.handle(style.endArrow, 340);
    io.color(style.arrowColor, {});
    io.bd(style.arrowSize, 40);
    io.text(style.excludedCharacters, 300);
    io.bd(style.arrowExtension, 40);
    // These four settings are at the end of the DWG data, but belong to
    // the identifier and end-line settings in the DXF.
    io.beginOrder();
    io.rank(1);
    io.dxfOnly(71, 2);
    describeLine(io, style.plane);
    describeLine(io, style.bend);
    io.bd(style.bendLength, 40);
    io.rank(3);
    io.bd(style.endLength, 40);
    describeLabel(io, style.label);
    io.dxfOnly(71, 4);
    io.color(style.hatchColor, {});
    io.color(style.hatchBackground, {});
    io.text(style.hatchPattern, 300);
    io.bd(style.hatchScale, 40);
    io.bl(style.hatchTransparency, 90);
    io.b(style.hatchFlag1, 290);
    io.b(style.hatchFlag2, 290);
    io.rank(0);
    io.bl(style.identifierPosition, 90);
    io.bd(style.identifierOffset, 40);
    io.bl(style.arrowPosition, 90);
    io.rank(2);
    io.bd(style.endOvershoot, 40);
    io.endOrder();
    io.bl(style.hatchAngleCount, 90);
    constexpr std::size_t kMinBitDoubleBits = 2;
    io.resize(style.hatchAngles, style.hatchAngleCount, Stream::Data, kMinBitDoubleBits);
    for (double& angle : style.hatchAngles) {
        io.bd(angle, 40);
    }
}

void fromGroups(MleaderStyleObject& style, GroupsReader& groups) {
    constexpr std::string_view kSubclass = "AcDbMLeaderStyle";
    if (const auto* const version = groups.first(179, kSubclass)) {
        style.version = static_cast<std::int16_t>(
            groups.integer(*version, 0, std::numeric_limits<std::int16_t>::max()));
    } else {
        style.version = MleaderStyleObject{}.version;
    }
    const auto setColorWord = [&](CmColor& color, Dxf code) {
        const auto* const group = groups.first(code, kSubclass);
        color.rgb = group == nullptr
                        ? MleaderStyleObject::kDefaultColor
                        : std::bit_cast<std::uint32_t>(static_cast<std::int32_t>(
                              groups.integer(*group, std::numeric_limits<std::int32_t>::min(),
                                             std::numeric_limits<std::int32_t>::max())));
    };
    setColorWord(style.lineColor, 91);
    setColorWord(style.textColor, 93);
    setColorWord(style.blockColor, 94);
}

void fromGroups(MlineStyleObject& style, GroupsReader& groups) {
    constexpr std::string_view kSubclass = "AcDbMlineStyle";
    const auto* const flags = groups.first(70, kSubclass);
    // Swapping the same bit pairs inverts the mapping in describe().
    if (flags != nullptr) {
        style.flags = static_cast<std::int16_t>(mlineFlags(
            static_cast<int>(groups.integer(*flags, std::numeric_limits<std::int16_t>::min(),
                                            std::numeric_limits<std::int16_t>::max()))));
    } else {
        style.flags = 0;
    }
    groups.setAngle(style.startAngle, groups.first(51, kSubclass));
    groups.setAngle(style.endAngle, groups.first(52, kSubclass));
    const auto offsets = groups.all(49, kSubclass);
    const auto names = groups.all(6, kSubclass);
    if (names.size() != offsets.size() ||
        offsets.size() > std::numeric_limits<std::uint8_t>::max()) {
        groups.fail("each multiline element needs an offset and a linetype");
        return;
    }
    style.elements.resize(offsets.size());
    style.elementCount = static_cast<std::uint8_t>(offsets.size());
    std::vector<CmColor*> colors{&style.fillColor};
    colors.reserve(style.elements.size() + 1);
    for (auto& element : style.elements) {
        colors.push_back(&element.color);
    }
    prepareStyleColors(colors, kSubclass, groups);
    for (std::size_t index = 0; index < names.size(); ++index) {
        auto& element = style.elements[index];
        const auto name = groups.text(*names[index]);
        if (groups.version() < Version::AC1032) {
            if (core::sameTableName(name, "ByLayer")) {
                element.linetypeIndex = kMlineByLayer;
                element.linetype = {};
                continue;
            }
            if (core::sameTableName(name, "ByBlock")) {
                element.linetypeIndex = kMlineByBlock;
                element.linetype = {};
                continue;
            }
            // An original named index remains available to rebuild(). The
            // writer resolves it in the target table after update().
            if (element.linetypeIndex == kMlineByLayer || element.linetypeIndex == kMlineByBlock) {
                element.linetypeIndex = -1;
            }
        }
        const auto handle = groups.handleOf("LTYPE", name);
        if (element.linetype.value != handle) {
            // The LTYPE pointer of MLINESTYLE Standard in dwg-vuoto-2018.
            element.linetype = {handleCode(6), handle};
        }
    }
}

std::optional<std::string> setMlineLinetypeIndices(MlineStyleObject& style, Version version,
                                                   std::span<const Handle> linetypes) {
    if (version >= Version::AC1032) {
        return std::nullopt;
    }
    std::vector<std::int16_t> indices;
    indices.reserve(style.elements.size());
    for (const auto& element : style.elements) {
        const auto handle = element.linetype.value;
        if (handle == 0 &&
            (element.linetypeIndex == kMlineByLayer || element.linetypeIndex == kMlineByBlock)) {
            indices.push_back(element.linetypeIndex);
            continue;
        }
        const auto record = std::ranges::find(linetypes, handle, &Handle::value);
        const auto index = record - linetypes.begin();
        if (handle == 0 || record == linetypes.end() || index >= kMlineByBlock) {
            return "linetype " + handleText(handle) + " has no writable LTYPE_CONTROL index";
        }
        indices.push_back(static_cast<std::int16_t>(index));
    }
    for (std::size_t index = 0; index < indices.size(); ++index) {
        style.elements[index].linetypeIndex = indices[index];
    }
    return std::nullopt;
}

void fromGroups(DetailViewStyleObject& style, GroupsReader& groups) {
    const std::array colors{&style.identifier.color, &style.arrowColor,       &style.boundary.color,
                            &style.label.color,      &style.connection.color, &style.border.color};
    prepareStyleColors(colors, "AcDbDetailViewStyle", groups);
}

void fromGroups(SectionViewStyleObject& style, GroupsReader& groups) {
    constexpr std::string_view kSubclass = "AcDbSectionViewStyle";
    const std::array colors{&style.identifier.color, &style.arrowColor,  &style.plane.color,
                            &style.bend.color,       &style.label.color, &style.hatchColor,
                            &style.hatchBackground};
    prepareStyleColors(colors, kSubclass, groups);
    const auto integers = groups.all(90, kSubclass);
    if (integers.empty()) {
        groups.fail("missing section view hatch angle count");
        return;
    }
    const auto reals = groups.all(40, kSubclass);
    const auto size = std::ranges::count_if(
        reals, [&](const core::RawGroup* group) { return group > integers.back(); });
    const auto count =
        groups.integer(*integers.back(), 0, std::numeric_limits<std::int32_t>::max());
    if (count != size) {
        groups.fail("section view hatch angle count does not match its list");
        return;
    }
    style.hatchAngleCount = static_cast<std::int32_t>(count);
    style.hatchAngles.resize(static_cast<std::size_t>(size));
}

template void describe(BitIn&, MleaderStyleObject&);
template void describe(BitOut&, MleaderStyleObject&);
template void describe(GroupsOut&, MleaderStyleObject&);
template void describe(BitIn&, MlineStyleObject&);
template void describe(BitOut&, MlineStyleObject&);
template void describe(GroupsOut&, MlineStyleObject&);
template void describe(BitIn&, DetailViewStyleObject&);
template void describe(BitOut&, DetailViewStyleObject&);
template void describe(GroupsOut&, DetailViewStyleObject&);
template void describe(BitIn&, SectionViewStyleObject&);
template void describe(BitOut&, SectionViewStyleObject&);
template void describe(GroupsOut&, SectionViewStyleObject&);

}  // namespace tg::io::dwg
