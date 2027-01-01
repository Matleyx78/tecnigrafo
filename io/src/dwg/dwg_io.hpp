// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// The three adapters of the single description (dwg_describe.hpp): BitIn,
// BitOut and GroupsOut, with the same members, and recodeObject. The fourth
// one, GroupsIn (dwg_groups_in.hpp), listens to a GroupsOut, so that it finds
// the fields exactly where GroupsOut gives their groups.

#include "dwg_bits.hpp"
#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/core/spline.hpp"
#include "tg/io/result.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io::dwg {

/// UTF-16 code units as UTF-8, with a lone surrogate written as its own
/// three bytes (WTF-8), so that fromWtf8 gives back the same units.
[[nodiscard]] std::string toWtf8(std::u16string_view units);

/// A text of the DWG, in WTF-8, as GroupsOut gives it in a group.
[[nodiscard]] std::string dxfValue(std::string_view text);

/// The colour index (group 62) of a CMC colour, as GroupsOut gives it.
[[nodiscard]] int colorIndex(const CmColor& color);

/// A text, in UTF-8, as a DXF value, which is one line: AutoCAD writes a
/// control character as a caret and the character 64 places after it, and a
/// caret as "^ " (the MTEXT B2 of dwg-testi, the classes).
[[nodiscard]] std::string dxfText(std::string_view text);

/// The inverse of toWtf8. An invalid byte becomes U+FFFD.
[[nodiscard]] std::u16string fromWtf8(std::string_view text);

/// What the BLOCK of the DXF takes from its block record (PT14).
struct BlockData {
    int flags{0};             ///< 70
    Point3 basePoint{};       ///< 10
    std::string path;         ///< 1, of an xref
    std::string description;  ///< 4
    /// 2 and 3: the name of the record, which GroupsOut fills.
    std::string name{};
};

/// Reads the fields of a description from the three streams of an object.
///
/// The first read that fails stops the description: the failure is kept
/// (error()), and every later member leaves its field as it is. A count
/// that would need more bits than are left fails before any memory is
/// reserved (resize). A real that is not finite is a failure too, since no
/// DXF group can hold it (the object then stays raw, docs/adr/0062, points 4
/// and 15), but the bits are still in step: the fields after it are read, so
/// that readEntityHeader finds the owner and the layer.
class BitIn {
public:
    /// `objectHandle` is the handle of the object, for the relative handle
    /// references.
    BitIn(Version version, std::uint64_t objectHandle, BitReader& data, BitReader& strings,
          BitReader& handles);

    [[nodiscard]] Version version() const { return m_version; }

    [[nodiscard]] bool since(Version version) const { return m_version >= version; }

    [[nodiscard]] bool before(Version version) const { return m_version < version; }

    /// True until a read fails or gives a real that is not finite.
    [[nodiscard]] bool ok() const { return !m_error.has_value(); }

    /// The first failure. Precondition: !ok().
    [[nodiscard]] const Error& error() const {
        assert(m_error.has_value());
        return *m_error;
    }

