// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs
// (readBlock, readBlockHeader, readDimStyle, readEndBlock).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/dwg.spec (BLOCK, BLOCK_HEADER, DIMSTYLE, ENDBLK).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#pragma once

// DIMSTYLE, BLOCK_RECORD, BLOCK and ENDBLK (docs/tappe/0.8.3/PT14-blocchi.md).
// The order and the values of the groups are those of the AutoCAD twins of
// Matleyx78/dxf-test-file at 7cd064d. Only AC1024 and later.

#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"
#include "dwg_tables.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <string>
#include <vector>

namespace tg::io::dwg {

// The defaults of the fields without a DXF group are what AutoCAD writes in an
// object like that: the comment names the test drawing where it was read.

namespace detail {

/// A reference to nothing has the code 5, as the xref of the BLOCK_RECORD 70 and
/// the arrows of the DIMSTYLE 58 of dwg-entita-base-2018.
inline constexpr Handle kNoReference{5, 0};

/// The common data of a record that does not come from an xref.
[[nodiscard]] inline CommonTableRecord ownRecord() {
    CommonTableRecord common;
    common.xref = kNoReference;
    return common;
}

}  // namespace detail

// ---------------------------------------------------------------------------
// BLOCK_RECORD
// ---------------------------------------------------------------------------

struct BlockRecord {
    /// Its name is without the number for an anonymous block ("*D") and for
    /// every layout ("*Paper_Space"): the DXF has that of the BLOCK.
    CommonTableRecord common{detail::ownRecord()};
    bool anonymous{false};
    bool hasAttributes{false};
    bool xref{false};
    bool overlay{false};
    bool unloaded{false};  ///< an xref that is not loaded
    std::int32_t entityCount{0};
    Point3 basePoint{};
    std::string path;  ///< of an xref
    /// One byte that is not 0 for each insert, and a 0 at the end.
    std::vector<std::uint8_t> insertMarks{0};
    std::string description;
    std::int32_t previewSize{0};
    std::vector<std::uint8_t> preview;  ///< 310
    std::int16_t units{0};
    bool explodable{true};
    std::uint8_t scaling{0};
    Handle begin;  ///< the BLOCK
    std::vector<Handle> entities;
    Handle end;                   ///< the ENDBLK
    std::vector<Handle> inserts;  ///< 331
    Handle layout{detail::kNoReference};

    /// An xref has no list of entities in its bits.
    [[nodiscard]] bool isXref() const { return xref || overlay; }

    /// Group 70 of its BLOCK.
    [[nodiscard]] int blockFlags() const;

