// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs
// (readCommonData, readCommonEntityData, readCommonNonEntityData, readEntityMode,
// readReactorsAndDictionaryHandle, readExtendedData, readXrefDependantBit).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/common_entity_data.spec,
// src/common_entity_handle_data.spec, src/common_object_handle_data.spec,
// src/spec.h (COMMON_TABLE_FLAGS), src/decode.c (dwg_decode_eed_data).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

// The common data of objects, entities and table records (PT9, point 3),
// described like the types (dwg_describe.hpp). Only AC1024 and later.

#include "dwg_bits.hpp"
#include "dwg_describe.hpp"
#include "tg/io/result.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io::dwg {

// ---------------------------------------------------------------------------
// Extended data (XDATA, groups 1001-1071)
// ---------------------------------------------------------------------------

/// One item of the extended data: a byte code (the DXF group minus 1000) and
/// its value; only the member of the code is used.
struct XdataItem {
    static constexpr std::uint8_t kString = 0;  ///< 1000, UTF-16 in the DWG
    static constexpr std::uint8_t kBrace = 2;   ///< 1002, "{" or "}"
    static constexpr std::uint8_t kLayer = 3;   ///< 1003, a layer by handle
    static constexpr std::uint8_t kBinary = 4;  ///< 1004
    static constexpr std::uint8_t kHandle = 5;  ///< 1005
    static constexpr std::uint8_t kPoint = 10;  ///< 1010
    static constexpr std::uint8_t kWorldPoint = 11;
    static constexpr std::uint8_t kDisplacement = 12;
    static constexpr std::uint8_t kDirection = 13;  ///< 1013, the last point code
    static constexpr std::uint8_t kReal = 40;       ///< 1040
    static constexpr std::uint8_t kDistance = 41;
    static constexpr std::uint8_t kScale = 42;  ///< 1042, the last real code
    static constexpr std::uint8_t kShort = 70;  ///< 1070
    static constexpr std::uint8_t kLong = 71;   ///< 1071

    std::uint8_t code{kString};
    std::string text;                 ///< kString, WTF-8 (dwg_io.hpp, toWtf8)
    bool closing{false};              ///< kBrace: false "{", true "}"
    std::uint64_t handle{0};          ///< kLayer, kHandle
    std::vector<std::uint8_t> bytes;  ///< kBinary, at most 255
    Point3 point{};                   ///< kPoint to kDirection
    double real{0.0};                 ///< kReal to kScale
    std::int16_t shortValue{0};       ///< kShort
    std::int32_t longValue{0};        ///< kLong

    friend bool operator==(const XdataItem&, const XdataItem&) = default;
};

/// The extended data of one application.
struct XdataApp {
    Handle application;  ///< the APPID record (1001 is its name)
    std::vector<XdataItem> items;

    friend bool operator==(const XdataApp&, const XdataApp&) = default;
};

/// The extended data of an object, application by application, as in the
/// file.
using Xdata = std::vector<XdataApp>;

/// Reads the extended data from the data stream: per application a BS
/// size in bytes (0 ends the list), the application handle and the items,
/// which must fill the size exactly. Codes other than those of XdataItem
/// are refused (the object then stays raw). The reals are given as read:
/// BitIn refuses those that are not finite.
[[nodiscard]] Result<Xdata> readXdata(BitReader& data, std::uint64_t objectHandle);

/// The bytes that the items of an application take.
[[nodiscard]] std::size_t xdataBytes(const XdataApp& app);

/// What the size of the extended data of an application can say.
inline constexpr std::size_t kHighestXdataBytes = 32767;

/// Writes what readXdata reads. Precondition: every application has items,
/// which fit in kHighestXdataBytes, a string in 65535 UTF-16 units and a
/// binary chunk in 255 bytes.
void writeXdata(BitWriter& data, const Xdata& xdata, std::uint64_t objectHandle);

// ---------------------------------------------------------------------------
// Common data
// ---------------------------------------------------------------------------

/// The common data of every object.
struct CommonObject {
    Handle handle;  ///< 5 (105 for DIMSTYLE), in the data stream
    Xdata xdata;    ///< 1001-1071, after every other group
    Handle owner;   ///< 330; an entity has it only in mode 0
    std::int32_t reactorCount{0};
    std::vector<Handle> reactors;  ///< 102 {ACAD_REACTORS, 330…, 102 }
    bool noXdictionary{true};
    Handle xdictionary;     ///< 102 {ACAD_XDICTIONARY, 360, 102 }
    bool hasDsData{false};  ///< since AC1027: binary data in AcDsPrototype

    friend bool operator==(const CommonObject&, const CommonObject&) = default;
};

