// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs
// (readExtendedData, readExtendedDataRecords) and src/ACadSharp/CadUtils.cs (ToValue).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/decode.c (dwg_decode_eed, dwg_decode_eed_data).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_common.hpp"

#include "dwg_groups_in.hpp"
#include "dwg_io.hpp"
#include "tg/core/layer.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace tg::io::dwg {
namespace {

constexpr std::size_t kByteBits = 8;
constexpr std::size_t kHandleBytes = 8;  // 1003 and 1005: eight bytes, big-endian
constexpr std::size_t kPointBytes = 24;  // three RD
constexpr std::size_t kRealBytes = 8;
constexpr std::size_t kShortBytes = 2;
constexpr std::size_t kLongBytes = 4;
constexpr std::size_t kCodeBytes = 1;
constexpr std::size_t kLengthBytes = 1;        // the length of a 1004 chunk
constexpr std::size_t kStringLengthBytes = 2;  // the length of a 1000 string
constexpr std::size_t kUnitBytes = 2;          // a UTF-16 unit

// The DXF value of the lineweight indices 0-23 (ACadSharp, CadUtils).
constexpr std::array<int, 24> kLineweights{0,  5,  9,  13, 15, 18,  20,  25,  30,  35,  40,  50,
                                           53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211};
constexpr std::uint8_t kLineweightByBlock = 30;
constexpr std::uint8_t kLineweightDefault = 31;
constexpr int kByLayerValue = -1;
constexpr int kByBlockValue = -2;
constexpr int kDefaultValue = -3;

Error damaged(std::string_view detail, std::size_t position) {
    return {Error::Kind::Malformed, 0,
            "damaged DWG file: " + std::string(detail) + " at bit " + std::to_string(position)};
}

/// The bytes of the value of an item, without its code byte.
std::size_t valueBytes(const XdataItem& item) {
    switch (item.code) {
        case XdataItem::kString:
            return kStringLengthBytes + kUnitBytes * fromWtf8(item.text).size();
        case XdataItem::kBrace:
            return 1;
        case XdataItem::kLayer:
        case XdataItem::kHandle:
            return kHandleBytes;
        case XdataItem::kBinary:
            return kLengthBytes + item.bytes.size();
        case XdataItem::kShort:
            return kShortBytes;
        case XdataItem::kLong:
            return kLongBytes;
        default:
            break;
    }
    if (item.code >= XdataItem::kPoint && item.code <= XdataItem::kDirection) {
        return kPointBytes;
    }
    assert(item.code >= XdataItem::kReal && item.code <= XdataItem::kScale);
    return kRealBytes;
}

/// Reads one application's items, which fill `size` bytes exactly.
class XdataItemReader {
public:
    XdataItemReader(BitReader& data, std::size_t size) : m_data(data), m_left(size) {}

    [[nodiscard]] bool done() const { return m_left == 0; }

    [[nodiscard]] Result<XdataItem> read() {
        auto code = take(kCodeBytes, [this] { return m_data.readRC(); });
        if (!code.ok()) {
            return code.error();
        }
        XdataItem item;
        item.code = code.value();
        if (auto error = readValue(item)) {
            return *std::move(error);
        }
        return item;
    }

private:
    template <class Read>
    auto take(std::size_t bytes, const Read& read) -> decltype(read()) {
        if (bytes > m_left) {
            return damaged("extended data item larger than its application data",
                           m_data.position());
        }
        m_left -= bytes;
        return read();
    }