    friend bool operator==(const BlockRecord&, const BlockRecord&) = default;
};

template <class Io>
void describe(Io& io, BlockRecord& block) {
    constexpr std::size_t kByteBits = 8;

    enum Rank : int { kLayout, kPreview, kInserts, kUnits };

    describe(io, block.common, "AcDbBlockTableRecord", 5, kNoDxf);
    io.blockName(block.common.object.handle, block.common.name, 2);
    io.beginOrder();
    io.b(block.anonymous, kNoDxf);
    io.b(block.hasAttributes, kNoDxf);
    io.b(block.xref, kNoDxf);
    io.b(block.overlay, kNoDxf);
    io.b(block.unloaded, kNoDxf);
    if (!block.isXref()) {
        io.bl(block.entityCount, kNoDxf);
    }
    io.bd3(block.basePoint, kNoDxf);
    io.text(block.path, kNoDxf);
    for (std::size_t index = 0;; ++index) {
        if (index == block.insertMarks.size()) {
            block.insertMarks.push_back(0);
        }
        io.rc(block.insertMarks[index], kNoDxf);
        if (block.insertMarks[index] == 0) {
            break;
        }
    }
    io.text(block.description, kNoDxf);
    io.rank(kPreview);
    io.bl(block.previewSize, kNoDxf);
    io.resize(block.preview, block.previewSize, Stream::Data, kByteBits);
    io.binary(block.preview, 310);
    io.rank(kUnits);
    io.bs(block.units, 70);
    io.b(block.explodable, 280);
    io.rc(block.scaling, 281);
    io.handle(block.begin, kNoDxf);
    io.resize(block.entities, block.entityCount, Stream::Handles, kMinHandleBits);
    for (auto& entity : block.entities) {
        io.handle(entity, kNoDxf);
    }
    io.handle(block.end, kNoDxf);
    const std::size_t insertCount = block.insertMarks.size() - 1;
    io.resize(block.inserts, static_cast<std::int64_t>(insertCount), Stream::Handles,
              kMinHandleBits);
    io.rank(kInserts);
    io.onlyIf(insertCount > 0);
    io.dxfOnly(102, "{BLKREFS");
    for (auto& insert : block.inserts) {
        io.handle(insert, 331);
    }
    io.onlyIf(insertCount > 0);
    io.dxfOnly(102, "}");
    io.rank(kLayout);
    io.handle(block.layout, 340);
    io.endOrder();
}

/// The entities of the block, in their order.
[[nodiscard]] std::vector<std::uint64_t> ownedObjects(const BlockRecord& block);

/// Gives a record its BLOCK, its entities in their order and its ENDBLK, which
/// are not in its groups: the caller takes them from the drawing, before the
/// groups. A reference that the record already had keeps its bits.
void setOwnedObjects(BlockRecord& block, std::uint64_t begin,
                     std::span<const std::uint64_t> entities, std::uint64_t end);

/// The flags, the base point, the path and the description are in the groups of
/// its BLOCK (GroupsInContext::groupsOf): when those change the record must be
/// filled again too, since the BLOCK has no field for them. Without a BLOCK or
/// an ENDBLK it is a failure.
void fromGroups(BlockRecord& block, GroupsReader& groups);

/// What the BLOCK of the DXF takes from its record.
[[nodiscard]] BlockData blockData(const BlockRecord& block);

// ---------------------------------------------------------------------------
// BLOCK and ENDBLK
// ---------------------------------------------------------------------------

struct BlockBegin {
    CommonEntity common;
    /// Whole, also of an anonymous block: "*D1". When it is empty, the DXF
    /// has the name of the record.
    std::string name;

    friend bool operator==(const BlockBegin&, const BlockBegin&) = default;
};

/// The name of its BLOCK_RECORD in the DXF.
[[nodiscard]] inline const std::string& nameOfRecord(const BlockBegin& block) {
    return block.name;
}

template <class Io>
void describe(Io& io, BlockBegin& block) {
    BlockData data;
    describe(io, block.common);
    io.blockData(block.common.mode, block.common.object.owner, data);
    io.subclass("AcDbBlockBegin");
    io.text(block.name, kNoDxf);
    io.dxfOnly(2, data.name);
    io.dxfOnly(70, data.flags);
    io.dxfOnly(10, data.basePoint[0]);
    io.dxfOnly(20, data.basePoint[1]);
    io.dxfOnly(30, data.basePoint[2]);
    io.dxfOnly(3, data.name);
    io.dxfOnly(1, data.path);
    io.onlyIf(!data.description.empty());
    io.dxfOnly(4, data.description);
}

/// Only the name is in its bits: its other groups fill the record.
void fromGroups(BlockBegin& block, GroupsReader& groups);

struct BlockEnd {
    CommonEntity common;

