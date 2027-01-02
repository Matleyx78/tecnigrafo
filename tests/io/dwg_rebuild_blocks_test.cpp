// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// Rebuilding DWG blocks, inserts and dimension styles (PT9).

#include "dwg/dwg_blocks.hpp"
#include "dwg/dwg_common.hpp"
#include "dwg/dwg_groups_in.hpp"
#include "dwg/dwg_inserts.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg/dwg_types.hpp"
#include "dxf_entities.hpp"
#include "tg/core/layer.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using core::RawGroups;

constexpr std::array kVersions{Version::AC1024, Version::AC1027, Version::AC1032};

constexpr std::uint64_t kHandle = 0x30;
constexpr std::uint64_t kBegin = 0x31;
constexpr std::uint64_t kEnd = 0x32;

// ---------------------------------------------------------------------------
// The drawing around the objects
// ---------------------------------------------------------------------------

struct Record {
    std::string_view table;
    std::string_view name;
};

const std::map<std::uint64_t, Record>& records() {
    static const std::map<std::uint64_t, Record> kRecords{
        {0x10, {"LAYER", "0"}},
        {0x17, {"STYLE", "Standard"}},
        {0x18, {"STYLE", "Titoli"}},
        {0x21, {"BLOCK_RECORD", "Vite"}},
        {0x22, {"BLOCK_RECORD", "parte"}},
        {0x23, {"BLOCK_RECORD", "*U3"}},
        {0x24, {"BLOCK_RECORD", "_DOT"}},
        {0x25, {"BLOCK_RECORD", "arredi"}},
    };
    return kRecords;
}

/// The names of the drawing; the record of the test has the name `whole` and
/// gives `data` to its BLOCK.
GroupsContext namesOut(const std::string& whole = "Vite", BlockData data = {}) {
    GroupsContext context;
    context.nameOf = [whole](std::uint64_t handle) -> std::optional<std::string> {
        const auto found = records().find(handle);
        if (handle == kHandle) {
            return whole;
        }
        return found == records().end() ? std::nullopt
                                        : std::optional{std::string{found->second.name}};
    };
    context.blockData = [data = std::move(data)](std::uint64_t) {
        return std::optional{data};
    };
    return context;
}

/// `block` are the groups of the BLOCK kBegin, if there is one.
GroupsInContext namesIn(const RawGroups* block = nullptr) {
    GroupsInContext context;
    context.handleOf = [](std::string_view table,
                          std::string_view name) -> std::optional<std::uint64_t> {
        for (const auto& [handle, record] : records()) {
            if (record.table == table && core::sameTableName(record.name, name)) {
                return handle;
            }
        }
        return std::nullopt;
    };
    context.groupsOf = [block](std::uint64_t handle) {
        return handle == kBegin ? block : nullptr;
    };
    return context;
}

template <class T>
RawGroups groupsOf(const T& object, Version version = Version::AC1032,
                   const GroupsContext& names = namesOut()) {
    const auto described = objectGroups(object, version, names);
    EXPECT_EQ(described.unreadableName, std::nullopt);
    return described.groups;
}

template <class T>
std::optional<std::string> fill(T& object, const RawGroups& groups,
                                Version version = Version::AC1032,
                                const GroupsInContext& context = namesIn()) {
    return fillFields(detail::describedFields(object), groups, version, context);
}

template <class T>
EncodedObject encoded(T object, Version version) {
    EncodedObject bits;
    BitOut out(version, kHandle, bits.data, bits.strings, bits.handles);
    describe(out, object);
    return bits;
}

bool sameBits(const EncodedObject& left, const EncodedObject& right) {
    const auto same = [](const BitWriter& a, const BitWriter& b) {
        return a.position() == b.position() && std::ranges::equal(a.bytes(), b.bytes());
    };
    return same(left.data, right.data) && same(left.strings, right.strings) &&
           same(left.handles, right.handles);
}

ObjectStreams streamsOf(const EncodedObject& bits) {
    const auto reader = [](const BitWriter& stream) {
        return BitReader(stream.bytes(), 0, stream.position());
    };
    return {0, 0, reader(bits.data), reader(bits.strings), reader(bits.handles), {}};
}

template <class T>
T decoded(const EncodedObject& bits, Version version, std::uint64_t handle = kHandle) {
    ObjectStreams streams = streamsOf(bits);
    auto read = decodeObject<T>(version, handle, streams.data, streams.strings, streams.handles);
    EXPECT_TRUE(read.ok());
    return read.ok() ? std::move(read).value() : T{};
}

/// Each of `from` takes the groups of `wanted`: it becomes `wanted`, bit by
/// bit, and the bits give the same groups.
template <class T>
void expectFilled(const std::vector<T>& from, const T& wanted) {
    for (const Version version : kVersions) {
        const RawGroups groups = groupsOf(wanted, version);
        const EncodedObject bits = encoded(wanted, version);
        for (std::size_t index = 0; index < from.size(); ++index) {
            SCOPED_TRACE(std::to_string(static_cast<int>(version)) + " from " +
                         std::to_string(index));
            T object = from[index];
            ASSERT_EQ(fill(object, groups, version), std::nullopt);
            EXPECT_TRUE(sameBits(encoded(object, version), bits));
            EXPECT_EQ(groupsOf(decoded<T>(encoded(object, version), version), version), groups);
        }
    }
}

std::size_t positionOf(const RawGroups& groups, int code, int nth = 1) {
    for (std::size_t index = 0; index < groups.size(); ++index) {
        if (groups[index].code == code && --nth == 0) {
            return index;
        }
    }
    ADD_FAILURE() << "no group " << code;
    return 0;
}

RawGroups with(RawGroups groups, int code, std::string value, int nth = 1) {
    groups[positionOf(groups, code, nth)].value = std::move(value);
    return groups;
}

RawGroups withoutAt(RawGroups groups, std::size_t index) {
    groups.erase(groups.begin() + static_cast<std::ptrdiff_t>(index));
    return groups;
}

RawGroups without(const RawGroups& groups, int code, int nth = 1) {
    return withoutAt(groups, positionOf(groups, code, nth));
}

RawGroups withLast(RawGroups groups, const RawGroups& added) {
    groups.insert(groups.end(), added.begin(), added.end());
    return groups;
}

// ---------------------------------------------------------------------------
// BLOCK_RECORD
// ---------------------------------------------------------------------------

/// What DrawingReader does: the name of the record is that of its BLOCK.
struct Block {
    BlockRecord record;
    std::string name;

    [[nodiscard]] GroupsContext names() const { return namesOut(name, blockData(record)); }

    [[nodiscard]] RawGroups groups(Version version = Version::AC1032) const {
        return groupsOf(record, version, names());
    }

