// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dxf_entity_common.hpp"
#include "dxf_extrusion.hpp"
#include "tg/core/spline.hpp"
#include "tg/io/dxf_groups.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>

namespace tg::io {
namespace {

struct PointParts {
    std::optional<double> x;
    std::optional<double> y;
    std::optional<double> z;
};

bool addCoordinate(std::vector<PointParts>& points, int component, std::string_view text) {
    const auto value = parseNumber(trimDxf(text));
    if (!value) {
        return false;
    }
    if (component == 0) {
        if (!points.empty() && (!points.back().y || !points.back().z)) {
            return false;
        }
        points.push_back({value, std::nullopt, std::nullopt});
        return true;
    }
    if (points.empty()) {
        return false;
    }
    auto& part = component == 1 ? points.back().y : points.back().z;
    if (part) {
        return false;
    }
    part = value;
    return true;
}

bool complete(const std::vector<PointParts>& points) {
    return std::ranges::all_of(points, [](const PointParts& p) { return p.x && p.y && p.z; });
}

bool singleNumber(const core::RawGroup& group, std::optional<double>& destination) {
    const auto value = parseNumber(trimDxf(group.value));
    if (!value || destination) {
        return false;
    }
    destination = value;
    return true;
}

std::optional<core::EntityRecord> readSpline(const core::RawGroups& groups,
                                             EntityReadContext& context) {
    auto parts = splitEntityGroups(groups);
    core::Spline spline;
    std::optional<double> flags;
    std::optional<double> degree;
    std::optional<double> knotCount;
    std::optional<double> controlCount;
    std::optional<double> fitCount;
    std::optional<double> knotTolerance;
    std::optional<double> controlTolerance;
    std::optional<double> fitTolerance;
    std::vector<PointParts> controlPoints;
    std::vector<PointParts> fitPoints;
    std::vector<PointParts> startTangent;
    std::vector<PointParts> endTangent;
    std::array<std::optional<double>, 3> normal;
    bool inSpline = false;
    bool sawSpline = false;

    for (const auto& group : groups) {
        if (group.code == 1001) {
            break;
        }
        if (group.code == 100) {
            const std::string_view subclass = trimDxf(group.value);
            const bool marker = subclass == "AcDbSpline";
            if (subclass != "AcDbEntity" && !marker) {
                // Placement groups are split from geometry before the modeled groups are
                // removed. An unknown subclass could own groups with the same codes, so
                // preserve the complete entity as raw data.
                return std::nullopt;
            }
            if (inSpline || (marker && sawSpline)) {
                // A second subclass cannot be modeled without losing its marker and any
                // groups whose codes SPLINE also owns. Keep the whole entity raw.
                return std::nullopt;
            }
            inSpline = marker;
            sawSpline = sawSpline || marker;
            continue;
        }
        if (!inSpline) {
            continue;
        }
        const int code = group.code;
        if (code == 70 && !singleNumber(group, flags)) {
            return std::nullopt;
        }
        if (code == 71 && !singleNumber(group, degree)) {
            return std::nullopt;
        }
        if (code == 72 && !singleNumber(group, knotCount)) {
            return std::nullopt;
        }
        if (code == 73 && !singleNumber(group, controlCount)) {
            return std::nullopt;
        }
        if (code == 74 && !singleNumber(group, fitCount)) {
            return std::nullopt;
        }
        if (code == 42 && !singleNumber(group, knotTolerance)) {
            return std::nullopt;
        }
        if (code == 43 && !singleNumber(group, controlTolerance)) {
            return std::nullopt;
        }
        if (code == 44 && !singleNumber(group, fitTolerance)) {
            return std::nullopt;
        }
        if (code == 40 || code == 41) {
            const auto value = parseNumber(trimDxf(group.value));
            if (!value) {
                return std::nullopt;
            }
            (code == 40 ? spline.knots : spline.weights).push_back(*value);
        }
        if (code >= 10 && code <= 33) {
            std::vector<PointParts>* target = nullptr;
            int component = -1;
            if (code == 10 || code == 20 || code == 30) {
                target = &controlPoints;
                component = code / 10 - 1;
            } else if (code == 11 || code == 21 || code == 31) {
                target = &fitPoints;
                component = (code - 1) / 10 - 1;
            } else if (code == 12 || code == 22 || code == 32) {
                target = &startTangent;
                component = (code - 2) / 10 - 1;
            } else if (code == 13 || code == 23 || code == 33) {
                target = &endTangent;
                component = (code - 3) / 10 - 1;
            }
            if (target != nullptr && !addCoordinate(*target, component, group.value)) {
                return std::nullopt;
            }
        }
        if (code == 210 || code == 220 || code == 230) {
            const auto value = parseNumber(trimDxf(group.value));
            const auto index = static_cast<std::size_t>(code / 10 - 21);
            if (!value || normal.at(index)) {
                return std::nullopt;
            }
            normal.at(index) = value;
        }
    }

    const auto integer = [](const std::optional<double>& value) {
        return value && std::isfinite(*value) && *value == std::floor(*value) && *value >= 0.0;
    };
    if (!sawSpline || !integer(flags) || !integer(degree) || !integer(knotCount) ||
        !integer(controlCount) || !integer(fitCount) || !knotTolerance || !controlTolerance ||
        !complete(controlPoints) || !complete(fitPoints) || !complete(startTangent) ||
        !complete(endTangent) || startTangent.size() > 1 || endTangent.size() > 1) {
        return std::nullopt;
    }
    const bool hasNormal = normal[0] || normal[1] || normal[2];
    if (hasNormal && !(normal[0] == 0.0 && normal[1] == 0.0 && normal[2] == 1.0)) {
        return std::nullopt;
    }
    if (static_cast<std::size_t>(knotCount.value_or(0.0)) != spline.knots.size() ||
        static_cast<std::size_t>(controlCount.value_or(0.0)) != controlPoints.size() ||
        static_cast<std::size_t>(fitCount.value_or(0.0)) != fitPoints.size() ||
        (!spline.weights.empty() && spline.weights.size() != controlPoints.size())) {
        return std::nullopt;
    }
    std::optional<double> commonZ;
    const auto appendPoints = [&commonZ](const std::vector<PointParts>& source,
                                         std::vector<core::Vec2>& destination) {
        for (const auto& point : source) {
            if (!commonZ) {
                commonZ = point.z;
            }
            if (*point.z != *commonZ) {
                return false;
            }
            destination.emplace_back(*point.x, *point.y);
        }
        return true;
    };
    if (!appendPoints(controlPoints, spline.controlPoints) ||
        !appendPoints(fitPoints, spline.fitPoints)) {
        return std::nullopt;
    }
    const auto tangent = [](const std::vector<PointParts>& value) -> std::optional<core::Vec2> {
        if (value.empty()) {
            return std::nullopt;
        }
        if (*value.front().z != 0.0) {
            return std::nullopt;
        }
        return core::Vec2{*value.front().x, *value.front().y};
    };
    spline.startTangent = tangent(startTangent);
    spline.endTangent = tangent(endTangent);
    if ((!startTangent.empty() && !spline.startTangent) ||
        (!endTangent.empty() && !spline.endTangent)) {
        return std::nullopt;
    }
    spline.flags = static_cast<std::uint32_t>(flags.value_or(0.0));
    spline.degree = static_cast<int>(degree.value_or(0.0));
    spline.knotTolerance = *knotTolerance;
    spline.controlTolerance = *controlTolerance;
    spline.fitTolerance = fitTolerance;
    spline.z = commonZ.value_or(0.0);
    if (!core::supported(spline)) {
        return std::nullopt;
    }

    constexpr std::array kModeled{70, 71, 72, 73, 74, 42, 43, 44, 40,
                                  41, 10, 20, 11, 21, 12, 22, 13, 23};
    bool ownSubclass = false;
    std::erase_if(parts.geometry, [&ownSubclass, &kModeled](const core::RawGroup& group) {
        if (group.code == 100 && trimDxf(group.value) == "AcDbSpline") {
            ownSubclass = true;
            return true;
        }
        return ownSubclass && std::ranges::find(kModeled, group.code) != kModeled.end();
    });
    std::erase_if(parts.extras.placement, [](const core::RawGroup& group) {
        return group.code == 30 || group.code == 31 || group.code == 32 || group.code == 33;
    });
    parts.extras.specific.insert(parts.extras.specific.end(), parts.geometry.begin(),
                                 parts.geometry.end());
    return core::EntityRecord{context.id, std::move(spline), std::move(parts.extras),
                              context.order};
}

void writePoint(std::int16_t xCode, const core::Vec2& point, double z, core::RawGroups& out) {
    out.push_back({xCode, formatNumber(point.x)});
    out.push_back({static_cast<std::int16_t>(xCode + 10), formatNumber(point.y)});
    out.push_back({static_cast<std::int16_t>(xCode + 20), formatNumber(z)});
}

/// True for the fit points of a closed spline without the closing point, as
/// core::FitInput has them: the DXF of AutoCAD repeats the first point after
/// the others (S6 of autocad-spline-passaggi, A8 of dwg-spline). The curve
/// must go from that point back to it, the same doubles. A spline read from a
/// DXF that leaves the point out, which AutoCAD never does, gets it too.
bool lacksClosingFitPoint(const core::Spline& spline) {
    constexpr std::uint32_t kClosedFit = core::kSplineClosed | core::kSplineFitMethod;
    return (spline.flags & kClosedFit) == kClosedFit && !spline.fitPoints.empty() &&
           spline.fitPoints.front() != spline.fitPoints.back() &&
           spline.fitPoints.front() == spline.controlPoints.front() &&
           spline.fitPoints.front() == spline.controlPoints.back();
}

void writeSpline(const core::EntityRecord& record, EntityWriteContext& context,
                 core::RawGroups& out) {
    core::Spline spline = std::get<core::Spline>(record.entity);
    constexpr std::uint32_t kClosedPeriodicFit =
        core::kSplineClosed | core::kSplinePeriodic | 2048U;
    const bool omitFit =
        spline.fitByTecnigrafo ||
        (spline.flags & (core::kSplineKnotsSquareRoot | core::kSplineKnotsUniform)) != 0 ||
        (spline.flags & kClosedPeriodicFit) == kClosedPeriodicFit;
    if (omitFit) {
        spline.fitPoints.clear();
        spline.startTangent.reset();
        spline.endTangent.reset();
        spline.fitTolerance.reset();
    } else if (lacksClosingFitPoint(spline)) {
        const core::Vec2 closing = spline.fitPoints.front();
        spline.fitPoints.push_back(closing);
    }
    writeEntityCommon(record, context, out);
    const std::size_t from = out.size();
    out.push_back({100, "AcDbSpline"});
    const bool readWithoutNormal =
        !record.extras.empty() &&
        std::ranges::none_of(record.extras.placement, [](const core::RawGroup& group) {
            return group.code == 210 || group.code == 220 || group.code == 230;
        });
    if (!readWithoutNormal) {
        if (record.extras.placement.empty()) {
            out.insert(out.end(), {{210, "0"}, {220, "0"}, {230, "1"}});
        } else {
            constexpr std::array kNormalCodes{210, 220, 230};
            writePlacement(record.extras, kNormalCodes, out);
        }
    }
    constexpr std::array kElevationAndThickness{38, 39};
    writePlacement(record.extras, kElevationAndThickness, out);
    out.push_back({70, std::to_string(spline.flags)});
    out.push_back({71, std::to_string(spline.degree)});
    out.push_back({72, std::to_string(spline.knots.size())});
    out.push_back({73, std::to_string(spline.controlPoints.size())});
    out.push_back({74, std::to_string(spline.fitPoints.size())});
    out.push_back({42, formatNumber(spline.knotTolerance)});
    out.push_back({43, formatNumber(spline.controlTolerance)});
    if (spline.fitTolerance) {
        out.push_back({44, formatNumber(*spline.fitTolerance)});
    }
    if (spline.startTangent) {
        writePoint(12, *spline.startTangent, 0.0, out);
    }
    if (spline.endTangent) {
        writePoint(13, *spline.endTangent, 0.0, out);
    }
    for (const double knot : spline.knots) {
        out.push_back({40, formatNumber(knot)});
    }
    for (std::size_t i = 0; i < spline.controlPoints.size(); ++i) {
        writePoint(10, spline.controlPoints[i], spline.z, out);
        if (!spline.weights.empty()) {
            out.push_back({41, formatNumber(spline.weights[i])});
        }
    }
    for (const auto& point : spline.fitPoints) {
        writePoint(11, point, spline.z, out);
    }
    writeEntityTail(record.extras, out);
    restorePlacement(record.extras, from, out);
}

}  // namespace

const EntityCodec kSplineCodec{"SPLINE", readSpline, writeSpline};

}  // namespace tg::io