    void b(bool& value, Dxf group);
    void bb(std::uint8_t& value, Dxf group);
    void b3(std::uint8_t& value, Dxf group);
    void bs(std::int16_t& value, Dxf group);
    void bl(std::int32_t& value, Dxf group);
    void bll(std::uint64_t& value, Dxf group);
    void bd(double& value, Dxf group);
    void rc(std::uint8_t& value, Dxf group);
    void rs(std::int16_t& value, Dxf group);
    void rl(std::int32_t& value, Dxf group);
    void rd(double& value, Dxf group);
    void rd2(Point2& value, Dxf group);
    void rd3(Point3& value, Dxf group);
    void bd2(Point2& value, Dxf group);
    void bd3(Point3& value, Dxf group);
    void mc(std::int64_t& value, Dxf group);
    void ms(std::uint32_t& value, Dxf group);
    void umc(std::uint64_t& value, Dxf group);
    void dd(double& value, double defaultValue, Dxf group);
    void bt(double& value, Dxf group);
    void be(Point3& value, Dxf group);
    void ot(std::uint16_t& value, Dxf group);
    void sn(Sentinel& value, Dxf group);
    void text(std::string& value, Dxf group);
    /// text() of any length: beyond 250 characters the DXF has a `part`
    /// group for each 250 and the rest in `group`.
    void longText(std::string& value, Dxf group, Dxf part);
    void dataText(std::string& value, Dxf group);
    void handle(Handle& value, Dxf group);
    void material(Handle& value, Dxf group);
    void name(Handle& value, Dxf group);
    /// name(), which the DXF leaves out for the record `omitted`.
    void nameUnless(Handle& value, std::string_view omitted, Dxf group);
    void objectHandle(Handle& value, Dxf group);
    /// Reads the handles left in the handle stream.
    void handlesToEnd(std::vector<Handle>& values);
    /// Fails with `failure` unless `condition` holds. False after any failure
    /// that leaves the streams out of step.
    [[nodiscard]] bool require(bool condition, std::string_view failure);
    void color(CmColor& value, ColorGroups groups);
    void color(EnColor& value, Handle& book, ColorGroups groups);
    /// Reads value.size() raw bytes from the data stream.
    void binary(std::vector<std::uint8_t>& value, Dxf group);
    void xdata(Xdata& value);

    void subclass(std::string_view /*marker*/) {}

    template <class Value>
    void dxfOnly(Dxf /*group*/, const Value& /*value*/) {}

    void onlyIf(bool /*keep*/) {}

    void beginOrder() {}

    void rank(int /*rank*/) {}

    void endOrder() {}

    void beginUnit() {}

    void endUnit() {}

    template <class Make>
    void spline(const Make& /*make*/) {}

    void spaceOwner(std::uint8_t /*entityMode*/, Dxf /*group*/) {}

    void paperSpaceFlag(std::uint8_t /*entityMode*/, const Handle& /*owner*/, Dxf /*group*/) {}

    void blockData(std::uint8_t /*entityMode*/, const Handle& /*owner*/, BlockData& /*data*/) {}

    void blockName(const Handle& /*record*/, const std::string& /*stored*/, Dxf /*group*/) {}

    /// Sizes `items` to `count`, a count read before. Fails without
    /// reserving memory if count is negative or the items, of at least
    /// `minBits` bits each, cannot fit in the bits left in `stream`.
    /// Precondition: minBits > 0.
    template <class T>
    void resize(std::vector<T>& items, std::int64_t count, Stream stream, std::size_t minBits) {
        if (fits(count, stream, minBits)) {
            // A new vector rather than clear() and resize(): GCC 13 at -O3
            // warns wrongly (stringop-overflow) on resizing a cleared vector.
            items = std::vector<T>(static_cast<std::size_t>(count));
        }
    }

private:
    template <class T>
    void take(T& value, Result<T> read) {
        if (!read.ok()) {
            stop(read.error());
            return;
        }
        value = std::move(read).value();
    }

    /// take() for a real or a point, which must be finite.
    template <class T>
    void takeReal(T& value, Result<T> read) {
        take(value, std::move(read));
        if constexpr (std::is_same_v<T, double>) {
            checkFinite({&value, 1});
        } else {
            checkFinite(value);
        }
    }

    /// False after a failure that leaves the streams out of step.
    [[nodiscard]] bool reading() const { return !m_stopped; }

    /// Keeps the first failure.
    void fail(Error error);
    /// fail(), and no later member reads.
    void stop(Error error);
    void checkFinite(std::span<const double> values);
    [[nodiscard]] bool fits(std::int64_t count, Stream stream, std::size_t minBits);
    [[nodiscard]] BitReader& reader(Stream stream);

    Version m_version;
    std::uint64_t m_objectHandle;
    BitReader* m_data;
    BitReader* m_strings;
    BitReader* m_handles;
    std::optional<Error> m_error;
    bool m_stopped{false};
};

/// Writes the fields of a description in the three streams of an object.
/// Writing never fails; the preconditions are those of BitWriter.
class BitOut {
public:
    BitOut(Version version, std::uint64_t objectHandle, BitWriter& data, BitWriter& strings,
           BitWriter& handles);

    [[nodiscard]] Version version() const { return m_version; }