    /// Those of its BLOCK.
    [[nodiscard]] RawGroups beginGroups(Version version = Version::AC1032) const {
        BlockBegin begin;
        begin.common.object.handle = {0, kBegin};
        begin.common.object.owner = {4, kHandle};
        begin.common.mode = CommonEntity::kOwned;
        begin.common.layer = {5, 0x10};
        begin.name = name;
        return groupsOf(begin, version, names());
    }
};

Block plainBlock() {
    Block block;
    block.record.common.object.handle = {0, kHandle};
    block.record.common.object.owner = {4, 0x1};
    block.record.common.name = "Vite";
    block.record.begin = {3, kBegin};
    block.record.end = {3, kEnd};
    block.record.entities = {{3, 0x40}, {3, 0x41}};
    block.record.entityCount = 2;
    block.name = "Vite";
    return block;
}

/// `object` takes the groups and the lists of `wanted`.
std::optional<std::string> fillBlock(BlockRecord& object, const Block& wanted, Version version) {
    setOwnedObjects(object, kBegin, ownedObjects(wanted.record), kEnd);
    const RawGroups begin = wanted.beginGroups(version);
    return fill(object, wanted.groups(version), version, namesIn(&begin));
}

void expectBlock(const Block& wanted) {
    Block other = plainBlock();
    other.name = "*D12";
    other.record.common.name = "*D";
    other.record.anonymous = true;
    other.record.hasAttributes = true;
    other.record.xref = true;
    other.record.unloaded = true;
    other.record.basePoint = {7.0, 8.0, 9.0};
    other.record.path = "altro.dwg";
    other.record.description = "altro";
    other.record.entities.clear();
    other.record.entityCount = 0;
    other.record.inserts = {{4, 0x50}};
    other.record.insertMarks = {1, 0};
    other.record.units = 6;
    other.record.explodable = false;
    other.record.scaling = 1;
    other.record.layout = {5, 0x60};
    other.record.previewSize = 1;
    other.record.preview = {9};
    for (const Version version : kVersions) {
        for (const BlockRecord& from :
             {plainBlock().record, other.record, wanted.record, BlockRecord{}}) {
            BlockRecord object = from;
            ASSERT_EQ(fillBlock(object, wanted, version), std::nullopt);
            // An xref forgets it is unloaded when it is not an xref any more, and
            // the bit without an xref says nothing.
            if (!wanted.record.isXref()) {
                object.unloaded = wanted.record.unloaded;
            }
            EXPECT_EQ(object, wanted.record);
            const auto again = decoded<BlockRecord>(encoded(object, version), version);
            EXPECT_EQ(again, wanted.record);
            EXPECT_EQ(groupsOf(again, version, wanted.names()), wanted.groups(version));
            const BlockData data = blockData(again);
            EXPECT_EQ(data.flags, blockData(wanted.record).flags);
        }
    }
}

TEST(DwgRebuildBlocks, ARecordTakesWhatItsBlockSays) {
    expectBlock(plainBlock());
    const auto changed = [](const std::function<void(Block&)>& change) {
        Block block = plainBlock();
        change(block);
        expectBlock(block);
    };
    changed([](Block& block) {
        block.name = "*U3";
        block.record.common.name = "*U";
        block.record.anonymous = true;
    });
    changed([](Block& block) { block.record.hasAttributes = true; });
    changed([](Block& block) { block.record.basePoint = {1.0, -2.0, 3.5}; });
    changed([](Block& block) { block.record.description = "Vite M8\tzincata"; });
    // A name with digits, and no asterisk.
    changed([](Block& block) { block.name = block.record.common.name = "Vite8"; });
}

TEST(DwgRebuildBlocks, ARecordOfAnXref) {
    const auto xref = [](const std::function<void(BlockRecord&)>& change) {
        Block block = plainBlock();
        block.record.entities.clear();
        block.record.entityCount = 0;
        block.record.path = R"(.\parti\vite.dwg)";
        change(block.record);
        expectBlock(block);
        return block.record.blockFlags();
    };
    EXPECT_EQ(xref([](BlockRecord& record) { record.xref = true; }), 36);
    EXPECT_EQ(xref([](BlockRecord& record) { record.overlay = true; }), 40);
    EXPECT_EQ(xref([](BlockRecord& record) { record.xref = record.overlay = true; }), 44);
    EXPECT_EQ(xref([](BlockRecord& record) { record.xref = record.unloaded = true; }), 4);
}

TEST(DwgRebuildBlocks, ARecordThatDependsOnAnXref) {
    Block block = plainBlock();
    block.name = block.record.common.name = "parte|Vite";
    block.record.common.xrefIndex = CommonTableRecord::kXrefDependentIndexBit;
    EXPECT_EQ(block.record.blockFlags(), 16);
    expectBlock(block);
    // The bit 32 names the xref, which the DXF has before the bar.
    block.record.common.xref = {5, 0x22};
    EXPECT_EQ(block.record.blockFlags(), 48);
    expectBlock(block);

    // Without that block the bit, ignored on input, is lost.
    block.name = block.record.common.name = "assente|Vite";
    BlockRecord object;
    ASSERT_EQ(fillBlock(object, block, Version::AC1032), std::nullopt);
    EXPECT_EQ(object.blockFlags(), 16);
}

TEST(DwgRebuildBlocks, ARecordThatChangesItsXrefWithTheSameFlags) {
    constexpr Handle kParte{4, 0x22};  // not the code of a new reference
    Block block = plainBlock();
    block.name = block.record.common.name = "parte|Vite";
    block.record.common.xrefIndex = CommonTableRecord::kXrefDependentIndexBit;
    block.record.common.xref = kParte;
    DimStyleRecord style;
    style.common = block.record.common;
    style.common.name = "parte|Quote";
    style.dimtxsty = {5, 0x17};

    struct Case {
        std::string xref;
        Handle handle;
        int flags;
    };

    for (const Case& each : {Case{"parte", kParte, 48}, Case{"PARTE", kParte, 48},
                             Case{"arredi", {5, 0x25}, 48}, Case{"assente", {5, 0}, 16}}) {
        SCOPED_TRACE(each.xref);
        for (const Version version : kVersions) {
            Block other = block;
            other.name = other.record.common.name = each.xref + "|Vite";
            EXPECT_EQ(other.record.blockFlags(), 48);
            BlockRecord record = block.record;
            ASSERT_EQ(fillBlock(record, other, version), std::nullopt);
            const auto recordAgain = decoded<BlockRecord>(encoded(record, version), version);
            EXPECT_EQ(recordAgain.common.xref, each.handle);
            EXPECT_EQ(recordAgain.blockFlags(), each.flags);

            DimStyleRecord wanted = style;
            wanted.common.name = each.xref + "|Quote";
            const RawGroups groups = groupsOf(wanted, version);
            EXPECT_EQ(groups[positionOf(groups, 70)].value, "48");
            DimStyleRecord object = style;
            ASSERT_EQ(fill(object, groups, version), std::nullopt);
            const auto styleAgain = decoded<DimStyleRecord>(encoded(object, version), version);
            EXPECT_EQ(styleAgain.common.xref, each.handle);
            EXPECT_EQ(recordFlags(styleAgain.common), each.flags);
        }
    }

    // A name that does not tell the xref leaves the one that the record has.
    Block whole = block;
    whole.name = whole.record.common.name = "Vite";
    BlockRecord record = block.record;
    ASSERT_EQ(fillBlock(record, whole, Version::AC1032), std::nullopt);
    EXPECT_EQ(record, whole.record);
}

