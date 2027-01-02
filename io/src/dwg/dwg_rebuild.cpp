// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// DWG objects filled again from their own DXF groups, to prove that the two
// ways agree (docs/adr/0062, point 16, `rebuild`).

#include "../dxf_entities.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_header_in.hpp"
#include "dwg_io.hpp"
#include "dwg_read.hpp"
#include "dwg_types.hpp"
#include "tg/io/dxf_groups.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

constexpr std::string_view kHeader = "HEADER";
constexpr std::string_view kBlockRecord = "BLOCK_RECORD";
constexpr std::string_view kMlineStyle = "MLINESTYLE";

/// The tolerance of the cases for a computed real, absolute
/// (docs/REGOLE-NUMERICHE.md, section 5).
constexpr double kComputedTolerance = 1e-9;
/// Rule N1 of the same section, for the computed points and knots of a
/// SPLINE: kBand of dwg_spline.cpp.
constexpr double kSplineBand = 0x1p-44;

// ---------------------------------------------------------------------------
// The comparison
// ---------------------------------------------------------------------------

double numberOf(const core::RawGroup& group) {
    return parseNumber(trimDxf(group.value)).value_or(0.0);
}

double largest(const core::RawGroups& groups, std::initializer_list<int> codes) {
    double size = 0.0;
    for (const auto& group : groups) {
        if (std::ranges::find(codes, group.code) != codes.end()) {
            size = std::max(size, std::abs(numberOf(group)));
        }
    }
    return size;
}

/// How far the computed reals of an object may be.
struct Tolerances {
    double points{kComputedTolerance};
    double knots{kComputedTolerance};

    [[nodiscard]] double of(int code) const {
        if (code == 10 || code == 20 || code == 30) {
            return points;
        }
        return code == 40 ? knots : kComputedTolerance;
    }
};

Tolerances tolerancesOf(std::string_view dxfName, const core::RawGroups& groups) {
    if (dxfName != "SPLINE") {
        return {};
    }
    const bool hasFit = std::ranges::find(groups, 11, &core::RawGroup::code) != groups.end();
    double lastKnot = 0.0;
    for (const auto& group : groups) {
        lastKnot = group.code == 40 ? numberOf(group) : lastKnot;
    }
    return {kSplineBand * (hasFit ? largest(groups, {11, 21, 31}) : largest(groups, {10, 20, 30})),
            kSplineBand * std::abs(lastKnot)};
}

/// The code of the first group of `original` that `rebuilt` has with another
/// value, 0 if a group is missing or there is one more, std::nullopt if they
/// are the same.
std::optional<int> firstDifference(const DescribedGroups& original, const DescribedGroups& rebuilt,
                                   const Tolerances& tolerances) {
    const std::size_t common = std::min(original.groups.size(), rebuilt.groups.size());
    for (std::size_t index = 0; index < common; ++index) {
        const core::RawGroup& wanted = original.groups[index];
        const core::RawGroup& actual = rebuilt.groups[index];
        if (wanted.code != actual.code) {
            return 0;
        }
        if (wanted.value == actual.value) {
            continue;
        }
        if (valueKind(wanted.code) != ValueKind::Real) {
            return wanted.code;
        }
        // A copied real is the same double, whatever the sign of a zero.
        const double tolerance = original.computed[index] ? tolerances.of(wanted.code) : 0.0;
        if (!(std::abs(numberOf(wanted) - numberOf(actual)) <= tolerance)) {
            return wanted.code;
        }
    }
    return original.groups.size() == rebuilt.groups.size() ? std::nullopt : std::optional{0};
}

// ---------------------------------------------------------------------------
// The names and the groups of the drawing
// ---------------------------------------------------------------------------

/// Answers as the document would: a GroupsInContext from the drawing itself.
class DrawingNames {
public:
    DrawingNames(const DecodedDrawing& drawing, const GroupsContext& context)
        : m_drawing(drawing), m_context(context) {
        for (const auto& entry : drawing.objects) {
            // A BLOCK has a name too: that of its record.
            const bool isNamed =
                entry.type->section == DxfSection::Tables || entry.type->dxfName == kMlineStyle;
            if (!isNamed || entry.object->recordName() == nullptr) {
                continue;
            }
            if (const auto name = context.nameOf(entry.handle)) {
                // Another layout can have the name of the active one.
                m_handles.try_emplace({entry.type->dxfName, folded(dxfValue(*name))}, entry.handle);
            }
        }
        if (context.modelSpace != 0) {
            m_handles[{kBlockRecord, folded("*Model_Space")}] = context.modelSpace;
        }
        if (context.paperSpace != 0) {
            m_handles[{kBlockRecord, folded("*Paper_Space")}] = context.paperSpace;
        }
    }

    [[nodiscard]] GroupsInContext context() {
        return {
            [this](std::string_view table, std::string_view name) { return handleOf(table, name); },
            [this](std::uint64_t handle) { return groupsOf(handle); }, m_context.mtextExtents,
            [this](std::uint64_t handle) {
                return rawTypeOf(handle);
            }};
    }

private:
    /// Names compare without case for ASCII letters (core::sameTableName()).
    static std::string folded(std::string_view name) {
        std::string key{name};
        std::ranges::transform(key, key.begin(), [](char character) {
            return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a')
                                                        : character;
        });
        return key;
    }