/// The common data of every entity, after those of every object.
struct CommonEntity {
    /// The entity modes (`entmode`): with an owner handle, in the paper
    /// space (*Paper_Space), in the model space.
    static constexpr std::uint8_t kOwned = 0;
    static constexpr std::uint8_t kPaperSpace = 1;
    static constexpr std::uint8_t kModelSpace = 2;
    /// The linetype, material and plot style flags: by layer, by block,
    /// continuous (or the default of the dictionary), a handle.
    static constexpr std::uint8_t kByLayer = 0;
    static constexpr std::uint8_t kByBlock = 1;
    static constexpr std::uint8_t kContinuous = 2;
    static constexpr std::uint8_t kWithHandle = 3;
    /// The lineweight indices that mean ByLayer: 29, and 28 that AutoCAD
    /// writes for VERTEX and SEQEND (LibreDWG, common_entity_handle_data.spec).
    static constexpr std::uint8_t kLineweightByLayer = 29;
    static constexpr std::uint8_t kLineweightByLayerToo = 28;
    /// The only bit of `invisible` that hides the entity.
    static constexpr std::int16_t kInvisibleBit = 1;

    CommonObject object;
    bool hasGraphics{false};
    std::uint64_t graphicsSize{0};       ///< 160, in bytes
    std::vector<std::uint8_t> graphics;  ///< 310: the proxy graphics
    std::uint8_t mode{kModelSpace};      ///< 67 1 in paper space; says the 330
    EnColor color{256, 0, 0};            ///< 62, 420, 440; ByLayer
    Handle colorBook;                    ///< 430 is its name (a DBCOLOR)
    double linetypeScale{1.0};           ///< 48
    Handle layer;                        ///< 8 is its name
    std::uint8_t linetypeFlags{kByLayer};
    Handle linetype;  ///< 6 is its name, with kWithHandle
    std::uint8_t materialFlags{kByLayer};
    /// 347, with kWithHandle; the DXF leaves out the one named ByLayer.
    Handle material;
    std::uint8_t shadowFlags{0};  ///< 284
    std::uint8_t plotStyleFlags{kByLayer};
    Handle plotStyle;  ///< 390, with kWithHandle; else 380 if not ByLayer
    bool hasFullVisualStyle{false};
    bool hasFaceVisualStyle{false};
    bool hasEdgeVisualStyle{false};
    Handle fullVisualStyle;                       ///< 348
    Handle faceVisualStyle;                       ///< no DXF group known: DWG only
    Handle edgeVisualStyle;                       ///< no DXF group known: DWG only
    std::int16_t invisible{0};                    ///< bit 0 gives 60 1; the rest is DWG only
    std::uint8_t lineweight{kLineweightByLayer};  ///< 370, as an index

    friend bool operator==(const CommonEntity&, const CommonEntity&) = default;
};

/// The common data of every table record, after those of every object.
struct CommonTableRecord {
    /// The bit of xrefIndex that says "dependent on an xref", and the bit of
    /// group 70 that says it.
    static constexpr std::int16_t kXrefDependentIndexBit = 0x100;
    static constexpr int kXrefDependentFlag = 16;

    CommonObject object;
    std::string name;           ///< 2
    std::int16_t xrefIndex{0};  ///< the xref index plus 1, with the dependent bit
    Handle xref;                ///< the block record of the xref, DWG only

    /// The bits of group 70 that the common data give; the type adds its
    /// own.
    [[nodiscard]] int flags70() const {
        return (xrefIndex & kXrefDependentIndexBit) != 0 ? kXrefDependentFlag : 0;
    }

    /// Takes from group 70 the bits of flags70(); the type takes its own.
    void setFlags70(int flags) {
        if (flags70() != (flags & kXrefDependentFlag)) {
            xrefIndex = static_cast<std::int16_t>(xrefIndex ^ kXrefDependentIndexBit);
        }
    }

    friend bool operator==(const CommonTableRecord&, const CommonTableRecord&) = default;
};

/// The DXF value of a lineweight index of the DWG: 0 to 23 are the
/// lineweights in hundredths of a millimetre, 28 and 29 ByLayer (-1),
/// 30 ByBlock (-2), and any other Default (-3) (ACadSharp, CadUtils.ToValue).
[[nodiscard]] int lineweightValue(std::uint8_t index);

/// The index of a DXF lineweight, or std::nullopt for a value that the DWG
/// does not have.
[[nodiscard]] std::optional<std::uint8_t> lineweightIndex(int value);

class GroupsReader;

// The common data that GroupsIn (dwg_groups_in.hpp) cannot match: the sizes,
// the flags and the values of the computed groups. GroupsIn calls them before
// the fromGroups() of the type, which does not.

void fromGroups(CommonObject& object, GroupsReader& groups);
void fromGroups(CommonEntity& entity, GroupsReader& groups);
/// The type takes its 70, and gives it to setFlags70().
void fromGroups(CommonTableRecord& record, GroupsReader& groups);