/// The names of the drawing without the block "parte".
GroupsInContext withoutParte(const RawGroups* block = nullptr) {
    GroupsInContext context = namesIn(block);
    context.handleOf = [](std::string_view table, std::string_view name) {
        return name == "parte" ? std::nullopt : namesIn().handleOf(table, name);
    };
    return context;
}

TEST(DwgRebuildBlocks, ARecordThatLeavesItsXrefForgetsIt) {
    Block block = plainBlock();
    block.name = block.record.common.name = "parte|Vite";
    block.record.common.xrefIndex = CommonTableRecord::kXrefDependentIndexBit;
    block.record.common.xref = {5, 0x22};
    DimStyleRecord style;
    style.common = block.record.common;
    style.common.name = "parte|Quote";
    style.dimtxsty = {5, 0x17};

    const Block own = plainBlock();
    DimStyleRecord ownStyle = style;
    ownStyle.common = own.record.common;
    ownStyle.common.name = "Quote";

    for (const Version version : kVersions) {
        // The 32 without the 16 says nothing.
        for (const std::string& flags : {std::string{"0"}, std::string{"32"}}) {
            SCOPED_TRACE(std::to_string(static_cast<int>(version)) + " with " + flags);
            BlockRecord record = block.record;
            setOwnedObjects(record, kBegin, ownedObjects(own.record), kEnd);
            const RawGroups begin = with(own.beginGroups(version), 70, flags);
            ASSERT_EQ(fill(record, own.groups(version), version, withoutParte(&begin)),
                      std::nullopt);
            EXPECT_EQ(decoded<BlockRecord>(encoded(record, version), version), own.record);

            DimStyleRecord object = style;
            const RawGroups groups = with(groupsOf(ownStyle, version), 70, flags);
            ASSERT_EQ(fill(object, groups, version, withoutParte()), std::nullopt);
            EXPECT_EQ(decoded<DimStyleRecord>(encoded(object, version), version), ownStyle);
        }
    }
}

TEST(DwgRebuildBlocks, AnXrefThatDependsOnAnotherXref) {
    Block nested = plainBlock();
    nested.name = nested.record.common.name = "parte|Vite";
    nested.record.common.xrefIndex = CommonTableRecord::kXrefDependentIndexBit;
    nested.record.common.xref = {4, 0x22};
    nested.record.entities.clear();
    nested.record.entityCount = 0;
    const BlockRecord block = nested.record;  // in the xref, not an xref
    nested.record.xref = true;
    nested.record.path = "vite.dwg";
    EXPECT_EQ(nested.record.blockFlags(), 52);

    Block moved = nested;
    moved.name = moved.record.common.name = "arredi|Vite";
    moved.record.common.xref = {5, 0x25};
    Block own = nested;
    own.name = own.record.common.name = "Vite";
    own.record.common.xrefIndex = 0;
    own.record.common.xref = {5, 0};
    Block unloaded = own;
    unloaded.record.unloaded = true;

    // The last four do not depend on an xref yet: a new record, a block of the
    // drawing and two xrefs of it.
    const std::vector<BlockRecord> before{nested.record,       block,      BlockRecord{},
                                          plainBlock().record, own.record, unloaded.record};
    for (const Version version : kVersions) {
        for (std::size_t from = 0; from < before.size(); ++from) {
            for (const Block& wanted : {nested, moved, own, unloaded}) {
                SCOPED_TRACE(std::to_string(static_cast<int>(version)) + " from " +
                             std::to_string(from) + " to " + wanted.name);
                BlockRecord expected = wanted.record;
                if (before[from].common.xref.value != expected.common.xref.value) {
                    expected.common.xref.code = 5;  // a new reference
                }
                BlockRecord record = before[from];
                ASSERT_EQ(fillBlock(record, wanted, version), std::nullopt);
                const auto again = decoded<BlockRecord>(encoded(record, version), version);
                EXPECT_EQ(again.common.xref.value, wanted.record.common.xref.value);
                EXPECT_EQ(again.blockFlags(), wanted.record.blockFlags());
                EXPECT_EQ(again, expected);
            }
        }
    }
}

TEST(DwgRebuildBlocks, TheOtherGroupsOfARecord) {
    Block block = plainBlock();
    block.record.units = 4;
    block.record.explodable = false;
    block.record.scaling = 1;
    block.record.layout = {5, 0x60};
    block.record.preview.assign(300, 0x5A);
    block.record.previewSize = 300;
    expectBlock(block);
}

TEST(DwgRebuildBlocks, TheListsOfARecordGrowAndShrink) {
    const auto listed = [](std::size_t count) {
        Block block = plainBlock();
        block.record.entities.clear();
        block.record.insertMarks.assign(count, 1);
        block.record.insertMarks.push_back(0);
        for (std::uint64_t index = 0; index < count; ++index) {
            block.record.entities.push_back({3, 0x40 + index});
            block.record.inserts.push_back({4, 0x50 + index});
        }
        block.record.entityCount = static_cast<std::int32_t>(count);
        return block;
    };
    for (const std::size_t from : {0U, 1U, 2U, 3U}) {
        for (const std::size_t to : {0U, 1U, 2U, 3U}) {
            SCOPED_TRACE(std::to_string(from) + " to " + std::to_string(to));
            for (const Version version : kVersions) {
                BlockRecord object = listed(from).record;
                ASSERT_EQ(fillBlock(object, listed(to), version), std::nullopt);
                EXPECT_EQ(object, listed(to).record);
                EXPECT_EQ(decoded<BlockRecord>(encoded(object, version), version), object);
            }
        }
    }
}

