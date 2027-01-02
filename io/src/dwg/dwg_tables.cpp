// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a and LibreDWG 0.15 (a8f182c): see dwg_tables.hpp.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_tables.hpp"

#include "../dxf_entities.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/raw_group.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

constexpr std::string_view kVportSubclass = "AcDbViewportTableRecord";
constexpr std::string_view kLtypeSubclass = "AcDbLinetypeTableRecord";
constexpr std::string_view kLayerSubclass = "AcDbLayerTableRecord";
constexpr std::string_view kStyleSubclass = "AcDbTextStyleTableRecord";
constexpr std::string_view kUcsSubclass = "AcDbUCSTableRecord";
constexpr int kXrefResolvedFlag = 32;
constexpr int kReferencedFlag = 64;  // DXF application-use bit, ignored on input.
constexpr int kPerspective = 1;
constexpr int kFrontClipping = 2;
constexpr int kBackClipping = 4;
constexpr int kUcsFollow = 8;
constexpr int kFrontClipNotAtEye = 16;
constexpr int kIconOn = 1;
constexpr int kIconAtOrigin = 2;
constexpr int kFrozenFlag = 1;
constexpr int kFrozenInNewFlag = 2;
constexpr int kLockedFlag = 4;
constexpr unsigned kByteBits = 8;
constexpr std::uint32_t kByteMask = 0xff;
constexpr std::uint32_t kRgbMask = 0xffffff;
constexpr std::uint32_t kTrueColor = 0xc2000000;
constexpr std::uint32_t kAciColor = 0xc3000000;
constexpr std::uint32_t kByLayerColor = 0xc0000000;
constexpr std::uint32_t kByBlockColor = 0xc1000000;
constexpr std::uint32_t kNoColor = 0xc8000000;
// The ambient light in the *Active VPORT of dwg-solid-2018 and its DXF twin.
constexpr int kDefaultAmbientIndex = 250;
constexpr int kLastIndex = 255;
constexpr int kByLayerIndex = 256;
constexpr int kNoColorIndex = 257;

int integerOr(GroupsReader& groups, const core::RawGroup* group, int fallback, int low, int high) {
    return group == nullptr ? fallback : static_cast<int>(groups.integer(*group, low, high));
}

int tableFlags(CommonTableRecord& common, GroupsReader& groups, std::string_view subclass,
               int ownFlags = 0) {
    constexpr int kXrefFlags = CommonTableRecord::kXrefDependentFlag | kXrefResolvedFlag;
    constexpr int kHighestFlags = std::numeric_limits<std::int16_t>::max();
    const int flags = integerOr(groups, groups.first(70, subclass), 0, 0, kHighestFlags);
    if ((flags & ~(ownFlags | kXrefFlags | kReferencedFlag)) != 0 ||
        (flags & kXrefFlags) == kXrefResolvedFlag) {
        groups.fail("invalid table record flags");
        return 0;
    }
    const int oldFlags = recordFlags(common);
    common.setFlags70(flags);
    if ((flags & kXrefFlags) == CommonTableRecord::kXrefDependentFlag) {
        common.xref.value = 0;
    } else if ((flags & kXrefResolvedFlag) != 0) {
        const auto* const name = groups.first(2, subclass);
        const std::string_view fullName = name == nullptr ? std::string_view{} : name->value;
        const auto pipe = fullName.find('|');
        // When rebuilding, the DWG still supplies the xref handle even if
        // there is no simple correspondence between the two record names.
        const std::string_view oldName = common.name;
        const auto oldPipe = oldName.find('|');
        const bool changedXref =
            oldPipe != std::string_view::npos &&
            !core::sameTableName(oldName.substr(0, oldPipe), fullName.substr(0, pipe));
        if ((oldFlags & kXrefResolvedFlag) == 0 || changedXref) {
            if (pipe == 0 || pipe == std::string_view::npos) {
                groups.fail("a resolved xref record has no xref name");
            } else {
                common.xref = {kTableHardPointer,
                               groups.handleOf("BLOCK_RECORD", fullName.substr(0, pipe))};
            }
        }
    }
    return flags;
}

