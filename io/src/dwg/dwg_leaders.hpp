// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a, DwgObjectReader.cs (LEADER, MLINE, MULTILEADER).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c), dwg.spec and dwg2.spec.
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

// The defaults are those of a new object (docs/adr/0062, points 8 and 9): what
// AutoCAD writes in the LEADER 93, the MLINE 92 and the MULTILEADER 95 of
// dwg-non-gestiti, where the value does not depend on the drawing. A null
// reference has a code there too.

#include "dwg_common.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace tg::io::dwg {

struct MTextEntity;
[[nodiscard]] MTextExtents textExtents(const MTextEntity& entity);

/// The kinds of the references below (the code of a DWG handle).
inline constexpr std::uint8_t kLeaderSoftPointer = 4;
inline constexpr std::uint8_t kLeaderHardPointer = 5;

/// ByLayer and ByBlock, as the colours of a MULTILEADER have them.
[[nodiscard]] inline CmColor leaderColor(std::uint32_t rgb) {
    CmColor color;
    color.rgb = rgb;
    return color;
}

inline constexpr std::uint32_t kLeaderByLayer = 0xc0000000;
inline constexpr std::uint32_t kLeaderByBlock = 0xc1000000;

struct LeaderEntity {
    CommonEntity common;
    bool unknown{};
    std::int16_t annotationType{3};
    std::int16_t pathType{};
    std::int32_t vertexCount{};
    std::vector<Point3> vertices;
    Point3 origin{};  ///< DWG only: the first vertex
    Point3 normal{0.0, 0.0, 1.0};
    Point3 horizontal{1.0, 0.0, 0.0};
    Point3 blockOffset{};
    Point3 annotationOffset{};
    bool hookDirection{};
    bool arrow{};
    std::int16_t arrowType{};
    bool unknown1{};
    bool unknown2{};
    Handle annotation{kLeaderHardPointer, 0};
    Handle dimstyle{kLeaderHardPointer, 0};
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
    Handle style{kLeaderHardPointer, 0};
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
    Point3 normal{0.0, 0.0, 1.0};
    Handle style{kLeaderHardPointer, 0};
    Point3 location{};
    Point3 direction{1.0, 0.0, 0.0};
    double rotation{};
    double width{};
    double height{};
    double spacing{1.0};
    std::int16_t spacingStyle{1};
    CmColor color = leaderColor(kLeaderByLayer);
    std::int16_t alignment{1};
    std::int16_t flow{5};
    CmColor backgroundColor = leaderColor(kLeaderByLayer);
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
    Handle record{kLeaderSoftPointer, 0};
    Point3 normal{0.0, 0.0, 1.0};
    Point3 location{};
    Point3 scale{1.0, 1.0, 1.0};
    double rotation{};
    CmColor color = leaderColor(kLeaderByBlock);
    std::array<double, 16> transform{};
};

struct MultiLeaderContext {
    std::int32_t branchCount{};
    std::vector<MultiLeaderBranch> branches;
    double scale{1.0};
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
    Point3 baseX{1.0, 0.0, 0.0};
    Point3 baseY{0.0, 1.0, 0.0};
    bool reverseNormal{};
    std::int16_t topAttachment{9};
    std::int16_t bottomAttachment{9};
};

struct MultiLeaderAttribute {
    Handle definition{kLeaderSoftPointer, 0};
    std::string label;
    std::int16_t index{};
    double width{};
};

struct MultiLeaderEntity {
    CommonEntity common;
    std::int16_t version{2};
    MultiLeaderContext context;
    Handle style{kLeaderHardPointer, 0};
    std::int32_t overrides{};
    std::int16_t pathType{1};
    CmColor lineColor = leaderColor(kLeaderByBlock);
    Handle linetype{kLeaderHardPointer, 0};
    std::int32_t lineweight{-2};
    bool landing{};
    bool dogleg{};
    double doglegLength{};
    Handle arrow{kLeaderHardPointer, 0};
    double arrowSize{};
    std::int16_t contentType{};
    Handle textStyle{kLeaderHardPointer, 0};
    std::int16_t textLeft{};
    std::int16_t textRight{};
    std::int16_t textAngleType{};
    std::int16_t textAlignment{};
    CmColor textColor = leaderColor(kLeaderByBlock);
    bool textFrame{};
    Handle block{kLeaderHardPointer, 0};
    CmColor blockColor = leaderColor(kLeaderByBlock);
    Point3 blockScale{1.0, 1.0, 1.0};
    double blockRotation{};
    std::int16_t blockConnection{};
    bool annotative{};
    std::int32_t attributeCount{};
    std::vector<MultiLeaderAttribute> attributes;
    bool negativeTextDirection{};
    std::int16_t ipeAlignment{};
    std::int16_t attachmentPoint{1};
    double scale{1.0};
    std::int16_t attachmentDirection{};
    std::int16_t bottomAttachment{9};
    std::int16_t topAttachment{9};
    /// Since AC1027: the twins of one drawing have true in 2013 and 2018, and
    /// no field in 2010.
    bool extendedToText{true};
};

template <class Io>
void describe(Io& io, LeaderEntity& leader);
template <class Io>
void describe(Io& io, MlineEntity& mline);
template <class Io>
void describe(Io& io, MultiLeaderEntity& leader);

/// The groups that the DXF has from elsewhere have no field: 40 and 41 are the
/// size of the MTEXT of the 340, and 75 says what the path and the vertices say.
/// Another value is a failure; the size is not checked where the drawing does not
/// know it (GroupsInContext::mtextExtents). The 340 must be in the drawing, even
/// if only as bits (GroupsInContext::rawTypeOf), and of the type that 73 says.
void fromGroups(LeaderEntity& leader, GroupsReader& groups);
/// The style is the MLINESTYLE of the 340, or without it the one that has the
/// name of the 2; with both, they must agree.
void fromGroups(MlineEntity& mline, GroupsReader& groups);
/// The same codes come back in every part (CONTEXT_DATA{, LEADER{,
/// LEADER_LINE{): each part must have its groups in the order of AutoCAD, or a
/// code must be missing from all of them.
void fromGroups(MultiLeaderEntity& leader, GroupsReader& groups);

}  // namespace tg::io::dwg
