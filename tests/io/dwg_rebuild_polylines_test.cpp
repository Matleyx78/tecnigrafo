// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_groups_in.hpp"
#include "dwg/dwg_new_objects.hpp"
#include "dwg/dwg_polylines.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "dxf_entities.hpp"
#include "tg/core/document.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/file_access.hpp"
#include "tg/io/io.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Rebuilding DWG heavy polylines and meshes (PT11).
namespace tg::io::dwg {
namespace {

using core::RawGroup;
using core::RawGroups;
using testing::objectOf;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};
constexpr std::uint64_t kLayer = 0x10;
constexpr std::uint64_t kModelSpace = 0x1F;
constexpr std::uint64_t kHandle = 0x30;
constexpr std::uint64_t kParent = 0x50;
constexpr std::uint64_t kMaterial = 0x70;

// ---------------------------------------------------------------------------
// Objects of the tests
// ---------------------------------------------------------------------------

/// A drawing with the layer 0 and, if `parent` is not empty, a POLYLINE.
struct Around {
    RawGroups parent;
    std::map<std::uint64_t, RawGroups> others;  ///< the other objects

    [[nodiscard]] GroupsInContext in() const {
        GroupsInContext context;
        context.handleOf = [](std::string_view table,
                              std::string_view name) -> std::optional<std::uint64_t> {
            if (table == "LAYER" && name == "0") {
                return kLayer;
            }
            return table == "BLOCK_RECORD" && name == "*Model_Space" ? std::optional{kModelSpace}
                                                                     : std::nullopt;
        };
        context.groupsOf = [this](std::uint64_t handle) -> const RawGroups* {
            if (handle == kParent) {
                return parent.empty() ? nullptr : &parent;
            }
            const auto found = others.find(handle);
            return found == others.end() ? nullptr : &found->second;
        };
        return context;
    }

