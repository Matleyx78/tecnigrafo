// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a: src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs
// (readExtendedData, readExtendedDataRecords) and src/ACadSharp/CadUtils.cs (ToValue).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Fields from LibreDWG 0.15 (a8f182c): src/decode.c (dwg_decode_eed, dwg_decode_eed_data).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_common.hpp"

#include "dwg_io.hpp"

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

void writeXdata(BitWriter& data, const Xdata& xdata, std::uint64_t objectHandle) {
    for (const auto& app : xdata) {
        std::size_t size = 0;
        for (const auto& item : app.items) {
            size += kCodeBytes + valueBytes(item);
        }
        assert(size > 0 &&
               size <= static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max()));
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
