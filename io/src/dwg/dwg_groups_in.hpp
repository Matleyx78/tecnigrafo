// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// GroupsIn, the fourth adapter of the single description (dwg_describe.hpp):
// it fills the fields of an object with DXF groups (docs/adr/0062, point 3;
// docs/tappe/0.8.4/PT5-quarto-adattatore.md, which also tells how a type is
// added).
//
// A description meets the fields in the order of the bits. GroupsIn listens
// to the same GroupsOut that gives the groups (FieldListener), so it knows
// the field of each group, in the order of the DXF, and the groups that
// onlyIf() leaves out. Inside each subclass (100), embedded object (101) and 102 {…},
// the new groups are matched with those, code by code, in their order:
//
//   - a group with the value that the field already has, as the DXF writes it,
//     does not touch the field, which keeps its bits;
//   - another value is converted;
//   - a group that was given and is missing puts the field back to its
//     default, that of T{};
//   - a group that was left out and is missing says nothing;
//   - a field without a group is never touched.
//
// Nothing is lost in silence: a group without a place, a name that is not in
// its table and a value that the field cannot hold are failures.
//
// What the match cannot know is said, beside describe(), by
//
//     void fromGroups(LineEntity& object, GroupsReader& groups);
//
// called before it: the sizes of the lists, the flags and the fields whose
// group is computed (dxfOnly). A type with this function, even empty, is
// ready to be written.

#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_fixed_types.hpp"
#include "dwg_io.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dwg.hpp"

#include <algorithm>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {

struct ObjectType;

/// Marks embedded MTEXT and 2018 MTEXT column data.
inline constexpr std::string_view kEmbeddedObject = "Embedded Object";

/// What an object needs from the rest of the drawing to be filled.
struct GroupsInContext {
    /// The handle of the record `name` of a table ("LAYER", "LTYPE", "STYLE",
    /// "DIMSTYLE", "BLOCK_RECORD", "APPID", "UCS", "VPORT"), or of an object
    /// that has a name as a record has ("MLINESTYLE", for an MLINE), or
    /// std::nullopt. The name is the text of the group, and its case does not
    /// count.
    std::function<std::optional<std::uint64_t>(std::string_view table, std::string_view name)>
        handleOf;
    /// The groups of another object, from its group 0 on, or nullptr: the
    /// POLYLINE of a VERTEX, the CELLSTYLEMAP of a TABLESTYLE, the MTEXT of a
    /// LEADER.
    std::function<const core::RawGroups*(std::uint64_t handle)> groupsOf;
    /// The size that the bits of an MTEXT have (GroupsContext::mtextExtents):
    /// its groups do not tell it, and its LEADER has it as 40 and 41.
    /// std::nullopt, or an empty function, when the drawing does not know it,
    /// as for an MTEXT that comes from a DXF.
    std::function<std::optional<MTextExtents>(std::uint64_t handle)> mtextExtents{};
    /// The DXF name of an object that the drawing has only as DWG bits, such as
    /// the TOLERANCE of a LEADER: groupsOf has no groups for it, as for an
    /// object that is not there. std::nullopt, or an empty function, for a
    /// missing object, also one that will not be in the file to write.
    std::function<std::optional<std::string_view>(std::uint64_t handle)> rawTypeOf{};
};

/// Where a group is: in which subclass, the how-manieth of that name, and
/// inside which 102 {…}.
struct GroupSection {
    std::string subclass;
    int occurrence{0};
    std::vector<std::string> braces;
    int embedded{0};  ///< 0 before the first embedded-object marker in this subclass

    friend auto operator<=>(const GroupSection&, const GroupSection&) = default;
};

/// Follows the sections of a sequence of groups.
class SectionWalker {
public:
    /// The section of the next group, which has this code and this value (used
    /// for 100 and 102). A marker is in the section that it begins or ends.
    const GroupSection& next(Dxf code, std::string_view value);
    /// The section that a marker 100 with this value would begin.
    [[nodiscard]] GroupSection afterMarker(std::string_view marker) const;

private:
    std::map<std::string, int, std::less<>> m_seen;
    GroupSection m_current;
    bool m_closed{false};  ///< the last group ended its 102 {…}
};

/// The groups of the object being filled (after group 0).
///
/// A group that first(), all() or groups() gives is taken care of: GroupsIn
/// does not ask for a field that holds it.
class GroupsReader {
public:
    /// `groups` and `context` must outlive the reader.
    GroupsReader(const core::RawGroups& groups, Version version, const GroupsInContext& context);

    /// The version that will be written.
    [[nodiscard]] Version version() const { return m_version; }