int ambientAci(const CmColor& color) {
    // When the bits have no explicit fallback index, AutoCAD uses 250 for
    // this grey; the nearest index would be 27 (PT13, point 5).
    const bool hasIndex = color.index >= 1 && color.index <= kLastIndex;
    return color.rgb == VportRecord::kDefaultAmbient && !hasIndex ? kDefaultAmbientIndex
                                                                  : colorIndex(color);
}

/// CMC stores indexed colours in the low byte, or holds a true colour with
/// an optional ACI fallback. Keep the original representation if both agree.
void setRecordColor(CmColor& color, int index, const core::RawGroup* rgbGroup, GroupsReader& groups,
                    int (*aci)(const CmColor&)) {
    const bool hasRgb = (color.rgb & ~kRgbMask) == kTrueColor;
    if (rgbGroup != nullptr) {
        const auto rgb = static_cast<std::uint32_t>(groups.integer(*rgbGroup, 0, kRgbMask));
        if (hasRgb && (color.rgb & kRgbMask) == rgb && aci(color) == index) {
            return;
        }
        color.rgb = kTrueColor | rgb;
        color.index = 0;
        if (index >= 1 && index <= kLastIndex && aci(color) != index) {
            color.index = static_cast<std::int16_t>(index);
        } else if (aci(color) != index) {
            groups.fail("invalid ACI fallback for a true colour");
        }
        return;
    }
    if (!hasRgb && aci(color) == index) {
        return;
    }
    color.index = 0;
    switch (index) {
        case 0:
            color.rgb = kByBlockColor;
            break;
        case kByLayerIndex:
            color.rgb = kByLayerColor;
            break;
        case kNoColorIndex:
            color.rgb = kNoColor;
            break;
        default:
            color.rgb = kAciColor | static_cast<std::uint32_t>(index);
            break;
    }
}

/// The colour index that GroupsOut gives for a colour.
std::string indexOf(CmColor color) {
    GroupsContext context;
    context.nameOf = [](std::uint64_t) {
        return std::optional<std::string>{};
    };
    GroupsOut out(Version::AC1032, std::move(context));
    out.color(color, ColorGroups{62, kNoDxf, kNoDxf, kNoDxf});
    const auto described = std::move(out).finish();
    return described.groups.front().value;
}

}  // namespace

int rankIn(std::span<const Dxf> codes, Dxf code) {
    const auto found = std::ranges::find(codes, code);
    assert(found != codes.end());
    return static_cast<int>(found - codes.begin());
}

int recordFlags(const CommonTableRecord& record) {
    const int dependent = record.flags70();
    return dependent + (dependent != 0 && record.xref.value != 0 ? kXrefResolvedFlag : 0);
}

std::string_view tableName(FixedType control) {
    switch (control) {
        case FixedType::VportControl:
            return "VPORT";
        case FixedType::LtypeControl:
            return "LTYPE";
        case FixedType::LayerControl:
            return "LAYER";
        case FixedType::StyleControl:
            return "STYLE";
        case FixedType::ViewControl:
            return "VIEW";
        case FixedType::UcsControl:
            return "UCS";
        case FixedType::AppidControl:
            return "APPID";
        case FixedType::DimstyleControl:
            return "DIMSTYLE";
        case FixedType::BlockControl:
            return "BLOCK_RECORD";
        default:
            return {};
    }
}

int VportRecord::viewMode() const {
    return (perspective ? kPerspective : 0) + (frontClipping ? kFrontClipping : 0) +
           (backClipping ? kBackClipping : 0) + (ucsFollow ? kUcsFollow : 0) +
           (frontClipAtEye ? 0 : kFrontClipNotAtEye);
}

std::string ambientColorIndex(const CmColor& ambient) {
    return std::to_string(ambientAci(ambient));
}

std::string LtypeRecord::textOf(const LinetypeDash& dash) const {
    // The place counts bytes, without a sign (ACadSharp, readLineTypeSegmentTexts).
    std::u16string text;
    for (std::size_t at = static_cast<std::uint16_t>(dash.shapeCode); at + 1 < texts.size();
         at += 2) {
        const auto unit = static_cast<char16_t>(texts[at] | (texts[at + 1] << kByteBits));
        if (unit == u'\0') {
            break;
        }
        text.push_back(unit);
    }
    return toWtf8(text);
}

