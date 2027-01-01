// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp DwgObjectReader.cs (4ef6c6a) and LibreDWG dwg.spec (0.15, a8f182c).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

#include "dwg_common.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tg::io::dwg {

struct LineEntity {
    CommonEntity common;
    bool zeroZ{true};
    Point3 start{};
    Point3 end{};
    double thickness{};
    Point3 normal{0, 0, 1};
    friend bool operator==(const LineEntity&, const LineEntity&) = default;
};

struct CircleEntity {
    CommonEntity common;
    Point3 center{};
    double radius{1};
    double thickness{};
    Point3 normal{0, 0, 1};
    friend bool operator==(const CircleEntity&, const CircleEntity&) = default;
};

struct ArcEntity : CircleEntity {
    double startAngle{};
    double endAngle{};
    friend bool operator==(const ArcEntity&, const ArcEntity&) = default;
};

struct PointEntity {
    CommonEntity common;
    Point3 point{};
    double thickness{};
    Point3 normal{0, 0, 1};
    double xAxisAngle{};
    friend bool operator==(const PointEntity&, const PointEntity&) = default;
};

struct SolidEntity {
    CommonEntity common;
    double thickness{};
    double elevation{};
    std::array<Point2, 4> corners{};
    Point3 normal{0, 0, 1};
    friend bool operator==(const SolidEntity&, const SolidEntity&) = default;
};

struct FaceEntity {
    CommonEntity common;
    bool noFlags{true};
    bool zeroZ{true};
    std::array<Point3, 4> corners{};
    std::int16_t invisibleEdges{};
    friend bool operator==(const FaceEntity&, const FaceEntity&) = default;
};

struct RayEntity {
    CommonEntity common;
    Point3 point{};
    Point3 direction{1, 0, 0};
    friend bool operator==(const RayEntity&, const RayEntity&) = default;
};

struct XlineEntity : RayEntity {
    friend bool operator==(const XlineEntity&, const XlineEntity&) = default;
};

struct LwPolylineEntity {
    static constexpr int kNormal = 1;
    static constexpr int kThickness = 2;
    static constexpr int kConstantWidth = 4;
    static constexpr int kElevation = 8;
    static constexpr int kBulges = 16;
    static constexpr int kWidths = 32;
    static constexpr int kPlinegen = 256;
    static constexpr int kClosed = 512;
    static constexpr int kVertexIds = 1024;

    CommonEntity common;
    std::int16_t flags{};
    double constantWidth{};
    double elevation{};
    double thickness{};
    Point3 normal{0, 0, 1};
    std::int32_t vertexCount{};
    std::int32_t bulgeCount{};
    std::int32_t idCount{};
    std::int32_t widthCount{};
    std::vector<Point2> vertices;
    std::vector<double> bulges;
    std::vector<std::int32_t> ids;
    std::vector<std::array<double, 2>> widths;
    friend bool operator==(const LwPolylineEntity&, const LwPolylineEntity&) = default;
};

struct EllipseEntity {
    CommonEntity common;
    Point3 center{};
    Point3 majorAxis{};
    Point3 normal{0, 0, 1};
    double ratio{1};
    double start{};
    double end{};
    friend bool operator==(const EllipseEntity&, const EllipseEntity&) = default;
};

// What GroupsIn cannot match (dwg_groups_in.hpp).

inline void fromGroups(LineEntity& line, GroupsReader& groups) {
    // With zeroZ the two Z are only in the DXF.
    const auto isZero = [&groups](const core::RawGroup* z) {
        return z == nullptr || groups.real(*z) == 0.0;
    };
    const bool startsAtZero = isZero(groups.first(30, "AcDbLine"));
    const bool endsAtZero = isZero(groups.first(31, "AcDbLine"));
    line.zeroZ = line.zeroZ && startsAtZero && endsAtZero;
}

inline void fromGroups(CircleEntity& /*circle*/, GroupsReader& /*groups*/) {}

inline void fromGroups(ArcEntity& arc, GroupsReader& groups) {
    groups.setAngle(arc.startAngle, groups.first(50, "AcDbArc"));
    groups.setAngle(arc.endAngle, groups.first(51, "AcDbArc"));
}

namespace detail {

inline constexpr Point3 kDefaultNormal{0, 0, 1};

[[nodiscard]] double angleInDegrees(double radians);
[[nodiscard]] bool hasExtrusion(const Point3& normal);
[[nodiscard]] Point3 ellipseDxfNormal(const Point3& normal);

template <class Io>
void simpleThickness(Io& io, double& thickness) {
    io.onlyIf(thickness != 0.0);
    io.bt(thickness, 39);
}

template <class Io>
void simpleExtrusion(Io& io, Point3& normal) {
    io.onlyIf(hasExtrusion(normal));
    io.be(normal, 210);
}

}  // namespace detail