    [[nodiscard]] std::optional<std::uint64_t> handleOf(std::string_view table,
                                                        std::string_view name) const {
        const auto found = m_handles.find({table, folded(name)});
        return found == m_handles.end() ? std::nullopt : std::optional{found->second};
    }

    [[nodiscard]] const core::RawGroups* groupsOf(std::uint64_t handle) {
        const auto [cached, added] = m_groups.try_emplace(handle);
        if (added) {
            const auto entry =
                std::ranges::lower_bound(m_drawing.objects, handle, {}, &DecodedEntry::handle);
            if (entry != m_drawing.objects.end() && entry->handle == handle) {
                auto described = entry->object->groups(m_drawing.version, m_context);
                if (!described.unreadableName) {
                    auto groups = std::make_unique<core::RawGroups>();
                    groups->reserve(described.groups.size() + 1);
                    groups->push_back({0, std::string{entry->type->dxfName}});
                    std::ranges::move(described.groups, std::back_inserter(*groups));
                    cached->second = std::move(groups);
                }
            }
        }
        return cached->second.get();
    }

    [[nodiscard]] std::optional<std::string_view> rawTypeOf(std::uint64_t handle) const {
        const auto found = m_drawing.raw.find(handle);
        return found == m_drawing.raw.end() ? std::nullopt : std::optional{found->second};
    }

    const DecodedDrawing& m_drawing;
    const GroupsContext& m_context;
    std::map<std::pair<std::string_view, std::string>, std::uint64_t> m_handles;
    std::unordered_map<std::uint64_t, std::unique_ptr<core::RawGroups>> m_groups;
};

// ---------------------------------------------------------------------------
// The objects
// ---------------------------------------------------------------------------

/// Reads again an object just written; nullptr if it cannot be read.
std::unique_ptr<DecodedObject> readBack(const EncodedObject& encoded, const ObjectType& type,
                                        Version version, std::uint64_t handle) {
    const auto reader = [](const BitWriter& stream) {
        return BitReader(stream.bytes(), 0, stream.position());
    };
    auto decoded = type.decode(version, handle,
                               ObjectStreams{0,
                                             encoded.data.position() + encoded.strings.position(),
                                             reader(encoded.data),
                                             reader(encoded.strings),
                                             reader(encoded.handles),
                                             {}});
    return decoded.ok() ? std::move(decoded).value() : nullptr;
}

/// The first difference of an object filled again with its `groups`, before
/// and after it is written.
std::optional<int> rebuildObject(const DecodedEntry& entry, const DescribedGroups& groups,
                                 Version version, const GroupsContext& names,
                                 const GroupsInContext& context) {
    const auto rebuilt = entry.object->blank(version, context);
    if (rebuilt->update(groups.groups, version, context)) {
        return 0;
    }
    const Tolerances tolerances = tolerancesOf(entry.type->dxfName, groups.groups);
    if (const auto code = firstDifference(groups, rebuilt->groups(version, names), tolerances)) {
        return code;
    }
    const auto again =
        readBack(rebuilt->encode(version, entry.handle), *entry.type, version, entry.handle);
    return again == nullptr ? std::optional{0}
                            : firstDifference(groups, again->groups(version, names), tolerances);
}

RebuildReport rebuildDrawing(const DecodedDrawing& drawing, std::span<const std::string> types) {
    const auto wanted = [types](std::string_view name) {
        return types.empty() || std::ranges::find(types, name) != types.end();
    };
    RebuildReport report;
    if (wanted(kHeader)) {
        if (const auto variables = rebuildHeader(drawing.header, drawing.context)) {
            report.compared[std::string{kHeader}] = 1;
            for (const std::string& variable : *variables) {
                report.differences.push_back({0, variable, 0});
            }
        } else {
            report.missing[std::string{kHeader}] = 1;
        }
    }
    GroupsContext context = drawing.context;
    context.markComputed = true;
    DrawingNames names{drawing, context};
    const GroupsInContext groupsIn = names.context();
    for (const DecodedEntry& entry : drawing.objects) {
        const std::string name{entry.type->dxfName};
        if (!wanted(name)) {
            continue;
        }
        if (!entry.type->ready) {
            ++report.missing[name];
            continue;
        }
        const DescribedGroups groups = entry.object->groups(drawing.version, context);
        if (groups.unreadableName) {
            continue;  // it has no groups: the object stays raw
        }
        ++report.compared[name];
        if (const auto code = rebuildObject(entry, groups, drawing.version, context, groupsIn)) {
            report.differences.push_back({entry.handle, name, *code});
        }
    }
    return report;
}

}  // namespace

Result<RebuildReport> rebuildDwg(std::string_view bytes, std::span<const std::string> types) {
    return rebuildDwg(bytes, types, objectTypes());
}

Result<RebuildReport> rebuildDwg(std::string_view bytes, std::span<const std::string> types,
                                 std::span<const ObjectType> registry) {
    RebuildReport report;
    if (auto error = withDecodedDrawing(bytes, registry, [&](const DecodedDrawing& drawing) {
            report = rebuildDrawing(drawing, types);
        })) {
        return *std::move(error);
    }
    return report;
}

}  // namespace tg::io::dwg