    /// The groups with `code` inside `subclass` ("" for all), in order. The
    /// groups inside a 102 {…} are only in the subclass with its name
    /// ("{ACAD_REACTORS").
    /// With `embedded`, only within that embedded object (0 for the outer groups).
    [[nodiscard]] std::vector<const core::RawGroup*> all(Dxf code, std::string_view subclass = {},
                                                         std::optional<int> embedded = {}) const;
    [[nodiscard]] const core::RawGroup* first(Dxf code, std::string_view subclass = {},
                                              std::optional<int> embedded = {}) const;
    /// The first group with `code` before the first 100 and outside a 102 {…}:
    /// the 330 of the owner.
    [[nodiscard]] const core::RawGroup* firstBeforeSubclasses(Dxf code) const;
    /// Every group, in order: for a type that reads them all itself.
    [[nodiscard]] const core::RawGroups& groups() const;

    /// A group filled by fromGroups() itself, even when a slot would match it.
    /// Precondition: group is one of this reader's input groups.
    void filled(const core::RawGroup& group);

    /// True for the MATERIAL named ByLayer, which an entity of the DXF does
    /// not write.
    [[nodiscard]] bool isByLayerMaterial(std::uint64_t material) const;

    [[nodiscard]] const GroupsInContext& context() const { return *m_context; }

    /// Keeps the first failure: the object is not written.
    void fail(std::string reason);

    [[nodiscard]] const std::optional<std::string>& failure() const { return m_failure; }

    // The value of a group; fail(), and a zero or "", if it is not one.

    [[nodiscard]] double real(const core::RawGroup& group);
    /// Between `lowest` and `highest`.
    [[nodiscard]] std::int64_t integer(const core::RawGroup& group, std::int64_t lowest,
                                       std::int64_t highest);
    [[nodiscard]] std::uint64_t handle(const core::RawGroup& group);
    /// The text of a field, without the DXF escapes of control characters.
    [[nodiscard]] std::string text(const core::RawGroup& group);

    /// Sets a field in radians from its computed group, in degrees: an angle
    /// that already gives those degrees keeps its bits. Without the group it
    /// is 0.
    void setAngle(double& radians, const core::RawGroup* degrees);

    /// The handle of the record `name` of a table, or 0 and fail().
    [[nodiscard]] std::uint64_t handleOf(std::string_view table, std::string_view name);

    /// The table of the names of `code` in this object. Without it: 8 is a
    /// LAYER, 6 a LTYPE, 7 a STYLE, 3 a DIMSTYLE, 2 a BLOCK_RECORD.
    void setTable(Dxf code, std::string_view table);

    /// The field stays as it is if its group is missing: for a default of the
    /// DXF that is not the one of T{}. It is the field of the object, or of an
    /// element of one of its lists, which must not change size afterwards.
    template <class Value>
    void keep(const Value& field) {
        m_kept.push_back(&field);
    }

    /// Skips matching for an ordinary field that fromGroups() has filled
    /// itself, including its default when absent. Its input group must also
    /// be read with first() or all(). Use this when repeated optional groups
    /// are separated by a record delimiter other than a subclass marker.
    /// The field must stay at the same address during matching.
    template <class Value>
    void filled(const Value& field) {
        m_filled.push_back(&field);
    }

private:
    friend class GroupsIn;

    [[nodiscard]] bool isXdata(std::size_t index) const { return index >= m_xdata; }

    [[nodiscard]] bool isIn(std::size_t index, std::string_view subclass,
                            std::optional<int> embedded = {}) const;
    [[nodiscard]] bool isKept(const void* field) const;
    /// "" when nothing tells it.
    [[nodiscard]] std::string_view tableOf(Dxf code) const;

    const core::RawGroups* m_groups;
    Version m_version;
    const GroupsInContext* m_context;
    std::vector<GroupSection> m_names;    ///< the sections, without repetitions
    std::vector<std::size_t> m_sections;  ///< of every group, in m_names
    std::size_t m_xdata{0};               ///< the first group of the extended data
    mutable std::vector<bool> m_taken;    ///< the groups given to fromGroups()
    /// Input groups to leave out of matching.
    std::vector<std::size_t> m_filledGroups;
    std::vector<std::pair<Dxf, std::string>> m_tables;
    std::vector<const void*> m_kept;
    std::vector<const void*> m_filled;
    std::optional<std::string> m_failure;
};

/// How the value of a group is written (DXF reference, "Group Code Value
/// Types"); a reference is a handle. A code that is not listed there is a text.
enum class ValueKind : std::uint8_t { Text, Real, Integer, Reference };

[[nodiscard]] ValueKind valueKind(int code);

/// True if two values of a group with this code are the same one: the same
/// text, double, integer or handle. There is no tolerance.
[[nodiscard]] bool sameGroupValue(int code, std::string_view left, std::string_view right);

/// The handle code that GroupsIn gives to a new reference with this group:
/// the kinds of pointer of the DXF reference (330 soft pointer, 340 hard
/// pointer, 350 soft owner, 360 hard owner); a name is a hard pointer.
[[nodiscard]] std::uint8_t handleCode(Dxf group);

