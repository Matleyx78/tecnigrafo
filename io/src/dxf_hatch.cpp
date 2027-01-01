// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dxf_hatch.hpp"

#include "dxf_entity_common.hpp"
#include "dxf_extrusion.hpp"
#include "tg/core/hatch.hpp"
#include "tg/core/math.hpp"
#include "tg/core/tolerance.hpp"
#include "tg/io/dxf_groups.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tg::io {
namespace {

/// The bit of the flags of a boundary path (92) derived from an internal point.
constexpr long long kDerivedPath = 4;

/// The groups that splitEntityGroups() keeps apart as placement.
bool isPlacement(int code) {
    constexpr std::array kPlacement{30, 31, 32, 33, 38, 39, 210, 220, 230};
    return std::ranges::find(kPlacement, code) != kPlacement.end();
}

/// The groups that count as missing where they are not: out of their place, in
/// any subclass, or beside the right one, the entity stays unhandled
/// (docs/tappe/fuori-tappa/F14-dxf-che-autocad-apre.md, point 2).
bool isOnlyInPlace(int code) {
    return code == 71 || code == 97 || code == 47;
}

/// `groups` with each of `additions` before the group at its key.
core::RawGroups withGroups(const core::RawGroups& groups,
                           const std::multimap<std::size_t, core::RawGroup>& additions) {
    core::RawGroups out;
    out.reserve(groups.size() + additions.size());
    auto next = additions.begin();
    for (std::size_t i = 0; i <= groups.size(); ++i) {
        for (; next != additions.end() && next->first == i; ++next) {
            out.push_back(next->second);
        }
        if (i < groups.size()) {
            out.push_back(groups[i]);
        }
    }
    return out;
}

/// The groups of a HATCH around its marker AcDbHatch.
struct HatchParts {
    core::EntityExtras extras;  ///< all but the groups of AcDbHatch outside the model
    core::RawGroups body;       ///< from the marker to the XDATA, as read
    core::RawGroups geometry;   ///< `body` without its placement groups
};

/// Splits the groups of a HATCH, or returns std::nullopt when it has to stay
/// unhandled. Unlike splitEntityGroups(), it leaves in the geometry, where they
/// are, the groups of the 102 {…} blocks of AcDbHatch that have the code of a
/// placement group: they belong to applications.
std::optional<HatchParts> splitHatch(const core::RawGroups& groups) {
    const auto own = dxf_groups::ownGroups(groups);
    std::size_t at = 0;
    while (at < groups.size() &&
           (!own[at] || groups[at].code != 100 || trimDxf(groups[at].value) == "AcDbEntity")) {
        if (own[at] && isOnlyInPlace(groups[at].code)) {
            return std::nullopt;
        }
        ++at;
    }
    if (at == groups.size() || trimDxf(groups[at].value) != "AcDbHatch") {
        return std::nullopt;
    }
    const auto marker = groups.begin() + static_cast<std::ptrdiff_t>(at);
    auto before = splitEntityGroups(core::RawGroups(groups.begin(), marker));
    if (!before.geometry.empty() || !before.extras.placement.empty()) {
        return std::nullopt;  // a subclass marker inside a 102 block
    }
    HatchParts parts{std::move(before.extras), {}, {}};
    const auto extended = std::ranges::find(marker, groups.end(), 1001, &core::RawGroup::code);
    parts.body.assign(marker, extended);
    parts.extras.extended.assign(extended, groups.end());
    for (std::size_t i = 0; i < parts.body.size(); ++i) {
        const bool placement = own[at + i] && isPlacement(parts.body[i].code);
        (placement ? parts.extras.placement : parts.geometry).push_back(parts.body[i]);
    }
    return parts;
}

/// Whether the writer gives a bulge (42) to the vertices of a path: to all of
/// them or to none, as AutoCAD.
bool writesBulges(const core::HatchLoop& loop) {
    return loop.polyline &&
           std::ranges::any_of(loop.polyline->vertices(), [](const core::PolylineVertex& vertex) {
               return vertex.bulge != 0.0;
           });
}

/// The anchor of every placement group of `body`, the groups of AcDbHatch read
/// as `hatch`, for withPlacement(): the last group before it that
/// subclassGroups() writes again. That is not any group: the bulges of a path
/// that are all 0 and the pattern of a solid hatch are left out, and a bulge
/// missing among others is added.
std::vector<core::GroupAnchor> hatchAnchors(const core::RawGroups& body, const core::Hatch& hatch) {
    enum class Part : std::uint8_t { Start, Paths, Pattern, Tail };
    Part part = Part::Start;
    const auto own = dxf_groups::ownGroups(body);
    std::vector<core::GroupAnchor> anchors;
    std::map<int, std::size_t> counts;  // of the groups written, by code
    core::GroupAnchor previous;
    std::size_t loop = 0;
    std::size_t vertex = 0;
    bool bulges = false;  // in the path at hand
    for (std::size_t i = 0; i < body.size(); ++i) {
        const int code = body[i].code;
        if (!own[i] && code != 102) {
            continue;
        }
        if (isPlacement(code)) {
            anchors.push_back(previous);
            continue;
        }
        if (part == Part::Start && code == 91) {
            part = Part::Paths;
        } else if (part == Part::Paths && (code == 92 || code == 75)) {
            counts[42] += bulges ? vertex : 0;
            vertex = 0;
            bulges = code == 92 && writesBulges(hatch.loops[loop++]);
            part = code == 75 ? Part::Pattern : part;
        } else if (part == Part::Paths && code == 10) {
            ++vertex;
        } else if (part == Part::Paths && code == 42) {
            if (bulges) {
                previous = {42, counts[42] + vertex};
            }
            continue;
        } else if (part == Part::Pattern && code == 98) {
            part = Part::Tail;
        } else if (part == Part::Pattern && hatch.solid && code != 76 && code != 47) {
            continue;
        }
        previous = {code, ++counts[code]};
    }
    return anchors;
}

/// `body`, the groups of subclassGroups(), with the placement groups of
/// `extras`: each after its anchor or, without one or when the model no longer
/// writes it, after the elevation (10 and 20).
core::RawGroups withPlacement(const core::RawGroups& body, const core::EntityExtras& extras) {
    constexpr std::size_t kAfterElevation = 3;  // 100, 10 and 20
    const auto& anchors = extras.placementAnchors;
    std::vector<std::size_t> places(extras.placement.size(), kAfterElevation);
    if (!anchors.empty() && anchors.size() == places.size()) {
        const auto own = dxf_groups::ownGroups(body);
        std::map<int, std::size_t> counts;
        for (std::size_t i = 0; i < body.size(); ++i) {
            if (!own[i] && body[i].code != 102) {
                continue;
            }
            const core::GroupAnchor here{body[i].code, ++counts[body[i].code]};
            for (std::size_t j = 0; j < places.size(); ++j) {
                if (anchors[j] == here) {
                    places[j] = i + 1;
                }
            }
        }
    }
    std::multimap<std::size_t, core::RawGroup> placement;
    for (std::size_t j = 0; j < places.size(); ++j) {
        placement.insert({places[j], extras.placement[j]});
    }
    return withGroups(body, placement);
}

class Cursor {
public:
    explicit Cursor(const core::RawGroups& groups) : m_groups(groups) {}