TEST(DwgRebuildBlocks, TheReferencesThatStayKeepTheirBits) {
    BlockRecord record = plainBlock().record;
    record.begin = {8, kBegin};
    record.entities = {{0, 0x40}, {6, 0x41}, {3, 0x42}};
    record.entityCount = 3;
    BlockRecord same = record;
    setOwnedObjects(same, kBegin, ownedObjects(record), kEnd);
    EXPECT_EQ(same, record);
    const std::array<std::uint64_t, 3> other{0x41, 0x43, 0x40};
    setOwnedObjects(same, kBegin, other, 0x33);
    EXPECT_EQ(same.begin, record.begin);
    EXPECT_EQ(same.entities, (std::vector<Handle>{{6, 0x41}, {3, 0x43}, {0, 0x40}}));
    EXPECT_EQ(same.end, (Handle{3, 0x33}));

    EntitySequence sequence{2, {{0, 0x40}, {6, 0x41}}, {7, 0x42}};
    setSequence(sequence, std::array<std::uint64_t, 1>{0x41}, 0x42);
    EXPECT_EQ(sequence.count, 1);
    EXPECT_EQ(sequence.members, (std::vector<Handle>{{6, 0x41}}));
    EXPECT_EQ(sequence.end, (Handle{7, 0x42}));
}

TEST(DwgRebuildBlocks, ARecordThatCannotBeFilled) {
    const Block block = plainBlock();
    const RawGroups groups = block.groups();
    BlockRecord created;
    EXPECT_EQ(fill(created, groups), "its BLOCK is not known");
    const RawGroups begin = block.beginGroups();
    for (const Version version : kVersions) {
        BlockRecord open;  // only its ENDBLK is missing
        setOwnedObjects(open, kBegin, {}, 0);
        EXPECT_EQ(fill(open, groups, version, namesIn(&begin)), "its ENDBLK is not known");
        setOwnedObjects(open, kBegin, {}, kEnd);
        EXPECT_EQ(fill(open, groups, version, namesIn(&begin)), std::nullopt);
    }
    BlockRecord object = block.record;
    EXPECT_EQ(fill(object, without(groups, 2)), "it has no name");
    const RawGroups wrong = with(block.beginGroups(), 70, "128");
    object = block.record;
    EXPECT_EQ(fill(object, groups, Version::AC1032, namesIn(&wrong)),
              "its BLOCK: group 70 has the wrong value \"128\"");

    // The bit 64 of other programs says nothing.
    const RawGroups referenced = with(block.beginGroups(), 70, "64");
    object = block.record;
    EXPECT_EQ(fill(object, groups, Version::AC1032, namesIn(&referenced)), std::nullopt);
    EXPECT_EQ(object, block.record);

    // A BLOCK without groups, which stayed raw, says nothing either.
    BlockRecord based = block.record;
    based.basePoint = {1.0, 2.0, 3.0};
    object = based;
    EXPECT_EQ(fill(object, groups), std::nullopt);
    EXPECT_EQ(object, based);
}

// ---------------------------------------------------------------------------
// BLOCK and ENDBLK
// ---------------------------------------------------------------------------

template <class T>
T blockEntity() {
    T entity;
    entity.common.object.handle = {0, kHandle};
    entity.common.object.owner = {4, 0x21};
    entity.common.mode = CommonEntity::kOwned;
    entity.common.layer = {5, 0x10};
    return entity;
}

TEST(DwgRebuildBlocks, ABlockKeepsOnlyItsName) {
    auto block = blockEntity<BlockBegin>();
    block.name = "*D1";
    const BlockData data{1, {1.0, 2.0, 3.0}, "vite.dwg", "Vite"};
    for (const Version version : kVersions) {
        // The record 21 has this name and these data.
        GroupsContext names = namesOut("", data);
        names.nameOf = [](std::uint64_t handle) {
            return std::optional<std::string>{handle == 0x21 ? "*D1" : "0"};
        };
        const RawGroups groups = groupsOf(block, version, names);
        for (const std::string_view before : {"*D1", "Vite", ""}) {
            BlockBegin object = block;
            object.name = before;
            ASSERT_EQ(fill(object, groups, version), std::nullopt);
            EXPECT_EQ(object, block);
            EXPECT_EQ(
                groupsOf(decoded<BlockBegin>(encoded(object, version), version), version, names),
                groups);
        }
        BlockBegin created;
        ASSERT_EQ(fill(created, groups, version), std::nullopt);
        EXPECT_EQ(created, block);
    }

    // Read without a name, which its record has whole.
    BlockBegin object = block;
    object.name.clear();
    const RawGroups groups = groupsOf(object);
    ASSERT_EQ(fill(object, groups), std::nullopt);
    EXPECT_EQ(object.name, "");
    BlockBegin created;
    ASSERT_EQ(fill(created, groups), std::nullopt);
    EXPECT_EQ(created.name, "Vite");
    EXPECT_EQ(fill(object, without(groups, 2)), "it has no name");
}

TEST(DwgRebuildBlocks, AnEndblkAndASeqend) {
    expectFilled({blockEntity<BlockEnd>(), BlockEnd{}}, blockEntity<BlockEnd>());
    expectFilled({blockEntity<SeqendEntity>(), SeqendEntity{}}, blockEntity<SeqendEntity>());
}

// ---------------------------------------------------------------------------
// INSERT and MINSERT
// ---------------------------------------------------------------------------

template <class T>
T plainInsert() {
    T insert;
    insert.common.object.handle = {0, kHandle};
    insert.common.layer = {5, 0x10};
    insert.insertion = {1.0, 2.0, 3.0};
    insert.block = {5, 0x21};
    return insert;
}

template <class T>
T fullInsert() {
    T insert = plainInsert<T>();
    insert.scaleMode = InsertEntity::kIndependent;
    insert.scale = {-1.0, 2.0, 0.5};
    insert.rotation = std::numbers::pi / 2;
    insert.normal = {0.0, 0.0, -1.0};
    insert.block = {5, 0x23};
    insert.hasAttributes = true;
    setSequence(insert.attributes, std::array<std::uint64_t, 2>{0x40, 0x41}, 0x42);
    return insert;
}

template <class T>
void expectInsert(const T& wanted) {
    std::vector<T> from{plainInsert<T>(), fullInsert<T>(), wanted, T{}};
    for (T& object : from) {
        object.attributes = wanted.attributes;  // from the caller
    }
    expectFilled(from, wanted);
}

template <class T>
void expectInserts() {
    expectInsert(plainInsert<T>());
    expectInsert(fullInsert<T>());
    const auto changed = [](const std::function<void(T&)>& change) {
        T insert = plainInsert<T>();
        change(insert);
        expectInsert(insert);
    };
    changed([](T& insert) { insert.block = {5, 0x23}; });
    changed([](T& insert) { insert.rotation = std::numbers::pi; });
    changed([](T& insert) { insert.normal = {0.0, 0.6, 0.8}; });
}

TEST(DwgRebuildBlocks, AnInsertTakesItsComputedGroups) {
    expectInserts<InsertEntity>();
}