int LayerRecord::flags70() const {
    return recordFlags(common) + (has(kFrozen) ? kFrozenFlag : 0) +
           (has(kFrozenInNew) ? kFrozenInNewFlag : 0) + (has(kLocked) ? kLockedFlag : 0);
}

std::string LayerRecord::colorIndex() const {
    const std::string index = indexOf(color);
    return has(kOff) ? "-" + index : index;
}

bool isTableControlOf(FixedType kind, const core::RawGroups& groups) {
    // A caller can pass either the body or a whole TABLE header.
    const std::size_t start = !groups.empty() && groups.front().code == 0 ? 1 : 0;
    for (const auto& group : std::span(groups).subspan(start)) {
        if (group.code == 0 || group.code == 100) {
            break;
        }
        if (group.code == 2) {
            return core::sameTableName(trimDxf(group.value), tableName(kind));
        }
    }
    return false;
}

void readTableControlHeader(FixedType kind, GroupsReader& groups) {
    const auto* const name = groups.firstBeforeSubclasses(2);
    if (name == nullptr || !core::sameTableName(trimDxf(name->value), tableName(kind))) {
        groups.fail("the table header has a different name");
    }
    if (const auto* const count = groups.first(70, "AcDbSymbolTable")) {
        static_cast<void>(groups.integer(*count, 0, std::numeric_limits<std::int32_t>::max()));
    }
}