template <class Io>
void describe(Io& io, LineEntity& line) {
    describe(io, line.common);
    io.subclass("AcDbLine");
    io.b(line.zeroZ, kNoDxf);
    io.beginOrder();
    for (Dxf axis = 0; axis < 3; ++axis) {
        const auto i = static_cast<std::size_t>(axis);
        const Dxf start = static_cast<Dxf>(10 + 10 * axis);
        const Dxf end = static_cast<Dxf>(start + 1);
        io.rank(1);
        if (axis == 2 && line.zeroZ) {
            io.dxfOnly(start, 0.0);
            io.rank(2);
            io.dxfOnly(end, 0.0);
        } else {
            io.rd(line.start[i], start);
            io.rank(2);
            io.dd(line.end[i], line.start[i], end);
        }
    }
    io.rank(0);
    detail::simpleThickness(io, line.thickness);
    io.rank(3);
    detail::simpleExtrusion(io, line.normal);
    io.endOrder();
}

template <class Io>
void describe(Io& io, CircleEntity& circle) {
    describe(io, circle.common);
    io.subclass("AcDbCircle");
    io.beginOrder();
    io.rank(1);
    io.bd3(circle.center, 10);
    io.bd(circle.radius, 40);
    io.rank(0);
    detail::simpleThickness(io, circle.thickness);
    io.rank(2);
    detail::simpleExtrusion(io, circle.normal);
    io.endOrder();
}

template <class Io>
void describe(Io& io, ArcEntity& arc) {
    describe(io, static_cast<CircleEntity&>(arc));
    io.subclass("AcDbArc");
    io.bd(arc.startAngle, kNoDxf);
    io.bd(arc.endAngle, kNoDxf);
    io.dxfOnly(50, [&arc] { return detail::angleInDegrees(arc.startAngle); });
    io.dxfOnly(51, [&arc] { return detail::angleInDegrees(arc.endAngle); });
}

template <class Io>
void describe(Io& io, PointEntity& point) {
    describe(io, point.common);
    io.subclass("AcDbPoint");
    io.bd3(point.point, 10);
    detail::simpleThickness(io, point.thickness);
    detail::simpleExtrusion(io, point.normal);
    io.bd(point.xAxisAngle, kNoDxf);
    io.onlyIf(point.xAxisAngle != 0.0);
    io.dxfOnly(50, [&point] { return detail::angleInDegrees(point.xAxisAngle); });
}

template <class Io>
void describe(Io& io, SolidEntity& solid) {
    describe(io, solid.common);
    io.subclass("AcDbTrace");
    io.beginOrder();
    io.rank(1);
    detail::simpleThickness(io, solid.thickness);
    io.bd(solid.elevation, kNoDxf);
    io.rank(0);
    for (Dxf corner = 0; corner < 4; ++corner) {
        io.rd2(solid.corners[static_cast<std::size_t>(corner)], static_cast<Dxf>(10 + corner));
        io.dxfOnly(static_cast<Dxf>(30 + corner), solid.elevation);
    }
    io.rank(2);
    detail::simpleExtrusion(io, solid.normal);
    io.endOrder();
}

template <class Io>
void describe(Io& io, FaceEntity& face) {
    describe(io, face.common);
    io.subclass("AcDbFace");
    io.b(face.noFlags, kNoDxf);
    io.b(face.zeroZ, kNoDxf);
    auto& first = face.corners.front();
    io.rd(first[0], 10);
    io.rd(first[1], 20);
    if (face.zeroZ) {
        io.dxfOnly(30, 0.0);
    } else {
        io.rd(first[2], 30);
    }
    for (std::size_t i = 1; i < face.corners.size(); ++i) {
        auto& current = face.corners[i];
        const auto& previous = face.corners[i - 1];
        // The first Z is implicit when zeroZ is set.
        const double previousZ = i == 1 && face.zeroZ ? 0.0 : previous[2];
        const auto corner = static_cast<Dxf>(i);
        io.dd(current[0], previous[0], static_cast<Dxf>(10 + corner));
        io.dd(current[1], previous[1], static_cast<Dxf>(20 + corner));
        io.dd(current[2], previousZ, static_cast<Dxf>(30 + corner));
    }
    if (!face.noFlags) {
        io.onlyIf(face.invisibleEdges != 0);
        io.bs(face.invisibleEdges, 70);
    }
}

template <class Io>
void describe(Io& io, RayEntity& ray, const char* subclass = "AcDbRay") {
    describe(io, ray.common);
    io.subclass(subclass);
    io.bd3(ray.point, 10);
    io.bd3(ray.direction, 11);
}