    std::optional<Error> readValue(XdataItem& item) {
        switch (item.code) {
            case XdataItem::kString:
                return readString(item);
            case XdataItem::kBrace: {
                auto value = take(1, [this] { return m_data.readRC(); });
                return keep(value, [&item](std::uint8_t brace) { item.closing = brace != 0; });
            }
            case XdataItem::kLayer:
            case XdataItem::kHandle:
                return readBigEndianHandle(item);
            case XdataItem::kBinary:
                return readBinary(item);
            case XdataItem::kShort: {
                auto value = take(kShortBytes, [this] { return m_data.readRS(); });
                return keep(value, [&item](std::int16_t number) { item.shortValue = number; });
            }
            case XdataItem::kLong: {
                auto value = take(kLongBytes, [this] { return m_data.readRL(); });
                return keep(value, [&item](std::int32_t number) { item.longValue = number; });
            }
            default:
                break;
        }
        if (item.code >= XdataItem::kPoint && item.code <= XdataItem::kDirection) {
            auto value = take(kPointBytes, [this] { return m_data.read3RD(); });
            return keep(value, [&item](const Point3& point) { item.point = point; });
        }
        if (item.code >= XdataItem::kReal && item.code <= XdataItem::kScale) {
            auto value = take(kRealBytes, [this] { return m_data.readRD(); });
            return keep(value, [&item](double real) { item.real = real; });
        }
        return damaged("extended data code " + std::to_string(item.code) + " is not known",
                       m_data.position());
    }

    template <class T, class Store>
    static std::optional<Error> keep(const Result<T>& value, const Store& store) {
        if (!value.ok()) {
            return value.error();
        }
        store(value.value());
        return std::nullopt;
    }

    std::optional<Error> readString(XdataItem& item) {
        auto length = take(kStringLengthBytes, [this] { return m_data.readRS(); });
        if (!length.ok()) {
            return length.error();
        }
        const auto count = static_cast<std::size_t>(std::bit_cast<std::uint16_t>(length.value()));
        if (count > m_left / kUnitBytes) {
            return damaged("extended data string longer than its application data",
                           m_data.position());
        }
        std::u16string units;
        units.reserve(count);
        for (std::size_t index = 0; index < count; ++index) {
            auto unit = take(kUnitBytes, [this] { return m_data.readRS(); });
            if (!unit.ok()) {
                return unit.error();
            }
            units.push_back(static_cast<char16_t>(std::bit_cast<std::uint16_t>(unit.value())));
        }
        item.text = toWtf8(units);
        return std::nullopt;
    }

    std::optional<Error> readBigEndianHandle(XdataItem& item) {
        if (kHandleBytes > m_left) {
            return damaged("extended data item larger than its application data",
                           m_data.position());
        }
        std::uint64_t value = 0;
        for (std::size_t index = 0; index < kHandleBytes; ++index) {
            auto byte = take(1, [this] { return m_data.readRC(); });
            if (!byte.ok()) {
                return byte.error();
            }
            value = (value << kByteBits) | byte.value();
        }
        item.handle = value;
        return std::nullopt;
    }

    std::optional<Error> readBinary(XdataItem& item) {
        auto length = take(kLengthBytes, [this] { return m_data.readRC(); });
        if (!length.ok()) {
            return length.error();
        }
        if (length.value() > m_left) {
            return damaged("extended data chunk longer than its application data",
                           m_data.position());
        }
        item.bytes.reserve(length.value());
        for (std::size_t index = 0; index < length.value(); ++index) {
            auto byte = take(1, [this] { return m_data.readRC(); });
            if (!byte.ok()) {
                return byte.error();
            }
            item.bytes.push_back(byte.value());
        }
        return std::nullopt;
    }

    BitReader& m_data;
    std::size_t m_left;
};

void writeItem(BitWriter& data, const XdataItem& item) {
    data.writeRC(item.code);
    switch (item.code) {
        case XdataItem::kString: {
            const auto units = fromWtf8(item.text);
            assert(units.size() <= std::numeric_limits<std::uint16_t>::max());
            data.writeRS(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(units.size())));
            for (const auto unit : units) {
                data.writeRS(std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(unit)));
            }
            return;
        }
        case XdataItem::kBrace:
            data.writeRC(item.closing ? 1 : 0);
            return;
        case XdataItem::kLayer:
        case XdataItem::kHandle:
            for (std::size_t index = kHandleBytes; index > 0; --index) {
                data.writeRC(static_cast<std::uint8_t>(item.handle >> ((index - 1) * kByteBits)));
            }
            return;
        case XdataItem::kBinary:
            assert(item.bytes.size() <= std::numeric_limits<std::uint8_t>::max());
            data.writeRC(static_cast<std::uint8_t>(item.bytes.size()));
            for (const auto byte : item.bytes) {
                data.writeRC(byte);
            }
            return;
        case XdataItem::kShort:
            data.writeRS(item.shortValue);
            return;
        case XdataItem::kLong:
            data.writeRL(item.longValue);
            return;
        default:
            break;
    }
    if (item.code >= XdataItem::kPoint && item.code <= XdataItem::kDirection) {
        data.write3RD(item.point);
        return;
    }
    data.writeRD(item.real);
}

}  // namespace

