// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a, DwgObjectReader.cs (LEADER, MLINE, MULTILEADER).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c), dwg.spec and dwg2.spec, checked against RT25.
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_leaders.hpp"

#include "../dxf_entities.hpp"
#include "dwg_dimensions.hpp"
#include "dwg_texts.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/math.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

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

// ---------------------------------------------------------------------------
// From the DXF groups (docs/tappe/0.8.4/PT13-gruppi-quote.md)
// ---------------------------------------------------------------------------

namespace {

using core::RawGroup;
using core::RawGroups;
using GroupList = std::vector<const RawGroup*>;

// What a LEADER annotates (73); kTextAnnotation is 0.
constexpr std::int16_t kToleranceAnnotation = 1;
constexpr std::int16_t kBlockAnnotation = 2;
constexpr std::int16_t kNoAnnotation = 3;
constexpr Dxf kNextAxis = 10;  // from the group of an X to that of its Y

template <class Integer>
Integer readInteger(GroupsReader& groups, const RawGroup* group, Integer missing = 0) {
    return group == nullptr
               ? missing
               : static_cast<Integer>(groups.integer(*group, std::numeric_limits<Integer>::min(),
                                                     std::numeric_limits<Integer>::max()));
}

bool readFlag(GroupsReader& groups, const RawGroup* group, bool missing = false) {
    return group == nullptr ? missing : groups.integer(*group, 0, 1) != 0;
}

/// The groups of a handle of the drawing, or nullptr.
const RawGroups* groupsOfHandle(const GroupsReader& groups, std::uint64_t handle) {
    const auto& groupsOf = groups.context().groupsOf;
    const RawGroups* const found = groupsOf && handle != 0 ? groupsOf(handle) : nullptr;
    return found != nullptr && !found->empty() ? found : nullptr;
}

/// The same if they are of the type `dxfName`.
const RawGroups* groupsOfType(const GroupsReader& groups, std::uint64_t handle,
                              std::string_view dxfName) {
    const RawGroups* const found = groupsOfHandle(groups, handle);
    return found != nullptr && found->front().value == dxfName ? found : nullptr;
}

/// The points of a list are matched one axis at a time: all must have their Y,
/// and all or none their Z.
void requireWholePoints(GroupsReader& groups, std::string_view subclass, Dxf code,
                        std::size_t count) {
    const auto countOf = [&](int axis) {
        return groups.all(static_cast<Dxf>(code + axis * kNextAxis), subclass).size();
    };
    const std::size_t heights = countOf(2);
    if (countOf(0) != count || countOf(1) != count || (heights != count && heights != 0)) {
        groups.fail("a point " + std::to_string(code) + " is not whole");
    }
}

constexpr std::string_view kLeaderSubclass = "AcDbLeader";
constexpr Dxf kVertex = 10;

/// The DXF name of an object of the drawing, even of one that only the bits
/// have; std::nullopt if it is not there.
std::optional<std::string_view> typeOfHandle(const GroupsReader& groups, std::uint64_t handle) {
    if (const RawGroups* const found = groupsOfHandle(groups, handle)) {
        return found->front().value;
    }
    const auto& rawTypeOf = groups.context().rawTypeOf;
    return rawTypeOf && handle != 0 ? rawTypeOf(handle) : std::nullopt;
}

/// The annotation of the 340 must be in the drawing, and be what 73 says: a
/// reference to a missing object is never written (docs/adr/0062, point 10).
/// A TOLERANCE is not a decoded type: that of a DWG is there only as bits.
std::uint64_t readAnnotation(LeaderEntity& leader, GroupsReader& groups) {
    leader.annotationType = readInteger(groups, groups.first(73, kLeaderSubclass), kNoAnnotation);
    const RawGroup* const reference = groups.first(340, kLeaderSubclass);
    const std::uint64_t handle = reference == nullptr ? 0 : groups.handle(*reference);
    const std::optional<std::string_view> found = typeOfHandle(groups, handle);
    const auto requireType = [&](std::string_view article, std::string_view dxfName) {
        if (found != dxfName) {
            groups.fail("its annotation " + handleText(handle) + " is not " + std::string{article} +
                        " " + std::string{dxfName} + " of the drawing");
        }
    };
    if (leader.annotationType == kTextAnnotation) {
        requireType("an", "MTEXT");  // AutoCAD says "Bad mtext id"
    } else if (handle == 0) {
        if (leader.annotationType != kNoAnnotation) {
            groups.fail("it has no annotation");
        }
    } else if (leader.annotationType == kBlockAnnotation) {
        requireType("an", "INSERT");
    } else if (leader.annotationType == kToleranceAnnotation) {
        requireType("a", "TOLERANCE");
    } else if (!found) {
        groups.fail("its annotation " + handleText(handle) + " is not in the drawing");
    }
    return handle;
}

/// The size of an annotated MTEXT, or std::nullopt if the drawing does not know
/// it. The DXF has it only in the MTEXT with columns (42 and 43).
std::optional<MTextExtents> annotationSize(const GroupsReader& groups, std::uint64_t handle) {
    const auto& mtextExtents = groups.context().mtextExtents;
    if (const auto known = mtextExtents ? mtextExtents(handle) : std::nullopt) {
        return known;
    }
    const RawGroups* const mtext = groupsOfHandle(groups, handle);
    const auto valueOf = [mtext](int code) -> std::optional<double> {
        if (mtext == nullptr) {
            return std::nullopt;
        }
        const auto group = std::ranges::find(*mtext, code, &RawGroup::code);
        return group == mtext->end() ? std::nullopt : parseNumber(trimDxf(group->value));
    };
    const auto width = valueOf(42);
    const auto height = valueOf(43);
    return width && height ? std::optional{MTextExtents{*height, *width}} : std::nullopt;
}

/// A group without a field must say what the object will give, as GroupsIn asks
/// for the computed groups that fromGroups() does not read.
void requireValue(GroupsReader& groups, Dxf code, std::string_view expected) {
    const RawGroup* const group = groups.first(code, kLeaderSubclass);
    if (group != nullptr && !sameGroupValue(code, group->value, expected)) {
        groups.fail("the value \"" + group->value + "\" of group " + std::to_string(code) +
                    " cannot be kept");
    }
}

/// 40 and 41 are the height and the width of the annotated MTEXT, 75 is what
/// the path and the vertices say (see dwg_leaders.hpp). Where the DXF leaves
/// them out a 0 says the same.
void checkComputedGroups(const LeaderEntity& leader, GroupsReader& groups,
                         std::uint64_t annotation) {
    std::optional<MTextExtents> size = MTextExtents{};
    if (leader.annotationType == kTextAnnotation) {
        size = annotationSize(groups, annotation);
    }
    if (size) {
        requireValue(groups, 40, formatNumber(size->height));
        requireValue(groups, 41, formatNumber(size->width));
    } else {
        for (const Dxf code : std::initializer_list<Dxf>{40, 41}) {
            if (const RawGroup* const group = groups.first(code, kLeaderSubclass)) {
                static_cast<void>(groups.real(*group));
            }
        }
    }

    LeaderEntity shape;
    shape.annotationType = leader.annotationType;
    shape.pathType = readInteger<std::int16_t>(groups, groups.first(72, kLeaderSubclass));
    const GroupList x = groups.all(kVertex, kLeaderSubclass);
    const GroupList y = groups.all(kVertex + kNextAxis, kLeaderSubclass);
    for (std::size_t index = 0; index < x.size(); ++index) {
        shape.vertices.push_back({groups.real(*x[index]), groups.real(*y[index]), 0.0});
    }
    requireValue(groups, 75, hasHookline(shape) ? "1" : "0");
}

}  // namespace

