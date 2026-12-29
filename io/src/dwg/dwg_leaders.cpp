// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a, DwgObjectReader.cs (LEADER, MLINE, MULTILEADER).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c), dwg.spec and dwg2.spec, checked against RT25.
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_leaders.hpp"

#include "dwg_texts.hpp"
#include "tg/core/math.hpp"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace tg::io::dwg {
namespace {

constexpr std::size_t kBitNumber = 2;  // Minimum width of a BS, BL or BD.
constexpr std::size_t kBitPoint = 3 * kBitNumber;
constexpr std::int16_t kTextAnnotation = 0;

// A straight text leader has an implicit landing if it has fewer than three
// vertices or its last XY segment exceeds 15 degrees from horizontal, following
// LibreDWG 0.15 (dwg.c). The angular test requires finite coordinate differences.
bool hasHookline(const LeaderEntity& leader) {
    if (leader.annotationType != kTextAnnotation || leader.pathType != 0) {
        return false;
    }
    constexpr std::size_t kVerticesWithExplicitLanding = 3;
    if (leader.vertices.size() < kVerticesWithExplicitLanding) {
        return true;
    }
    const auto& last = leader.vertices.back();
    const auto& prior = *(leader.vertices.end() - 2);
    const double dx = std::abs(last[0] - prior[0]);
    const double dy = std::abs(last[1] - prior[1]);
    constexpr double kHorizontalLimit = core::kPi / 12;
    return std::isfinite(dx) && std::isfinite(dy) && core::atan2(dy, dx) > kHorizontalLimit;
}

template <class Io>
void describeColor(Io& io, CmColor& color, Dxf group) {
    io.color(color, {kNoDxf, kNoDxf, kNoDxf, kNoDxf});
    io.dxfOnly(group, [&color] { return std::bit_cast<std::int32_t>(color.rgb); });
}

template <class Io>
void describeBreaks(Io& io, std::int32_t& count, std::vector<LeaderBreak>& breaks, Dxf start,
                    Dxf end) {
    io.bl(count, kNoDxf);
    io.resize(breaks, count, Stream::Data, 2 * kBitPoint);
    for (auto& pair : breaks) {
        io.bd3(pair.start, start);
        io.bd3(pair.end, end);
    }
}

template <class Io>
void describeLine(Io& io, MultiLeaderLine& line) {
    io.dxfOnly(304, "LEADER_LINE{");
    io.bl(line.vertexCount, kNoDxf);
    io.resize(line.vertices, line.vertexCount, Stream::Data, kBitPoint);
    for (auto& vertex : line.vertices) {
        io.bd3(vertex, 10);
    }

    io.bl(line.breakCount, kNoDxf);
    io.resize(line.breaks, line.breakCount, Stream::Data, 2 * kBitNumber);
    for (auto& segment : line.breaks) {
        io.bl(segment.segment, 90);
        describeBreaks(io, segment.count, segment.pairs, 11, 12);
    }
    io.bl(line.index, 91);

    // Every line has these fields in DWG. DXF lists the overrides only when set.
    io.bs(line.pathType, kNoDxf);
    describeColor(io, line.color, kNoDxf);
    io.handle(line.linetype, kNoDxf);
    io.bl(line.weight, kNoDxf);
    io.bd(line.arrowSize, kNoDxf);
    io.handle(line.arrow, kNoDxf);
    io.bl(line.overrides, kNoDxf);
    if constexpr (std::is_same_v<Io, GroupsOut>) {
        if (line.overrides != 0) {
            io.dxfOnly(170, line.pathType);
            io.dxfOnly(92, [&line] { return std::bit_cast<std::int32_t>(line.color.rgb); });
            io.handle(line.linetype, 340);
            io.dxfOnly(171, line.weight);
            io.dxfOnly(40, line.arrowSize);
            io.handle(line.arrow, 341);
            io.dxfOnly(93, line.overrides);
        }
    }
    io.dxfOnly(305, "}");
}

template <class Io>
void describeBranch(Io& io, MultiLeaderBranch& branch) {
    io.dxfOnly(302, "LEADER{");
    io.b(branch.hasLastPoint, 290);
    io.b(branch.hasDogleg, 291);
    io.onlyIf(branch.hasLastPoint);
    io.bd3(branch.lastPoint, 10);
    io.onlyIf(branch.hasDogleg);
    io.bd3(branch.dogleg, 11);
    describeBreaks(io, branch.breakCount, branch.breaks, 12, 13);
    io.bl(branch.index, 90);
    io.bd(branch.doglegLength, 40);
    io.bl(branch.lineCount, kNoDxf);
    constexpr std::size_t kLineMinBits = 8 * kBitNumber;
    io.resize(branch.lines, branch.lineCount, Stream::Data, kLineMinBits);
    for (auto& line : branch.lines) {
        describeLine(io, line);
    }
    io.bs(branch.attachmentDirection, 271);
    io.dxfOnly(303, "}");
}

template <class Io>
void describeText(Io& io, MultiLeaderText& content) {
    io.text(content.label, 304);
    io.bd3(content.normal, 11);
    io.handle(content.style, 340);
    io.bd3(content.location, 12);
    io.bd3(content.direction, 13);
    io.bd(content.rotation, 42);
    io.bd(content.width, 43);
    io.bd(content.height, 44);
    io.bd(content.spacing, 45);
    io.bs(content.spacingStyle, 170);
    describeColor(io, content.color, 90);
    io.bs(content.alignment, 171);
    io.bs(content.flow, 172);
    describeColor(io, content.backgroundColor, 91);
    io.bd(content.backgroundScale, 141);
    io.bl(content.backgroundTransparency, 92);
    io.b(content.backgroundFill, 291);
    io.b(content.backgroundMask, 292);
    io.bs(content.columnType, 173);
    io.b(content.automaticHeight, 293);
    io.bd(content.columnWidth, 142);
    io.bd(content.columnGutter, 143);
    io.b(content.reversedColumns, 294);
    io.bl(content.columnSizeCount, kNoDxf);
    io.resize(content.columnSizes, content.columnSizeCount, Stream::Data, kBitNumber);
    for (auto& height : content.columnSizes) {
        io.bd(height, 144);
    }
    io.b(content.wordBreak, 295);
    io.b(content.unknown, kNoDxf);
}

template <class Io>
void describeBlock(Io& io, MultiLeaderBlock& block) {
    io.handle(block.record, 341);
    io.bd3(block.normal, 14);
    io.bd3(block.location, 15);
    io.bd3(block.scale, 16);
    io.bd(block.rotation, 46);
    describeColor(io, block.color, 93);
    for (auto& value : block.transform) {
        io.bd(value, 47);
    }
}

template <class Io>
void describeContext(Io& io, MultiLeaderContext& context) {
    io.dxfOnly(300, "CONTEXT_DATA{");
    io.beginOrder();
    // In DWG the branches precede the context data. In DXF they follow it.
    io.rank(1);
    io.bl(context.branchCount, kNoDxf);
    constexpr std::size_t kBranchMinBits = 2 + 2 * kBitPoint + 5 * kBitNumber;
    io.resize(context.branches, context.branchCount, Stream::Data, kBranchMinBits);
    for (auto& branch : context.branches) {
        describeBranch(io, branch);
    }

    io.rank(0);
    io.bd(context.scale, 40);
    io.bd3(context.contentBase, 10);
    io.bd(context.textHeight, 41);
    io.bd(context.arrowSize, 140);
    io.bd(context.landingGap, 145);
    io.bs(context.leftAttachment, 174);
    io.bs(context.rightAttachment, 175);
    io.bs(context.textAlignment, 176);
    io.bs(context.blockConnection, 177);
    io.b(context.hasText, 290);
    if (context.hasText) {
        describeText(io, context.text);
        io.dxfOnly(296, 0);
    } else {
        io.b(context.hasBlock, 296);
        if (context.hasBlock) {
            describeBlock(io, context.block);
        }
    }

    io.bd3(context.base, 110);
    io.bd3(context.baseX, 111);
    io.bd3(context.baseY, 112);
    io.b(context.reverseNormal, 297);
    io.rank(3);
    io.bs(context.topAttachment, 273);
    io.rank(2);
    io.bs(context.bottomAttachment, 272);
    io.endOrder();
    io.dxfOnly(301, "}");
}

}  // namespace