    friend bool operator==(const BlockEnd&, const BlockEnd&) = default;
};

template <class Io>
void describe(Io& io, BlockEnd& block) {
    describe(io, block.common);
    io.subclass("AcDbBlockEnd");
}

inline void fromGroups(BlockEnd& /*block*/, GroupsReader& /*groups*/) {}

// ---------------------------------------------------------------------------
// DIMSTYLE
// ---------------------------------------------------------------------------

/// A dimension style: each field is the variable of the same name. AutoCAD
/// leaves out of the DXF the variables with the value of these initializers,
/// which are those of an inch drawing (core::dxfDefaultDimVariables()).
struct DimStyleRecord {
    CommonTableRecord common{detail::ownRecord()};
    std::string dimpost;
    std::string dimapost;
    double dimscale{1.0};
    double dimasz{0.18};
    double dimexo{0.0625};
    double dimdli{0.38};
    double dimexe{0.18};
    double dimrnd{0.0};
    double dimdle{0.0};
    double dimtp{0.0};
    double dimtm{0.0};
    double dimfxl{1.0};
    double dimjogang{std::numbers::pi / 4};  ///< in radians
    std::int16_t dimtfill{0};
    CmColor dimtfillclr{byBlock()};
    bool dimtol{false};
    bool dimlim{false};
    bool dimtih{true};
    bool dimtoh{true};
    bool dimse1{false};
    bool dimse2{false};
    std::int16_t dimtad{0};
    std::int16_t dimzin{0};
    std::int16_t dimazin{0};
    std::int16_t dimarcsym{0};
    double dimtxt{0.18};
    double dimcen{0.09};
    double dimtsz{0.0};
    double dimaltf{25.4};
    double dimlfac{1.0};
    double dimtvp{0.0};
    double dimtfac{1.0};
    double dimgap{0.09};
    double dimaltrnd{0.0};
    bool dimalt{false};
    std::int16_t dimaltd{2};
    bool dimtofl{false};
    bool dimsah{false};
    bool dimtix{false};
    bool dimsoxd{false};
    CmColor dimclrd{byBlock()};
    CmColor dimclre{byBlock()};
    CmColor dimclrt{byBlock()};
    std::int16_t dimadec{0};
    std::int16_t dimdec{4};
    std::int16_t dimtdec{4};
    std::int16_t dimaltu{2};
    std::int16_t dimalttd{2};
    std::int16_t dimaunit{0};
    std::int16_t dimfrac{0};
    std::int16_t dimlunit{2};
    std::int16_t dimdsep{'.'};
    std::int16_t dimtmove{0};
    std::int16_t dimjust{0};
    bool dimsd1{false};
    bool dimsd2{false};
    std::int16_t dimtolj{1};
    std::int16_t dimtzin{0};
    std::int16_t dimaltz{0};
    std::int16_t dimalttz{0};
    bool dimupt{false};
    std::int16_t dimatfit{3};
    bool dimfxlon{false};
    bool dimtxtdirection{false};
    // No group is known for these four: DWG only. The DIMSTYLE 58 of
    // dwg-entita-base-2018 has these values, like all those of the test drawings.
    double dimaltmzf{100.0};
    std::string dimaltmzs;
    double dimmzf{100.0};
    std::string dimmzs;
    std::int16_t dimlwd{-2};
    std::int16_t dimlwe{-2};
    bool flag{false};  ///< the bit 1 of 70
    Handle dimtxsty{detail::kNoReference};
    Handle dimldrblk{detail::kNoReference};
    Handle dimblk{detail::kNoReference};
    Handle dimblk1{detail::kNoReference};
    Handle dimblk2{detail::kNoReference};
    Handle dimltype{detail::kNoReference};
    Handle dimltex1{detail::kNoReference};
    Handle dimltex2{detail::kNoReference};

    /// The colour ByBlock, as in the bits.
    [[nodiscard]] static CmColor byBlock() {
        constexpr std::uint32_t kByBlockRgb = 0xc1000000;
        CmColor color;
        color.rgb = kByBlockRgb;
        return color;
    }

    /// True for a colour whose index is that of ByBlock.
    [[nodiscard]] static bool isByBlock(const CmColor& color);

    friend bool operator==(const DimStyleRecord&, const DimStyleRecord&) = default;
};

/// The DXF order of DIMSTYLE. DIMTFILLCLR, a second 70, goes with DIMTFILL.
/// The place of the groups that the twins do not have follows the DXF
/// reference.
inline constexpr auto kDimStyleOrder = std::to_array<Dxf>(
    {70,  3,   4,   40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  69,  71,  72,  73,  74,
     75,  76,  77,  78,  79,  90,  140, 141, 142, 143, 144, 145, 146, 147, 148, 170, 171, 172, 173,
     174, 175, 176, 177, 178, 179, 271, 272, 273, 274, 275, 276, 277, 278, 279, 280, 281, 282, 283,
     284, 285, 286, 288, 289, 290, 294, 340, 341, 342, 343, 344, 345, 346, 347, 371, 372});

/// The members of a DIMSTYLE, each with its place in the DXF and left out at
/// the value that AutoCAD leaves out.
template <class Io>
class DimVariablesIo {
public:
    explicit DimVariablesIo(Io& io) : m_io(&io) {}