void fromGroups(LeaderEntity& leader, GroupsReader& groups) {
    const GroupList vertices = groups.all(kVertex, kLeaderSubclass);
    requireWholePoints(groups, kLeaderSubclass, kVertex, vertices.size());
    if (groups.failure()) {
        return;
    }
    // The origin is the first vertex, and moves with it.
    if (!vertices.empty() &&
        (leader.vertices.empty() || leader.origin == leader.vertices.front())) {
        const RawGroup* const height = groups.first(kVertex + 2 * kNextAxis, kLeaderSubclass);
        leader.origin = {groups.real(*vertices.front()),
                         groups.real(*groups.first(kVertex + kNextAxis, kLeaderSubclass)),
                         height == nullptr ? 0.0 : groups.real(*height)};
    }
    leader.vertices.resize(vertices.size());
    leader.vertexCount = static_cast<std::int32_t>(vertices.size());
    groups.keep(leader.vertexCount);

    dimension_groups::readStyle(leader.dimstyle, groups, kLeaderSubclass);
    leader.arrow = readFlag(groups, groups.first(71, kLeaderSubclass), true);
    leader.hookDirection = readFlag(groups, groups.first(74, kLeaderSubclass));
    const std::uint64_t annotation = readAnnotation(leader, groups);
    checkComputedGroups(leader, groups, annotation);
}