TEST(DwgRebuildBlocks, AMinsertTakesItsComputedGroups) {
    expectInserts<MinsertEntity>();
    auto array = plainInsert<MinsertEntity>();
    array.columns = 2;
    array.rows = 3;
    array.columnSpacing = 10.0;
    array.rowSpacing = -5.0;
    expectInsert(array);
    MinsertEntity object = array;
    ASSERT_EQ(fill(object, groupsOf(plainInsert<MinsertEntity>())), std::nullopt);
    EXPECT_EQ(object.columns, 1);
    EXPECT_EQ(object.rows, 1);
    EXPECT_EQ(object.columnSpacing, 0.0);
    EXPECT_EQ(object.rowSpacing, 0.0);
}

TEST(DwgRebuildBlocks, TheScaleHasTheShortestForm) {
    struct Case {
        Point3 scale;
        std::uint8_t mode;
    };

    for (const Case& each :
         {Case{{1.0, 1.0, 1.0}, InsertEntity::kNoScale},
          Case{{2.5, 2.5, 2.5}, InsertEntity::kUniform},
          Case{{-1.0, -1.0, -1.0}, InsertEntity::kUniform},
          Case{{1.0, 2.0, 1.0}, InsertEntity::kUnitX}, Case{{1.0, 1.0, 2.0}, InsertEntity::kUnitX},
          Case{{-1.0, 1.0, 1.0}, InsertEntity::kIndependent},
          Case{{2.0, 2.0, 1.0}, InsertEntity::kIndependent}}) {
        auto wanted = plainInsert<InsertEntity>();
        wanted.scaleMode = each.mode;
        wanted.scale = each.scale;
        expectInsert(wanted);
    }
    // The same scale in another form keeps its bits.
    auto insert = plainInsert<InsertEntity>();
    insert.scaleMode = InsertEntity::kIndependent;
    insert.scale = {2.0, 2.0, 2.0};
    InsertEntity object = insert;
    ASSERT_EQ(fill(object, groupsOf(insert)), std::nullopt);
    EXPECT_EQ(object.scaleMode, InsertEntity::kIndependent);
}

TEST(DwgRebuildBlocks, TheAttributesOfAnInsertGrowAndShrink) {
    const auto listed = [](std::uint64_t count) {
        auto insert = plainInsert<InsertEntity>();
        insert.hasAttributes = true;
        std::vector<std::uint64_t> members;
        for (std::uint64_t index = 0; index < count; ++index) {
            members.push_back(0x40 + index);
        }
        setSequence(insert.attributes, members, 0x4F);
        return insert;
    };
    const auto none = plainInsert<InsertEntity>();
    for (const std::uint64_t to : {0U, 1U, 2U, 3U}) {
        std::vector<InsertEntity> from{none, listed(0), listed(1), listed(2), listed(3)};
        for (InsertEntity& object : from) {
            setSequence(object.attributes, sequenceHandles(listed(to).attributes), 0x4F);
            object.attributes.members.pop_back();  // the SEQEND
            --object.attributes.count;
        }
        expectFilled(from, listed(to));
    }
    InsertEntity object = listed(2);
    ASSERT_EQ(fill(object, groupsOf(none)), std::nullopt);
    EXPECT_FALSE(object.hasAttributes);
    EXPECT_EQ(object.attributes.count, 0);
    EXPECT_TRUE(object.attributes.members.empty());
    object = none;
    EXPECT_EQ(fill(object, groupsOf(listed(2))), "its attributes and their SEQEND are not known");
}

TEST(DwgRebuildBlocks, AnInsertOfAnotherProgram) {
    const auto plain = plainInsert<InsertEntity>();
    const RawGroups groups = groupsOf(plain);
    auto object = fullInsert<InsertEntity>();
    ASSERT_EQ(fill(object, withLast(groups, {{66, "0"},
                                             {41, "1.0"},
                                             {42, "1"},
                                             {43, "1.0"},
                                             {50, "0.0"},
                                             {70, "1"},
                                             {71, "0"},
                                             {44, "5.0"},
                                             {45, "0.0"},
                                             {210, "0.0"},
                                             {220, "0.0"},
                                             {230, "1.0"}})),
              std::nullopt);
    EXPECT_EQ(groupsOf(object), groups);
    EXPECT_EQ(object.scaleMode, InsertEntity::kNoScale);

    object = plain;
    EXPECT_EQ(fill(object, withLast(groups, {{70, "2"}})), "group 70 has the wrong value \"2\"");
    object = plain;
    EXPECT_EQ(fill(object, without(groups, 2)), "it names no block");
    object = plain;
    EXPECT_EQ(fill(object, with(groups, 2, "Assente")), "there is no block named \"Assente\"");
}

/// The groups of a MINSERT with the subclass of an INSERT.
RawGroups asInsert(RawGroups groups) {
    const std::size_t marker = positionOf(groups, 100, 2);
    EXPECT_EQ(groups[marker].value, "AcDbMInsertBlock");
    groups[marker].value = "AcDbBlockReference";
    return groups;
}

TEST(DwgRebuildBlocks, AMinsertWithTheSubclassOfAnInsert) {
    auto array = plainInsert<MinsertEntity>();
    array.columns = 2;
    array.columnSpacing = 5.0;  // the INSERT 101 of inserimenti-non-gestiti
    auto full = fullInsert<MinsertEntity>();
    full.columns = 3;
    full.rows = 4;
    full.columnSpacing = -2.5;
    full.rowSpacing = 7.0;
    auto rows = plainInsert<MinsertEntity>();
    rows.rows = 2;
    rows.rowSpacing = 6.0;
    for (const MinsertEntity& wanted : {array, full, rows}) {
        for (const Version version : kVersions) {
            const RawGroups groups = groupsOf(wanted, version);
            for (const MinsertEntity& from : {MinsertEntity{}, array, full, rows}) {
                MinsertEntity object = from;
                object.attributes = wanted.attributes;  // from the caller
                ASSERT_EQ(fill(object, asInsert(groups), version), std::nullopt);
                EXPECT_TRUE(sameBits(encoded(object, version), encoded(wanted, version)));
                const auto again = decoded<MinsertEntity>(encoded(object, version), version);
                EXPECT_EQ(again.columns, wanted.columns);
                EXPECT_EQ(again.rows, wanted.rows);
                EXPECT_EQ(again.columnSpacing, wanted.columnSpacing);
                EXPECT_EQ(again.rowSpacing, wanted.rowSpacing);
                EXPECT_EQ(groupsOf(again, version), groups);
            }
        }
    }

    // All the groups of that INSERT: the values that the DXF can leave out too.
    const RawGroups groups = asInsert(groupsOf(array));
    const RawGroups defaults{{41, "1"}, {42, "1"}, {43, "1"}, {50, "0"}, {71, "1"}, {45, "0"}};
    MinsertEntity object;
    ASSERT_EQ(fill(object, withLast(groups, defaults)), std::nullopt);
    EXPECT_EQ(groupsOf(object), groupsOf(array));
    // No rows are one, as for an INSERT.
    object = {};
    ASSERT_EQ(fill(object, withLast(groups, {{71, "0"}})), std::nullopt);
    EXPECT_EQ(object.rows, 1);

    object = {};
    EXPECT_EQ(fill(object, with(groups, 2, "Assente")), "there is no block named \"Assente\"");
    object = {};
    EXPECT_EQ(fill(object, without(groups, 2)), "it names no block");
    object = {};
    EXPECT_EQ(fill(object, withLast(groups, {{40, "1.0"}})),
              "there is no place for group 40 \"1.0\"");
}

