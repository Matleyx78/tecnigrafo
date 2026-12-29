// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs
// (readCommonDimensionData, readCommonDimensionAlignedData, readDimAligned, readDimAngular3pt,
// readDimArc, readDimDiameter, readDimLine2pt, readDimLinear, readDimOrdinate, readDimRadius).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/dwg_spec_shared.h (COMMON_ENTITY_DIMENSION),
// src/dwg.spec (DIMENSION_*, LARGE_RADIAL_DIMENSION), src/dwg2.spec (ARC_DIMENSION).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

// The dimensions (docs/tappe/0.8.3/PT18-quote.md): seven types of the DWG that
// are all DIMENSION in the DXF, ARC_DIMENSION and LARGE_RADIAL_DIMENSION. The
// order and the values of the groups are those of the AutoCAD twins of
// Matleyx78/dxf-test-file at 7cd064d (dwg-quote). Only AC1024 and later.

#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_io.hpp"
#include "dwg_tables.hpp"

#include <cstdint>
#include <string>

namespace tg::io::dwg {

/// The type of a dimension in the low bits of group 70.
enum class DimensionType : std::uint8_t {
    Linear = 0,
    Aligned = 1,
    Angular2Line = 2,
    Diameter = 3,
    Radius = 4,
    Angular3Point = 5,  ///< and ARC_DIMENSION
    Ordinate = 6,
    LargeRadial = 9,
};

/// The data of every dimension.
struct DimensionData {
    /// The bits of `flags`: the text is where the style puts it (the opposite
    /// of the bit 128 of group 70), and the block is of this dimension only
    /// (the bit 32).
    static constexpr std::uint8_t kDefaultTextPlace = 1;
    static constexpr std::uint8_t kOwnBlock = 2;

    CommonEntity common;
    std::uint8_t classVersion{0};     ///< 280
    Point3 extrusion{0.0, 0.0, 1.0};  ///< 210
    Point2 textPoint{};               ///< 11, with the elevation as its Z
    double elevation{0.0};            ///< the Z of 11, 12 and 16
    std::uint8_t flags{kDefaultTextPlace | kOwnBlock};
    std::string text;                      ///< 1
    double textRotation{0.0};              ///< 53, in radians
    double horizontalDirection{0.0};       ///< 51, in radians
    Point3 insertionScale{1.0, 1.0, 1.0};  ///< 43 is that of Z; X and Y are DWG only
    double insertionRotation{0.0};         ///< 54, in radians
    std::int16_t attachment{5};            ///< 71
    std::int16_t lineSpacingStyle{1};      ///< 72
    double lineSpacingFactor{1.0};         ///< 41
    double measurement{0.0};               ///< 42
    bool unknown{false};                   ///< 73
    bool flipFirstArrow{false};            ///< 74
    bool flipSecondArrow{false};           ///< 75
    Point2 clonePoint{};                   ///< 12
    /// 10: each type has it at its own place in the bits.
    Point3 definitionPoint{};
    Handle style;  ///< 3 is its name
    Handle block;  ///< 2 is its name, *D and a number

    /// Group 70 without what only an ordinate dimension adds.
    [[nodiscard]] int flags70(DimensionType type) const;

