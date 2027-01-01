// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a, DwgObjectReader.cs (LEADER, MLINE, MULTILEADER).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c), dwg.spec and dwg2.spec.
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

#include "dwg_common.hpp"
#include "dwg_io.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace tg::io::dwg {

struct MTextEntity;
[[nodiscard]] MTextExtents textExtents(const MTextEntity& entity);

struct LeaderEntity {
    CommonEntity common;
    bool unknown{};
    std::int16_t annotationType{3};
    std::int16_t pathType{};
    std::int32_t vertexCount{};
    std::vector<Point3> vertices;
    Point3 origin{};
    Point3 normal{0.0, 0.0, 1.0};
    Point3 horizontal{1.0, 0.0, 0.0};
    Point3 blockOffset{};
    Point3 annotationOffset{};
    bool hookDirection{};
    bool arrow{};
    std::int16_t arrowType{};
    bool unknown1{};
    bool unknown2{};
    Handle annotation;
    Handle dimstyle;
};

struct MlineElement {
    std::int16_t parameterCount{};
    std::vector<double> parameters;
    std::int16_t fillCount{};
    std::vector<double> fillParameters;
};

struct MlineVertex {
    Point3 position{};
    Point3 direction{};
    Point3 miter{};
    std::vector<MlineElement> elements;
};

struct MlineEntity {
    CommonEntity common;
    double scale{1.0};
    std::uint8_t justification{};
    Point3 base{};
    Point3 normal{0.0, 0.0, 1.0};
    std::int16_t flags{};
    std::uint8_t elementCount{};
    std::int16_t vertexCount{};
    std::vector<MlineVertex> vertices;
    Handle style;
};

struct LeaderBreak {
    Point3 start{};
    Point3 end{};
};

struct LeaderLineBreaks {
    std::int32_t segment{};
    std::int32_t count{};
    std::vector<LeaderBreak> pairs;
};

struct MultiLeaderLine {
    std::int32_t vertexCount{};
    std::vector<Point3> vertices;
    std::int32_t breakCount{};
    std::vector<LeaderLineBreaks> breaks;
    std::int32_t index{};
    std::int16_t pathType{};
    CmColor color;
    Handle linetype;
    std::int32_t weight{};
    double arrowSize{};
    Handle arrow;
    std::int32_t overrides{};
};

struct MultiLeaderBranch {
    bool hasLastPoint{};
    bool hasDogleg{};
    Point3 lastPoint{};
    Point3 dogleg{};
    std::int32_t breakCount{};
    std::vector<LeaderBreak> breaks;
    std::int32_t index{};
    double doglegLength{};
    std::int32_t lineCount{};
    std::vector<MultiLeaderLine> lines;
    std::int16_t attachmentDirection{};
};

struct MultiLeaderText {
    std::string label;
    Point3 normal{};
    Handle style;
    Point3 location{};
    Point3 direction{};
    double rotation{};
    double width{};
    double height{};
    double spacing{};
    std::int16_t spacingStyle{};
    CmColor color;
    std::int16_t alignment{};
    std::int16_t flow{};
    CmColor backgroundColor;
    double backgroundScale{};
    std::int32_t backgroundTransparency{};
    bool backgroundFill{};
    bool backgroundMask{};
    std::int16_t columnType{};
    bool automaticHeight{};
    double columnWidth{};
    double columnGutter{};
    bool reversedColumns{};
    std::int32_t columnSizeCount{};
    std::vector<double> columnSizes;
    bool wordBreak{};
    bool unknown{};
};

struct MultiLeaderBlock {
    Handle record;
    Point3 normal{};
    Point3 location{};
    Point3 scale{};
    double rotation{};
    CmColor color;
    std::array<double, 16> transform{};
};

struct MultiLeaderContext {
    std::int32_t branchCount{};
    std::vector<MultiLeaderBranch> branches;
    double scale{};
    Point3 contentBase{};
    double textHeight{};
    double arrowSize{};
    double landingGap{};
    std::int16_t leftAttachment{};
    std::int16_t rightAttachment{};
    std::int16_t textAlignment{};
    std::int16_t blockConnection{};
    bool hasText{};
    MultiLeaderText text;
    bool hasBlock{};
    MultiLeaderBlock block;
    Point3 base{};
    Point3 baseX{};
    Point3 baseY{};
    bool reverseNormal{};
    std::int16_t topAttachment{};
    std::int16_t bottomAttachment{};
};

struct MultiLeaderAttribute {
    Handle definition;
    std::string label;
    std::int16_t index{};
    double width{};
};

struct MultiLeaderEntity {
    CommonEntity common;
    std::int16_t version{};
    MultiLeaderContext context;
    Handle style;
    std::int32_t overrides{};
    std::int16_t pathType{};
    CmColor lineColor;
    Handle linetype;
    std::int32_t lineweight{};
    bool landing{};
    bool dogleg{};
    double doglegLength{};
    Handle arrow;
    double arrowSize{};
    std::int16_t contentType{};
    Handle textStyle;
    std::int16_t textLeft{};
    std::int16_t textRight{};
    std::int16_t textAngleType{};
    std::int16_t textAlignment{};
    CmColor textColor;
    bool textFrame{};
    Handle block;
    CmColor blockColor;
    Point3 blockScale{};
    double blockRotation{};
    std::int16_t blockConnection{};
    bool annotative{};
    std::int32_t attributeCount{};
    std::vector<MultiLeaderAttribute> attributes;
    bool negativeTextDirection{};
    std::int16_t ipeAlignment{};
    std::int16_t attachmentPoint{};
    double scale{};
    std::int16_t attachmentDirection{};
    std::int16_t bottomAttachment{};
    std::int16_t topAttachment{};
    bool extendedToText{};
};

template <class Io>
void describe(Io& io, LeaderEntity& leader);
template <class Io>
void describe(Io& io, MlineEntity& mline);
template <class Io>
void describe(Io& io, MultiLeaderEntity& leader);

}  // namespace tg::io::dwg