MTextExtents textExtents(const MTextEntity& entity) {
    return {entity.text.extentsHeight, entity.text.extentsWidth};
}

template <class Io>
void describe(Io& io, LeaderEntity& leader) {
    describe(io, leader.common);
    io.subclass("AcDbLeader");
    io.beginOrder();
    io.b(leader.unknown, kNoDxf);
    io.rank(3);
    io.bs(leader.annotationType, 73);
    io.rank(2);
    io.onlyIf(leader.pathType != 0);
    io.bs(leader.pathType, 72);
    io.rank(7);
    io.bl(leader.vertexCount, 76);
    io.resize(leader.vertices, leader.vertexCount, Stream::Data, kBitPoint);
    for (auto& vertex : leader.vertices) {
        io.bd3(vertex, 10);
    }
    io.bd3(leader.origin, kNoDxf);
    io.rank(9);
    io.onlyIf(leader.normal != Point3{0.0, 0.0, 1.0});
    io.bd3(leader.normal, 210);
    io.onlyIf(leader.horizontal != Point3{1.0, 0.0, 0.0});
    io.bd3(leader.horizontal, 211);
    io.onlyIf(leader.blockOffset != Point3{});
    io.bd3(leader.blockOffset, 212);
    io.onlyIf(leader.annotationOffset != Point3{});
    io.bd3(leader.annotationOffset, 213);

    io.b(leader.hookDirection, kNoDxf);
    io.b(leader.arrow, kNoDxf);
    io.bs(leader.arrowType, kNoDxf);
    io.b(leader.unknown1, kNoDxf);
    io.b(leader.unknown2, kNoDxf);
    io.handle(leader.annotation, kNoDxf);
    io.rank(0);
    io.name(leader.dimstyle, 3);

    if constexpr (std::is_same_v<Io, GroupsOut>) {
        io.rank(1);
        io.onlyIf(!leader.arrow);
        io.dxfOnly(71, 0);
        const bool hookline = hasHookline(leader);
        io.rank(4);
        io.onlyIf(leader.annotationType == kTextAnnotation || leader.hookDirection || hookline);
        io.dxfOnly(74, leader.hookDirection);
        io.onlyIf(hookline);
        io.dxfOnly(75, 1);
        io.rank(6);
        if (leader.annotationType == kTextAnnotation) {
            io.leaderTextExtents(leader.annotation.value);
        }
        io.rank(8);
        io.onlyIf(leader.annotation.value != 0);
        io.handle(leader.annotation, 340);
    }
    io.endOrder();
}