namespace {

constexpr std::string_view kMlineSubclass = "AcDbMline";

/// Gives the values of an element, 41 or 42, to the group that counts them, 74
/// or 75: they follow it, before `end` (nullptr: the last ones).
class ElementValues {
public:
    ElementValues(GroupsReader& groups, Dxf code)
        : m_groups(groups), m_code(code), m_values(groups.all(code, kMlineSubclass)) {}

    void give(std::int16_t& count, std::vector<double>& values, const RawGroup& counter,
              const RawGroup* end) {
        const auto size = static_cast<std::size_t>(
            m_groups.integer(counter, 0, std::numeric_limits<std::int16_t>::max()));
        const std::less<> before;
        const bool fits =
            size <= m_values.size() - m_next &&
            (size == 0 || (before(&counter, m_values[m_next]) &&
                           (end == nullptr || before(m_values[m_next + size - 1], end))));
        if (!fits) {
            m_groups.fail("group " + std::to_string(counter.code) + " does not count its values");
            return;
        }
        m_next += size;
        count = static_cast<std::int16_t>(size);
        values.resize(size);
    }

    /// Fails if a value is left: no count has it.
    void finish() {
        if (m_next != m_values.size()) {
            m_groups.fail("there is no place for group " + std::to_string(m_code) + " \"" +
                          m_values[m_next]->value + "\"");
        }
    }

private:
    GroupsReader& m_groups;
    Dxf m_code;
    GroupList m_values;
    std::size_t m_next{0};
};

void readMlineElements(MlineEntity& mline, GroupsReader& groups) {
    const GroupList parameters = groups.all(74, kMlineSubclass);
    const GroupList fills = groups.all(75, kMlineSubclass);
    const std::size_t count = mline.vertices.size() * mline.elementCount;
    if (parameters.size() != count || fills.size() != count) {
        groups.fail("a vertex has not the " + std::to_string(mline.elementCount) +
                    " elements of group 73");
        return;
    }
    ElementValues parameterValues(groups, 41);
    ElementValues fillValues(groups, 42);
    std::size_t index = 0;
    for (MlineVertex& vertex : mline.vertices) {
        vertex.elements.resize(mline.elementCount);
        for (MlineElement& element : vertex.elements) {
            const RawGroup* const next = index + 1 < count ? parameters[index + 1] : nullptr;
            parameterValues.give(element.parameterCount, element.parameters, *parameters[index],
                                 fills[index]);
            fillValues.give(element.fillCount, element.fillParameters, *fills[index], next);
            ++index;
        }
    }
    parameterValues.finish();
    fillValues.finish();
}

/// The name of the style, 2, and its handle, 340: one is enough, and two must
/// agree.
void readMlineStyle(Handle& style, GroupsReader& groups) {
    const RawGroup* const name = groups.first(2, kMlineSubclass);
    const RawGroup* const reference = groups.first(340, kMlineSubclass);
    std::uint64_t handle = 0;
    if (reference != nullptr) {
        handle = groups.handle(*reference);
        const RawGroups* const found = groupsOfType(groups, handle, "MLINESTYLE");
        if (found == nullptr) {
            groups.fail("its style " + handleText(handle) + " is not an MLINESTYLE of the drawing");
            return;
        }
        const auto itsName = std::ranges::find(*found, 2, &RawGroup::code);
        if (name != nullptr &&
            (itsName == found->end() || !core::sameTableName(itsName->value, name->value))) {
            groups.fail("its style " + handleText(handle) + " is not named \"" + name->value +
                        "\"");
            return;
        }
    } else if (name != nullptr) {
        handle = groups.handleOf("MLINESTYLE", name->value);
    } else {
        groups.fail("it has no style");
        return;
    }
    if (style.value != handle) {
        style = {kLeaderHardPointer, handle};
    }
    groups.filled(style);
}

}  // namespace