Result<Xdata> readXdata(BitReader& data, std::uint64_t objectHandle) {
    Xdata xdata;
    for (;;) {
        const auto size = data.readBS();
        if (!size.ok()) {
            return size.error();
        }
        if (size.value() == 0) {
            return xdata;
        }
        if (size.value() < 0) {
            return damaged("negative extended data size", data.position());
        }
        auto application = data.readH(objectHandle);
        if (!application.ok()) {
            return application.error();
        }
        const auto bytes = static_cast<std::size_t>(size.value());
        if (bytes > data.remaining() / kByteBits) {
            return damaged("extended data larger than the object", data.position());
        }
        XdataApp app{application.value(), {}};
        XdataItemReader items(data, bytes);
        while (!items.done()) {
            auto item = items.read();
            if (!item.ok()) {
                return item.error();
            }
            app.items.push_back(std::move(item).value());
        }
        xdata.push_back(std::move(app));
    }
}

std::size_t xdataBytes(const XdataApp& app) {
    std::size_t size = 0;
    for (const auto& item : app.items) {
        size += kCodeBytes + valueBytes(item);
    }
    return size;
}

void writeXdata(BitWriter& data, const Xdata& xdata, std::uint64_t objectHandle) {
    for (const auto& app : xdata) {
        const std::size_t size = xdataBytes(app);
        assert(size > 0 && size <= kHighestXdataBytes);
        data.writeBS(static_cast<std::int16_t>(size));
        data.writeH(app.application, objectHandle);
        for (const auto& item : app.items) {
            writeItem(data, item);
        }
    }
    data.writeBS(0);
}

int lineweightValue(std::uint8_t index) {
    if (index < kLineweights.size()) {
        return kLineweights.at(index);
    }
    if (index == CommonEntity::kLineweightByLayer || index == CommonEntity::kLineweightByLayerToo) {
        return kByLayerValue;
    }
    if (index == kLineweightByBlock) {
        return kByBlockValue;
    }
    return kDefaultValue;
}

std::optional<std::uint8_t> lineweightIndex(int value) {
    switch (value) {
        case kByLayerValue:
            return CommonEntity::kLineweightByLayer;
        case kByBlockValue:
            return kLineweightByBlock;
        case kDefaultValue:
            return kLineweightDefault;
        default:
            break;
    }
    for (std::size_t index = 0; index < kLineweights.size(); ++index) {
        if (kLineweights.at(index) == value) {
            return static_cast<std::uint8_t>(index);
        }
    }
    return std::nullopt;
}

void fromGroups(CommonObject& object, GroupsReader& groups) {
    const auto reactors = groups.all(330, "{ACAD_REACTORS").size();
    object.reactorCount = static_cast<std::int32_t>(reactors);
    object.reactors.resize(reactors);
    object.noXdictionary = groups.first(360, "{ACAD_XDICTIONARY") == nullptr;
}

void fromGroups(CommonTableRecord& record, GroupsReader& groups) {
    fromGroups(record.object, groups);
}