TEST(DwgRebuildBlocks, TheSubclassOrTheCountsTellAMinsert) {
    const auto typeOf = [](const RawGroups& groups) {
        const ObjectType* const row = typeToWrite(objectTypes(), "INSERT", groups);
        return row == nullptr ? std::nullopt : row->fixed;
    };
    const RawGroups single = groupsOf(plainInsert<InsertEntity>());
    EXPECT_EQ(typeOf(single), FixedType::Insert);
    EXPECT_EQ(typeOf(withLast(single, {{70, "1"}, {71, "0"}})), FixedType::Insert);
    EXPECT_EQ(typeOf(withLast(single, {{70, "2"}, {71, "1"}})), FixedType::Minsert);
    EXPECT_EQ(typeOf(withLast(single, {{70, "1"}, {71, "     3"}})), FixedType::Minsert);
    EXPECT_EQ(typeOf(groupsOf(plainInsert<MinsertEntity>())), FixedType::Minsert);
    for (const std::string_view name : {"BLOCK_RECORD", "BLOCK", "ENDBLK", "DIMSTYLE", "SEQEND"}) {
        EXPECT_NE(typeToWrite(objectTypes(), name, {}), nullptr) << name;
    }
}

// ---------------------------------------------------------------------------
// DIMSTYLE
// ---------------------------------------------------------------------------

DimStyleRecord plainStyle() {
    DimStyleRecord style;
    style.common.object.handle = {0, kHandle};
    style.common.object.owner = {4, 0xA};
    style.common.name = "Quote";
    style.dimtxsty = {5, 0x17};
    return style;
}

/// Every variable with another value than the one that the DXF leaves out.
DimStyleRecord fullStyle() {
    const auto indexed = [](std::uint32_t index) {
        constexpr std::uint32_t kByIndex = 0xc3000000;
        CmColor color;
        color.rgb = kByIndex + index;
        return color;
    };
    DimStyleRecord style = plainStyle();
    style.flag = true;
    style.dimpost = "<> mm";
    style.dimapost = "[] in";
    double next = 2.0;
    for (double* const real :
         {&style.dimscale, &style.dimasz, &style.dimexo, &style.dimdli, &style.dimexe,
          &style.dimrnd, &style.dimdle, &style.dimtp, &style.dimtm, &style.dimfxl, &style.dimtxt,
          &style.dimcen, &style.dimtsz, &style.dimaltf, &style.dimlfac, &style.dimtvp,
          &style.dimtfac, &style.dimgap, &style.dimaltrnd}) {
        *real = next;
        next += 0.5;
    }
    style.dimjogang = std::numbers::pi / 2;
    std::int16_t code = 5;
    for (std::int16_t* const integer :
         {&style.dimtfill, &style.dimtad,   &style.dimzin,  &style.dimazin,  &style.dimarcsym,
          &style.dimaltd,  &style.dimadec,  &style.dimdec,  &style.dimtdec,  &style.dimaltu,
          &style.dimalttd, &style.dimaunit, &style.dimfrac, &style.dimlunit, &style.dimdsep,
          &style.dimtmove, &style.dimjust,  &style.dimtolj, &style.dimtzin,  &style.dimaltz,
          &style.dimalttz, &style.dimatfit, &style.dimlwd,  &style.dimlwe}) {
        *integer = code++;
    }
    for (bool* const flag :
         {&style.dimtol, &style.dimlim, &style.dimtih, &style.dimtoh, &style.dimse1, &style.dimse2,
          &style.dimalt, &style.dimtofl, &style.dimsah, &style.dimtix, &style.dimsoxd,
          &style.dimsd1, &style.dimsd2, &style.dimupt, &style.dimfxlon, &style.dimtxtdirection}) {
        *flag = !*flag;
    }
    style.dimtfillclr = indexed(1);
    style.dimclrd = indexed(2);
    style.dimclre = indexed(3);
    style.dimclrt = indexed(4);
    style.dimtxsty = {5, 0x18};
    std::uint64_t handle = 0x70;
    for (Handle* const reference : {&style.dimldrblk, &style.dimblk, &style.dimblk1, &style.dimblk2,
                                    &style.dimltype, &style.dimltex1, &style.dimltex2}) {
        *reference = {5, handle++};
    }
    return style;
}

/// The fields that no group tells, not at their default.
DimStyleRecord withDwgOnly(DimStyleRecord style) {
    style.dimaltmzf = 12.0;
    style.dimaltmzs = "cm";
    style.dimmzf = 13.0;
    style.dimmzs = "mm";
    return style;
}

TEST(DwgRebuildBlocks, EveryVariableOfADimStyle) {
    expectFilled({plainStyle(), fullStyle(), DimStyleRecord{}}, fullStyle());
    expectFilled({plainStyle(), fullStyle(), DimStyleRecord{}}, plainStyle());
    expectFilled({withDwgOnly(plainStyle()), withDwgOnly(fullStyle())}, withDwgOnly(fullStyle()));
    expectFilled({withDwgOnly(plainStyle()), withDwgOnly(fullStyle())}, withDwgOnly(plainStyle()));
}

TEST(DwgRebuildBlocks, EachVariableOfADimStyleComesAndGoes) {
    const RawGroups all = groupsOf(fullStyle());
    const std::size_t first = positionOf(all, 70) + 1;
    EXPECT_EQ(all.size() - first, kDimStyleOrder.size());  // and the DIMTFILLCLR, without the 70
    for (std::size_t index = first; index < all.size(); ++index) {
        if (all[index].code == 340) {
            continue;  // below
        }
        SCOPED_TRACE(std::to_string(all[index].code) + " at " + std::to_string(index));
        const RawGroups fewer = withoutAt(all, index);
        for (const Version version : kVersions) {
            DimStyleRecord object = fullStyle();
            ASSERT_EQ(fill(object, fewer, version), std::nullopt);
            EXPECT_EQ(groupsOf(decoded<DimStyleRecord>(encoded(object, version), version), version),
                      fewer);
            ASSERT_EQ(fill(object, all, version), std::nullopt);
            EXPECT_EQ(object, fullStyle());
        }
    }
}