void fromGroups(MlineEntity& mline, GroupsReader& groups) {
    constexpr Dxf kPosition = 11;
    const std::size_t count = groups.all(kPosition, kMlineSubclass).size();
    for (const Dxf code : {kPosition, Dxf{12}, Dxf{13}}) {
        requireWholePoints(groups, kMlineSubclass, code, count);
    }
    if (count > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())) {
        groups.fail("it has too many vertices");
    }
    mline.elementCount = readInteger<std::uint8_t>(groups, groups.first(73, kMlineSubclass));
    if (groups.failure()) {
        return;
    }
    mline.vertices.resize(count);
    mline.vertexCount = static_cast<std::int16_t>(count);
    groups.keep(mline.vertexCount);
    readMlineElements(mline, groups);
    readMlineStyle(mline.style, groups);
}

namespace {

constexpr std::string_view kMultiLeaderSubclass = "AcDbMLeader";
// What opens a part; the code that closes it is the next one.
constexpr Dxf kContext = 300;
constexpr Dxf kBranch = 302;
constexpr Dxf kLine = 304;
constexpr Dxf kExtendedToText = 295;  // also in the context, with another meaning

/// A part of the groups of a MULTILEADER: those outside every brace, the first
/// one, or those of a CONTEXT_DATA{, a LEADER{ or a LEADER_LINE{, without those
/// of the parts inside it.
struct Part {
    Dxf opening{kNoDxf};
    std::size_t parent{0};
    std::map<Dxf, GroupList> groups;

    [[nodiscard]] GroupList all(Dxf code) const {
        const auto found = groups.find(code);
        return found == groups.end() ? GroupList{} : found->second;
    }

    [[nodiscard]] const RawGroup* first(Dxf code) const {
        const auto found = groups.find(code);
        return found == groups.end() ? nullptr : found->second.front();
    }
};

/// The parts of the groups, in the order in which they open.
struct Parts {
    std::vector<Part> parts;
    /// For every code, the part of each of its groups, in order.
    std::map<Dxf, std::vector<std::size_t>> places;
    bool closed{true};

    explicit Parts(const RawGroups& groups) : parts(1) {
        constexpr Dxf kMarker = 100;
        constexpr Dxf kFirstXdata = 1000;
        auto group = std::ranges::find_if(groups, [](const RawGroup& each) {
            return each.code == kMarker && trimDxf(each.value) == kMultiLeaderSubclass;
        });
        if (group != groups.end()) {
            ++group;  // after the marker
        }
        std::size_t current = 0;
        for (; group != groups.end() && group->code != kMarker && group->code < kFirstXdata;
             ++group) {
            if (group->code == openingInside(parts[current].opening) &&
                trimDxf(group->value).ends_with('{')) {
                parts.push_back({group->code, current, {}});
                current = parts.size() - 1;
            }
            parts[current].groups[group->code].push_back(&*group);
            places[group->code].push_back(current);
            if (current != 0 && group->code == parts[current].opening + 1) {
                current = parts[current].parent;
            }
        }
        closed = current == 0;
    }