/// What the common data of an entity say about where it belongs, each
/// if it was read (PT10, point 1.5): for every entity, even of an unknown
/// type or with a body that cannot be read.
struct EntityHeader {
    std::optional<std::uint8_t> mode;
    std::optional<std::uint64_t> owner;  ///< only in mode CommonEntity::kOwned
    std::optional<std::uint64_t> layer;
};

/// Reads the common data of an entity and gives what it could. The
/// readers are copies: the caller's positions do not move.
[[nodiscard]] EntityHeader readEntityHeader(Version version, std::uint64_t objectHandle,
                                            BitReader data, BitReader strings, BitReader handles);

// ---------------------------------------------------------------------------
// Descriptions
// ---------------------------------------------------------------------------

namespace common_rank {
// The order of the common groups in AutoCAD's DXF (the twins of
// Matleyx78/dxf-test-file at 7cd064d, as dwg-entita-base-2018-dxf): handle,
// extension dictionary, reactors, owner, 100 AcDbEntity, 67, 8, 6, 347,
// 62 420 430 440, 48, 60, 370. The place of the codes that the twins never
// carry (390 and 380, 284, 348, the proxy graphics) follows the DXF
// reference.
inline constexpr int kHandle = 0;
inline constexpr int kXdictionary = 1;
inline constexpr int kReactors = 2;
inline constexpr int kOwner = 3;
inline constexpr int kSubclass = 4;
inline constexpr int kPaperSpace = 5;
inline constexpr int kLayer = 6;
inline constexpr int kLinetype = 7;
inline constexpr int kMaterial = 8;
inline constexpr int kColor = 9;
inline constexpr int kPlotStyle = 10;
inline constexpr int kLinetypeScale = 11;
inline constexpr int kInvisible = 12;
inline constexpr int kGraphics = 13;
inline constexpr int kLineweight = 14;
inline constexpr int kShadow = 15;
inline constexpr int kVisualStyle = 16;
}  // namespace common_rank

/// The bits of a handle at least: the code and size byte.
inline constexpr std::size_t kMinHandleBits = 8;

namespace detail {

/// The groups of the object part that come in the handle stream: owner,
/// reactors, extension dictionary, in this order in the bits.
template <class Io>
void describeObjectHandles(Io& io, CommonObject& object, bool withOwner) {
    if (withOwner) {
        io.rank(common_rank::kOwner);
        io.handle(object.owner, 330);
    }
    io.resize(object.reactors, object.reactorCount, Stream::Handles, kMinHandleBits);
    io.rank(common_rank::kReactors);
    io.onlyIf(object.reactorCount > 0);
    io.dxfOnly(102, "{ACAD_REACTORS");
    for (auto& reactor : object.reactors) {
        io.handle(reactor, 330);
    }
    io.onlyIf(object.reactorCount > 0);
    io.dxfOnly(102, "}");
    if (!object.noXdictionary) {
        io.rank(common_rank::kXdictionary);
        io.dxfOnly(102, "{ACAD_XDICTIONARY");
        io.handle(object.xdictionary, 360);
        io.dxfOnly(102, "}");
    }
}

}  // namespace detail

/// The common data of an object that is not an entity: handle, XDATA,
/// owner, reactors and extension dictionary, in AutoCAD's order (5, the
/// 102 groups, 330; XDATA last).
template <class Io>
void describe(Io& io, CommonObject& object, Dxf handleGroup = 5) {
    io.beginOrder();
    io.rank(common_rank::kHandle);
    io.objectHandle(object.handle, handleGroup);
    io.xdata(object.xdata);
    io.bl(object.reactorCount, kNoDxf);
    io.b(object.noXdictionary, kNoDxf);
    if (io.since(Version::AC1027)) {
        io.b(object.hasDsData, kNoDxf);
    }
    detail::describeObjectHandles(io, object, true);
    io.endOrder();
}

