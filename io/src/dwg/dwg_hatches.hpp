// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Field references: ACadSharp 4ef6c6a, DwgObjectReader.cs (readHatch, readCadImage)
// and DwgObjectReader.Objects.cs (readWipeoutVariables).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Field references: LibreDWG 0.15 (a8f182c), src/dwg.spec (HATCH) and
// src/dwg2.spec (WIPEOUT, WIPEOUTVARIABLES).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

#include "dwg_common.hpp"
#include "dwg_describe.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace tg::io::dwg {

class GroupsReader;

struct HatchGradientStop {
    double position{};
    CmColor color;
};

struct HatchGradient {
    std::int32_t enabled{}, reserved{}, singleColor{}, stopCount{};
    double angle{}, shift{}, tint{};
    std::vector<HatchGradientStop> stops;
    std::string name;
};

struct HatchSplineControl {
    Point2 point{};
    double weight{};
};

struct HatchSplineEdge {
    std::int32_t degree{}, knotCount{}, controlCount{}, fitCount{};
    bool rational{}, periodic{};
    std::vector<double> knots;
    std::vector<HatchSplineControl> controls;
    std::vector<Point2> fits;
    Point2 startTangent{}, endTangent{};
};

struct HatchEdge {
    enum class Kind : std::uint8_t { Line = 1, Arc = 2, Ellipse = 3, Spline = 4 };

    std::uint8_t kind{};
    Point2 first{}, second{};
    double radiusOrRatio{}, startAngle{}, endAngle{};
    bool counterClockwise{};
    HatchSplineEdge spline;
};

struct HatchVertex {
    Point2 point{};
    double bulge{};
};

struct HatchLoop {
    std::int32_t flags{}, elementCount{}, sourceCount{};
    bool hasBulges{}, closed{};
    std::vector<HatchVertex> vertices;
    std::vector<HatchEdge> edges;
    std::vector<Handle> sources;
};

struct HatchPatternLine {
    double angle{};
    Point2 base{}, offset{};
    std::int16_t dashCount{};
    std::vector<double> dashes;
};

struct HatchObject {
    CommonEntity common;
    // Pattern HATCH A8 in dwg-retini (2010, 2013 and 2018) stores a disabled
    // gradient with all numeric fields zero, no stops and an empty name.
    HatchGradient gradient;
    double elevation{};
    Point3 normal{0.0, 0.0, 1.0};
    std::string pattern;
    bool solid{}, associative{};
    std::int32_t loopCount{};
    std::vector<HatchLoop> loops;
    std::int16_t islandStyle{}, patternType{}, lineCount{};
    double angle{}, scale{1.0}, pixelSize{};
    bool doublePattern{};
    std::vector<HatchPatternLine> lines;
    std::int32_t seedCount{};
    std::vector<Point2> seeds;
};

struct WipeoutObject {
    CommonEntity common;
    std::int32_t classVersion{};
    Point3 origin{}, uVector{}, vVector{};
    // Image defaults of WIPEOUT 99 in dwg-non-gestiti, in all three versions.
    Point2 imageSize{1, 1};
    Handle definition{5, 0}, reactor{3, 0};
    std::int16_t displayFlags{7}, boundaryType{1};
    bool clipping{true}, invertClip{};
    std::uint8_t brightness{50}, contrast{50}, fade{};
    std::int32_t polygonCount{};
    std::vector<Point2> boundary;
};

struct WipeoutVariablesObject {
    CommonObject common;
    std::int16_t displayFrame{};
};

void fromGroups(HatchObject& hatch, GroupsReader& groups);
void fromGroups(WipeoutObject& wipeout, GroupsReader& groups);
void fromGroups(WipeoutVariablesObject& variables, GroupsReader& groups);

template <class Io>
void describe(Io& io, HatchObject& hatch);

template <class Io>
void describe(Io& io, WipeoutObject& wipeout);

template <class Io>
void describe(Io& io, WipeoutVariablesObject& variables);

}  // namespace tg::io::dwg