    [[nodiscard]] bool since(Version version) const { return m_version >= version; }

    [[nodiscard]] bool before(Version version) const { return m_version < version; }

    void b(bool& value, Dxf group);
    void bb(std::uint8_t& value, Dxf group);
    void b3(std::uint8_t& value, Dxf group);
    void bs(std::int16_t& value, Dxf group);
    void bl(std::int32_t& value, Dxf group);
    void bll(std::uint64_t& value, Dxf group);
    void bd(double& value, Dxf group);
    void rc(std::uint8_t& value, Dxf group);
    void rs(std::int16_t& value, Dxf group);
    void rl(std::int32_t& value, Dxf group);
    void rd(double& value, Dxf group);
    void rd2(Point2& value, Dxf group);
    void rd3(Point3& value, Dxf group);
    void bd2(Point2& value, Dxf group);
    void bd3(Point3& value, Dxf group);
    void mc(std::int64_t& value, Dxf group);
    void ms(std::uint32_t& value, Dxf group);
    void umc(std::uint64_t& value, Dxf group);
    void dd(double& value, double defaultValue, Dxf group);
    void bt(double& value, Dxf group);
    void be(Point3& value, Dxf group);
    void ot(std::uint16_t& value, Dxf group);
    void sn(Sentinel& value, Dxf group);
    void text(std::string& value, Dxf group);
    /// text() of any length: beyond 250 characters the DXF has a `part`
    /// group for each 250 and the rest in `group`.
    void longText(std::string& value, Dxf group, Dxf part);
    void dataText(std::string& value, Dxf group);
    void handle(Handle& value, Dxf group);
    void material(Handle& value, Dxf group);
    void name(Handle& value, Dxf group);
    /// name(), which the DXF leaves out for the record `omitted`.
    void nameUnless(Handle& value, std::string_view omitted, Dxf group);
    void objectHandle(Handle& value, Dxf group);
    void handlesToEnd(std::vector<Handle>& values);

    [[nodiscard]] bool require(bool /*condition*/, std::string_view /*failure*/) { return true; }

    void color(CmColor& value, ColorGroups groups);
    void color(EnColor& value, Handle& book, ColorGroups groups);
    void binary(std::vector<std::uint8_t>& value, Dxf group);
    void xdata(Xdata& value);

    void subclass(std::string_view /*marker*/) {}

    template <class Value>
    void dxfOnly(Dxf /*group*/, const Value& /*value*/) {}

    void onlyIf(bool /*keep*/) {}

    void beginOrder() {}

    void rank(int /*rank*/) {}

    void endOrder() {}

    void beginUnit() {}

    void endUnit() {}

    template <class Make>
    void spline(const Make& /*make*/) {}

    void spaceOwner(std::uint8_t /*entityMode*/, Dxf /*group*/) {}

    void paperSpaceFlag(std::uint8_t /*entityMode*/, const Handle& /*owner*/, Dxf /*group*/) {}

    void blockData(std::uint8_t /*entityMode*/, const Handle& /*owner*/, BlockData& /*data*/) {}

    void blockName(const Handle& /*record*/, const std::string& /*stored*/, Dxf /*group*/) {}

    /// Precondition: items.size() == count (the description keeps the
    /// count field in step with its vector).
    template <class T>
    void resize(std::vector<T>& items, std::int64_t count, Stream /*stream*/,
                std::size_t /*minBits*/) {
        assert(count >= 0 && items.size() == static_cast<std::size_t>(count));
        static_cast<void>(items);
        static_cast<void>(count);
    }

private:
    Version m_version;
    std::uint64_t m_objectHandle;
    BitWriter* m_data;
    BitWriter* m_strings;
    BitWriter* m_handles;
};

/// DXF 68 (stacking order) and 69 (identifier), which have no DWG fields.
struct ViewportNumbers {
    int stack{0};
    int id{0};
};

struct PolylineWidths {
    double start{};
    double end{};
};

struct MTextExtents {
    double height{};
    double width{};
};