    friend bool operator==(const DimensionData&, const DimensionData&) = default;
};

namespace dimension_rank {
// The DXF order. The twins have no 12, 41, 43, 51, 52, 54, 72 and 210: their
// place follows the DXF reference or, for 12, 43 and 54, which it does not
// place among the common ones, LibreDWG.
inline constexpr int kVersion = 0;
inline constexpr int kBlock = 1;
inline constexpr int kDefinitionPoint = 2;
inline constexpr int kTextPoint = 3;
inline constexpr int kFlags = 4;
inline constexpr int kText = 5;
inline constexpr int kValues = 6;  ///< 71 to 75, 12, 43 and 54, as in the bits
inline constexpr int kTextRotation = 7;
inline constexpr int kDirection = 8;
inline constexpr int kExtrusion = 9;
inline constexpr int kStyle = 10;
inline constexpr int kType = 11;  ///< from here on, the groups of the type
}  // namespace dimension_rank

/// The common part of a dimension; it leaves the order of the groups open for
/// those of the type, up to describeDimensionEnd(). `flags70` is its group 70.
template <class Io>
void describeDimensionStart(Io& io, DimensionData& dimension, int flags70) {
    namespace rank = dimension_rank;
    describe(io, dimension.common);
    io.subclass("AcDbDimension");
    io.beginOrder();
    io.rank(rank::kDefinitionPoint);
    io.dxfOnly(10, dimension.definitionPoint[0]);
    io.dxfOnly(20, dimension.definitionPoint[1]);
    io.dxfOnly(30, dimension.definitionPoint[2]);
    io.rank(rank::kVersion);
    io.rc(dimension.classVersion, 280);
    io.rank(rank::kExtrusion);
    io.onlyIf(dimension.extrusion != Point3{0.0, 0.0, 1.0});
    io.bd3(dimension.extrusion, 210);
    io.rank(rank::kTextPoint);
    io.rd2(dimension.textPoint, 11);
    io.bd(dimension.elevation, 31);
    io.rank(rank::kFlags);
    io.rc(dimension.flags, kNoDxf);
    io.dxfOnly(70, flags70);
    io.rank(rank::kText);
    io.onlyIf(!dimension.text.empty());
    io.text(dimension.text, 1);
    io.rank(rank::kTextRotation);
    io.bd(dimension.textRotation, kNoDxf);
    io.onlyIf(dimension.textRotation != 0.0);
    io.dxfOnly(53, [&dimension] { return toDegrees(dimension.textRotation); });
    io.rank(rank::kDirection);
    io.bd(dimension.horizontalDirection, kNoDxf);
    io.onlyIf(dimension.horizontalDirection != 0.0);
    io.dxfOnly(51, [&dimension] { return toDegrees(dimension.horizontalDirection); });
    io.bd3(dimension.insertionScale, kNoDxf);
    io.bd(dimension.insertionRotation, kNoDxf);
    io.rank(rank::kValues);
    io.bs(dimension.attachment, 71);
    io.onlyIf(dimension.lineSpacingStyle != 1);
    io.bs(dimension.lineSpacingStyle, 72);
    io.onlyIf(dimension.lineSpacingFactor != 1.0);
    io.bd(dimension.lineSpacingFactor, 41);
    io.bd(dimension.measurement, 42);
    io.b(dimension.unknown, 73);
    io.b(dimension.flipFirstArrow, 74);
    io.b(dimension.flipSecondArrow, 75);
    const bool hasClonePoint = dimension.clonePoint != Point2{};
    io.onlyIf(hasClonePoint);
    io.rd2(dimension.clonePoint, 12);
    io.onlyIf(hasClonePoint);
    io.dxfOnly(32, dimension.elevation);
    io.onlyIf(dimension.insertionScale[2] != 1.0);
    io.dxfOnly(43, dimension.insertionScale[2]);
    io.onlyIf(dimension.insertionRotation != 0.0);
    io.dxfOnly(54, [&dimension] { return toDegrees(dimension.insertionRotation); });
    io.rank(rank::kType);
}

/// The handles of a dimension, the last of its bits.
template <class Io>
void describeDimensionEnd(Io& io, DimensionData& dimension) {
    io.rank(dimension_rank::kStyle);
    io.onlyIf(dimension.style.value != 0);
    io.name(dimension.style, 3);
    io.rank(dimension_rank::kBlock);
    io.onlyIf(dimension.block.value != 0);
    io.name(dimension.block, 2);
    io.endOrder();
}

// ---------------------------------------------------------------------------
// DIMENSION
// ---------------------------------------------------------------------------

struct AlignedDimension : DimensionData {
    Point3 firstPoint{};   ///< 13
    Point3 secondPoint{};  ///< 14
    double oblique{0.0};   ///< 52, in radians

    friend bool operator==(const AlignedDimension&, const AlignedDimension&) = default;
};

/// The bits that a linear dimension shares with an aligned one.
template <class Io>
void describeAlignedData(Io& io, AlignedDimension& dimension) {
    io.subclass("AcDbAlignedDimension");
    io.bd3(dimension.firstPoint, 13);
    io.bd3(dimension.secondPoint, 14);
    io.bd3(dimension.definitionPoint, kNoDxf);
    io.bd(dimension.oblique, kNoDxf);
}

template <class Io>
void describe(Io& io, AlignedDimension& dimension) {
    describeDimensionStart(io, dimension, dimension.flags70(DimensionType::Aligned));
    describeAlignedData(io, dimension);
    io.onlyIf(dimension.oblique != 0.0);
    io.dxfOnly(52, [&dimension] { return toDegrees(dimension.oblique); });
    describeDimensionEnd(io, dimension);
}

struct LinearDimension : AlignedDimension {
    double rotation{0.0};  ///< 50, in radians