    /// The parts immediately inside `parent`.
    [[nodiscard]] std::vector<std::size_t> inside(std::size_t parent) const {
        std::vector<std::size_t> found;
        for (std::size_t index = 1; index < parts.size(); ++index) {
            if (parts[index].parent == parent) {
                found.push_back(index);
            }
        }
        return found;
    }

private:
    /// What opens a part inside another one: the text of the content is a 304
    /// of the context too, and the label of an attribute a 302 outside.
    static Dxf openingInside(Dxf opening) {
        switch (opening) {
            case kNoDxf:
                return kContext;
            case kContext:
                return kBranch;
            case kBranch:
                return kLine;
            default:
                return kNoDxf;
        }
    }
};

/// Another colour. What no group tells stays, as in the colours that GroupsIn
/// matches: the reserved bits and the names. The index is the 0 of AutoCAD.
void setRgb(CmColor& color, std::uint32_t rgb) {
    if (rgb != color.rgb) {
        color.index = 0;
        color.rgb = rgb;
    }
}

/// The colour is its 32 bits, which the DXF writes with a sign.
void readColor(CmColor& color, GroupsReader& groups, const RawGroup* group, std::uint32_t missing) {
    const std::uint32_t rgb = group == nullptr
                                  ? missing
                                  : static_cast<std::uint32_t>(groups.integer(
                                        *group, std::numeric_limits<std::int32_t>::min(),
                                        std::numeric_limits<std::uint32_t>::max()));
    setRgb(color, rgb);
}

/// What the line of a new leader has where the DXF has no overrides: those of
/// the MULTILEADER 95 of dwg-non-gestiti.
void resetOverrides(MultiLeaderLine& line) {
    constexpr std::int32_t kWeightByBlock = -2;
    line.pathType = 1;
    setRgb(line.color, kLeaderByBlock);
    line.linetype = {kLeaderHardPointer, 0};
    line.weight = kWeightByBlock;
    line.arrowSize = 0.0;
    line.arrow = {kLeaderHardPointer, 0};
    line.overrides = 0;
}

/// How many breaks follow each 90 of a line, or std::nullopt if one is not whole.
/// A break is 11, 21, 31, 12, 22, 32, without the Z where the line has none: the
/// match goes on from a segment to the next one, and would take the end of a
/// break from there.
std::optional<std::vector<std::size_t>> countBreaks(const Part& part) {
    std::vector<GroupList> axes;
    for (const Dxf code : std::initializer_list<Dxf>{11, 21, 31, 12, 22, 32}) {
        constexpr Dxf kFirstZ = 30;
        if (GroupList axis = part.all(code); !axis.empty() || code < kFirstZ) {
            axes.push_back(std::move(axis));
        }
    }
    const std::size_t count = axes.front().size();
    if (!std::ranges::all_of(axes, [count](const auto& axis) { return axis.size() == count; })) {
        return std::nullopt;
    }
    const GroupList segments = part.all(90);
    const std::less<> before;
    const auto segmentOf = [&](const RawGroup* group) {
        return std::ranges::upper_bound(segments, group, before) - segments.begin();
    };
    std::vector<std::size_t> counts(segments.size());
    const RawGroup* last = nullptr;
    for (std::size_t index = 0; index < count; ++index) {
        const auto segment = segmentOf(axes.front()[index]);
        for (const GroupList& axis : axes) {
            if (segment == 0 || segmentOf(axis[index]) != segment ||
                (last != nullptr && !before(last, axis[index]))) {
                return std::nullopt;
            }
            last = axis[index];
        }
        ++counts[static_cast<std::size_t>(segment) - 1];
    }
    return counts;
}

void readBreaks(MultiLeaderLine& line, const Part& part, GroupsReader& groups) {
    const auto counts = countBreaks(part);
    if (!counts) {
        groups.fail("a break of a line has not its two points, 11 and 12, after the same group 90");
        return;
    }
    line.breaks.resize(counts->size());
    line.breakCount = static_cast<std::int32_t>(counts->size());
    for (std::size_t index = 0; index < counts->size(); ++index) {
        line.breaks[index].pairs.resize((*counts)[index]);
        line.breaks[index].count = static_cast<std::int32_t>((*counts)[index]);
    }
}

void readLine(MultiLeaderLine& line, const Part& part, GroupsReader& groups) {
    line.vertices.resize(part.all(10).size());
    line.vertexCount = static_cast<std::int32_t>(line.vertices.size());
    readBreaks(line, part, groups);
    const auto overrides = readInteger<std::int32_t>(groups, part.first(93));
    if (overrides == 0) {
        if (line.overrides != 0) {
            resetOverrides(line);
        }
        return;
    }
    line.overrides = overrides;
    line.pathType = readInteger<std::int16_t>(groups, part.first(170));
    readColor(line.color, groups, part.first(92), kLeaderByBlock);
    line.weight = readInteger<std::int32_t>(groups, part.first(171));
    dimension_groups::readReal(line.arrowSize, groups, part.first(40));
}

void readBranch(MultiLeaderBranch& branch, const Parts& parts, std::size_t index,
                GroupsReader& groups) {
    const Part& part = parts.parts[index];
    branch.hasLastPoint = readFlag(groups, part.first(290));
    branch.hasDogleg = readFlag(groups, part.first(291));
    branch.breaks.resize(part.all(12).size());
    branch.breakCount = static_cast<std::int32_t>(branch.breaks.size());
    const auto lines = parts.inside(index);
    for (std::size_t old = branch.lines.size(); old < lines.size(); ++old) {
        resetOverrides(branch.lines.emplace_back());
    }
    branch.lines.resize(lines.size());
    branch.lineCount = static_cast<std::int32_t>(lines.size());
    for (std::size_t line = 0; line < lines.size(); ++line) {
        readLine(branch.lines[line], parts.parts[lines[line]], groups);
    }
}

void readContext(MultiLeaderContext& context, const Parts& parts, std::size_t index,
                 GroupsReader& groups) {
    const Part& part = parts.parts[index];
    context.hasText = readFlag(groups, part.first(290));
    if (context.hasText) {
        readColor(context.text.color, groups, part.first(90), kLeaderByLayer);
        readColor(context.text.backgroundColor, groups, part.first(91), kLeaderByLayer);
        context.text.columnSizes.resize(part.all(144).size());
        context.text.columnSizeCount = static_cast<std::int32_t>(context.text.columnSizes.size());
    } else {
        context.hasBlock = readFlag(groups, part.first(296));
        if (context.hasBlock) {
            readColor(context.block.color, groups, part.first(93), kLeaderByBlock);
            if (part.first(47) == nullptr) {
                groups.fail("its block has no transformation (group 47)");
            }
        }
    }
    const auto branches = parts.inside(index);
    context.branches.resize(branches.size());
    context.branchCount = static_cast<std::int32_t>(branches.size());
    for (std::size_t branch = 0; branch < branches.size(); ++branch) {
        readBranch(context.branches[branch], parts, branches[branch], groups);
    }
}

/// A group of `actual` that is not in the part where the description has it,
/// or kNoDxf. A code that is missing everywhere is not one: its fields take the
/// defaults, as where a DXF of AutoCAD 2007 has no 271, 272 and 273.
Dxf misplacedGroup(const Parts& actual, const Parts& described) {
    // They are alone in the DXF and it can leave them out.
    constexpr std::array<Dxf, 2> kOptional{342, 344};
    const auto placesOf = [](const Parts& parts, Dxf code) {
        const auto found = parts.places.find(code);
        auto places = found == parts.places.end() ? std::vector<std::size_t>{} : found->second;
        // The one outside comes after that of the context, or it would take its
        // place. Only the DWG since AC1027 has it, and only its DXF.
        if (code == kExtendedToText && !places.empty() && places.back() == 0) {
            places.pop_back();
        }
        return places;
    };
    for (const auto& entry : actual.places) {
        const Dxf code = entry.first;
        if (std::ranges::find(kOptional, code) == kOptional.end() &&
            placesOf(actual, code) != placesOf(described, code)) {
            return code;
        }
    }
    return kNoDxf;
}

/// misplacedGroup() against the groups that the object, with its lists and flags
/// already set, would give.
Dxf checkPlaces(const MultiLeaderEntity& leader, const Parts& actual, Version version) {
    GroupsContext context;
    context.nameOf = [](std::uint64_t) -> std::optional<std::string> {
        return std::string{};  // the names are not compared
    };
    const DescribedGroups described = objectGroups(leader, version, std::move(context));
    return misplacedGroup(actual, Parts{described.groups});
}

}  // namespace