template <class Io>
void describe(Io& io, XlineEntity& line) {
    describe(io, static_cast<RayEntity&>(line), "AcDbXline");
}

template <class Io>
void describe(Io& io, LwPolylineEntity& polyline) {
    using Polyline = LwPolylineEntity;
    describe(io, polyline.common);
    io.subclass("AcDbPolyline");
    io.bs(polyline.flags, kNoDxf);
    if ((polyline.flags & Polyline::kConstantWidth) != 0) {
        io.bd(polyline.constantWidth, kNoDxf);
    }
    if ((polyline.flags & Polyline::kElevation) != 0) {
        io.bd(polyline.elevation, kNoDxf);
    }
    if ((polyline.flags & Polyline::kThickness) != 0) {
        io.bd(polyline.thickness, kNoDxf);
    }
    if ((polyline.flags & Polyline::kNormal) != 0) {
        io.bd3(polyline.normal, kNoDxf);
    }
    io.bl(polyline.vertexCount, 90);
    if ((polyline.flags & Polyline::kBulges) != 0) {
        io.bl(polyline.bulgeCount, kNoDxf);
    }
    if ((polyline.flags & Polyline::kVertexIds) != 0) {
        io.bl(polyline.idCount, kNoDxf);
    }
    if ((polyline.flags & Polyline::kWidths) != 0) {
        io.bl(polyline.widthCount, kNoDxf);
    }

    if constexpr (std::same_as<Io, GroupsOut>) {
        const int flags = ((polyline.flags & Polyline::kClosed) != 0 ? 1 : 0) |
                          ((polyline.flags & Polyline::kPlinegen) != 0 ? 128 : 0);
        io.dxfOnly(70, flags);
        io.onlyIf(polyline.constantWidth != 0.0 || polyline.widths.empty());
        io.dxfOnly(43, polyline.constantWidth);
        io.onlyIf(polyline.elevation != 0.0);
        io.dxfOnly(38, polyline.elevation);
        io.onlyIf(polyline.thickness != 0.0);
        io.dxfOnly(39, polyline.thickness);
        // DWG stores separate arrays. DXF writes these fields with each vertex.
        for (std::size_t i = 0; i < polyline.vertices.size(); ++i) {
            io.rd2(polyline.vertices[i], 10);
            if (i < polyline.widths.size()) {
                const auto& widths = polyline.widths[i];
                if (widths[0] != 0.0 || widths[1] != 0.0) {
                    io.dxfOnly(40, widths[0]);
                    io.dxfOnly(41, widths[1]);
                }
            }
            if (i < polyline.bulges.size() && polyline.bulges[i] != 0.0) {
                io.dxfOnly(42, polyline.bulges[i]);
            }
            if (i < polyline.ids.size()) {
                io.dxfOnly(91, polyline.ids[i]);
            }
        }
        io.onlyIf(detail::hasExtrusion(polyline.normal));
        io.bd3(polyline.normal, 210);
    } else {
        // The first pair is raw; every subsequent pair needs at least four bits.
        io.resize(polyline.vertices, polyline.vertexCount, Stream::Data, 4);
        if (!polyline.vertices.empty()) {
            io.rd2(polyline.vertices.front(), kNoDxf);
        }
        for (std::size_t i = 1; i < polyline.vertices.size(); ++i) {
            io.dd(polyline.vertices[i][0], polyline.vertices[i - 1][0], kNoDxf);
            io.dd(polyline.vertices[i][1], polyline.vertices[i - 1][1], kNoDxf);
        }
        io.resize(polyline.bulges, polyline.bulgeCount, Stream::Data, 2);
        for (auto& bulge : polyline.bulges) {
            io.bd(bulge, kNoDxf);
        }
        io.resize(polyline.ids, polyline.idCount, Stream::Data, 2);
        for (auto& id : polyline.ids) {
            io.bl(id, kNoDxf);
        }
        io.resize(polyline.widths, polyline.widthCount, Stream::Data, 4);
        for (auto& widths : polyline.widths) {
            io.bd2(widths, kNoDxf);
        }
    }
}

template <class Io>
void describe(Io& io, EllipseEntity& ellipse) {
    describe(io, ellipse.common);
    io.subclass("AcDbEllipse");
    // All three vectors are in WCS, including when the normal is -Z.
    io.bd3(ellipse.center, 10);
    io.bd3(ellipse.majorAxis, 11);
    if constexpr (std::same_as<Io, GroupsOut>) {
        auto normal = detail::ellipseDxfNormal(ellipse.normal);
        io.bd3(normal, 210);
    } else {
        io.bd3(ellipse.normal, 210);
    }
    io.bd(ellipse.ratio, 40);
    io.bd(ellipse.start, 41);
    io.bd(ellipse.end, 42);
}

}  // namespace tg::io::dwg