namespace {

/// Keeps an unchanged handle's kind, including its original relative code.
void setTableReference(Handle& handle, GroupsReader& groups, Dxf code, std::string_view subclass) {
    const auto* const group = groups.first(code, subclass);
    const auto value = group == nullptr ? 0 : groups.handle(*group);
    if (handle.value != value) {
        handle = {handleCode(code), value};
    }
}

void setViewportWidth(VportRecord& vport, GroupsReader& groups) {
    const auto* const heightGroup = groups.first(40, kVportSubclass);
    const auto* const ratioGroup = groups.first(41, kVportSubclass);
    const double height = heightGroup == nullptr ? VportRecord{}.height : groups.real(*heightGroup);
    const double ratio = ratioGroup == nullptr ? 1.0 : groups.real(*ratioGroup);
    if (height == vport.height && ratio == vport.aspectRatio()) {
        return;
    }
    const double width = height * ratio;
    if (!std::isfinite(width) || (height == 0.0 && ratio != 0.0)) {
        groups.fail("the viewport aspect ratio does not give a representable width");
        return;
    }
    vport.width = width;
}

void setAmbientColor(VportRecord& vport, GroupsReader& groups) {
    const auto* const aci = groups.first(63, kVportSubclass);
    const auto* const rgb = groups.first(421, kVportSubclass);
    if (aci == nullptr && rgb == nullptr) {
        vport.ambient.index = 0;
        vport.ambient.rgb = VportRecord::kDefaultAmbient;
        return;
    }
    const auto encoded =
        rgb == nullptr ? VportRecord::kDefaultAmbient
                       : kTrueColor | static_cast<std::uint32_t>(groups.integer(*rgb, 0, kRgbMask));
    CmColor fallback;
    fallback.rgb = encoded;
    const int index = integerOr(groups, aci, ambientAci(fallback), 0, kNoColorIndex);
    setRecordColor(vport.ambient, index, rgb, groups, ambientAci);
}

/// The groups that belong to a dash between consecutive 49s. Offset and
/// scale groups can be absent on any dash, even when the next one has them.
struct DashGroups {
    const core::RawGroup* flags{};
    const core::RawGroup* shape{};
    const core::RawGroup* angle{};
    const core::RawGroup* text{};
    const core::RawGroup* style{};
    const core::RawGroup* scale{};
    const core::RawGroup* offsetX{};
    const core::RawGroup* offsetY{};
};

std::vector<DashGroups> dashGroups(GroupsReader& groups,
                                   const std::vector<const core::RawGroup*>& lengths) {
    std::vector<DashGroups> result(lengths.size());
    const auto place = [&](Dxf code, const core::RawGroup* DashGroups::*member) {
        std::size_t after = 0;
        for (const auto* group : groups.all(code, kLtypeSubclass)) {
            while (after < lengths.size() && lengths[after] < group) {
                ++after;
            }
            if (after == 0 || result[after - 1].*member != nullptr) {
                groups.fail("misplaced linetype group " + std::to_string(code));
                return;
            }
            result[after - 1].*member = group;
        }
    };
    place(74, &DashGroups::flags);
    place(75, &DashGroups::shape);
    place(50, &DashGroups::angle);
    place(9, &DashGroups::text);
    place(340, &DashGroups::style);
    place(46, &DashGroups::scale);
    place(44, &DashGroups::offsetX);
    place(45, &DashGroups::offsetY);
    return result;
}

void setDash(LinetypeDash& dash, const DashGroups& input, GroupsReader& groups) {
    constexpr int kMaxShort = std::numeric_limits<std::int16_t>::max();
    constexpr int kMinShort = std::numeric_limits<std::int16_t>::min();
    dash.flags = static_cast<std::int16_t>(integerOr(groups, input.flags, 0, kMinShort, kMaxShort));
    groups.filled(dash.flags);
    if (dash.flags == 0) {
        if (input.shape != nullptr || input.angle != nullptr || input.text != nullptr ||
            input.style != nullptr || input.scale != nullptr || input.offsetX != nullptr ||
            input.offsetY != nullptr) {
            groups.fail("a simple linetype element has a shape or text group");
        }
        return;
    }
    if (input.style == nullptr) {
        groups.fail("a complex linetype element has no style reference");
        return;
    }
    const auto style = groups.handle(*input.style);
    if (style != dash.style.value) {
        dash.style = {kTableHardPointer, style};
    }
    // A unit scale and no offset match the defaults of a linetype shape.
    const auto setReal = [&](double& field, const core::RawGroup* group, double fallback) {
        const double value = group == nullptr ? fallback : groups.real(*group);
        if (field != value) {
            field = value;
        }
        groups.filled(field);
    };
    setReal(dash.scale, input.scale, 1.0);
    setReal(dash.offsetX, input.offsetX, 0.0);
    setReal(dash.offsetY, input.offsetY, 0.0);
    groups.filled(dash.style);
    groups.setAngle(dash.rotation, input.angle);

    const int shape = integerOr(groups, input.shape, 0, 0, kMaxShort);
    if (dash.isText()) {
        if (shape != 0) {
            groups.fail("a text linetype element has a nonzero shape number");
        }
    } else {
        dash.shapeCode = static_cast<std::int16_t>(shape);
        if (input.text != nullptr) {
            groups.fail("a shape linetype element has a text group");
        }
    }
}

struct DashText {
    std::size_t dash;
    std::u16string units;
    std::optional<std::size_t> offset;