/// An object of a described type, without its type.
struct DescribedFields {
    std::function<void(GroupsOut&)> describe;
    /// fromGroups() of the common data, then of the type.
    std::function<void(GroupsReader&)> fromGroups;
    std::span<const std::byte> object;
    std::span<const std::byte> defaults;  ///< the same bytes of T{}
};

/// Fills `fields` with `groups`; the failure, or std::nullopt.
[[nodiscard]] std::optional<std::string> fillFields(const DescribedFields& fields,
                                                    const core::RawGroups& groups, Version version,
                                                    const GroupsInContext& context);

/// A member of a description, to tell that two visits are the same: the type
/// of the field and its group.
using FieldCall = std::pair<std::size_t, Dxf>;

/// The members with a group that the description of `fields` visits.
[[nodiscard]] std::vector<FieldCall> fieldCalls(const DescribedFields& fields, Version version,
                                                const GroupsInContext& context);

/// Puts back to the default the fields of the members [first, last) of
/// `calls`. False if the members up to `last` are not those of `calls` any
/// more: the object must be thrown away.
[[nodiscard]] bool clearFields(const DescribedFields& fields, std::span<const FieldCall> calls,
                               std::size_t first, std::size_t last, Version version,
                               const GroupsInContext& context);

namespace detail {

/// Converts to a T& and, unlike a T, not to a reference to a base of T: an
/// ArcEntity does not take the fromGroups() of CircleEntity.
template <class T>
struct ExactReference {
    template <class U>
        requires std::same_as<U, T>
    operator U&()
        const;  // NOLINT(google-explicit-constructor): the implicit conversion is the test
};

/// The same for isTypeOf(const T*, groups).
template <class T>
struct ExactPointer {
    template <class U>
        requires std::same_as<U, const T*>
    operator U() const;  // NOLINT(google-explicit-constructor): the implicit conversion is the test
};

/// A T like TableControl<Kind>, whose functions can be templates: they do not
/// take an ExactReference, and T has no described base.
template <class T>
inline constexpr bool kOfFixedType = false;
template <template <FixedType> class Template, FixedType Kind>
inline constexpr bool kOfFixedType<Template<Kind>> = true;

template <class T>
concept HasFromGroups = requires(ExactReference<T> object, GroupsReader& groups) {
    fromGroups(object, groups);
} || (kOfFixedType<T> && requires(T& object, GroupsReader& groups) { fromGroups(object, groups); });

template <class T>
concept HasIsTypeOf = requires(ExactPointer<T> object, const core::RawGroups& groups) {
    { isTypeOf(object, groups) } -> std::same_as<bool>;
} || (kOfFixedType<T> && requires(const T* object, const core::RawGroups& groups) {
                          { isTypeOf(object, groups) } -> std::same_as<bool>;
                      });

template <class T>
[[nodiscard]] DescribedFields describedFields(T& object) {
    static const T kDefaults{};
    return {[&object](GroupsOut& out) { describe(out, object); },
            [&object](GroupsReader& groups) {
                fromGroups(object.common, groups);
                if constexpr (HasFromGroups<T>) {
                    fromGroups(object, groups);
                }
            },
            std::as_bytes(std::span(&object, 1)), std::as_bytes(std::span(&kDefaults, 1))};
}

}  // namespace detail

/// A copy of `object` where every field with a DXF group, even one that
/// onlyIf() leaves out, has its default, and the others stay: what
/// rebuildDwg() fills again.
template <class T>
[[nodiscard]] T withoutGroups(const T& object, Version version, const GroupsInContext& context) {
    T cleared = object;
    const std::vector<FieldCall> calls =
        fieldCalls(detail::describedFields(cleared), version, context);
    // All together, or, where a field that is cleared changes what the
    // description visits, by parts from the last one.
    std::vector<std::pair<std::size_t, std::size_t>> parts{{0, calls.size()}};
    while (!parts.empty()) {
        const auto [first, last] = parts.back();
        parts.pop_back();
        T trial = cleared;
        if (clearFields(detail::describedFields(trial), calls, first, last, version, context)) {
            cleared = std::move(trial);
        } else if (last - first > 1) {
            const std::size_t middle = first + (last - first) / 2;
            parts.emplace_back(first, middle);
            parts.emplace_back(middle, last);
        }
    }
    return cleared;
}

/// tg::io::rebuildDwg().
[[nodiscard]] Result<RebuildReport> rebuildDwg(std::string_view bytes,
                                               std::span<const std::string> types);

/// The same with the decoded types `registry`, which the tests give.
[[nodiscard]] Result<RebuildReport> rebuildDwg(std::string_view bytes,
                                               std::span<const std::string> types,
                                               std::span<const ObjectType> registry);

}  // namespace tg::io::dwg