namespace {

constexpr std::string_view kEntitySubclass = "AcDbEntity";

constexpr std::string_view kModelSpaceName = "*Model_Space";
constexpr std::string_view kPaperSpaceName = "*Paper_Space";

/// The block records of the model space and of the active layout.
struct Spaces {
    std::uint64_t model{0};
    std::uint64_t paper{0};
};

/// True if the entities of `owner`, a block record or another entity, are in a
/// layout: their DXF has 67 1. std::nullopt if the drawing does not tell.
std::optional<bool> isInPaper(std::uint64_t owner, const Spaces& spaces,
                              const GroupsInContext& context) {
    if (owner == 0) {
        return std::nullopt;
    }
    if (owner == spaces.model || owner == spaces.paper) {
        return owner == spaces.paper;
    }
    const core::RawGroups* const groups = context.groupsOf ? context.groupsOf(owner) : nullptr;
    if (groups == nullptr || groups->empty()) {
        return std::nullopt;
    }
    if (groups->front().value != "BLOCK_RECORD") {
        const auto flag = std::ranges::find(*groups, 67, &core::RawGroup::code);
        return flag != groups->end() && sameGroupValue(67, flag->value, "1");
    }
    const auto name = std::ranges::find(*groups, 2, &core::RawGroup::code);
    if (name == groups->end()) {
        return std::nullopt;
    }
    // The other layouts are *Paper_Space0, *Paper_Space1...
    return core::sameTableName(std::string_view(name->value).substr(0, kPaperSpaceName.size()),
                               kPaperSpaceName);
}

/// The mode of an entity from its owner, the 330 before the first 100, or
/// without an owner from the 67. The owner itself is matched with the group, when
/// the mode asks for it.
void spaceFromGroups(CommonEntity& entity, GroupsReader& groups) {
    const auto spaceOf = [&groups](std::string_view name) -> std::uint64_t {
        const auto& handleOf = groups.context().handleOf;
        return handleOf ? handleOf("BLOCK_RECORD", name).value_or(0) : 0;
    };
    const Spaces spaces{spaceOf(kModelSpaceName), spaceOf(kPaperSpaceName)};
    const core::RawGroup* const flag = groups.first(67, kEntitySubclass);
    const bool saysPaper = flag != nullptr && groups.integer(*flag, 0, 1) != 0;
    std::uint64_t current = spaces.model;
    if (entity.mode == CommonEntity::kOwned) {
        current = entity.object.owner.value;
    } else if (entity.mode == CommonEntity::kPaperSpace) {
        current = spaces.paper;
    }

    // 0 is no owner; without the group an owned entity keeps the one it has.
    const core::RawGroup* const owner = groups.firstBeforeSubclasses(330);
    std::uint64_t handle = 0;
    if (owner != nullptr) {
        handle = groups.handle(*owner);
    } else {
        groups.keep(entity.object.owner);
        handle = entity.mode == CommonEntity::kOwned ? current : 0;
    }

    if (handle == 0) {
        // The 67 chooses, as for a new object. An entity that already had the
        // owner 0 and is not in a layout does not change.
        const bool loses = entity.mode == CommonEntity::kOwned && current != 0;
        if (loses || saysPaper != (entity.mode == CommonEntity::kPaperSpace)) {
            entity.mode = saysPaper ? CommonEntity::kPaperSpace : CommonEntity::kModelSpace;
        }
    } else if (handle != current) {
        if (handle == spaces.model) {
            entity.mode = CommonEntity::kModelSpace;
        } else {
            entity.mode = handle == spaces.paper ? CommonEntity::kPaperSpace : CommonEntity::kOwned;
        }
    }

    if (flag == nullptr) {
        return;
    }
    // The DWG has no 67: it must be what the owner gives. About an owner that
    // the drawing does not know, the groups are believed only if they name it.
    const std::optional<bool> inPaper =
        entity.mode == CommonEntity::kOwned
            ? isInPaper(handle, spaces, groups.context())
            : std::optional{entity.mode == CommonEntity::kPaperSpace};
    const bool agrees = inPaper ? *inPaper == saysPaper : !saysPaper || owner != nullptr;
    if (!agrees) {
        groups.fail("the value \"" + flag->value + "\" of group 67 is not that of its owner");
    }
}

void linetypeFromGroups(CommonEntity& entity, GroupsReader& groups) {
    const core::RawGroup* const linetype = groups.first(6, kEntitySubclass);
    if (linetype == nullptr) {
        entity.linetypeFlags = CommonEntity::kByLayer;
        return;
    }
    const auto& handleOf = groups.context().handleOf;
    if (entity.linetypeFlags == CommonEntity::kWithHandle && handleOf &&
        handleOf("LTYPE", linetype->value) == entity.linetype.value) {
        return;  // the record of a linetype that has a flag too
    }
    if (core::sameTableName(linetype->value, "ByLayer")) {
        entity.linetypeFlags = CommonEntity::kByLayer;
    } else if (core::sameTableName(linetype->value, "ByBlock")) {
        entity.linetypeFlags = CommonEntity::kByBlock;
    } else {
        // GroupsOut gives this spelling for the flag: another one is a record.
        entity.linetypeFlags =
            linetype->value == "Continuous" ? CommonEntity::kContinuous : CommonEntity::kWithHandle;
    }
}

void graphicsFromGroups(CommonEntity& entity, GroupsReader& groups) {
    const core::RawGroup* const size = groups.first(160, kEntitySubclass);
    std::size_t bytes = 0;
    for (const auto* chunk : groups.all(310, kEntitySubclass)) {
        bytes += chunk->value.size() / 2;
    }
    entity.hasGraphics = size != nullptr || bytes > 0;
    if (entity.hasGraphics && size == nullptr) {
        groups.fail("its graphics have no group 160");
    }
}

}  // namespace