    [[nodiscard]] std::size_t sizeInBytes() const { return (units.size() + 1) * 2; }
};

/// First keep the offsets of existing, unchanged strings. If a replacement
/// only fits after compaction, allocate the whole buffer again.
bool placeDashTexts(std::vector<DashText>& texts) {
    std::array<bool, LtypeRecord::kTextsSize> used{};
    for (const auto& text : texts) {
        if (text.offset) {
            std::ranges::fill(std::span(used).subspan(*text.offset, text.sizeInBytes()), true);
        }
    }
    for (auto& text : texts) {
        if (text.offset) {
            continue;
        }
        const auto shared = std::ranges::find_if(texts, [&](const DashText& other) {
            return other.offset.has_value() && other.units == text.units;
        });
        if (shared != texts.end()) {
            text.offset = shared->offset;
            continue;
        }
        const auto free =
            std::ranges::search_n(used, static_cast<std::ptrdiff_t>(text.sizeInBytes()), false);
        if (free.empty()) {
            return false;
        }
        text.offset = static_cast<std::size_t>(free.begin() - used.begin());
        std::ranges::fill(free, true);
    }
    return true;
}

void storeDashTexts(LtypeRecord& ltype, const std::vector<DashGroups>& inputs,
                    GroupsReader& groups) {
    if (!ltype.hasTexts()) {
        ltype.texts.clear();
        return;
    }
    std::vector<DashText> texts;
    for (std::size_t index = 0; index < inputs.size(); ++index) {
        const auto& dash = ltype.dashes[index];
        if (!dash.isText()) {
            continue;
        }
        const auto* const input = inputs[index].text;
        const std::string_view value = input == nullptr ? std::string_view{} : input->value;
        DashText text{index, fromWtf8(value), std::nullopt};
        if (text.sizeInBytes() > LtypeRecord::kTextsSize ||
            text.units.find(u'\0') != std::u16string::npos || toWtf8(text.units) != value) {
            groups.fail("invalid linetype text for the DWG string buffer");
            return;
        }
        const auto offset = static_cast<std::uint16_t>(dash.shapeCode);
        if (offset + text.sizeInBytes() <= ltype.texts.size() && ltype.textOf(dash) == value) {
            text.offset = offset;
        }
        texts.push_back(std::move(text));
    }
    if (!placeDashTexts(texts)) {
        for (auto& text : texts) {
            text.offset.reset();
        }
        if (!placeDashTexts(texts)) {
            groups.fail("linetype text exceeds the DWG string buffer");
            return;
        }
    }

    // Only the occupied bytes have a DXF group. Keep the rest of the block.
    ltype.texts.resize(LtypeRecord::kTextsSize);
    for (const auto& text : texts) {
        assert(text.offset.has_value());
        std::size_t at = *text.offset;
        ltype.dashes[text.dash].shapeCode = static_cast<std::int16_t>(at);
        for (const char16_t unit : text.units) {
            ltype.texts[at++] = static_cast<std::uint8_t>(unit & kByteMask);
            ltype.texts[at++] = static_cast<std::uint8_t>(unit >> kByteBits);
        }
        ltype.texts[at++] = 0;
        ltype.texts[at++] = 0;
    }
}

}  // namespace

void fromGroups(VportRecord& vport, GroupsReader& groups) {
    static_cast<void>(tableFlags(vport.common, groups, kVportSubclass));
    setViewportWidth(vport, groups);
    groups.setAngle(vport.twist, groups.first(51, kVportSubclass));
    groups.setAngle(vport.snapRotation, groups.first(50, kVportSubclass));
    constexpr int kViewModeMask =
        kPerspective | kFrontClipping | kBackClipping | kUcsFollow | kFrontClipNotAtEye;
    const int mode = integerOr(groups, groups.first(71, kVportSubclass), 0, 0, kViewModeMask);
    vport.perspective = (mode & kPerspective) != 0;
    vport.frontClipping = (mode & kFrontClipping) != 0;
    vport.backClipping = (mode & kBackClipping) != 0;
    vport.ucsFollow = (mode & kUcsFollow) != 0;
    vport.frontClipAtEye = (mode & kFrontClipNotAtEye) == 0;

    constexpr int kUcsIconMask = kIconOn | kIconAtOrigin;
    const int icon =
        integerOr(groups, groups.first(74, kVportSubclass), kUcsIconMask, 0, kUcsIconMask);
    vport.ucsIconOn = (icon & kIconOn) != 0;
    vport.ucsIconAtOrigin = (icon & kIconAtOrigin) != 0;
    setAmbientColor(vport, groups);
    setTableReference(vport.background, groups, 332, kVportSubclass);
    setTableReference(vport.visualStyle, groups, 348, kVportSubclass);
    setTableReference(vport.sun, groups, 361, kVportSubclass);
    setTableReference(vport.namedUcs, groups, 345, kVportSubclass);
    setTableReference(vport.baseUcs, groups, 346, kVportSubclass);
}

void fromGroups(LtypeRecord& ltype, GroupsReader& groups) {
    static_cast<void>(tableFlags(ltype.common, groups, kLtypeSubclass));
    const auto lengths = groups.all(49, kLtypeSubclass);
    if (lengths.size() > std::numeric_limits<std::uint8_t>::max()) {
        groups.fail("too many linetype elements");
        return;
    }
    const auto oldSize = ltype.dashes.size();
    ltype.dashes.resize(lengths.size());
    const auto inputs = dashGroups(groups, lengths);
    for (std::size_t index = 0; index < inputs.size(); ++index) {
        auto& dash = ltype.dashes[index];
        setDash(dash, inputs[index], groups);
        if (index >= oldSize && dash.flags == 0) {
            // The simple CENTER dashes of dwg-xref-2018 have unit scale.
            dash.scale = 1.0;
        }
    }
    storeDashTexts(ltype, inputs, groups);
}