    [[nodiscard]] GroupsContext out() const {
        GroupsContext context;
        context.nameOf = [](std::uint64_t handle) {
            return handle == kLayer ? std::optional<std::string>{"0"} : std::nullopt;
        };
        context.modelSpace = kModelSpace;
        context.isByLayerMaterial = [this](std::uint64_t handle) {
            const auto found = others.find(handle);
            return found != others.end() &&
                   std::ranges::find(found->second, RawGroup{1, "ByLayer"}) != found->second.end();
        };
        context.polylineWidths = [this](std::uint64_t handle) -> std::optional<PolylineWidths> {
            if (handle != kParent || parent.empty()) {
                return std::nullopt;
            }
            const auto width = [this](int code) {
                const auto found = std::ranges::find(parent, code, &RawGroup::code);
                return found == parent.end() ? 0.0 : std::stod(found->value);
            };
            return PolylineWidths{width(40), width(41)};
        };
        return context;
    }
};

RawGroups joined(RawGroups first, const RawGroups& second) {
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

/// A POLYLINE of the model space: `own` are the groups after the 20.
RawGroups polylineGroups(const char* subclass, const RawGroups& own) {
    return joined({{5, "30"},
                   {330, "1F"},
                   {100, "AcDbEntity"},
                   {8, "0"},
                   {100, subclass},
                   {66, "1"},
                   {10, "0.0"},
                   {20, "0.0"}},
                  own);
}

/// A VERTEX of kParent: `own` are the groups after the position, and
/// `color` those of AcDbEntity after the layer.
RawGroups vertexGroups(const RawGroups& subclasses, const RawGroups& own,
                       const RawGroups& color = {}) {
    RawGroups groups =
        joined({{5, "30"}, {330, "50"}, {100, "AcDbEntity"}, {8, "0"}}, joined(color, subclasses));
    return joined(joined(std::move(groups), {{10, "1.0"}, {20, "2.0"}, {30, "3.0"}}), own);
}

RawGroups flatVertex(const RawGroups& own) {
    return vertexGroups({{100, "AcDbVertex"}, {100, "AcDb2dVertex"}}, own);
}

RawGroups faceGroups(const RawGroups& own, const RawGroups& color = {}) {
    RawGroups groups =
        joined({{5, "30"}, {330, "50"}, {100, "AcDbEntity"}, {8, "0"}}, joined(color, {}));
    return joined(
        joined(std::move(groups), {{100, "AcDbFaceRecord"}, {10, "0.0"}, {20, "0.0"}, {30, "0.0"}}),
        own);
}

Around around(const RawGroups& widths = {}) {
    return {joined({{0, "POLYLINE"}, {5, "50"}, {100, "AcDb2dPolyline"}}, widths), {}};
}

/// The references to the vertices 60, 61... and to their SEQEND.
EntitySequence sequence(std::size_t size) {
    constexpr std::uint8_t kHardOwner = 3;
    constexpr std::uint64_t kFirst = 0x60;
    EntitySequence vertices;
    for (std::size_t index = 0; index < size; ++index) {
        vertices.members.push_back({kHardOwner, kFirst + index});
    }
    vertices.end = {kHardOwner, 0x90};
    return vertices;
}

template <class T>
T withVertices(std::size_t size = 2) {
    T polyline;
    polyline.vertices = sequence(size);
    return polyline;
}

template <class T>
std::optional<std::string> fill(T& object, const RawGroups& groups, Version version,
                                const Around& drawing) {
    const GroupsInContext context = drawing.in();
    return fillFields(detail::describedFields(object), groups, version, context);
}

/// The object that its bits give.
template <class T>
T reread(const T& object, Version version) {
    const auto bits = objectOf(kHandle, 0, object, version);
    BitReader data{bits.data.bytes(), 0, bits.data.position()};
    BitReader strings{bits.strings.bytes(), 0, bits.strings.position()};
    BitReader handles{bits.handles.bytes(), 0, bits.handles.position()};
    auto read = decodeObject<T>(version, kHandle, data, strings, handles);
    EXPECT_TRUE(read.ok()) << read.error().message;
    EXPECT_EQ(data.remaining() + strings.remaining() + handles.remaining(), 0U);
    return read.ok() ? std::move(read).value() : T{};
}

/// Fills the object, and its bits must give the same groups again.
template <class T>
void expectKept(T& object, const RawGroups& groups, Version version,
                const Around& drawing = around()) {
    ASSERT_EQ(fill(object, groups, version, drawing), std::nullopt);
    EXPECT_EQ(objectGroups(reread(object, version), version, drawing.out()).groups, groups);
}

template <class Test>
void inEveryVersion(const Test& test) {
    for (const Version version : kVersions) {
        SCOPED_TRACE(static_cast<int>(version));
        test(version);
    }
}

// ---------------------------------------------------------------------------
// The drawings of AutoCAD
// ---------------------------------------------------------------------------

constexpr std::array kDrawings{"dwg-polilinee-2010",      "dwg-polilinee-2013",
                               "dwg-polilinee-2018",      "dwg-polilinee-reti-2010",
                               "dwg-polilinee-reti-2013", "dwg-polilinee-reti-2018"};

std::string drawingBytes(const char* name) {
    DiskFiles files;
    auto bytes = files.read(std::string{TG_DWG_WRITE_TEST_SOURCES "/"} + name);
    EXPECT_TRUE(bytes.ok()) << name;
    return bytes.ok() ? std::move(bytes).value() : std::string{};
}

TEST(DwgRebuildPolylines, TheDrawingsOfAutoCadAreTheSame) {
    const std::vector<std::string> types{"POLYLINE", "VERTEX"};
    for (const char* name : kDrawings) {
        SCOPED_TRACE(name);
        const auto report = tg::io::rebuildDwg(drawingBytes(name), types);
        ASSERT_TRUE(report.ok()) << report.error().message;
        EXPECT_TRUE(report.value().missing.empty());
        EXPECT_TRUE(report.value().differences.empty());
        EXPECT_EQ(report.value().compared.size(), types.size());
    }
}

/// The names and the groups of a whole drawing.
class WholeDrawing {
public:
    explicit WholeDrawing(const DecodedDrawing& drawing) : m_drawing(&drawing) {
        for (const auto& entry : drawing.objects) {
            if (entry.type->section == DxfSection::Tables &&
                entry.object->recordName() != nullptr) {
                m_records.try_emplace({entry.type->dxfName, *entry.object->recordName()},
                                      entry.handle);
            }
            m_objects[entry.handle] =
                joined({{0, std::string{entry.type->dxfName}}},
                       entry.object->groups(drawing.version, drawing.context).groups);
        }
        // Every layout has the same name in its record.
        m_records[{"BLOCK_RECORD", "*Model_Space"}] = drawing.context.modelSpace;
    }

    [[nodiscard]] GroupsInContext in() const {
        GroupsInContext context;
        context.handleOf = [this](std::string_view table,
                                  std::string_view name) -> std::optional<std::uint64_t> {
            for (const auto& [record, handle] : m_records) {
                if (record.first == table && core::sameTableName(record.second, name)) {
                    return handle;
                }
            }
            return std::nullopt;
        };
        context.groupsOf = [this](std::uint64_t handle) -> const RawGroups* {
            const auto found = m_objects.find(handle);
            return found == m_objects.end() ? nullptr : &found->second;
        };
        return context;
    }

    /// A new object with the groups of an object of AutoCAD has its bits.
    /// False if the object is not a T.
    template <class T>
    [[nodiscard]] bool fillsNew(const DecodedEntry& entry, FixedType type) const {
        if (entry.type->fixed != type) {
            return false;
        }
        SCOPED_TRACE(entry.handle);
        const Version version = m_drawing->version;
        const auto reader = [](const BitWriter& stream) {
            return BitReader{stream.bytes(), 0, stream.position()};
        };
        const auto stored = entry.object->encode(version, entry.handle);
        BitReader data = reader(stored.data);
        BitReader strings = reader(stored.strings);
        BitReader handles = reader(stored.handles);
        auto read = decodeObject<T>(version, entry.handle, data, strings, handles);
        EXPECT_TRUE(read.ok());
        if (!read.ok()) {
            return true;
        }
        T original = std::move(read).value();
        const RawGroups groups = entry.object->groups(version, m_drawing->context).groups;
        EXPECT_EQ(typeToWrite(objectTypes(), entry.type->dxfName, groups), entry.type);

        T created;
        if constexpr (requires { created.vertices; }) {
            created.vertices = original.vertices;
        }
        const GroupsInContext context = in();
        EXPECT_EQ(fillFields(detail::describedFields(created), groups, version, context),
                  std::nullopt);
        // AutoCAD writes the owner relative to the vertex: both are valid.
        original.common.object.owner.code = created.common.object.owner.code;
        // What its bits say of the material, and the DXF does not.
        const auto written = reread(created, version).common;
        EXPECT_EQ(written.materialFlags, original.common.materialFlags);
        EXPECT_EQ(written.material, original.common.material);
        if constexpr (requires { original.tangent; }) {
            // From the radians to the degrees and back.
            EXPECT_NEAR(created.tangent, original.tangent, 1e-12);
            created.tangent = original.tangent;
        }
        const auto wanted = objectOf(entry.handle, 0, original, version);
        const auto actual = objectOf(entry.handle, 0, created, version);
        const auto same = [](const BitWriter& left, const BitWriter& right) {
            return left.position() == right.position() &&
                   std::ranges::equal(left.bytes(), right.bytes());
        };
        EXPECT_TRUE(same(wanted.data, actual.data));
        EXPECT_TRUE(same(wanted.strings, actual.strings));
        EXPECT_TRUE(same(wanted.handles, actual.handles));
        return true;
    }

private:
    const DecodedDrawing* m_drawing;
    std::map<std::pair<std::string_view, std::string>, std::uint64_t> m_records;
    std::map<std::uint64_t, RawGroups> m_objects;
};

TEST(DwgRebuildPolylines, NewObjectsHaveTheBitsOfAutoCad) {
    std::map<FixedType, int> filled;
    for (const char* name : kDrawings) {
        SCOPED_TRACE(name);
        const std::string bytes = drawingBytes(name);
        const auto error =
            withDecodedDrawing(bytes, objectTypes(), [&](const DecodedDrawing& drawing) {
                const WholeDrawing whole{drawing};
                for (const auto& entry : drawing.objects) {
                    if (whole.fillsNew<Polyline2dEntity>(entry, FixedType::Polyline2d) ||
                        whole.fillsNew<Polyline3dEntity>(entry, FixedType::Polyline3d) ||
                        whole.fillsNew<PolyfaceEntity>(entry, FixedType::PolylinePface) ||
                        whole.fillsNew<PolygonMeshEntity>(entry, FixedType::PolylineMesh) ||
                        whole.fillsNew<Vertex2dEntity>(entry, FixedType::Vertex2d) ||
                        whole.fillsNew<Vertex3dEntity>(entry, FixedType::Vertex3d) ||
                        whole.fillsNew<MeshVertexEntity>(entry, FixedType::VertexMesh) ||
                        whole.fillsNew<PolyfaceVertexEntity>(entry, FixedType::VertexPface) ||
                        whole.fillsNew<FaceVertexEntity>(entry, FixedType::VertexPfaceFace)) {
                        ++filled[*entry.type->fixed];
                    }
                }
            });
        EXPECT_FALSE(error.has_value());
    }
    EXPECT_EQ(filled.size(), 9U);  // every type of the family is in the drawings
}

// ---------------------------------------------------------------------------
// The type
// ---------------------------------------------------------------------------

TEST(DwgRebuildPolylines, TheFlagsChooseTheType) {
    const auto typeOf = [](std::string_view name, const char* flags) -> std::optional<FixedType> {
        const RawGroups groups =
            flags == nullptr ? RawGroups{{5, "30"}} : RawGroups{{5, "30"}, {70, flags}};
        const auto* const type = typeToWrite(objectTypes(), name, groups);
        return type == nullptr ? std::nullopt : type->fixed;
    };
    for (const char* flags : {static_cast<const char*>(nullptr), "0", "1", "5", "     2", "128"}) {
        EXPECT_EQ(typeOf("POLYLINE", flags), FixedType::Polyline2d);
    }
    for (const char* flags : {"8", "9", "12"}) {
        EXPECT_EQ(typeOf("POLYLINE", flags), FixedType::Polyline3d);
    }
    for (const char* flags : {"16", "21", "52"}) {
        EXPECT_EQ(typeOf("POLYLINE", flags), FixedType::PolylineMesh);
    }
    EXPECT_EQ(typeOf("POLYLINE", "64"), FixedType::PolylinePface);

    for (const char* flags : {static_cast<const char*>(nullptr), "0", "1", "2", "8", "16"}) {
        EXPECT_EQ(typeOf("VERTEX", flags), FixedType::Vertex2d);
    }
    for (const char* flags : {"32", "40", "48"}) {
        EXPECT_EQ(typeOf("VERTEX", flags), FixedType::Vertex3d);
    }
    for (const char* flags : {"64", "72", "80"}) {
        EXPECT_EQ(typeOf("VERTEX", flags), FixedType::VertexMesh);
    }
    EXPECT_EQ(typeOf("VERTEX", "192"), FixedType::VertexPface);
    EXPECT_EQ(typeOf("VERTEX", "128"), FixedType::VertexPfaceFace);
}

// ---------------------------------------------------------------------------
// The polylines
// ---------------------------------------------------------------------------

TEST(DwgRebuildPolylines, FlatPolylineChangesAndLosesEachComputedGroup) {
    const auto groups = [](const RawGroups& own) {
        return polylineGroups("AcDb2dPolyline", own);
    };
    inEveryVersion([&](Version version) {
        auto polyline = withVertices<Polyline2dEntity>();
        expectKept(polyline,
                   groups({{30, "1.5"},
                           {39, "2.0"},
                           {70, "5"},
                           {40, "0.3"},
                           {41, "0.5"},
                           {75, "6"},
                           {210, "0.0"},
                           {220, "0.0"},
                           {230, "-1.0"}}),
                   version);
        EXPECT_EQ(polyline.flags, 5);
        EXPECT_EQ(polyline.curveType, 6);
        expectKept(
            polyline,
            groups({{30, "1.5"}, {39, "-3.0"}, {70, "132"}, {40, "0.7"}, {41, "0.9"}, {75, "5"}}),
            version);
        expectKept(polyline, groups({{30, "0.0"}}), version);
        EXPECT_EQ(polyline.flags, 0);
        EXPECT_EQ(polyline.curveType, 0);
        EXPECT_EQ(polyline.normal, (Point3{0, 0, 1}));
    });
    auto polyline = withVertices<Polyline2dEntity>();
    EXPECT_EQ(fill(polyline, groups({{40, "-1.0"}}), Version::AC1032, around()),
              "a width is negative");
}

TEST(DwgRebuildPolylines, SpatialPolylineSplitsTheFlagsInTwoBytes) {
    using Polyline = Polyline3dEntity;
    const auto groups = [](const RawGroups& own) {
        return polylineGroups("AcDb3dPolyline", joined({{30, "0.0"}}, own));
    };
    inEveryVersion([&](Version version) {
        auto polyline = withVertices<Polyline>();
        constexpr std::uint8_t kUnknownBit = 0x80;  // only in the DWG
        polyline.splineFlags = kUnknownBit;
        polyline.closureFlags = kUnknownBit;
        expectKept(polyline, groups({{70, "9"}}), version);
        EXPECT_EQ(polyline.closureFlags, kUnknownBit | Polyline::kClosed);
        EXPECT_EQ(polyline.splineFlags, kUnknownBit);
        expectKept(polyline, groups({{70, "13"}, {75, "6"}}), version);
        EXPECT_EQ(polyline.splineFlags, kUnknownBit | Polyline::kCubicSpline);
        expectKept(polyline, groups({{70, "12"}, {75, "5"}}), version);
        EXPECT_EQ(polyline.closureFlags, kUnknownBit);
        EXPECT_EQ(polyline.splineFlags, kUnknownBit | Polyline::kQuadraticSpline);
        expectKept(polyline, groups({{70, "8"}}), version);
        EXPECT_EQ(polyline.splineFlags, kUnknownBit);
    });
    // The bits have no place for these: nothing is lost in silence.
    const auto failure = [&](const RawGroups& own) {
        auto polyline = withVertices<Polyline>();
        return fill(polyline, groups(own), Version::AC1032, around());
    };
    EXPECT_EQ(failure({{70, "12"}, {75, "8"}}), "the value \"8\" of group 75 cannot be kept");
    EXPECT_EQ(failure({{70, "12"}}), "the value \"12\" of group 70 cannot be kept");
    EXPECT_EQ(failure({{70, "8"}, {75, "5"}}), "the value \"8\" of group 70 cannot be kept");
    EXPECT_EQ(failure({{70, "136"}}), "the value \"136\" of group 70 cannot be kept");
}

TEST(DwgRebuildPolylines, PolygonMeshAndPolyfaceKeepTheirSizesAndFlags) {
    const auto mesh = [](const RawGroups& own) {
        return polylineGroups("AcDbPolygonMesh", joined({{30, "0.0"}}, own));
    };
    const auto polyface = [](const RawGroups& own) {
        return polylineGroups("AcDbPolyFaceMesh", joined({{30, "0.0"}}, own));
    };
    inEveryVersion([&](Version version) {
        auto polyline = withVertices<PolygonMeshEntity>();
        expectKept(polyline,
                   mesh({{70, "52"}, {71, "4"}, {72, "5"}, {73, "7"}, {74, "9"}, {75, "8"}}),
                   version);
        EXPECT_EQ(polyline.flags, 52);
        EXPECT_EQ(polyline.curveType, 8);
        expectKept(polyline,
                   mesh({{70, "21"}, {71, "4"}, {72, "6"}, {73, "7"}, {74, "9"}, {75, "6"}}),
                   version);
        expectKept(polyline, mesh({{70, "16"}, {71, "4"}, {72, "6"}}), version);
        EXPECT_EQ(polyline.curveType, 0);
        EXPECT_EQ(reread(polyline, version).flags, 16);
        // A mesh without its bit in the DWG keeps it out, also when the 70
        // changes: the DXF does not tell.
        polyline.flags = 1;
        expectKept(polyline, mesh({{70, "17"}, {71, "4"}, {72, "6"}}), version);
        EXPECT_EQ(reread(polyline, version).flags, 1);
        expectKept(polyline, mesh({{70, "16"}, {71, "4"}, {72, "6"}}), version);
        EXPECT_EQ(reread(polyline, version).flags, 0);
        expectKept(polyline, mesh({{70, "48"}, {71, "4"}, {72, "6"}}), version);
        EXPECT_EQ(reread(polyline, version).flags, 32);

        auto faces = withVertices<PolyfaceEntity>();
        expectKept(faces, polyface({{70, "64"}, {71, "5"}, {72, "2"}}), version);
        expectKept(faces, polyface({{70, "64"}, {71, "7"}, {72, "3"}}), version);
    });
    auto polyline = withVertices<PolygonMeshEntity>();
    EXPECT_EQ(fill(polyline, mesh({{70, "1"}}), Version::AC1032, around()),
              "the value \"1\" of group 70 cannot be kept");
    auto faces = withVertices<PolyfaceEntity>();
    EXPECT_EQ(fill(faces, polyface({{70, "65"}}), Version::AC1032, around()),
              "the value \"65\" of group 70 cannot be kept");
}

template <class T>
void expectVertexLists(const RawGroups& groups, Version version) {
    auto polyline = withVertices<T>(3);
    for (const std::size_t size : {3U, 4U, 2U, 0U}) {
        SCOPED_TRACE(size);
        polyline.vertices.members = sequence(size).members;  // the count is the old one
        expectKept(polyline, groups, version);
        const T read = reread(polyline, version);
        EXPECT_EQ(read.vertices.count, static_cast<std::int32_t>(size));
        EXPECT_EQ(read.vertices.members, sequence(size).members);
        EXPECT_EQ(read.vertices.end, sequence(size).end);
    }
}

TEST(DwgRebuildPolylines, TheVerticesAreThoseThatTheCallerGives) {
    const auto flat = polylineGroups("AcDb2dPolyline", {{30, "0.0"}});
    inEveryVersion([&](Version version) {
        expectVertexLists<Polyline2dEntity>(flat, version);
        expectVertexLists<Polyline3dEntity>(
            polylineGroups("AcDb3dPolyline", {{30, "0.0"}, {70, "8"}}), version);
        expectVertexLists<PolygonMeshEntity>(
            polylineGroups("AcDbPolygonMesh", {{30, "0.0"}, {70, "16"}, {71, "2"}, {72, "2"}}),
            version);
        expectVertexLists<PolyfaceEntity>(
            polylineGroups("AcDbPolyFaceMesh", {{30, "0.0"}, {70, "64"}, {71, "3"}, {72, "1"}}),
            version);
    });
    // Without them the DWG would have a reference to the handle 0.
    const auto* const type = typeToWrite(objectTypes(), "POLYLINE", flat);
    ASSERT_NE(type, nullptr);
    const Around drawing = around();
    const auto error = type->create()->update(flat, Version::AC1032, drawing.in());
    EXPECT_EQ(error ? error->message : std::string{},
              "POLYLINE 30: its vertices and their SEQEND are not known");
}

// ---------------------------------------------------------------------------
// The vertices
// ---------------------------------------------------------------------------

TEST(DwgRebuildPolylines, TheWidthsOfAVertexComeFromItsPolyline) {
    const Around wide = around({{40, "0.3"}, {41, "0.5"}});
    inEveryVersion([&](Version version) {
        Vertex2dEntity vertex;
        const auto expectWidths = [&](const RawGroups& own, const Around& drawing, double start,
                                      double end) {
            expectKept(vertex, flatVertex(own), version, drawing);
            EXPECT_EQ(vertex.startWidth, start);
            EXPECT_EQ(vertex.endWidth, end);
        };
        expectWidths({}, wide, 0.3, 0.5);
        expectWidths({{40, "0.7"}}, wide, 0.7, 0.5);
        expectWidths({{41, "0.7"}}, wide, 0.3, 0.7);
        expectWidths({{40, "0.7"}, {41, "0.9"}}, wide, 0.7, 0.9);
        expectWidths({{40, "0.0"}}, wide, 0.0, 0.5);
        // Two equal widths are one negative number, but not two zeros.
        expectWidths({{40, "0.7"}, {41, "0.7"}}, wide, -0.7, 0.0);
        expectWidths({{40, "0.5"}}, wide, -0.5, 0.0);
        expectWidths({{40, "0.0"}, {41, "0.0"}}, wide, 0.0, 0.0);
        // The polyline changes, and the groups of the vertex do not.
        expectWidths({}, around({{40, "0.4"}, {41, "0.4"}}), -0.4, 0.0);
        expectWidths({}, around(), 0.0, 0.0);
        // Equal widths that the DWG has as two numbers keep their bits.
        vertex.startWidth = 0.7;
        vertex.endWidth = 0.7;
        expectWidths({{40, "0.7"}, {41, "0.7"}}, wide, 0.7, 0.7);
    });
}

TEST(DwgRebuildPolylines, AVertexNeedsItsPolylineOnlyForTheWidthsThatAreNotThere) {
    const Around nothing;
    Vertex2dEntity vertex;
    expectKept(vertex, flatVertex({{40, "0.2"}, {41, "0.3"}}), Version::AC1032, nothing);
    const std::string unknown = "its widths are those of its POLYLINE, which is not known";
    EXPECT_EQ(fill(vertex, flatVertex({{40, "0.2"}}), Version::AC1032, nothing), unknown);
    const Around other{{{0, "INSERT"}, {5, "50"}, {41, "2.0"}}, {}};
    EXPECT_EQ(fill(vertex, flatVertex({}), Version::AC1032, other), unknown);
    EXPECT_EQ(fill(vertex, flatVertex({{40, "-0.2"}, {41, "0.3"}}), Version::AC1032, nothing),
              "a width is negative");
}

TEST(DwgRebuildPolylines, FlatVertexChangesAndLosesItsFlagsTangentAndId) {
    inEveryVersion([&](Version version) {
        Vertex2dEntity vertex;
        expectKept(vertex, flatVertex({{42, "0.5"}, {70, "2"}, {50, "90.0"}, {91, "7"}}), version);
        EXPECT_EQ(vertex.flags, 2);
        EXPECT_EQ(vertex.id, 7);
        expectKept(vertex, flatVertex({{42, "-0.5"}, {70, "1"}, {50, "180.0"}, {91, "-8"}}),
                   version);
        expectKept(vertex, flatVertex({{70, "2"}, {50, "0.0"}}), version);
        expectKept(vertex, flatVertex({{70, "16"}}), version);
        expectKept(vertex, flatVertex({}), version);
        EXPECT_EQ(vertex.flags, 0);
        EXPECT_EQ(vertex.tangent, 0.0);
        EXPECT_EQ(vertex.id, 0);
    });
    Vertex2dEntity vertex;
    EXPECT_EQ(fill(vertex, flatVertex({{70, "256"}}), Version::AC1032, around()),
              "group 70 has the wrong value \"256\"");
}

TEST(DwgRebuildPolylines, TheOtherVerticesChangeTheirFlags) {
    const auto groups = [](const char* subclass, const char* flags) {
        return vertexGroups({{100, "AcDbVertex"}, {100, subclass}}, {{70, flags}});
    };
    inEveryVersion([&](Version version) {
        Vertex3dEntity spatial;
        expectKept(spatial, groups("AcDb3dPolylineVertex", "32"), version);
        expectKept(spatial, groups("AcDb3dPolylineVertex", "48"), version);
        MeshVertexEntity mesh;
        expectKept(mesh, groups("AcDbPolygonMeshVertex", "64"), version);
        expectKept(mesh, groups("AcDbPolygonMeshVertex", "80"), version);
        PolyfaceVertexEntity polyface;
        expectKept(polyface, groups("AcDbPolyFaceMeshVertex", "192"), version);
        EXPECT_EQ(polyface.flags, 192);
    });
}

TEST(DwgRebuildPolylines, AFaceKeepsItsHiddenEdgesAndItsColour) {
    inEveryVersion([&](Version version) {
        FaceVertexEntity face;
        expectKept(
            face,
            faceGroups({{70, "128"}, {71, "1"}, {72, "-2"}, {73, "3"}, {74, "-4"}}, {{62, "3"}}),
            version);
        EXPECT_EQ(face.indices, (std::array<std::int16_t, 4>{1, -2, 3, -4}));
        // A triangle, with a true colour.
        expectKept(face,
                   faceGroups({{70, "128"}, {71, "-1"}, {72, "2"}, {73, "5"}},
                              {{62, "1"}, {420, "16711680"}}),
                   version);
        EXPECT_EQ(face.indices, (std::array<std::int16_t, 4>{-1, 2, 5, 0}));
        expectKept(face, faceGroups({{70, "128"}, {71, "1"}, {72, "2"}, {73, "0"}}), version);
    });
    FaceVertexEntity face;
    EXPECT_EQ(fill(face, faceGroups({{70, "129"}, {71, "1"}}), Version::AC1032, around()),
              "the value \"129\" of group 70 cannot be kept");
}

/// A drawing with a material: the way to it is the LAYOUT of the model space.
/// The layer 0 has neither a material nor a plot style.
Around withMaterial(const char* name) {
    Around drawing = around();
    drawing.others = {
        {kModelSpace,
         {{0, "BLOCK_RECORD"},
          {5, "1F"},
          {330, "1"},
          {100, "AcDbSymbolTableRecord"},
          {100, "AcDbBlockTableRecord"},
          {2, "*Model_Space"},
          {340, "22"}}},
        {0x22,
         {{0, "LAYOUT"},
          {5, "22"},
          {102, "{ACAD_REACTORS"},
          {330, "99"},
          {102, "}"},
          {330, "1A"},
          {100, "AcDbPlotSettings"},
          {100, "AcDbLayout"},
          {330, "1F"}}},
        {kLayer,
         {{0, "LAYER"},
          {5, "10"},
          {330, "2"},
          {100, "AcDbSymbolTableRecord"},
          {100, "AcDbLayerTableRecord"},
          {2, "0"},
          {390, "0"},
          {347, "0"}}},
        {0x1A, {{0, "DICTIONARY"}, {5, "1A"}, {330, "C"}, {100, "AcDbDictionary"}}},
        {0xC,
         {{0, "DICTIONARY"},
          {5, "C"},
          {330, "0"},
          {100, "AcDbDictionary"},
          {3, "ACAD_LAYOUT"},
          {350, "1A"},
          {3, "ACAD_MATERIAL"},
          {350, "6A"},
          {3, "ACAD_PLOTSTYLENAME"},
          {350, "E"}}},
        {0xE, {{0, "ACDBDICTIONARYWDFLT"}, {5, "E"}, {330, "C"}, {100, "AcDbDictionary"}}},
        {0xF, {{0, "ACDBPLACEHOLDER"}, {5, "F"}, {330, "E"}}},
        {0x71, {{0, "MATERIAL"}, {5, "71"}, {330, "6A"}, {100, "AcDbMaterial"}, {1, "Global"}}},
        {0x6A,
         {{0, "DICTIONARY"},
          {5, "6A"},
          {330, "C"},
          {100, "AcDbDictionary"},
          {3, "Global"},
          {350, "71"},
          {3, name},
          {350, "70"}}},
        {kMaterial, {{0, "MATERIAL"}, {5, "70"}, {330, "6A"}, {100, "AcDbMaterial"}, {1, name}}},
    };
    return drawing;
}

/// The drawing with the material ByLayer, where the model space does not name
/// its LAYOUT: what leads to the material is a group of the layer 0.
Around withoutLayout(const RawGroup& ofLayer) {
    Around drawing = withMaterial("ByLayer");
    const auto set = [&drawing](std::uint64_t handle, const RawGroup& group) {
        RawGroups& record = drawing.others.at(handle);
        const auto found = std::ranges::find(record, group.code, &RawGroup::code);
        ASSERT_NE(found, record.end());
        found->value = group.value;
    };
    set(kModelSpace, {340, "0"});
    set(kLayer, ofLayer);
    return drawing;
}

/// The material of a new vertex or face of a polyface.
template <class T>
void expectNewMaterial(const RawGroups& groups) {
    const Around byLayer = withMaterial("ByLayer");
    const Handle material{5, kMaterial};
    inEveryVersion([&](Version version) {
        const auto written = [&](T object, const Around& drawing) {
            expectKept(object, groups, version, drawing);
            return reread(object, version).common;
        };
        const auto created = written(T{}, byLayer);
        const bool by2010 = version == Version::AC1024;
        EXPECT_EQ(created.materialFlags,
                  by2010 ? CommonEntity::kWithHandle : CommonEntity::kByLayer);
        EXPECT_EQ(created.material, by2010 ? material : Handle{});
        // The material Global of the layer 0, or its plot style, is enough.
        for (const RawGroup& ofLayer : {RawGroup{347, "71"}, RawGroup{390, "F"}}) {
            SCOPED_TRACE(ofLayer.code);
            const auto found = written(T{}, withoutLayout(ofLayer));
            EXPECT_EQ(found.materialFlags, created.materialFlags);
            EXPECT_EQ(found.material, created.material);
        }
        // A drawing without it has only the flag.
        EXPECT_EQ(written(T{}, withMaterial("Steel")).materialFlags, CommonEntity::kByLayer);
        EXPECT_EQ(written(T{}, around()).materialFlags, CommonEntity::kByLayer);
        // An object of a DWG keeps the form of its bits, in every version.
        T flagged;
        flagged.common.object.handle = {0, kHandle};
        EXPECT_EQ(written(flagged, byLayer).materialFlags, CommonEntity::kByLayer);
        flagged.common.materialFlags = CommonEntity::kWithHandle;
        flagged.common.material = material;
        EXPECT_EQ(written(flagged, byLayer).material, material);
    });
}

TEST(DwgRebuildPolylines, ANewVertexOfAPolyfaceHasTheMaterialOfItsVersion) {
    expectNewMaterial<PolyfaceVertexEntity>(
        vertexGroups({{100, "AcDbVertex"}, {100, "AcDbPolyFaceMeshVertex"}}, {{70, "192"}}));
    expectNewMaterial<FaceVertexEntity>(faceGroups({{70, "128"}, {71, "1"}, {72, "2"}, {73, "3"}}));
    // A material in the groups is the one of the vertex.
    FaceVertexEntity face;
    const Around steel = withMaterial("Steel");
    expectKept(face, faceGroups({{70, "128"}, {71, "1"}, {72, "2"}, {73, "3"}}, {{347, "70"}}),
               Version::AC1024, steel);
    EXPECT_EQ(face.common.material, (Handle{5, kMaterial}));
}

/// An empty DXF whose block records do not name a LAYOUT, completed for the
/// DWG (PT6).
GroupFile completedWithoutLayouts() {
    const auto written = writeDxf(core::Document{}, DxfVersion::R2018);
    EXPECT_TRUE(written.ok());
    auto read = readGroups(written.ok() ? written.value() : std::string{});
    EXPECT_TRUE(read.ok());
    if (!read.ok()) {
        return {};
    }
    GroupFile file = std::move(read).value();
    std::string_view type;
    std::uint64_t last = 0;
    for (RawGroup& group : file.groups) {
        if (group.code == 0) {
            type = group.value;
        } else if (group.code == 340 && type == "BLOCK_RECORD") {
            group.value = "0";
        } else if (group.code == 5 || group.code == 105) {
            last = std::max(last, parseHandle(group.value).value_or(0));
        }
    }
    NewHandles handles{last + 1};
    completeDrawing(file, handles);
    return file;
}

/// The names and the groups of a DXF.
class DxfObjects {
public:
    explicit DxfObjects(const GroupFile& file) {
        for (auto start = file.groups.begin(); start != file.groups.end();) {
            const auto next = std::ranges::find(start + 1, file.groups.end(), 0, &RawGroup::code);
            const auto handle = std::ranges::find(start, next, 5, &RawGroup::code);
            if (handle != next) {
                m_objects[parseHandle(handle->value).value_or(0)] = RawGroups(start, next);
            }
            start = next;
        }
    }

    /// The object of a type whose first group `code` is `name`, or 0.
    [[nodiscard]] std::uint64_t find(std::string_view type, int code, std::string_view name) const {
        for (const auto& [handle, groups] : m_objects) {
            const auto found = std::ranges::find(groups, code, &RawGroup::code);
            if (groups.front().value == type && found != groups.end() &&
                core::sameTableName(found->value, name)) {
                return handle;
            }
        }
        return 0;
    }

    [[nodiscard]] const RawGroups* groups(std::uint64_t handle) const {
        const auto found = m_objects.find(handle);
        return found == m_objects.end() ? nullptr : &found->second;
    }

    [[nodiscard]] GroupsInContext in() const {
        GroupsInContext context;
        context.handleOf = [this](std::string_view table,
                                  std::string_view name) -> std::optional<std::uint64_t> {
            const std::uint64_t handle = find(table, 2, name);
            return handle == 0 ? std::nullopt : std::optional{handle};
        };
        context.groupsOf = [this](std::uint64_t handle) {
            return groups(handle);
        };
        return context;
    }

private:
    std::map<std::uint64_t, RawGroups> m_objects;
};

template <class T>
void expectMaterialIn2010(const RawGroups& groups, const DxfObjects& drawing) {
    const std::uint64_t material = drawing.find("MATERIAL", 1, "ByLayer");
    ASSERT_NE(material, 0U);
    T object;
    const GroupsInContext context = drawing.in();
    ASSERT_EQ(fillFields(detail::describedFields(object), groups, Version::AC1024, context),
              std::nullopt);
    const auto written = reread(object, Version::AC1024).common;
    EXPECT_EQ(written.materialFlags, CommonEntity::kWithHandle);
    EXPECT_EQ(written.material, (Handle{5, material}));
}

TEST(DwgRebuildPolylines, ADxfWithoutLayoutsGivesItsMaterialToANewPolyface) {
    const DxfObjects drawing{completedWithoutLayouts()};
    const RawGroups* const space = drawing.groups(drawing.find("BLOCK_RECORD", 2, "*Model_Space"));
    ASSERT_NE(space, nullptr);
    ASSERT_NE(std::ranges::find(*space, RawGroup{340, "0"}), space->end());
    expectMaterialIn2010<PolyfaceVertexEntity>(
        vertexGroups({{100, "AcDbVertex"}, {100, "AcDbPolyFaceMeshVertex"}}, {{70, "192"}}),
        drawing);
    expectMaterialIn2010<FaceVertexEntity>(
        faceGroups({{70, "128"}, {71, "1"}, {72, "2"}, {73, "3"}}), drawing);
}

}  // namespace
}  // namespace tg::io::dwg