TEST(DwgRebuildBlocks, TheComputedGroupsOfADimStyle) {
    const DimStyleRecord plain = plainStyle();
    const RawGroups groups = groupsOf(plain);
    DimStyleRecord expected = plain;
    DimStyleRecord object = plain;
    ASSERT_EQ(fill(object, with(groups, 70, "1")), std::nullopt);
    expected.flag = true;
    EXPECT_EQ(object, expected);

    // The values that the DXF leaves out, written by another program.
    RawGroups explicitly = groups;
    const RawGroups defaults{{50, "45.0"}, {73, "1"}, {74, "1"}, {78, "0"}, {176, "0"}, {342, "0"}};
    explicitly.insert(explicitly.end() - 1, defaults.begin(), defaults.end());
    for (const DimStyleRecord& from : {plain, fullStyle(), DimStyleRecord{}}) {
        object = from;
        ASSERT_EQ(fill(object, explicitly), std::nullopt);
        EXPECT_EQ(groupsOf(object), groups);
    }

    // An angle that does not change keeps its bits.
    expected = plain;
    expected.dimjogang = 1.0 / 3.0;
    object = expected;
    ASSERT_EQ(fill(object, groupsOf(expected)), std::nullopt);
    EXPECT_EQ(object, expected);

    expected = plain;
    expected.common.name = "parte|Quote";
    expected.common.xref = {5, 0x22};
    expected.common.xrefIndex = CommonTableRecord::kXrefDependentIndexBit;
    expectFilled({plain, expected, DimStyleRecord{}}, expected);
}

TEST(DwgRebuildBlocks, ADimStyleWithoutATextStyleHasStandard) {
    const RawGroups groups = without(groupsOf(plainStyle()), 340);
    for (const DimStyleRecord& from : {DimStyleRecord{}, fullStyle()}) {
        DimStyleRecord object = from;
        ASSERT_EQ(fill(object, groups), std::nullopt);
        EXPECT_EQ(object, plainStyle());
    }
    DimStyleRecord object = plainStyle();
    object.dimtxsty = {5, 0};
    const DimStyleRecord before = object;
    ASSERT_EQ(fill(object, groups), std::nullopt);
    EXPECT_EQ(object, before);
}

TEST(DwgRebuildBlocks, TheArrowsOfAnOldDimStyleAreNames) {
    const RawGroups groups = withLast(groupsOf(plainStyle()), {{5, "Vite"}, {6, ""}, {7, "_Dot"}});
    DimStyleRecord object;
    ASSERT_EQ(fill(object, groups), std::nullopt);
    DimStyleRecord expected = plainStyle();
    expected.dimblk = {5, 0x21};
    expected.dimblk2 = {5, 0x24};
    EXPECT_EQ(object, expected);
    // The handle says more than the name.
    object = {};
    ASSERT_EQ(fill(object, withLast(groups, {{342, "23"}})), std::nullopt);
    EXPECT_EQ(object.dimblk, (Handle{5, 0x23}));
    EXPECT_EQ(fill(object, withLast(groupsOf(plainStyle()), {{6, "Assente"}})),
              "there is no block named \"Assente\"");
}

// ---------------------------------------------------------------------------
// The defaults
// ---------------------------------------------------------------------------

TEST(DwgRebuildBlocks, TheDwgOnlyFieldsOfNewObjectsAreThoseOfAutoCad) {
    // Of the BLOCK_RECORD 70 and of the DIMSTYLE 58 of dwg-entita-base-2018.
    constexpr Handle kNothing{5, 0};
    const Block block = plainBlock();
    BlockRecord record;
    ASSERT_EQ(fillBlock(record, block, Version::AC1032), std::nullopt);
    EXPECT_EQ(record.common.xref, kNothing);
    EXPECT_EQ(record.layout, kNothing);
    EXPECT_EQ(record.begin, (Handle{3, kBegin}));
    EXPECT_EQ(record.end, (Handle{3, kEnd}));
    EXPECT_EQ(record.insertMarks, std::vector<std::uint8_t>{0});
    DimStyleRecord style;
    ASSERT_EQ(fill(style, groupsOf(plainStyle())), std::nullopt);
    EXPECT_EQ(style.common.xref, kNothing);
    EXPECT_EQ(style.dimaltmzf, 100.0);
    EXPECT_EQ(style.dimmzf, 100.0);
    EXPECT_EQ(style.dimblk, kNothing);
    EXPECT_EQ(style.dimltype, kNothing);
}

// ---------------------------------------------------------------------------
// The test drawings
// ---------------------------------------------------------------------------

/// The names and the groups of a drawing, for the objects of this family.
class Surroundings {
public:
    explicit Surroundings(const DecodedDrawing& drawing) : m_drawing(drawing) {
        for (const auto& entry : drawing.objects) {
            if (entry.type->section == DxfSection::Tables &&
                entry.object->recordName() != nullptr) {
                m_names.emplace_back(entry.type->dxfName,
                                     drawing.context.nameOf(entry.handle).value_or(""),
                                     entry.handle);
            }
        }
    }

    [[nodiscard]] GroupsInContext context() {
        return {
            [this](std::string_view table, std::string_view name) -> std::optional<std::uint64_t> {
                for (const auto& [ofTable, each, handle] : m_names) {
                    if (ofTable == table && core::sameTableName(dxfValue(each), name)) {
                        return handle;
                    }
                }
                return std::nullopt;
            },
            [this](std::uint64_t handle) {
                return groupsOf(handle);
            }};
    }

private:
    [[nodiscard]] const RawGroups* groupsOf(std::uint64_t handle) {
        const auto entry =
            std::ranges::lower_bound(m_drawing.objects, handle, {}, &DecodedEntry::handle);
        if (entry == m_drawing.objects.end() || entry->handle != handle) {
            return nullptr;
        }
        RawGroups& groups = m_groups[handle];
        if (groups.empty()) {
            // Not insert() at the beginning: GCC 13 at -O3 warns of a false null
            // dereference in it (-Wnull-dereference).
            RawGroups described =
                entry->object->groups(m_drawing.version, m_drawing.context).groups;
            groups.reserve(described.size() + 1);
            groups.push_back({0, std::string{entry->type->dxfName}});
            std::ranges::move(described, std::back_inserter(groups));
        }
        return &groups;
    }

    const DecodedDrawing& m_drawing;
    std::vector<std::tuple<std::string_view, std::string, std::uint64_t>> m_names;
    std::map<std::uint64_t, RawGroups> m_groups;
};