/// The common data of an entity, up to the groups of AcDbEntity included.
///
/// The order of the data stream is ACadSharp's (readEntityMode): linetype,
/// material and shadow flags before the plot style flags. The ODA
/// specification and LibreDWG's common_entity_data.spec put the plot style
/// flags before the shadow, but the files do not: example_2004, 2010 and 2013
/// of LibreDWG (test/test-data) are one drawing, whose SEQEND 41B and 4EE have
/// plot style flags 3 in 2004, where there is no shadow, and the ten bits
/// 00000000 11 in 2010 and 2013. The last handle, which LibreDWG takes for a
/// shadow, is the plot style there too: like ACadSharp, no shadow handle.
template <class Io>
void describe(Io& io, CommonEntity& entity) {
    auto& object = entity.object;
    io.beginOrder();
    io.rank(common_rank::kHandle);
    io.objectHandle(object.handle, 5);
    io.xdata(object.xdata);
    io.b(entity.hasGraphics, kNoDxf);
    if (entity.hasGraphics) {
        io.rank(common_rank::kGraphics);
        io.bll(entity.graphicsSize, 160);
        io.resize(entity.graphics, static_cast<std::int64_t>(entity.graphicsSize), Stream::Data, 8);
        io.binary(entity.graphics, 310);
    }
    io.bb(entity.mode, kNoDxf);
    io.bl(object.reactorCount, kNoDxf);
    io.b(object.noXdictionary, kNoDxf);
    if (io.since(Version::AC1027)) {
        io.b(object.hasDsData, kNoDxf);
    }
    const bool owned = entity.mode == CommonEntity::kOwned;
    if (!owned) {
        io.rank(common_rank::kOwner);
        io.spaceOwner(entity.mode, 330);
    }
    detail::describeObjectHandles(io, object, owned);
    io.rank(common_rank::kSubclass);
    io.subclass("AcDbEntity");
    io.rank(common_rank::kPaperSpace);
    io.paperSpaceFlag(entity.mode, object.owner, 67);

    io.rank(common_rank::kColor);
    io.color(entity.color, entity.colorBook, ColorGroups{});
    io.rank(common_rank::kLinetypeScale);
    io.onlyIf(entity.linetypeScale != 1.0);
    io.bd(entity.linetypeScale, 48);
    io.rank(common_rank::kLayer);
    io.name(entity.layer, 8);

    io.rank(common_rank::kLinetype);
    io.bb(entity.linetypeFlags, kNoDxf);
    io.onlyIf(entity.linetypeFlags == CommonEntity::kByBlock);
    io.dxfOnly(6, "ByBlock");
    io.onlyIf(entity.linetypeFlags == CommonEntity::kContinuous);
    io.dxfOnly(6, "Continuous");
    if (entity.linetypeFlags == CommonEntity::kWithHandle) {
        io.name(entity.linetype, 6);
    }

    io.bb(entity.materialFlags, kNoDxf);
    if (entity.materialFlags == CommonEntity::kWithHandle) {
        io.rank(common_rank::kMaterial);
        io.material(entity.material, 347);
    }
    io.rank(common_rank::kShadow);
    io.onlyIf(entity.shadowFlags != 0);
    io.rc(entity.shadowFlags, 284);

    io.rank(common_rank::kPlotStyle);
    io.bb(entity.plotStyleFlags, kNoDxf);
    if (entity.plotStyleFlags == CommonEntity::kWithHandle) {
        io.handle(entity.plotStyle, 390);
    } else {
        io.onlyIf(entity.plotStyleFlags != CommonEntity::kByLayer);
        io.dxfOnly(380, entity.plotStyleFlags);
    }

    io.rank(common_rank::kVisualStyle);
    io.b(entity.hasFullVisualStyle, kNoDxf);
    io.b(entity.hasFaceVisualStyle, kNoDxf);
    io.b(entity.hasEdgeVisualStyle, kNoDxf);
    if (entity.hasFullVisualStyle) {
        io.handle(entity.fullVisualStyle, 348);
    }
    if (entity.hasFaceVisualStyle) {
        io.handle(entity.faceVisualStyle, kNoDxf);
    }
    if (entity.hasEdgeVisualStyle) {
        io.handle(entity.edgeVisualStyle, kNoDxf);
    }

    io.rank(common_rank::kInvisible);
    io.bs(entity.invisible, kNoDxf);
    io.onlyIf((entity.invisible & CommonEntity::kInvisibleBit) != 0);
    io.dxfOnly(60, 1);
    io.rank(common_rank::kLineweight);
    io.rc(entity.lineweight, kNoDxf);
    io.onlyIf(entity.lineweight != CommonEntity::kLineweightByLayer &&
              entity.lineweight != CommonEntity::kLineweightByLayerToo);
    io.dxfOnly(370, [&entity] { return lineweightValue(entity.lineweight); });
    io.endOrder();
}

/// The common data of a table record: those of an object (`handleGroup` is
/// 105 for DIMSTYLE), the two subclass markers (`subclass` is the type's,
/// as AcDbLayerTableRecord), the name and the xref. The type gives its 70,
/// adding flags70(). `nameGroup` is kNoDxf for a type that gives its name.
template <class Io>
void describe(Io& io, CommonTableRecord& record, std::string_view subclass, Dxf handleGroup = 5,
              Dxf nameGroup = 2) {
    describe(io, record.object, handleGroup);
    io.subclass("AcDbSymbolTableRecord");
    io.subclass(subclass);
    io.text(record.name, nameGroup);
    io.bs(record.xrefIndex, kNoDxf);
    io.handle(record.xref, kNoDxf);
}

}  // namespace tg::io::dwg