/// What GroupsOut needs from the whole drawing (from readDwg, after every
/// object is read, PT10).
struct GroupsContext {
    /// The name of a record (layer, linetype, text style, dimension style,
    /// XDATA application, block…) or of a colour object: the value present,
    /// even "", is the name; std::nullopt for a record that stayed raw,
    /// even if its name alone was read.
    std::function<std::optional<std::string>(std::uint64_t handle)> nameOf;
    /// The block records of *Model_Space and *Paper_Space: the 330 of an
    /// entity whose mode says model or paper space (it has no owner handle).
    std::uint64_t modelSpace{0};
    std::uint64_t paperSpace{0};
    /// True when an entity owned by `owner` (a block record, or the parent
    /// of an attribute, vertex or end of sequence) is in a paper space
    /// layout: its DXF has 67 1. Empty means never.
    std::function<bool(std::uint64_t owner)> inPaperSpace;
    /// True for the MATERIAL named ByLayer, which an entity of the DXF does
    /// not write (PT14, point 5). Empty means never.
    std::function<bool(std::uint64_t material)> isByLayerMaterial{};
    /// What a BLOCK takes from its block record; std::nullopt, or an empty
    /// function, when the record cannot be read.
    std::function<std::optional<BlockData>(std::uint64_t record)> blockData{};
    /// The nonempty LAYOUT list supplies IDs for every entry and stack
    /// numbers only for viewports that are on. For an empty list the first
    /// viewport of the sheet has ID 1. All other unlisted viewports give 0
    /// for both numbers. Off-screen viewports and those past $MAXACTVP are
    /// numbered as usual when on (no -1 in this reader).
    std::function<ViewportNumbers(std::uint64_t handle)> viewportNumbers{};
    /// The on-wire LTYPE_CONTROL entries used by pre-2018 multiline styles.
    std::span<const Handle> linetypeIndices{};
    /// Start and end widths of a decoded 2D POLYLINE. An absent parent or
    /// one kept as raw makes the vertex emit both of its own widths.
    std::function<std::optional<PolylineWidths>(std::uint64_t handle)> polylineWidths{};
    /// Extents of a decoded MTEXT, after objects kept as raw are settled.
    std::function<std::optional<MTextExtents>(std::uint64_t handle)> mtextExtents{};
    /// Fills DescribedGroups::computed.
    bool markComputed{false};
};

/// The DXF groups of one object, as GroupsOut gives them.
struct DescribedGroups {
    /// In AutoCAD's order; empty when `unreadableName` is set.
    core::RawGroups groups;
    /// With GroupsContext::markComputed, for every group of `groups`: true for
    /// a real that dxfOnly() computed, which is not a field of the DWG.
    std::vector<bool> computed;
    /// The first handle, in the order of the description, whose name the
    /// resolver did not give outside a unit: the object keeps no groups at
    /// all and stays raw (docs/adr/0062, point 4; PT10, point 1.3).
    std::optional<std::uint64_t> unreadableName;
    /// For every unit left out (HEADER: one variable), the handle whose name
    /// was missing, in the order of the description.
    std::vector<std::uint64_t> droppedUnits;
    /// The fit data that the DXF may leave out, beside the groups (PT10,
    /// point 1.4); only the description of PT24 sets it.
    std::optional<core::Spline> spline;
};

/// A member of a description with a DXF group, as a FieldListener hears it.
struct TracedField {
    /// The field, of the type of the member (std::int16_t for a bs, a double
    /// for each axis of a point); none for a computed group.
    using Target = std::variant<std::monostate, bool*, std::uint8_t*, std::uint16_t*, std::int16_t*,
                                std::uint32_t*, std::int32_t*, std::uint64_t*, std::int64_t*,
                                double*, Sentinel*, std::string*, std::vector<std::uint8_t>*,
                                Handle*, CmColor*, EnColor*, Xdata*>;

    enum class Role : std::uint8_t {
        Value,         ///< the group is the value of the field
        Computed,      ///< dxfOnly(), a marker, or what the drawing tells
        ObjectHandle,  ///< the handle of the object
        Name,          ///< a record, by its name
    };