template <class Io>
void describe(Io& io, MlineEntity& mline) {
    describe(io, mline.common);
    io.subclass("AcDbMline");
    io.beginOrder();
    io.rank(1);
    io.bd(mline.scale, 40);
    io.rc(mline.justification, 70);
    io.rank(2);
    io.bd3(mline.base, 10);
    io.bd3(mline.normal, 210);
    io.rank(1);
    io.bs(mline.flags, 71);
    io.rc(mline.elementCount, kNoDxf);
    io.bs(mline.vertexCount, 72);
    io.dxfOnly(73, mline.elementCount);

    io.rank(2);
    const auto minElement = 2 * kBitNumber;
    io.resize(mline.vertices, mline.vertexCount, Stream::Data,
              3 * kBitPoint + mline.elementCount * minElement);
    for (auto& vertex : mline.vertices) {
        io.bd3(vertex.position, 11);
        io.bd3(vertex.direction, 12);
        io.bd3(vertex.miter, 13);
        io.resize(vertex.elements, mline.elementCount, Stream::Data, minElement);
        for (auto& element : vertex.elements) {
            io.bs(element.parameterCount, 74);
            io.resize(element.parameters, element.parameterCount, Stream::Data, kBitNumber);
            for (auto& value : element.parameters) {
                io.bd(value, 41);
            }
            io.bs(element.fillCount, 75);
            io.resize(element.fillParameters, element.fillCount, Stream::Data, kBitNumber);
            for (auto& value : element.fillParameters) {
                io.bd(value, 42);
            }
        }
    }
    io.rank(0);
    io.handle(mline.style, kNoDxf);
    if constexpr (std::is_same_v<Io, GroupsOut>) {
        io.name(mline.style, 2);
        io.handle(mline.style, 340);
    }
    io.endOrder();
}

