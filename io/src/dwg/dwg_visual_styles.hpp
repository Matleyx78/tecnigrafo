// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Field references: ACadSharp 4ef6c6a, DwgObjectReader.Objects.cs (readVisualStyle)
// and DwgObjectReader.cs (readMaterial) in src/ACadSharp/IO/DWG/DwgStreamReaders.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Field references: LibreDWG 0.15 (a8f182c), src/dwg2.spec (VISUALSTYLE, MATERIAL).
// Copyright (C) 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

#include "dwg_common.hpp"
#include "dwg_describe.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace tg::io::dwg {

class GroupsReader;

/// Each visual property carries its own operation code (DXF 176).
template <class T>
struct VisualProperty {
    T value{};
    std::int16_t operation{1};
};

struct VisualStyleObject {
    CommonObject common;
    std::string description;
    std::int32_t type{};
    // The DWG word is 2 in dwg-vuoto in all three versions (even with DXF 177 = 3).
    std::int16_t format{2};
    bool internal{};

    VisualProperty<std::int32_t> lightingModel, lightingQuality, faceColorMode;
    VisualProperty<std::int16_t> faceModifiers;
    VisualProperty<double> faceOpacity, faceSpecular;
    VisualProperty<CmColor> faceColor;
    VisualProperty<std::int32_t> edgeModel, edgeStyle;
    VisualProperty<CmColor> intersectionColor, obscuredColor;
    VisualProperty<std::int32_t> obscuredLineType, intersectionLineType;
    VisualProperty<double> creaseAngle;
    VisualProperty<std::int32_t> edgeModifiers;
    VisualProperty<CmColor> edgeColor;
    VisualProperty<double> edgeOpacity;
    VisualProperty<std::int32_t> edgeWidth, edgeOverhang, edgeJitter;
    VisualProperty<CmColor> silhouetteColor;
    VisualProperty<std::int32_t> silhouetteWidth, haloGap, isolines;
    VisualProperty<bool> hidePrecision;
    VisualProperty<std::int32_t> displaySettings;
    VisualProperty<double> brightness;
    VisualProperty<std::int32_t> shadowType;

    // Additional properties from AC1027.
    VisualProperty<bool> drawOrder, viewportTransparency, lighting, poster, mono, blur, pencil,
        bloom, pastel;
    VisualProperty<std::int32_t> blurAmount;
    VisualProperty<double> pencilAngle, pencilScale;
    VisualProperty<std::int32_t> pencilPattern;
    VisualProperty<CmColor> pencilColor;
    VisualProperty<std::int32_t> bloomThreshold, bloomRadius;
    VisualProperty<CmColor> tintColor;
    VisualProperty<bool> faceAdjustment;
    VisualProperty<std::int32_t> postContrast, postBrightness, postPower;
    VisualProperty<bool> tint;
    VisualProperty<std::int32_t> bloomIntensity;
    VisualProperty<CmColor> displayColor;
    VisualProperty<double> transparency;
    VisualProperty<std::int32_t> edgeWiggle;
    VisualProperty<std::string> strokeTexture;
    VisualProperty<bool> depthOfField;
    VisualProperty<double> focusDistance, focusWidth;
};

struct MaterialColor {
    std::uint8_t method{};
    double factor{1.0};
    std::int32_t rgb{};
};

struct MaterialMap {
    double blend{1.0};
    std::uint8_t projection{2};
    std::uint8_t tiling{1};
    std::uint8_t autoTransform{1};
    // A row-major 4x4 transformation matrix.
    std::array<double, 16> matrix{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    std::uint8_t source{1};
    std::string fileName{};
    std::int16_t textureType{};
    MaterialColor firstColor{}, secondColor{};
};

struct MaterialObject {
    CommonObject common;
    std::string name, description;
    MaterialColor ambient, diffuse, specular;
    MaterialMap diffuseMap, specularMap, reflectionMap, opacityMap, bumpMap;
    MaterialMap refractionMap{.source = 0};
    double gloss{0.5};
    double opacity{1.0};
    double refractionIndex{1.0};
    double translucence{};
    double selfIllumination{};
    double reflectivity{};
    std::int32_t illuminationModel{};
    std::int32_t channels{127};
    std::int32_t mode{};
};

template <class Io>
void describe(Io& io, VisualStyleObject& style);

template <class Io>
void describe(Io& io, MaterialObject& material);

void fromGroups(VisualStyleObject& style, GroupsReader& groups);
void fromGroups(MaterialObject& material, GroupsReader& groups);

}  // namespace tg::io::dwg