    [[nodiscard]] bool at(int code) const {
        return m_pos < m_groups.size() && m_groups[m_pos].code == code;
    }

    [[nodiscard]] std::optional<double> number(int code) {
        if (!at(code)) {
            return std::nullopt;
        }
        return parseNumber(trimDxf(m_groups[m_pos++].value));
    }

    [[nodiscard]] std::optional<std::string> text(int code) {
        if (!at(code)) {
            return std::nullopt;
        }
        return std::string{trimDxf(m_groups[m_pos++].value)};
    }

    [[nodiscard]] const core::RawGroup* take(int code) {
        return at(code) ? &m_groups[m_pos++] : nullptr;
    }

    /// The index of the next group.
    [[nodiscard]] std::size_t position() const { return m_pos; }

private:
    const core::RawGroups& m_groups;
    std::size_t m_pos{0};
};

std::optional<core::Vec2> point(Cursor& cursor, int xCode = 10, int yCode = 20) {
    const auto x = cursor.number(xCode);
    const auto y = cursor.number(yCode);
    if (!x || !y) {
        return std::nullopt;
    }
    return core::Vec2{*x, *y};
}

/// Reads a boundary path. Without its 97 it reads as with 0 associated
/// objects, and its extras stay empty: Tecnigrafo wrote it so up to 0.8.3
/// (docs/tappe/fuori-tappa/F14-dxf-che-autocad-apre.md, point 2).
std::optional<core::HatchLoop> readLoop(Cursor& cursor, bool flipped) {
    const auto flags = cursor.number(92);
    if (!flags) {
        return std::nullopt;
    }
    core::HatchLoop loop;
    loop.flags = static_cast<std::uint32_t>(*flags);
    constexpr std::uint32_t kPolyline = 2;
    if ((loop.flags & kPolyline) != 0) {
        const auto hasBulge = cursor.number(72);
        const auto closed = cursor.number(73);
        const auto count = cursor.number(93);
        if (!hasBulge || !closed || !count || *closed == 0 || *count < 1) {
            return std::nullopt;
        }
        std::vector<core::PolylineVertex> vertices;
        for (int i = 0; i < static_cast<int>(*count); ++i) {
            auto position = point(cursor);
            if (!position) {
                return std::nullopt;
            }
            double bulge = cursor.number(42).value_or(0.0);
            if (flipped) {
                *position = flipX(*position);
                bulge = negate(bulge);
            }
            vertices.push_back({*position, bulge});
        }
        loop.polyline = core::Polyline{std::move(vertices), true};
    } else {
        const auto count = cursor.number(93);
        if (!count || *count < 1) {
            return std::nullopt;
        }
        for (int i = 0; i < static_cast<int>(*count); ++i) {
            const auto type = cursor.number(72);
            if (!type) {
                return std::nullopt;
            }
            if (*type == 1) {
                auto start = point(cursor);
                auto end = point(cursor, 11, 21);
                if (!start || !end) {
                    return std::nullopt;
                }
                if (flipped) {
                    *start = flipX(*start);
                    *end = flipX(*end);
                }
                loop.edges.push_back({core::Line{*start, *end}});
            } else if (*type == 2) {
                auto center = point(cursor);
                const auto radius = cursor.number(40);
                const auto start = cursor.number(50);
                const auto end = cursor.number(51);
                const auto ccw = cursor.number(73);
                if (!center || !radius || !start || !end || !ccw || !(*radius > 0.0)) {
                    return std::nullopt;
                }
                double first = *start;
                double last = *end;
                if (*ccw == 0) {
                    std::swap(first, last);
                }
                if (flipped) {
                    *center = flipX(*center);
                    const double oldFirst = first;
                    first = flipDirectionDegrees(last);
                    last = flipDirectionDegrees(oldFirst);
                }
                const double firstRad = core::degreesToRadians(normalizeDegrees(first));
                double lastRad = core::degreesToRadians(normalizeDegrees(last));
                if (std::abs(last - first) >= 360.0) {
                    lastRad = firstRad + core::kTwoPi;
                }
                loop.edges.push_back({core::Arc{*center, *radius, firstRad, lastRad}});
            } else {
                return std::nullopt;  // Ellipse and spline boundary edges stay raw.
            }
        }
    }
    const auto* const associated = cursor.take(97);
    if (associated == nullptr) {
        return loop;
    }
    loop.extras.push_back(*associated);
    const long long count = dxf_groups::parseInteger(associated->value).value_or(-1);
    if (count < 0) {
        return std::nullopt;
    }
    for (long long i = 0; i < count; ++i) {
        const auto* const handle = cursor.take(330);
        if (handle == nullptr) {
            return std::nullopt;
        }
        loop.extras.push_back(*handle);
    }
    return loop;
}

std::optional<core::EntityRecord> readHatch(const core::RawGroups& groups,
                                            EntityReadContext& context) {
    const Extrusion extrusion = entityExtrusion(groups);
    if (extrusion == Extrusion::Other) {
        return std::nullopt;
    }
    auto split = splitHatch(groups);
    if (!split) {
        return std::nullopt;
    }
    HatchParts& parts = *split;
    // The fixed prefix. The first point is the elevation: its Z is a placement
    // group.
    Cursor read(parts.geometry);
    if (!read.text(100) || !point(read)) {
        return std::nullopt;
    }
    auto pattern = read.text(2);
    if (!pattern) {
        return std::nullopt;
    }
    core::Hatch hatch;
    hatch.pattern = *std::move(pattern);
    const auto solid = read.number(70);
    const core::RawGroup* associative = read.take(71);
    const auto loopCount = read.number(91);
    if (!solid || !loopCount || *loopCount < 0) {
        return std::nullopt;
    }
    hatch.solid = *solid != 0;
    // A missing 71 reads as 0, as a missing 97 in readLoop(). It is a flag:
    // any other value keeps the entity unhandled.
    if (associative != nullptr) {
        const auto flag = dxf_groups::parseInteger(associative->value);
        if (flag != 0 && flag != 1) {
            return std::nullopt;
        }
        parts.extras.specific.push_back(*associative);
    }
    for (int i = 0; i < static_cast<int>(*loopCount); ++i) {
        auto loop = readLoop(read, extrusion == Extrusion::Down);
        if (!loop) {
            return std::nullopt;
        }
        hatch.loops.push_back(std::move(*loop));
    }
    const auto islands = read.number(75);
    const auto patternType = read.number(76);
    if (!islands || !patternType) {
        return std::nullopt;
    }
    const double angle = read.number(52).value_or(0.0);
    const double scale = read.number(41).value_or(1.0);
    const double doubled = read.number(77).value_or(0.0);
    const double lineCount = read.number(78).value_or(0.0);
    hatch.islands = static_cast<core::IslandStyle>(static_cast<int>(*islands));
    hatch.patternType = static_cast<int>(*patternType);
    hatch.angle = core::reducedDegreesToRadians(angle);
    hatch.scale = scale;
    hatch.doubled = doubled != 0;
    for (int i = 0; i < static_cast<int>(lineCount); ++i) {
        const auto lineAngle = read.number(53);
        auto origin = point(read, 43, 44);
        auto offset = point(read, 45, 46);
        const auto dashCount = read.number(79);
        if (!lineAngle || !origin || !offset || !dashCount) {
            return std::nullopt;
        }
        core::PatternLine line{core::reducedDegreesToRadians(*lineAngle), *origin, *offset, {}};
        for (int dash = 0; dash < static_cast<int>(*dashCount); ++dash) {
            const auto value = read.number(49);
            if (!value) {
                return std::nullopt;
            }
            line.dashes.push_back(*value);
        }
        hatch.patternLines.push_back(std::move(line));
    }
    if (const core::RawGroup* const pixelSize = read.take(47)) {
        if (!parseNumber(trimDxf(pixelSize->value))) {
            return std::nullopt;
        }
        parts.extras.specific.push_back(*pixelSize);
    }
    const auto seedCount = read.number(98);
    if (!seedCount) {
        return std::nullopt;
    }
    for (int i = 0; i < static_cast<int>(*seedCount); ++i) {
        auto seed = point(read);
        if (!seed) {
            return std::nullopt;
        }
        hatch.seeds.push_back(extrusion == Extrusion::Down ? flipX(*seed) : *seed);
    }
    // The rest goes back as it is. What is in a 102 {…} block belongs to an
    // application and says nothing of the hatch.
    const auto own = dxf_groups::ownGroups(parts.geometry);
    for (std::size_t i = read.position(); i < parts.geometry.size(); ++i) {
        const core::RawGroup& group = parts.geometry[i];
        const bool gradient =
            group.code == 450 && parseNumber(trimDxf(group.value)).value_or(0) != 0;
        if (own[i] && (isOnlyInPlace(group.code) || gradient)) {
            return std::nullopt;
        }
        parts.extras.specific.push_back(group);
    }
    parts.extras.flippedExtrusion = extrusion == Extrusion::Down;
    parts.extras.placementAnchors = hatchAnchors(parts.body, hatch);
    if (!core::supported(hatch)) {
        return std::nullopt;
    }
    const core::ToleranceRule rule{context.units};
    for (const auto& loop : hatch.loops) {
        if (!core::isClosed(loop, rule)) {
            return std::nullopt;
        }
    }
    return core::EntityRecord{context.id, std::move(hatch), std::move(parts.extras), context.order};
}

std::string integerText(std::size_t value) {
    return std::to_string(value);
}

/// The groups of AcDbHatch, without the placement ones.
core::RawGroups subclassGroups(const core::EntityRecord& record) {
    const auto& hatch = std::get<core::Hatch>(record.entity);
    const auto& specific = record.extras.specific;
    const bool flipped = record.extras.flippedExtrusion;
    const auto own = dxf_groups::ownGroups(specific);
    core::RawGroups out;
    const auto appendSpecific = [&](int code) {
        if (const auto at = dxf_groups::firstOwn(specific, own, code)) {
            out.push_back(specific[*at]);
        }
    };
    out.push_back({100, "AcDbHatch"});
    out.push_back({10, "0"});
    out.push_back({20, "0"});
    out.push_back({2, hatch.pattern});
    out.push_back({70, hatch.solid ? "1" : "0"});
    appendSpecific(71);
    out.push_back({91, integerText(hatch.loops.size())});
    for (const auto& loop : hatch.loops) {
        out.push_back({92, std::to_string(loop.flags)});
        if (loop.polyline) {
            const bool hasBulge = writesBulges(loop);
            out.push_back({72, hasBulge ? "1" : "0"});
            out.push_back({73, "1"});
            out.push_back({93, integerText(loop.polyline->vertexCount())});
            for (const auto& vertex : loop.polyline->vertices()) {
                const core::Vec2 position = flipped ? flipX(vertex.position) : vertex.position;
                out.push_back({10, formatNumber(position.x)});
                out.push_back({20, formatNumber(position.y)});
                const double bulge = flipped ? negate(vertex.bulge) : vertex.bulge;
                // AutoCAD writes a bulge for every vertex when group 72 is set.
                if (hasBulge) {
                    out.push_back({42, formatNumber(bulge)});
                }
            }
        } else {
            out.push_back({93, integerText(loop.edges.size())});
            for (const auto& edge : loop.edges) {
                if (const auto* line = std::get_if<core::Line>(&edge.curve)) {
                    const auto start = flipped ? flipX(line->start) : line->start;
                    const auto end = flipped ? flipX(line->end) : line->end;
                    out.insert(out.end(), {{72, "1"},
                                           {10, formatNumber(start.x)},
                                           {20, formatNumber(start.y)},
                                           {11, formatNumber(end.x)},
                                           {21, formatNumber(end.y)}});
                } else {
                    const auto& arc = std::get<core::Arc>(edge.curve);
                    const auto center = flipped ? flipX(arc.center) : arc.center;
                    double start = core::radiansToDegrees(arc.startAngle);
                    double end = core::radiansToDegrees(arc.endAngle);
                    if (flipped) {
                        const double old = start;
                        start = flipDirectionDegrees(end);
                        end = flipDirectionDegrees(old);
                    }
                    out.insert(out.end(), {{72, "2"},
                                           {10, formatNumber(center.x)},
                                           {20, formatNumber(center.y)},
                                           {40, formatNumber(arc.radius)},
                                           {50, formatNumber(start)},
                                           {51, formatNumber(end)},
                                           {73, "1"}});
                }
            }
        }
        out.insert(out.end(), loop.extras.begin(), loop.extras.end());
    }
    out.push_back({75, std::to_string(static_cast<int>(hatch.islands))});
    out.push_back({76, std::to_string(hatch.patternType)});
    if (!hatch.solid) {
        out.push_back({52, formatNumber(core::radiansToDegrees(hatch.angle))});
        out.push_back({41, formatNumber(hatch.scale)});
        out.push_back({77, hatch.doubled ? "1" : "0"});
        out.push_back({78, integerText(hatch.patternLines.size())});
        for (const auto& line : hatch.patternLines) {
            out.insert(out.end(), {{53, formatNumber(core::radiansToDegrees(line.angle))},
                                   {43, formatNumber(line.origin.x)},
                                   {44, formatNumber(line.origin.y)},
                                   {45, formatNumber(line.offset.x)},
                                   {46, formatNumber(line.offset.y)},
                                   {79, integerText(line.dashes.size())}});
            for (const double dash : line.dashes) {
                out.push_back({49, formatNumber(dash)});
            }
        }
    }
    appendSpecific(47);
    out.push_back({98, integerText(hatch.seeds.size())});
    for (const auto& modelSeed : hatch.seeds) {
        const auto seed = flipped ? flipX(modelSeed) : modelSeed;
        out.push_back({10, formatNumber(seed.x)});
        out.push_back({20, formatNumber(seed.y)});
    }
    for (std::size_t i = 0; i < specific.size(); ++i) {
        if (!own[i] || (specific[i].code != 71 && specific[i].code != 47)) {
            out.push_back(specific[i]);
        }
    }
    return out;
}

void writeHatch(const core::EntityRecord& record, EntityWriteContext& context,
                core::RawGroups& out) {
    const auto& extended = record.extras.extended;
    core::RawGroups groups;
    writeEntityCommon(record, context, groups);
    const auto body = withPlacement(subclassGroups(record), record.extras);
    groups.insert(groups.end(), body.begin(), body.end());
    groups.insert(groups.end(), extended.begin(), extended.end());
    addHatchGroups(groups);
    out.insert(out.end(), groups.begin(), groups.end());
}

}  // namespace

