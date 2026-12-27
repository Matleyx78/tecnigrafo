// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a and LibreDWG 0.15 (a8f182c): see dwg_tables.hpp.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_tables.hpp"

#include "dwg_io.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace tg::io::dwg {
namespace {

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
    constexpr int kXrefResolvedFlag = 32;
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
    constexpr int kPerspective = 1;
    constexpr int kFrontClipping = 2;
    constexpr int kBackClipping = 4;
    constexpr int kUcsFollow = 8;
    constexpr int kFrontClipNotAtEye = 16;
    return (perspective ? kPerspective : 0) + (frontClipping ? kFrontClipping : 0) +
           (backClipping ? kBackClipping : 0) + (ucsFollow ? kUcsFollow : 0) +
           (frontClipAtEye ? 0 : kFrontClipNotAtEye);
}

std::string VportRecord::ambientIndex() const {
    // AutoCAD's ambient light, 51,51,51 without an index in the bits, is 250 in
    // all the twins; the nearest index would be 27 (PT13, point 5).
    constexpr std::uint32_t kDefaultAmbient = 0xc2333333;
    constexpr int kLastIndex = 255;
    const bool hasIndex = ambient.index >= 1 && ambient.index <= kLastIndex;
    return ambient.rgb == kDefaultAmbient && !hasIndex ? "250" : indexOf(ambient);
}

std::string LtypeRecord::textOf(const LinetypeDash& dash) const {
    constexpr unsigned kByteBits = 8;
    std::u16string units;
    units.reserve(texts.size() / 2);
    for (std::size_t at = 0; at + 1 < texts.size(); at += 2) {
        units.push_back(static_cast<char16_t>(texts[at] | (texts[at + 1] << kByteBits)));
    }
    // A text begins at the start or after the end of another one.
    const auto beginsAt = [&units](std::size_t at) {
        return at < units.size() && units[at] != u'\0' && (at == 0 || units[at - 1] == u'\0');
    };
    // The place counts UTF-16 units, or bytes if no text begins there.
    std::size_t at = dash.shapeCode < 0 ? 0 : static_cast<std::size_t>(dash.shapeCode);
    if (!beginsAt(at) && at % 2 == 0 && beginsAt(at / 2)) {
        at /= 2;
    }
    if (at >= units.size()) {
        return {};
    }
    const std::u16string_view rest = std::u16string_view{units}.substr(at);
    return toWtf8(rest.substr(0, rest.find(u'\0')));
}

int LayerRecord::flags70() const {
    constexpr int kFrozenFlag = 1;
    constexpr int kFrozenInNewFlag = 2;
    constexpr int kLockedFlag = 4;
    return recordFlags(common) + (has(kFrozen) ? kFrozenFlag : 0) +
           (has(kFrozenInNew) ? kFrozenInNewFlag : 0) + (has(kLocked) ? kLockedFlag : 0);
}

std::string LayerRecord::colorIndex() const {
    const std::string index = indexOf(color);
    return has(kOff) ? "-" + index : index;
}

}  // namespace tg::io::dwg
