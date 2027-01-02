// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a, DwgObjectReader.cs (readMultiLeaderStyle, readMLineStyle).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c), dwg.spec and dwg2.spec.
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

#include "dwg_common.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace tg::io::dwg {

class GroupsReader;

struct MleaderStyleObject {
    // All three colour records of Standard in dwg-vuoto use this ByBlock word.
    static constexpr std::uint32_t kDefaultColor = 0xc1000000;

    CommonObject common;
    std::int16_t version{};
    std::int16_t contentType{};
    std::int16_t multileaderOrder{};
    std::int16_t leaderOrder{};
    std::int32_t maxPoints{};
    double firstSegmentAngle{};
    double secondSegmentAngle{};
    std::int16_t leaderType{};
    CmColor lineColor{0, kDefaultColor, 0, {}, {}};
    Handle linetype;
    std::int32_t lineweight{};
    bool landing{};
    double landingGap{};
    bool dogleg{};
    double doglegLength{};
    std::string description;
    Handle arrowhead{5, 0};  ///< Null hard pointer in MLEADERSTYLE 67 of dwg-acis-2018.
    double arrowheadSize{};
    std::string defaultText;
    Handle textStyle;
    std::int16_t leftAttachment{};
    std::int16_t rightAttachment{};
    std::int16_t textAngleType{};
    std::int16_t textAlignment{};
    CmColor textColor{0, kDefaultColor, 0, {}, {}};
    double textHeight{};
    bool textFrame{};
    bool alwaysAlignLeft{};
    double alignmentSpace{};
    Handle block{5, 0};  ///< Null hard pointer in the same style.
    CmColor blockColor{0, kDefaultColor, 0, {}, {}};
    double blockScaleX{};
    double blockScaleY{};
    double blockScaleZ{};
    bool useBlockScale{};
    double blockRotation{};
    bool useBlockRotation{};
    std::int16_t blockConnection{};
    double scale{};
    bool changed{};
    bool annotative{};
    double breakSize{};
    std::int16_t attachmentDirection{};
    std::int16_t topAttachment{};
    std::int16_t bottomAttachment{};
    bool extendedText{};
};

struct MlineStyleElement {
    double offset{};
    CmColor color;
    std::int16_t linetypeIndex{};
    Handle linetype;
};

struct MlineStyleObject {
    CommonObject common;
    std::string name;
    std::string description;
    std::int16_t flags{};
    CmColor fillColor;
    double startAngle{};
    double endAngle{};
    std::uint8_t elementCount{};
    std::vector<MlineStyleElement> elements;
};

/// Resolves the linetypes read by update() against the target LTYPE_CONTROL,
/// including empty slots. DWG 2018 writes handles and needs no index list.
/// On failure no index is changed.
[[nodiscard]] std::optional<std::string> setMlineLinetypeIndices(MlineStyleObject& style,
                                                                 Version version,
                                                                 std::span<const Handle> linetypes);

/// The name used by the header's current multiline style reference.
[[nodiscard]] inline const std::string& nameOfRecord(const MlineStyleObject& style) {
    return style.name;
}

struct ModelDocViewStyle {
    std::int16_t version{};
    std::string description;
    bool modifiedForRecompute{};
    std::string displayName;
    std::int32_t flags{};
};

struct ViewStyleIdentifier {
    Handle textStyle;
    CmColor color;
    double height{};
};

struct ViewStyleLabel {
    Handle textStyle;
    CmColor color;
    double height{};
    std::int32_t attachment{};
    double offset{};
    std::int32_t alignment{};
    std::string pattern;
};

struct ViewStyleLine {
    Handle linetype;
    std::int32_t lineweight{};
    CmColor color;
};

struct DetailViewStyleObject {
    CommonObject common;
    ModelDocViewStyle modelDoc;
    std::int16_t version{};
    std::int32_t flags{};
    ViewStyleIdentifier identifier;
    std::string excludedCharacters;
    double identifierOffset{};
    std::uint8_t identifierPlacement{};
    Handle arrowSymbol{5, 0};  ///< Null hard pointer in ACDBDETAILVIEWSTYLE 6B of dwg-acis-2018.
    CmColor arrowColor;
    double arrowSize{};
    ViewStyleLine boundary;
    ViewStyleLabel label;
    ViewStyleLine connection;
    ViewStyleLine border;
    std::uint8_t modelEdge{};
};

struct SectionViewStyleObject {
    CommonObject common;
    ModelDocViewStyle modelDoc;
    std::int16_t version{};
    std::int32_t flags{};
    ViewStyleIdentifier identifier;
    // Null hard pointers in ACDBSECTIONVIEWSTYLE 69 of dwg-acis-2018.
    Handle startArrow{5, 0};
    Handle endArrow{5, 0};
    CmColor arrowColor;
    double arrowSize{};
    std::string excludedCharacters;
    double arrowExtension{};
    ViewStyleLine plane;
    ViewStyleLine bend;
    double bendLength{};
    double endLength{};
    ViewStyleLabel label;
    CmColor hatchColor;
    CmColor hatchBackground;
    std::string hatchPattern;
    double hatchScale{};
    std::int32_t hatchTransparency{};
    bool hatchFlag1{};
    bool hatchFlag2{};
    std::int32_t identifierPosition{};
    double identifierOffset{};
    std::int32_t arrowPosition{};
    double endOvershoot{};
    std::int32_t hatchAngleCount{};
    std::vector<double> hatchAngles;
};

template <class Io>
void describe(Io& io, MleaderStyleObject& style);

template <class Io>
void describe(Io& io, MlineStyleObject& style);

template <class Io>
void describe(Io& io, DetailViewStyleObject& style);

template <class Io>
void describe(Io& io, SectionViewStyleObject& style);

void fromGroups(MleaderStyleObject& style, GroupsReader& groups);
void fromGroups(MlineStyleObject& style, GroupsReader& groups);

void fromGroups(DetailViewStyleObject& style, GroupsReader& groups);

void fromGroups(SectionViewStyleObject& style, GroupsReader& groups);

}  // namespace tg::io::dwg