    friend bool operator==(const LinearDimension&, const LinearDimension&) = default;
};

template <class Io>
void describe(Io& io, LinearDimension& dimension) {
    describeDimensionStart(io, dimension, dimension.flags70(DimensionType::Linear));
    describeAlignedData(io, dimension);
    io.bd(dimension.rotation, kNoDxf);
    io.onlyIf(dimension.rotation != 0.0);
    io.dxfOnly(50, [&dimension] { return toDegrees(dimension.rotation); });
    io.onlyIf(dimension.oblique != 0.0);
    io.dxfOnly(52, [&dimension] { return toDegrees(dimension.oblique); });
    io.subclass("AcDbRotatedDimension");
    describeDimensionEnd(io, dimension);
}

struct Angular2LineDimension : DimensionData {
    Point3 firstStart{};   ///< 13
    Point3 firstEnd{};     ///< 14
    Point3 secondStart{};  ///< 15; the second line ends at 10
    Point2 arcPoint{};     ///< 16, with the elevation as its Z

    friend bool operator==(const Angular2LineDimension&, const Angular2LineDimension&) = default;
};

template <class Io>
void describe(Io& io, Angular2LineDimension& dimension) {
    describeDimensionStart(io, dimension, dimension.flags70(DimensionType::Angular2Line));
    io.subclass("AcDb2LineAngularDimension");
    io.rank(dimension_rank::kType + 1);
    io.rd2(dimension.arcPoint, 16);
    io.dxfOnly(36, dimension.elevation);
    io.rank(dimension_rank::kType);
    io.bd3(dimension.firstStart, 13);
    io.bd3(dimension.firstEnd, 14);
    io.bd3(dimension.secondStart, 15);
    io.bd3(dimension.definitionPoint, kNoDxf);
    describeDimensionEnd(io, dimension);
}

struct Angular3PointDimension : DimensionData {
    Point3 firstPoint{};   ///< 13
    Point3 secondPoint{};  ///< 14
    Point3 vertex{};       ///< 15

    friend bool operator==(const Angular3PointDimension&, const Angular3PointDimension&) = default;
};

/// The points that a three point angular dimension shares with ARC_DIMENSION.
template <class Io>
void describeAngularPoints(Io& io, Angular3PointDimension& dimension) {
    io.bd3(dimension.definitionPoint, kNoDxf);
    io.bd3(dimension.firstPoint, 13);
    io.bd3(dimension.secondPoint, 14);
    io.bd3(dimension.vertex, 15);
}

template <class Io>
void describe(Io& io, Angular3PointDimension& dimension) {
    describeDimensionStart(io, dimension, dimension.flags70(DimensionType::Angular3Point));
    io.subclass("AcDb3PointAngularDimension");
    describeAngularPoints(io, dimension);
    describeDimensionEnd(io, dimension);
}

struct RadiusDimension : DimensionData {
    Point3 arcPoint{};         ///< 15
    double leaderLength{0.0};  ///< 40

    friend bool operator==(const RadiusDimension&, const RadiusDimension&) = default;
};

template <class Io>
void describe(Io& io, RadiusDimension& dimension) {
    describeDimensionStart(io, dimension, dimension.flags70(DimensionType::Radius));
    io.subclass("AcDbRadialDimension");
    io.bd3(dimension.definitionPoint, kNoDxf);
    io.bd3(dimension.arcPoint, 15);
    io.bd(dimension.leaderLength, 40);
    describeDimensionEnd(io, dimension);
}

struct DiameterDimension : DimensionData {
    Point3 arcPoint{};         ///< 15
    double leaderLength{0.0};  ///< 40