void fromGroups(LayerRecord& layer, GroupsReader& groups) {
    const int flags = tableFlags(layer.common, groups, kLayerSubclass,
                                 kFrozenFlag | kFrozenInNewFlag | kLockedFlag);
    const auto plotted = integerOr(groups, groups.first(290, kLayerSubclass), 1, 0, 1) != 0;
    constexpr int kWhite = 7;  // ACI of layer 0 in dwg-vuoto-2018.
    const auto* const colorGroup = groups.first(62, kLayerSubclass);
    const int index = integerOr(groups, colorGroup, kWhite, -kNoColorIndex, kNoColorIndex);
    const bool off = index < 0 || (index == 0 && colorGroup != nullptr &&
                                   trimDxf(colorGroup->value).starts_with('-'));
    setRecordColor(layer.color, std::abs(index), groups.first(420, kLayerSubclass), groups,
                   colorIndex);

    // Keep all bits without a group and preserve equivalent lineweight codes.
    constexpr int kDxfDefaultLineweight = -3;
    constexpr int kMaxLineweight = 211;
    const int weight = integerOr(groups, groups.first(370, kLayerSubclass), kDxfDefaultLineweight,
                                 kDxfDefaultLineweight, kMaxLineweight);
    constexpr unsigned kWeightBits = LayerRecord::kLineweightMask << LayerRecord::kLineweightShift;
    constexpr unsigned kDxfBits = LayerRecord::kFrozen | LayerRecord::kFrozenInNew |
                                  LayerRecord::kLocked | LayerRecord::kPlotted | LayerRecord::kOff;
    auto packed = (static_cast<unsigned>(layer.flags) & ~kDxfBits) |
                  ((flags & kFrozenFlag) != 0 ? LayerRecord::kFrozen : 0) |
                  ((flags & kFrozenInNewFlag) != 0 ? LayerRecord::kFrozenInNew : 0) |
                  ((flags & kLockedFlag) != 0 ? LayerRecord::kLocked : 0) |
                  (plotted ? LayerRecord::kPlotted : 0) | (off ? LayerRecord::kOff : 0);
    if (weight != lineweightValue(layer.lineweight())) {
        const auto bits = lineweightIndex(weight);
        if (!bits) {
            groups.fail("invalid layer lineweight");
            return;
        }
        packed = (packed & ~kWeightBits) |
                 (static_cast<unsigned>(*bits) << LayerRecord::kLineweightShift);
    }
    layer.flags = static_cast<std::int16_t>(packed);
}

void fromGroups(StyleRecord& style, GroupsReader& groups) {
    const int flags = tableFlags(style.common, groups, kStyleSubclass,
                                 StyleRecord::kShapeFileFlag | StyleRecord::kVerticalFlag);
    style.shapeFile = (flags & StyleRecord::kShapeFileFlag) != 0;
    style.vertical = (flags & StyleRecord::kVerticalFlag) != 0;
    groups.setAngle(style.oblique, groups.first(50, kStyleSubclass));
    // GroupsIn copies 71, 42 and the ACAD TrueType metadata in common XDATA.
}

void fromGroups(UcsRecord& ucs, GroupsReader& groups) {
    static_cast<void>(tableFlags(ucs.common, groups, kUcsSubclass));
    const auto count = groups.all(71, kUcsSubclass).size();
    if (count > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())) {
        groups.fail("too many orthographic UCS origins");
        return;
    }
    ucs.originCount = static_cast<std::int16_t>(count);
    ucs.origins.resize(count);
    setTableReference(ucs.baseUcs, groups, 346, kUcsSubclass);
}

void fromGroups(AppidRecord& application, GroupsReader& groups) {
    static_cast<void>(tableFlags(application.common, groups, "AcDbRegAppTableRecord"));
}

}  // namespace tg::io::dwg