template <class Io>
void describe(Io& io, MultiLeaderEntity& leader) {
    describe(io, leader.common);
    io.subclass("AcDbMLeader");
    io.bs(leader.version, 270);
    describeContext(io, leader.context);

    io.handle(leader.style, 340);
    io.bl(leader.overrides, 90);
    io.bs(leader.pathType, 170);
    describeColor(io, leader.lineColor, 91);
    io.handle(leader.linetype, 341);
    io.bl(leader.lineweight, 171);
    io.b(leader.landing, 290);
    io.b(leader.dogleg, 291);
    io.bd(leader.doglegLength, 41);
    io.onlyIf(leader.arrow.value != 0);
    io.handle(leader.arrow, 342);
    io.bd(leader.arrowSize, 42);
    io.bs(leader.contentType, 172);
    io.handle(leader.textStyle, 343);
    io.bs(leader.textLeft, 173);
    io.bs(leader.textRight, 95);
    io.bs(leader.textAngleType, 174);
    io.bs(leader.textAlignment, 175);
    describeColor(io, leader.textColor, 92);
    io.b(leader.textFrame, 292);
    io.onlyIf(leader.block.value != 0);
    io.handle(leader.block, 344);
    describeColor(io, leader.blockColor, 93);
    io.bd3(leader.blockScale, 10);
    io.bd(leader.blockRotation, 43);
    io.bs(leader.blockConnection, 176);
    io.b(leader.annotative, 293);
    io.bl(leader.attributeCount, kNoDxf);
    io.resize(leader.attributes, leader.attributeCount, Stream::Handles, kMinHandleBits);
    for (auto& attribute : leader.attributes) {
        io.handle(attribute.definition, 330);
        io.bs(attribute.index, 177);
        io.bd(attribute.width, 44);
        io.text(attribute.label, 302);
    }
    io.b(leader.negativeTextDirection, 294);
    io.bs(leader.ipeAlignment, 178);
    io.bs(leader.attachmentPoint, 179);
    io.bd(leader.scale, 45);
    io.bs(leader.attachmentDirection, 271);
    io.bs(leader.bottomAttachment, 272);
    io.bs(leader.topAttachment, 273);
    if (io.since(Version::AC1027)) {
        io.b(leader.extendedToText, 295);
    }
}

template void describe(BitIn&, LeaderEntity&);
template void describe(BitOut&, LeaderEntity&);
template void describe(GroupsOut&, LeaderEntity&);
template void describe(BitIn&, MlineEntity&);
template void describe(BitOut&, MlineEntity&);
template void describe(GroupsOut&, MlineEntity&);
template void describe(BitIn&, MultiLeaderEntity&);
template void describe(BitOut&, MultiLeaderEntity&);
template void describe(GroupsOut&, MultiLeaderEntity&);

}  // namespace tg::io::dwg