void fromGroups(CommonEntity& entity, GroupsReader& groups) {
    fromGroups(entity.object, groups);
    spaceFromGroups(entity, groups);
    linetypeFromGroups(entity, groups);
    graphicsFromGroups(entity, groups);

    if (groups.first(347, kEntitySubclass) != nullptr) {
        entity.materialFlags = CommonEntity::kWithHandle;
    } else if (entity.materialFlags == CommonEntity::kWithHandle &&
               !groups.isByLayerMaterial(entity.material.value)) {
        entity.materialFlags = CommonEntity::kByLayer;
    }

    const core::RawGroup* const plotStyle = groups.first(380, kEntitySubclass);
    if (groups.first(390, kEntitySubclass) != nullptr) {
        entity.plotStyleFlags = CommonEntity::kWithHandle;
    } else {
        entity.plotStyleFlags =
            plotStyle == nullptr
                ? CommonEntity::kByLayer
                : static_cast<std::uint8_t>(groups.integer(*plotStyle, CommonEntity::kByLayer,
                                                           CommonEntity::kContinuous));
    }
    entity.hasFullVisualStyle = groups.first(348, kEntitySubclass) != nullptr;

    const core::RawGroup* const invisible = groups.first(60, kEntitySubclass);
    const bool hidden = invisible != nullptr && groups.integer(*invisible, 0, 1) != 0;
    if (hidden != ((entity.invisible & CommonEntity::kInvisibleBit) != 0)) {
        entity.invisible =
            static_cast<std::int16_t>(entity.invisible ^ CommonEntity::kInvisibleBit);
    }

    const core::RawGroup* const weight = groups.first(370, kEntitySubclass);
    const int lineweight =
        weight == nullptr
            ? kByLayerValue
            : static_cast<int>(groups.integer(*weight, std::numeric_limits<std::int16_t>::min(),
                                              std::numeric_limits<std::int16_t>::max()));
    // More indices have one value: an equal value keeps its index.
    if (lineweight != lineweightValue(entity.lineweight)) {
        const auto index = lineweightIndex(lineweight);
        if (!index) {
            groups.fail("there is no lineweight " + std::to_string(lineweight));
        }
        entity.lineweight = index.value_or(CommonEntity::kLineweightByLayer);
    }
}

EntityHeader readEntityHeader(Version version, std::uint64_t objectHandle, BitReader data,
                              BitReader strings, BitReader handles) {
    // A value no read gives: the mode is two bits, a handle code four.
    constexpr std::uint8_t kUnread = 0xff;
    CommonEntity entity;
    entity.mode = kUnread;
    entity.object.owner.code = kUnread;
    entity.layer.code = kUnread;
    BitIn in(version, objectHandle, data, strings, handles);
    describe(in, entity);
    EntityHeader header;
    if (entity.mode != kUnread) {
        header.mode = entity.mode;
    }
    if (entity.object.owner.code != kUnread) {
        header.owner = entity.object.owner.value;
    }
    if (entity.layer.code != kUnread) {
        header.layer = entity.layer.value;
    }
    return header;
}

}  // namespace tg::io::dwg