    Target target{};
    Dxf group{kNoDxf};  ///< kNoDxf for a colour and for the XDATA
    bool given{true};   ///< false when onlyIf() leaves the group out
    Role role{Role::Value};
    std::uint64_t highest{0};    ///< of an unsigned integer: what its encoding holds
    Dxf part{kNoDxf};            ///< longText(): the group of its parts
    std::string_view omitted{};  ///< nameUnless(): the record that the DXF leaves out
    ColorGroups colors{};        ///< of a colour
    Handle* book{nullptr};       ///< of the colour of an entity
    /// The value of a computed group, if it is known: a text also when the
    /// group is left out, a number only when it is given.
    std::optional<std::string> value{};
};

/// Hears the members of a description in place of the groups: how GroupsIn
/// finds the field of every group. Members without a group are not heard.
class FieldListener {
public:
    FieldListener() = default;
    virtual ~FieldListener() = default;
    FieldListener(const FieldListener&) = delete;
    FieldListener& operator=(const FieldListener&) = delete;
    FieldListener(FieldListener&&) = delete;
    FieldListener& operator=(FieldListener&&) = delete;

    /// It may change the field.
    virtual void field(const TracedField& field) = 0;
    virtual void beginOrder() = 0;
    virtual void rank(int rank) = 0;
    virtual void endOrder() = 0;
    /// resize(): a list and the count that the DWG writes for it.
    virtual void list(std::size_t size, std::int64_t count) = 0;
    /// True if the APPID `handle` has the name `name`.
    [[nodiscard]] virtual bool isApplication(std::uint64_t handle, std::string_view name) = 0;
    /// takeXdata() took the extended data of `application`.
    virtual void taken(std::uint64_t application) = 0;
};

/// Gives the DXF groups of the fields of a description, already filled.
class GroupsOut {
public:
    /// Precondition: context.nameOf is set.
    GroupsOut(Version version, GroupsContext context);
    /// Gives no groups: `listener` hears the members. Of `context` only
    /// isByLayerMaterial, polylineWidths and viewportNumbers are used.
    GroupsOut(Version version, GroupsContext context, FieldListener& listener);

    [[nodiscard]] Version version() const { return m_version; }

    [[nodiscard]] bool since(Version version) const { return m_version >= version; }

    [[nodiscard]] bool before(Version version) const { return m_version < version; }

    void b(bool& value, Dxf group);
    void bb(std::uint8_t& value, Dxf group);
    void b3(std::uint8_t& value, Dxf group);
    void bs(std::int16_t& value, Dxf group);
    void bl(std::int32_t& value, Dxf group);
    void bll(std::uint64_t& value, Dxf group);
    void bd(double& value, Dxf group);
    void rc(std::uint8_t& value, Dxf group);
    void rs(std::int16_t& value, Dxf group);
    void rl(std::int32_t& value, Dxf group);
    void rd(double& value, Dxf group);
    void rd2(Point2& value, Dxf group);
    void rd3(Point3& value, Dxf group);
    void bd2(Point2& value, Dxf group);
    void bd3(Point3& value, Dxf group);
    void mc(std::int64_t& value, Dxf group);
    void ms(std::uint32_t& value, Dxf group);
    void umc(std::uint64_t& value, Dxf group);
    void dd(double& value, double defaultValue, Dxf group);
    void bt(double& value, Dxf group);
    void be(Point3& value, Dxf group);
    void ot(std::uint16_t& value, Dxf group);
    void sn(Sentinel& value, Dxf group);
    void text(std::string& value, Dxf group);
    /// text() of any length: beyond 250 characters the DXF has a `part`
    /// group for each 250 and the rest in `group`.
    void longText(std::string& value, Dxf group, Dxf part);
    void dataText(std::string& value, Dxf group);
    void handle(Handle& value, Dxf group);
    void material(Handle& value, Dxf group);
    void name(Handle& value, Dxf group);
    /// name(), which the DXF leaves out for the record `omitted`.
    void nameUnless(Handle& value, std::string_view omitted, Dxf group);
    void linetypeName(const Handle& handle, std::optional<std::int16_t> index, Dxf group);
    void objectHandle(Handle& value, Dxf group);

    void handlesToEnd(std::vector<Handle>& /*values*/) {}