void addHatchGroups(core::RawGroups& groups) {
    const auto own = dxf_groups::ownGroups(groups);
    const std::size_t end = groups.size();
    // The first own group `code` from the position `at` on, or `end`.
    const auto next = [&groups, &own, end](std::size_t at, int code) {
        while (at < end && (!own[at] || groups[at].code != code)) {
            ++at;
        }
        return at;
    };
    std::size_t hatch = next(0, 100);
    while (hatch < end && trimDxf(groups[hatch].value) != "AcDbHatch") {
        hatch = next(hatch + 1, 100);
    }
    const std::size_t solid = next(hatch, 70);
    std::size_t elevation = next(next(hatch, 10), 20);
    if (elevation >= solid || solid == end) {
        return;  // never, by the precondition
    }
    if (const std::size_t z = next(elevation, 30); z < solid) {
        elevation = z;
    }

    std::multimap<std::size_t, core::RawGroup> missing;  // before the group at the key
    // A component out of its place, even in the common part, is not missing:
    // entityExtrusion() has read it, and another one would change the normal.
    std::size_t at = elevation + 1;
    for (const core::RawGroup& group : core::RawGroups{{210, "0"}, {220, "0"}, {230, "1"}}) {
        if (const std::size_t found = next(0, group.code); found < end) {
            at = std::max(at, found + 1);
        } else {
            missing.insert({at, group});
        }
    }
    if (next(hatch, 71) == end) {
        missing.insert({solid + 1, {71, "0"}});
    }
    // The paths, each from its 92, go up to the island style (75).
    const std::size_t islands = next(solid, 75);
    bool counted = true;
    bool derived = false;
    for (std::size_t i = next(solid, 91); i < islands; ++i) {
        if (groups[i].code == 97) {
            counted = true;
        } else if (groups[i].code == 92) {
            if (!counted) {
                missing.insert({i, {97, "0"}});
            }
            counted = false;
            const long long flags = dxf_groups::parseInteger(groups[i].value).value_or(0);
            derived = derived || (flags & kDerivedPath) != 0;
        }
    }
    if (!counted) {
        missing.insert({islands, {97, "0"}});
    }
    if (derived && next(hatch, 47) == end) {
        missing.insert({next(islands, 98), {47, "1.0"}});
    }
    groups = withGroups(groups, missing);
}

const EntityCodec kHatchCodec{"HATCH", readHatch, writeHatch};

}  // namespace tg::io
