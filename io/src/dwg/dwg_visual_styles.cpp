// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Field references: ACadSharp 4ef6c6a, DwgObjectReader.Objects.cs (readVisualStyle)
// and DwgObjectReader.cs (readMaterial) in src/ACadSharp/IO/DWG/DwgStreamReaders.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Field references: LibreDWG 0.15 (a8f182c), src/dwg2.spec (VISUALSTYLE, MATERIAL).
// Copyright (C) 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_visual_styles.hpp"

#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>

namespace tg::io::dwg {

namespace {

constexpr std::uint32_t kTrueWhite = 0xc2ffffff;
constexpr std::int16_t kWhiteIndex = 7;
constexpr int kTrueColorOffset = 420 - 62;
constexpr int kColorNameOffset = 430 - 62;
constexpr int kLegacyRevision = 2;
constexpr int kExtendedRevision = 3;
constexpr std::size_t kBaseProperties = 28;
constexpr std::size_t kExtendedProperties = 58;

ColorGroups visualColorGroups(Dxf code) {
    return {code, static_cast<Dxf>(code + kTrueColorOffset),
            static_cast<Dxf>(code + kColorNameOffset), kNoDxf};
}

template <class Io, class T>
void visualProperty(Io& io, VisualProperty<T>& field, Dxf group) {
    if constexpr (std::is_same_v<T, bool>) {
        io.b(field.value, group);
    } else if constexpr (std::is_same_v<T, double>) {
        io.bd(field.value, group);
    } else if constexpr (std::is_same_v<T, std::int16_t>) {
        io.bs(field.value, group);
    } else if constexpr (std::is_same_v<T, std::int32_t>) {
        io.bl(field.value, group);
    } else if constexpr (std::is_same_v<T, CmColor>) {
        // The visual-style palette uses ACI 7 as the fallback for true white
        // when there is no explicit index (both 7 and 255 represent white).
        auto& color = field.value;
        const ColorGroups groups = visualColorGroups(group);
        if constexpr (std::is_same_v<Io, GroupsOut>) {
            auto dxfColor = color;
            if (color.index == 0 && color.rgb == kTrueWhite) {
                dxfColor.index = kWhiteIndex;
            }
            io.color(dxfColor, groups);
        } else {
            io.color(color, groups);
        }
    } else {
        static_assert(std::is_same_v<T, std::string>);
        io.text(field.value, group);
    }
    io.bs(field.operation, 176);
}

}  // namespace

template <class Io>
void describe(Io& io, VisualStyleObject& style) {
    describe(io, style.common);
    io.subclass("AcDbVisualStyle");
    io.text(style.description, 2);
    io.bl(style.type, 70);
    const bool extended = io.since(Version::AC1027);
    io.bs(style.format, kNoDxf);
    // AutoCAD writes the property-list revision in DXF. Keep the DWG word
    // separately so writing the object back keeps its original bits.
    io.dxfOnly(177, extended ? kExtendedRevision : kLegacyRevision);
    io.b(style.internal, 291);
    if (extended) {
        io.dxfOnly(70, kExtendedProperties);
    }

    auto baseProperty = [&io, extended](auto& field, Dxf legacyGroup, Dxf extendedGroup) {
        visualProperty(io, field, extended ? extendedGroup : legacyGroup);
    };
    baseProperty(style.lightingModel, 71, 90);
    baseProperty(style.lightingQuality, 72, 90);
    baseProperty(style.faceColorMode, 73, 90);
    baseProperty(style.faceModifiers, 90, 90);
    baseProperty(style.faceOpacity, 40, 40);
    baseProperty(style.faceSpecular, 41, 40);
    baseProperty(style.faceColor, 63, 62);
    baseProperty(style.edgeModel, 74, 90);
    baseProperty(style.edgeStyle, 91, 90);
    baseProperty(style.intersectionColor, 64, 62);
    baseProperty(style.obscuredColor, 65, 62);
    baseProperty(style.obscuredLineType, 75, 90);
    baseProperty(style.intersectionLineType, 175, 90);
    baseProperty(style.creaseAngle, 42, 40);
    baseProperty(style.edgeModifiers, 92, 90);
    baseProperty(style.edgeColor, 66, 62);
    baseProperty(style.edgeOpacity, 43, 40);
    baseProperty(style.edgeWidth, 76, 90);
    baseProperty(style.edgeOverhang, 77, 90);
    baseProperty(style.edgeJitter, 78, 90);
    baseProperty(style.silhouetteColor, 67, 62);
    baseProperty(style.silhouetteWidth, 79, 90);
    baseProperty(style.haloGap, 170, 90);
    baseProperty(style.isolines, 171, 90);
    baseProperty(style.hidePrecision, 290, 290);
    baseProperty(style.displaySettings, 93, 90);
    baseProperty(style.brightness, 44, 40);
    baseProperty(style.shadowType, 173, 90);

    if (extended) {
        visualProperty(io, style.drawOrder, 290);
        visualProperty(io, style.viewportTransparency, 290);
        visualProperty(io, style.lighting, 290);
        visualProperty(io, style.poster, 290);
        visualProperty(io, style.mono, 290);
        visualProperty(io, style.blur, 290);
        visualProperty(io, style.pencil, 290);
        visualProperty(io, style.bloom, 290);
        visualProperty(io, style.pastel, 290);
        visualProperty(io, style.blurAmount, 90);
        visualProperty(io, style.pencilAngle, 40);
        visualProperty(io, style.pencilScale, 40);
        visualProperty(io, style.pencilPattern, 90);
        visualProperty(io, style.pencilColor, 62);
        visualProperty(io, style.bloomThreshold, 90);
        visualProperty(io, style.bloomRadius, 90);
        visualProperty(io, style.tintColor, 62);
        visualProperty(io, style.faceAdjustment, 290);
        visualProperty(io, style.postContrast, 90);
        visualProperty(io, style.postBrightness, 90);
        visualProperty(io, style.postPower, 90);
        visualProperty(io, style.tint, 290);
        visualProperty(io, style.bloomIntensity, 90);
        visualProperty(io, style.displayColor, 62);
        visualProperty(io, style.transparency, 40);
        visualProperty(io, style.edgeWiggle, 90);
        visualProperty(io, style.strokeTexture, 1);
        visualProperty(io, style.depthOfField, 290);
        visualProperty(io, style.focusDistance, 40);
        visualProperty(io, style.focusWidth, 40);
    }
}

namespace {

template <class Io, class T>
void materialField(Io& io, T& value, Dxf group, T defaultValue) {
    io.onlyIf(value != defaultValue);
    if constexpr (std::is_same_v<T, double>) {
        io.bd(value, group);
    } else if constexpr (std::is_same_v<T, std::uint8_t>) {
        io.rc(value, group);
    } else {
        static_assert(std::is_same_v<T, std::int32_t>);
        io.bl(value, group);
    }
}

template <class Io>
void materialColor(Io& io, MaterialColor& color, Dxf method, Dxf factor, Dxf rgb) {
    constexpr std::uint8_t kOverride = 1;
    materialField(io, color.method, method, std::uint8_t{0});
    materialField(io, color.factor, factor, 1.0);
    if (color.method == kOverride) {
        io.bl(color.rgb, rgb);
    }
}

struct MapGroups {
    Dxf blend{kNoDxf}, source{kNoDxf}, file{kNoDxf}, projection{kNoDxf}, tiling{kNoDxf},
        autoTransform{kNoDxf}, matrix{kNoDxf};
    std::uint8_t defaultSource{1};
};

template <class Io>
void materialMap(Io& io, MaterialMap& map, MapGroups groups) {
    constexpr std::uint8_t kFile = 1;
    constexpr std::uint8_t kProcedural = 2;
    materialField(io, map.blend, groups.blend, 1.0);
    io.beginOrder();
    // DXF puts the source and optional filename before the mapper data.
    io.rank(2);
    materialField(io, map.projection, groups.projection, std::uint8_t{2});
    materialField(io, map.tiling, groups.tiling, std::uint8_t{1});
    materialField(io, map.autoTransform, groups.autoTransform, std::uint8_t{1});
    for (double& value : map.matrix) {
        io.bd(value, groups.matrix);
    }
    io.rank(0);
    materialField(io, map.source, groups.source, groups.defaultSource);
    io.rank(1);
    if (map.source == kFile) {
        io.onlyIf(!map.fileName.empty());
        io.text(map.fileName, groups.file);
    }
    io.endOrder();
    if (map.source == kProcedural) {
        io.bs(map.textureType, 277);
        if (!io.require(map.textureType == 0 || map.textureType == 1,
                        "unsupported MATERIAL procedural texture")) {
            return;
        }
        // Wood and marble have the same two color records with different group codes.
        if (map.textureType == 0) {
            materialColor(io, map.firstColor, 278, 460, 95);
            materialColor(io, map.secondColor, 279, 461, 96);
        } else {
            materialColor(io, map.firstColor, 280, 465, 97);
            materialColor(io, map.secondColor, 281, 466, 98);
        }
    }
}

}  // namespace

template <class Io>
void describe(Io& io, MaterialObject& material) {
    describe(io, material.common);
    io.subclass("AcDbMaterial");
    io.text(material.name, 1);
    io.onlyIf(!material.description.empty());
    io.text(material.description, 2);
    materialColor(io, material.ambient, 70, 40, 90);
    materialColor(io, material.diffuse, 71, 41, 91);
    materialMap(io, material.diffuseMap, {42, 72, 3, 73, 74, 75, 43});
    materialColor(io, material.specular, 76, 45, 92);
    io.onlyIf(material.gloss != 0.5);
    io.dxfOnly(44, material.gloss);
    materialMap(io, material.specularMap, {46, 77, 4, 78, 79, 170, 47});
    io.bd(material.gloss, kNoDxf);
    materialMap(io, material.reflectionMap, {48, 171, 6, 172, 173, 174, 49});
    materialField(io, material.opacity, 140, 1.0);
    materialMap(io, material.opacityMap, {141, 175, 7, 176, 177, 178, 142});
    materialMap(io, material.bumpMap, {143, 179, 8, 270, 271, 272, 144});
    materialField(io, material.refractionIndex, 145, 1.0);
    materialMap(io, material.refractionMap, {146, 273, 9, 274, 275, 276, 147, 0});
    materialField(io, material.translucence, 148, 0.0);
    materialField(io, material.selfIllumination, 149, 0.0);
    materialField(io, material.reflectivity, 468, 0.0);
    materialField(io, material.illuminationModel, 93, std::int32_t{0});
    materialField(io, material.channels, 94, std::int32_t{127});
    materialField(io, material.mode, 282, std::int32_t{0});
}

namespace {

constexpr std::string_view kVisualSubclass = "AcDbVisualStyle";
constexpr std::string_view kMaterialSubclass = "AcDbMaterial";

using GroupPointers = std::span<const core::RawGroup* const>;

void readVisualColor(CmColor& color, Dxf code, const core::RawGroup* begin,
                     const core::RawGroup* end, GroupsReader& groups) {
    const auto codes = visualColorGroups(code);
    core::RawGroups input;
    for (const auto& group : std::span(begin + 1, end)) {
        if (group.code == codes.index || group.code == codes.rgb || group.code == codes.name) {
            groups.filled(group);
            input.push_back(group);
        }
    }
    // Apply the usual CMC conversion to this property in isolation. Several
    // properties use 62/420/430, and only some of them have a 420 or 430.
    static const CmColor kDefaultColor;
    const DescribedFields fields{[&](GroupsOut& out) { out.color(color, codes); },
                                 [](GroupsReader&) {}, std::as_bytes(std::span(&color, 1)),
                                 std::as_bytes(std::span(&kDefaultColor, 1))};
    const bool explicitWhiteIndex = color.rgb == kTrueWhite && color.index == kWhiteIndex;
    if (color.rgb == kTrueWhite && color.index == 0) {
        color.index = kWhiteIndex;
    }
    if (const auto failure = fillFields(fields, input, groups.version(), groups.context())) {
        groups.fail(*failure);
    }
    // AutoCAD writes true white with index 0 in dwg-vuoto (e.g. 2A in 2018);
    // a DXF fallback of 7 alone does not call for an explicit DWG index.
    if (!explicitWhiteIndex && color.rgb == kTrueWhite && color.index == kWhiteIndex) {
        color.index = 0;
    }
}

void readVisualColors(VisualStyleObject& style, GroupPointers ops, bool extended,
                      GroupsReader& groups) {
    struct PropertyColor {
        std::size_t position;
        Dxf legacyGroup;
        CmColor* color;
    };

    // An operation (176) terminates each property, including its optional CMC
    // groups. These positions are shared by the 2010 and extended lists.
    const std::array colors{
        PropertyColor{6, 63, &style.faceColor.value},
        PropertyColor{9, 64, &style.intersectionColor.value},
        PropertyColor{10, 65, &style.obscuredColor.value},
        PropertyColor{15, 66, &style.edgeColor.value},
        PropertyColor{20, 67, &style.silhouetteColor.value},
        PropertyColor{41, kNoDxf, &style.pencilColor.value},
        PropertyColor{44, kNoDxf, &style.tintColor.value},
        PropertyColor{51, kNoDxf, &style.displayColor.value},
    };
    for (const auto& property : colors) {
        if (property.position < ops.size()) {
            readVisualColor(*property.color, extended ? Dxf{62} : property.legacyGroup,
                            ops[property.position - 1], ops[property.position], groups);
        }
    }
}

template <class Integer>
void readMaterialSelector(Integer& value, Dxf code, Integer fallback, GroupsReader& groups) {
    const auto* const group = groups.first(code, kMaterialSubclass);
    value =
        group == nullptr
            ? fallback
            : static_cast<Integer>(groups.integer(*group, 0, std::numeric_limits<Integer>::max()));
}

struct ProceduralColorGroups {
    Dxf method;
    Dxf factor;
};

void readProceduralColor(MaterialColor& color, ProceduralColorGroups codes,
                         const core::RawGroup* start, const core::RawGroup* end,
                         GroupsReader& groups) {
    const auto part = [&](Dxf code) -> const core::RawGroup* {
        const auto all = groups.all(code, kMaterialSubclass);
        const auto found = std::ranges::find_if(all, [=](const core::RawGroup* group) {
            return group > start && (end == nullptr || group < end);
        });
        return found == all.end() ? nullptr : *found;
    };
    const auto* const method = part(codes.method);
    color.method = method == nullptr ? 0
                                     : static_cast<std::uint8_t>(groups.integer(
                                           *method, 0, std::numeric_limits<std::uint8_t>::max()));
    const auto* const factor = part(codes.factor);
    const auto value = factor == nullptr ? 1.0 : groups.real(*factor);
    if (color.factor != value) {
        color.factor = value;
    }
}

}  // namespace

void fromGroups(VisualStyleObject& style, GroupsReader& groups) {
    const bool extended = groups.version() >= Version::AC1027;
    const auto* const revision = groups.first(177, kVisualSubclass);
    const int expectedRevision = extended ? kExtendedRevision : kLegacyRevision;
    if (revision == nullptr ||
        groups.integer(*revision, kLegacyRevision, kExtendedRevision) != expectedRevision) {
        groups.fail("visual style revision does not match the DWG version");
        return;
    }
    const auto ops = groups.all(176, kVisualSubclass);
    if (ops.size() != (extended ? kExtendedProperties : kBaseProperties)) {
        groups.fail("visual style properties need one operation each");
        return;
    }
    readVisualColors(style, ops, extended, groups);
}

void fromGroups(MaterialObject& material, GroupsReader& groups) {
    constexpr double kDefaultGloss = 0.5;
    const auto* const gloss = groups.first(44, kMaterialSubclass);
    const double value = gloss == nullptr ? kDefaultGloss : groups.real(*gloss);
    if (material.gloss != value) {
        material.gloss = value;
    }
    readMaterialSelector(material.ambient.method, 70, std::uint8_t{0}, groups);
    readMaterialSelector(material.diffuse.method, 71, std::uint8_t{0}, groups);
    readMaterialSelector(material.specular.method, 76, std::uint8_t{0}, groups);
    readMaterialSelector(material.diffuseMap.source, 72, std::uint8_t{1}, groups);
    readMaterialSelector(material.specularMap.source, 77, std::uint8_t{1}, groups);
    readMaterialSelector(material.reflectionMap.source, 171, std::uint8_t{1}, groups);
    readMaterialSelector(material.opacityMap.source, 175, std::uint8_t{1}, groups);
    readMaterialSelector(material.bumpMap.source, 179, std::uint8_t{1}, groups);
    readMaterialSelector(material.refractionMap.source, 273, std::uint8_t{0}, groups);

    constexpr std::uint8_t kProcedural = 2;
    const auto textureTypes = groups.all(277, kMaterialSubclass);
    const std::array maps{&material.diffuseMap, &material.specularMap, &material.reflectionMap,
                          &material.opacityMap, &material.bumpMap,     &material.refractionMap};
    const auto count = std::ranges::count(maps, kProcedural, &MaterialMap::source);
    if (static_cast<std::size_t>(count) != textureTypes.size()) {
        groups.fail("each procedural material map needs a texture type");
        return;
    }
    std::size_t index = 0;
    for (auto* map : maps) {
        if (map->source != kProcedural) {
            continue;
        }
        const auto* const texture = textureTypes[index++];
        const auto* const next = index == textureTypes.size() ? nullptr : textureTypes[index];
        map->textureType = static_cast<std::int16_t>(groups.integer(*texture, 0, 1));
        if (map->textureType == 0) {
            readProceduralColor(map->firstColor, {278, 460}, texture, next, groups);
            readProceduralColor(map->secondColor, {279, 461}, texture, next, groups);
        } else {
            readProceduralColor(map->firstColor, {280, 465}, texture, next, groups);
            readProceduralColor(map->secondColor, {281, 466}, texture, next, groups);
        }
    }
}

template void describe(BitIn&, MaterialObject&);
template void describe(BitOut&, MaterialObject&);
template void describe(GroupsOut&, MaterialObject&);

template void describe(BitIn&, VisualStyleObject&);
template void describe(BitOut&, VisualStyleObject&);
template void describe(GroupsOut&, VisualStyleObject&);

}  // namespace tg::io::dwg