    [[nodiscard]] bool require(bool /*condition*/, std::string_view /*failure*/) { return true; }

    void color(CmColor& value, ColorGroups groups);
    void color(EnColor& value, Handle& book, ColorGroups groups);
    void binary(std::vector<std::uint8_t>& value, Dxf group);
    /// The XDATA groups go after every other group of the object.
    void xdata(Xdata& value);
    /// The extended data of the application named `application` (the first
    /// ones), or nullptr. xdata() then leaves them out: the DXF of AutoCAD
    /// does not have them, and the description gives what they say with other
    /// groups (SPLINE, PT24). To call before xdata(); only GroupsOut has it,
    /// since the bits have the application by its handle.
    [[nodiscard]] const XdataApp* takeXdata(const Xdata& value, std::string_view application);

    void subclass(std::string_view marker);

    /// `value` is a string, an integer, a double, or a callable without
    /// arguments that gives one of them; only GroupsOut calls it.
    template <class Value>
    void dxfOnly(Dxf group, const Value& value) {
        const bool keep = keepNext();
        if (group == kNoDxf) {
            return;
        }
        if constexpr (std::is_invocable_v<const Value&>) {
            if (keep) {
                addComputed(group, value());
            } else {
                leaveOut(group, std::nullopt);
            }
        } else if (keep) {
            addComputed(group, value);
        } else if constexpr (std::is_convertible_v<const Value&, std::string_view>) {
            leaveOut(group, std::string(std::string_view(value)));
        } else {
            leaveOut(group, std::nullopt);
        }
    }

    void onlyIf(bool keep) { m_keepNext = m_keepNext && keep; }

    /// Precondition: no order already open.
    void beginOrder();
    /// Precondition: inside beginOrder() and endOrder().
    void rank(int rank);
    void endOrder();
    /// Precondition: no unit already open.
    void beginUnit();
    void endUnit();

    template <class Make>
    void spline(const Make& make) {
        m_spline = make();
    }

    [[nodiscard]] std::optional<PolylineWidths> polylineWidths(std::uint64_t parent) const;

    void leaderTextExtents(std::uint64_t annotation);
    void spaceOwner(std::uint8_t entityMode, Dxf group);
    void paperSpaceFlag(std::uint8_t entityMode, const Handle& owner, Dxf group);
    /// Fills `data` from the block record that the entity belongs to; without
    /// it the object has no groups.
    void blockData(std::uint8_t entityMode, const Handle& owner, BlockData& data);
    /// The name that the resolver gives for a block record, or else `stored`,
    /// the one in its bits.
    void blockName(const Handle& record, const std::string& stored, Dxf group);

    template <class T>
    void resize(std::vector<T>& items, std::int64_t count, Stream /*stream*/,
                std::size_t /*minBits*/) {
        if (m_listener != nullptr) {
            m_listener->list(items.size(), count);
        }
    }

    [[nodiscard]] ViewportNumbers viewportNumbers(std::uint64_t handle) const {
        return m_context.viewportNumbers ? m_context.viewportNumbers(handle) : ViewportNumbers{};
    }

    /// The groups of the description. Precondition: no order or unit open.
    [[nodiscard]] DescribedGroups finish() &&;

private:
    struct Entry {
        core::RawGroup group;
        int rank{0};
        bool computed{false};  ///< a real of dxfOnly()
    };

    /// The group of dxfOnly().
    template <class Value>
    void addComputed(Dxf group, const Value& value) {
        if (m_listener != nullptr) {
            traceComputed(group, true, format(value));
        } else {
            add(group, format(value), std::is_same_v<Value, double>);
        }
    }

    /// A group of dxfOnly() that onlyIf() leaves out.
    void leaveOut(Dxf group, std::optional<std::string> value) {
        if (m_listener != nullptr) {
            traceComputed(group, false, std::move(value));
        }
    }

    // The members for the listener. trace() and tracePoint() are false when
    // there is none: the member gives its group.
    void traceComputed(Dxf group, bool given, std::optional<std::string> value);
    /// `highest` is for an unsigned integer.
    template <class Value>
    [[nodiscard]] bool trace(Value& value, Dxf group, std::uint64_t highest = 0,
                             TracedField::Role role = TracedField::Role::Value);
    [[nodiscard]] bool tracePoint(std::span<double> value, Dxf group);
    void traceColor(TracedField::Target color, Handle* book, ColorGroups groups);