void fromGroups(MultiLeaderEntity& leader, GroupsReader& groups) {
    // Through a copy of the reader, which leaves every group still to place.
    const Parts parts{GroupsReader{groups}.groups()};
    const auto contexts = parts.inside(0);
    if (!parts.closed || contexts.size() != 1) {
        groups.fail("it must have one whole CONTEXT_DATA{");
        return;
    }
    readContext(leader.context, parts, contexts.front(), groups);

    const Part& own = parts.parts.front();
    readColor(leader.lineColor, groups, own.first(91), kLeaderByBlock);
    readColor(leader.textColor, groups, own.first(92), kLeaderByBlock);
    readColor(leader.blockColor, groups, own.first(93), kLeaderByBlock);
    leader.attributes.resize(own.all(330).size());
    leader.attributeCount = static_cast<std::int32_t>(leader.attributes.size());
    if (groups.failure()) {
        return;
    }
    if (const Dxf code = checkPlaces(leader, parts, groups.version()); code != kNoDxf) {
        groups.fail("group " + std::to_string(code) + " is not where AutoCAD writes it");
        return;
    }
    // The computed groups, just read: the match finds the places of the others.
    for (const Dxf code : std::initializer_list<Dxf>{40, 90, 91, 92, 93, 170, 171}) {
        static_cast<void>(groups.all(code, kMultiLeaderSubclass));
    }
    if (groups.version() < Version::AC1027) {
        // The DWG 2010 has no place for it, and AutoCAD leaves it out.
        static_cast<void>(groups.all(kExtendedToText, kMultiLeaderSubclass));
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