/// The same groups, with the tolerance of `rebuild` for the angles, which go to
/// degrees and back.
void expectSameGroups(const RawGroups& actual, const RawGroups& wanted) {
    ASSERT_EQ(actual.size(), wanted.size());
    for (std::size_t index = 0; index < wanted.size(); ++index) {
        ASSERT_EQ(actual[index].code, wanted[index].code);
        if (wanted[index].code == 50) {
            EXPECT_NEAR(parseNumber(actual[index].value).value_or(0.0),
                        parseNumber(wanted[index].value).value_or(1.0), 1e-9);
        } else {
            EXPECT_EQ(actual[index].value, wanted[index].value) << wanted[index].code;
        }
    }
}

/// A new object, with the lists of `read` and the groups of the drawing.
template <class T>
void expectRebuiltFromNothing(const DecodedEntry& entry, const DecodedDrawing& drawing,
                              const GroupsInContext& context) {
    const Version version = drawing.version;
    const T read = decoded<T>(entry.object->encode(version, entry.handle), version, entry.handle);
    T object;
    if constexpr (std::same_as<T, BlockRecord>) {
        setOwnedObjects(object, read.begin.value, ownedObjects(read), read.end.value);
    } else if constexpr (std::derived_from<T, InsertEntity>) {
        std::vector<std::uint64_t> members = sequenceHandles(read.attributes);
        members.pop_back();
        setSequence(object.attributes, members, read.attributes.end.value);
    }
    const RawGroups groups = objectGroups(read, version, drawing.context).groups;
    const auto failure = fillFields(detail::describedFields(object), groups, version, context);
    ASSERT_EQ(failure, std::nullopt);
    expectSameGroups(objectGroups(object, version, drawing.context).groups, groups);
    if constexpr (std::same_as<T, BlockRecord>) {
        EXPECT_EQ(object.common.name, read.common.name);
        EXPECT_EQ(object.begin, read.begin);
        EXPECT_EQ(object.entities, read.entities);
        EXPECT_EQ(object.end, read.end);
        EXPECT_EQ(object.insertMarks, read.insertMarks);
        EXPECT_EQ(blockData(object).flags, blockData(read).flags);
        EXPECT_EQ(object.basePoint, read.basePoint);
        EXPECT_EQ(object.path, read.path);
        EXPECT_EQ(object.description, read.description);
    } else if constexpr (std::same_as<T, BlockBegin>) {
        EXPECT_EQ(object.name, read.name);
    } else if constexpr (std::derived_from<T, InsertEntity>) {
        EXPECT_EQ(object.scaleMode, read.scaleMode);
        EXPECT_EQ(object.attributes.members, read.attributes.members);
    }
}

void expectRebuilt(FixedType type, const DecodedEntry& entry, const DecodedDrawing& drawing,
                   const GroupsInContext& context) {
    switch (type) {
        case FixedType::BlockHeader:
            expectRebuiltFromNothing<BlockRecord>(entry, drawing, context);
            break;
        case FixedType::Block:
            expectRebuiltFromNothing<BlockBegin>(entry, drawing, context);
            break;
        case FixedType::Endblk:
            expectRebuiltFromNothing<BlockEnd>(entry, drawing, context);
            break;
        case FixedType::Insert:
            expectRebuiltFromNothing<InsertEntity>(entry, drawing, context);
            break;
        case FixedType::Minsert:
            expectRebuiltFromNothing<MinsertEntity>(entry, drawing, context);
            break;
        case FixedType::Seqend:
            expectRebuiltFromNothing<SeqendEntity>(entry, drawing, context);
            break;
        default:
            expectRebuiltFromNothing<DimStyleRecord>(entry, drawing, context);
            break;
    }
}

constexpr std::array kFamily{FixedType::BlockHeader, FixedType::Block,   FixedType::Endblk,
                             FixedType::Insert,      FixedType::Minsert, FixedType::Seqend,
                             FixedType::Dimstyle};

bool isOfFamily(const ObjectType& type) {
    return type.fixed && std::ranges::find(kFamily, *type.fixed) != kFamily.end();
}

/// Every object of the family in the drawings of a version: its own groups do
/// not change its bits, and a new object takes them.
void expectDrawings(std::string_view year) {
    std::map<FixedType, int> counts;
    for (const auto& file : std::filesystem::directory_iterator(TG_DWG_WRITE_TEST_SOURCES)) {
        const std::string name = file.path().filename().string();
        // dwg-grande has no other case, and the rebuild of its case reads it.
        if (!name.starts_with("dwg-") || !name.ends_with(year) ||
            name.starts_with("dwg-versioni-rifiutate") || name.starts_with("dwg-grande")) {
            continue;
        }
        SCOPED_TRACE(name);
        const std::ifstream stream(file.path(), std::ios::binary);
        // Not std::istreambuf_iterator: see cadx_test.cpp.
        std::ostringstream buffer;
        buffer << stream.rdbuf();
        const std::string bytes = std::move(buffer).str();
        const auto error =
            withDecodedDrawing(bytes, objectTypes(), [&](const DecodedDrawing& drawing) {
                Surroundings surroundings{drawing};
                const GroupsInContext context = surroundings.context();
                for (const auto& entry : drawing.objects) {
                    // Not a search here in an array of expectDrawings(): MSVC took
                    // every object, from the TABLE 1 on.
                    if (!isOfFamily(*entry.type)) {
                        continue;
                    }
                    const FixedType type = entry.type->fixed.value_or(FixedType::Block);
                    SCOPED_TRACE(std::string{entry.type->dxfName} + " " + handleText(entry.handle));
                    ++counts[type];
                    const Version version = drawing.version;
                    const EncodedObject bits = entry.object->encode(version, entry.handle);
                    const auto object = entry.type->decode(version, entry.handle, streamsOf(bits));
                    ASSERT_TRUE(object.ok());
                    const RawGroups groups = entry.object->groups(version, drawing.context).groups;
                    const auto failure = object.value()->update(groups, version, context);
                    ASSERT_FALSE(failure.has_value()) << (failure ? failure->message : "");
                    EXPECT_TRUE(sameBits(object.value()->encode(version, entry.handle), bits));
                    expectRebuilt(type, entry, drawing, context);
                }
            });
        EXPECT_FALSE(error.has_value()) << (error ? error->message : "");
    }
    for (const FixedType type : kFamily) {
        EXPECT_GT(counts[type], 0) << static_cast<int>(type);
    }
}

TEST(DwgRebuildBlocks, TheObjectsOfTheDrawingsOf2010) {
    expectDrawings("-2010");
}

TEST(DwgRebuildBlocks, TheObjectsOfTheDrawingsOf2013) {
    expectDrawings("-2013");
}

TEST(DwgRebuildBlocks, TheObjectsOfTheDrawingsOf2018) {
    expectDrawings("-2018");
}

}  // namespace
}  // namespace tg::io::dwg