    [[nodiscard]] static std::string format(std::string_view value) { return std::string(value); }

    [[nodiscard]] static std::string format(const std::string& value) { return value; }

    [[nodiscard]] static std::string format(const char* value) { return value; }

    [[nodiscard]] static std::string format(double value);

    template <class Integer>
        requires std::is_integral_v<Integer>
    [[nodiscard]] static std::string format(Integer value) {
        return std::to_string(value);
    }

    /// False when the next member must give no group (onlyIf); resets it.
    [[nodiscard]] bool keepNext();
    [[nodiscard]] bool stopped() const;
    void add(Dxf group, std::string value, bool computed = false);
    void addPoint(Dxf group, std::span<const double> value);
    /// The name that the resolver gives for `handle`, as a DXF value: every
    /// reference to a record has the same text as its definition.
    [[nodiscard]] std::optional<std::string> dxfName(std::uint64_t handle) const;
    /// A name the resolver did not give: the unit, or the object, has no
    /// groups.
    void unreadable(std::uint64_t handle);

    Version m_version;
    GroupsContext m_context;
    std::vector<Entry> m_entries;
    core::RawGroups m_trailing;
    std::vector<std::uint64_t> m_takenXdata;  ///< the applications of takeXdata()
    std::optional<std::uint64_t> m_unreadable;
    std::vector<std::uint64_t> m_droppedUnits;
    std::optional<core::Spline> m_spline;
    bool m_keepNext{true};
    bool m_inOrder{false};
    std::size_t m_orderStart{0};
    int m_rank{0};
    bool m_inUnit{false};
    bool m_unitDropped{false};
    std::size_t m_unitStart{0};
    FieldListener* m_listener{nullptr};
};

/// The bits of one stream of an object: [begin, end) of `bytes`, MSB first.
struct StreamBits {
    std::span<const std::uint8_t> bytes;
    std::size_t begin{0};
    std::size_t end{0};
};

/// The three streams of an object as read (PT8 gives them).
struct ObjectBits {
    StreamBits data;
    StreamBits strings;
    StreamBits handles;
};

/// The first bit that differs, counted from the start of its stream. A
/// stream of another length differs at the first bit that one of the two
/// lacks.
struct BitDifference {
    Stream stream{Stream::Data};
    std::size_t bit{0};

    friend bool operator==(const BitDifference&, const BitDifference&) = default;
};

/// The first difference between the streams written and those read, in the
/// order data, strings, handles; std::nullopt if they are the same bits.
[[nodiscard]] std::optional<BitDifference> firstDifference(const ObjectBits& original,
                                                           const BitWriter& data,
                                                           const BitWriter& strings,
                                                           const BitWriter& handles);

/// Reads an object of type T with its description. `object` keeps what was
/// read before a failure.
template <class T>
[[nodiscard]] Result<T> decodeObject(Version version, std::uint64_t objectHandle, BitReader& data,
                                     BitReader& strings, BitReader& handles) {
    T object{};
    BitIn in(version, objectHandle, data, strings, handles);
    describe(in, object);
    if (!in.ok()) {
        return in.error();
    }
    return object;
}

/// The DXF groups of a decoded object.
template <class T>
[[nodiscard]] DescribedGroups objectGroups(T object, Version version, GroupsContext context) {
    GroupsOut out(version, std::move(context));
    describe(out, object);
    return std::move(out).finish();
}

/// Writes a decoded object again with its description and compares the three
/// streams with those read, bit by bit (docs/adr/0062, point 16, `recode`).
template <class T>
[[nodiscard]] std::optional<BitDifference> recodeObject(T object, Version version,
                                                        std::uint64_t objectHandle,
                                                        const ObjectBits& original) {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
    BitOut out(version, objectHandle, data, strings, handles);
    describe(out, object);
    return firstDifference(original, data, strings, handles);
}

}  // namespace tg::io::dwg