    friend bool operator==(const DiameterDimension&, const DiameterDimension&) = default;
};

/// Its points are in the bits in the other order than those of a radius.
template <class Io>
void describe(Io& io, DiameterDimension& dimension) {
    describeDimensionStart(io, dimension, dimension.flags70(DimensionType::Diameter));
    io.subclass("AcDbDiametricDimension");
    io.bd3(dimension.arcPoint, 15);
    io.bd3(dimension.definitionPoint, kNoDxf);
    io.bd(dimension.leaderLength, 40);
    describeDimensionEnd(io, dimension);
}

struct OrdinateDimension : DimensionData {
    static constexpr std::uint8_t kMeasuresX = 1;  ///< of ordinateFlags

    Point3 feature{};               ///< 13
    Point3 leaderEnd{};             ///< 14
    std::uint8_t ordinateFlags{0};  ///< kMeasuresX is the bit 64 of group 70

    /// Group 70. LibreDWG sets the bit 128 here, but the twins have 64.
    [[nodiscard]] int ordinateFlags70() const;

    friend bool operator==(const OrdinateDimension&, const OrdinateDimension&) = default;
};

template <class Io>
void describe(Io& io, OrdinateDimension& dimension) {
    describeDimensionStart(io, dimension, dimension.ordinateFlags70());
    io.subclass("AcDbOrdinateDimension");
    io.bd3(dimension.definitionPoint, kNoDxf);
    io.bd3(dimension.feature, 13);
    io.bd3(dimension.leaderEnd, 14);
    io.rc(dimension.ordinateFlags, kNoDxf);
    describeDimensionEnd(io, dimension);
}

// ---------------------------------------------------------------------------
// ARC_DIMENSION and LARGE_RADIAL_DIMENSION
// ---------------------------------------------------------------------------

/// Its vertex is the centre of the arc.
struct ArcDimension : Angular3PointDimension {
    bool partial{false};         ///< 70
    double startAngle{0.0};      ///< 40, in radians in the DXF too
    double endAngle{0.0};        ///< 41, in radians in the DXF too
    bool hasLeader{false};       ///< 71
    Point3 firstLeaderPoint{};   ///< 16
    Point3 secondLeaderPoint{};  ///< 17

    friend bool operator==(const ArcDimension&, const ArcDimension&) = default;
};

template <class Io>
void describe(Io& io, ArcDimension& dimension) {
    describeDimensionStart(io, dimension, dimension.flags70(DimensionType::Angular3Point));
    io.subclass("AcDbArcDimension");
    describeAngularPoints(io, dimension);
    io.b(dimension.partial, 70);
    io.bd(dimension.startAngle, 40);
    io.bd(dimension.endAngle, 41);
    io.b(dimension.hasLeader, 71);
    io.bd3(dimension.firstLeaderPoint, 16);
    io.bd3(dimension.secondLeaderPoint, 17);
    describeDimensionEnd(io, dimension);
}

/// A jogged radius (LibreDWG only: ACadSharp does not know it). LibreDWG gives
/// 14 to the overridden centre and 13 to the jog, but the twins have them the
/// other way round: in 141 of dwg-quote the jog is between the arc and the
/// overridden centre.
struct LargeRadialDimension : DimensionData {
    Point3 arcPoint{};        ///< 15
    double jogAngle{0.0};     ///< 40
    Point3 centerOverride{};  ///< 13
    Point3 jogPoint{};        ///< 14

    friend bool operator==(const LargeRadialDimension&, const LargeRadialDimension&) = default;
};

template <class Io>
void describe(Io& io, LargeRadialDimension& dimension) {
    // 13, 14, 15 and 40 in the DXF; 15, 40, 13 and 14 in the bits.
    constexpr int kArcPoint = dimension_rank::kType + 1;
    describeDimensionStart(io, dimension, dimension.flags70(DimensionType::LargeRadial));
    io.subclass("AcDbRadialDimensionLarge");
    io.bd3(dimension.definitionPoint, kNoDxf);
    io.rank(kArcPoint);
    io.bd3(dimension.arcPoint, 15);
    io.bd(dimension.jogAngle, 40);
    io.rank(dimension_rank::kType);
    io.bd3(dimension.centerOverride, 13);
    io.bd3(dimension.jogPoint, 14);
    describeDimensionEnd(io, dimension);
}

}  // namespace tg::io::dwg