    void real(double& value, Dxf code, double omitted) {
        place(code, value != omitted);
        m_io->bd(value, code);
    }

    void integer(std::int16_t& value, Dxf code, std::int16_t omitted) {
        place(code, value != omitted);
        m_io->bs(value, code);
    }

    void flag(bool& value, Dxf code, bool omitted) {
        place(code, value != omitted);
        m_io->b(value, code);
    }

    void text(std::string& value, Dxf code) {
        place(code, !value.empty());
        m_io->text(value, code);
    }

    /// The DXF has only the index of a colour.
    void color(CmColor& value, Dxf code) {
        place(code, !DimStyleRecord::isByBlock(value));
        m_io->color(value, ColorGroups{code, kNoDxf, kNoDxf, kNoDxf});
    }

    void handle(Handle& value, Dxf code) {
        place(code, value.value != 0);
        m_io->handle(value, code);
    }

private:
    void place(Dxf code, bool keep) {
        m_io->rank(rankIn(kDimStyleOrder, code));
        m_io->onlyIf(keep);
    }

    Io* m_io;
};

template <class Io>
void describe(Io& io, DimStyleRecord& style) {
    constexpr Dxf kHandleGroup = 105;
    const DimStyleRecord omitted;
    DimVariablesIo<Io> vars(io);
    describe(io, style.common, "AcDbDimStyleTableRecord", kHandleGroup);
    io.beginOrder();
    vars.text(style.dimpost, 3);
    vars.text(style.dimapost, 4);
    vars.real(style.dimscale, 40, omitted.dimscale);
    vars.real(style.dimasz, 41, omitted.dimasz);
    vars.real(style.dimexo, 42, omitted.dimexo);
    vars.real(style.dimdli, 43, omitted.dimdli);
    vars.real(style.dimexe, 44, omitted.dimexe);
    vars.real(style.dimrnd, 45, omitted.dimrnd);
    vars.real(style.dimdle, 46, omitted.dimdle);
    vars.real(style.dimtp, 47, omitted.dimtp);
    vars.real(style.dimtm, 48, omitted.dimtm);
    vars.real(style.dimfxl, 49, omitted.dimfxl);
    io.rank(rankIn(kDimStyleOrder, 50));
    io.bd(style.dimjogang, kNoDxf);
    io.onlyIf(style.dimjogang != omitted.dimjogang);
    io.dxfOnly(50, [&style] { return toDegrees(style.dimjogang); });
    vars.integer(style.dimtfill, 69, omitted.dimtfill);
    // At the place of DIMTFILL.
    io.onlyIf(!DimStyleRecord::isByBlock(style.dimtfillclr));
    io.color(style.dimtfillclr, ColorGroups{70, kNoDxf, kNoDxf, kNoDxf});
    vars.flag(style.dimtol, 71, omitted.dimtol);
    vars.flag(style.dimlim, 72, omitted.dimlim);
    vars.flag(style.dimtih, 73, omitted.dimtih);
    vars.flag(style.dimtoh, 74, omitted.dimtoh);
    vars.flag(style.dimse1, 75, omitted.dimse1);
    vars.flag(style.dimse2, 76, omitted.dimse2);
    vars.integer(style.dimtad, 77, omitted.dimtad);
    vars.integer(style.dimzin, 78, omitted.dimzin);
    vars.integer(style.dimazin, 79, omitted.dimazin);
    vars.integer(style.dimarcsym, 90, omitted.dimarcsym);
    vars.real(style.dimtxt, 140, omitted.dimtxt);
    vars.real(style.dimcen, 141, omitted.dimcen);
    vars.real(style.dimtsz, 142, omitted.dimtsz);
    vars.real(style.dimaltf, 143, omitted.dimaltf);
    vars.real(style.dimlfac, 144, omitted.dimlfac);
    vars.real(style.dimtvp, 145, omitted.dimtvp);
    vars.real(style.dimtfac, 146, omitted.dimtfac);
    vars.real(style.dimgap, 147, omitted.dimgap);
    vars.real(style.dimaltrnd, 148, omitted.dimaltrnd);
    vars.flag(style.dimalt, 170, omitted.dimalt);
    vars.integer(style.dimaltd, 171, omitted.dimaltd);
    vars.flag(style.dimtofl, 172, omitted.dimtofl);
    vars.flag(style.dimsah, 173, omitted.dimsah);
    vars.flag(style.dimtix, 174, omitted.dimtix);
    vars.flag(style.dimsoxd, 175, omitted.dimsoxd);
    vars.color(style.dimclrd, 176);
    vars.color(style.dimclre, 177);
    vars.color(style.dimclrt, 178);
    vars.integer(style.dimadec, 179, omitted.dimadec);
    vars.integer(style.dimdec, 271, omitted.dimdec);
    vars.integer(style.dimtdec, 272, omitted.dimtdec);
    vars.integer(style.dimaltu, 273, omitted.dimaltu);
    vars.integer(style.dimalttd, 274, omitted.dimalttd);
    vars.integer(style.dimaunit, 275, omitted.dimaunit);
    vars.integer(style.dimfrac, 276, omitted.dimfrac);
    vars.integer(style.dimlunit, 277, omitted.dimlunit);
    vars.integer(style.dimdsep, 278, omitted.dimdsep);
    vars.integer(style.dimtmove, 279, omitted.dimtmove);
    vars.integer(style.dimjust, 280, omitted.dimjust);
    vars.flag(style.dimsd1, 281, omitted.dimsd1);
    vars.flag(style.dimsd2, 282, omitted.dimsd2);
    vars.integer(style.dimtolj, 283, omitted.dimtolj);
    vars.integer(style.dimtzin, 284, omitted.dimtzin);
    vars.integer(style.dimaltz, 285, omitted.dimaltz);
    vars.integer(style.dimalttz, 286, omitted.dimalttz);
    vars.flag(style.dimupt, 288, omitted.dimupt);
    vars.integer(style.dimatfit, 289, omitted.dimatfit);
    vars.flag(style.dimfxlon, 290, omitted.dimfxlon);
    vars.flag(style.dimtxtdirection, 294, omitted.dimtxtdirection);
    io.bd(style.dimaltmzf, kNoDxf);
    io.text(style.dimaltmzs, kNoDxf);
    io.bd(style.dimmzf, kNoDxf);
    io.text(style.dimmzs, kNoDxf);
    vars.integer(style.dimlwd, 371, omitted.dimlwd);
    vars.integer(style.dimlwe, 372, omitted.dimlwe);
    io.rank(rankIn(kDimStyleOrder, 70));
    io.b(style.flag, kNoDxf);
    io.dxfOnly(70, recordFlags(style.common) + (style.flag ? 1 : 0));
    vars.handle(style.dimtxsty, 340);
    vars.handle(style.dimldrblk, 341);
    vars.handle(style.dimblk, 342);
    vars.handle(style.dimblk1, 343);
    vars.handle(style.dimblk2, 344);
    vars.handle(style.dimltype, 345);
    vars.handle(style.dimltex1, 346);
    vars.handle(style.dimltex2, 347);
    io.endOrder();
}

/// A variable that the DXF leaves out has the value of DimStyleRecord{}; without
/// a DIMTXSTY the text style is Standard, as for readDxf(). A DXF older than
/// 2000 names the arrow blocks, in 5, 6 and 7.
void fromGroups(DimStyleRecord& style, GroupsReader& groups);

}  // namespace tg::io::dwg
