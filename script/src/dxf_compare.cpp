// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dxf_compare.hpp"

#include "text.hpp"
#include "tg/core/dwg_source.hpp"
#include "tg/core/spline.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <variant>

namespace tg::script::detail {
namespace {

using core::RawGroup;

constexpr std::string_view kCellStyleMap = "CELLSTYLEMAP";
constexpr std::string_view kDictionary = "DICTIONARY";
constexpr std::string_view kDictionaryWithDefault = "ACDBDICTIONARYWDFLT";

constexpr int kNameCode = 2;
constexpr int kEntryNameCode = 3;
constexpr int kVariableCode = 9;
constexpr int kSubclassCode = 100;
constexpr int kWrapperCode = 102;
constexpr int kCommentCode = 999;
constexpr int kOwnerCode = 330;

/// The sections whose objects have a handle, in the order of the answer.
constexpr std::array<std::string_view, 4> kObjectSections{"TABLES", "BLOCKS", "ENTITIES",
                                                          "OBJECTS"};

/// The header dates of rule N2.
constexpr std::array<std::string_view, 6> kDateVariables{"$TDCREATE",  "$TDUCREATE", "$TDUPDATE",
                                                         "$TDUUPDATE", "$TDINDWG",   "$TDUSRTIMER"};

template <typename Range, typename Value>
bool contains(const Range& range, const Value& value) {
    return std::ranges::find(range, value) != std::ranges::end(range);
}

std::string_view valueOf(const RawGroup& group) {
    return trim(group.value);
}

// ---------------------------------------------------------------------------
// What the value of a group is (docs/adr/0017, point 4)

enum class ValueKind : std::uint8_t { Text, Real, Integer, Handle };

struct CodeRange {
    int first;
    int last;
    ValueKind kind;
};

/// The codes whose value is a number or a handle (DXF Reference, "Group Code
/// Value Types"), those that io::readGroups() checks; 5 is the handle of
/// every object but a DIMSTYLE. Any other code is text, binary data included.
constexpr std::array<CodeRange, 20> kValueKinds{{
    {5, 5, ValueKind::Handle},      {10, 59, ValueKind::Real},
    {60, 79, ValueKind::Integer},   {90, 99, ValueKind::Integer},
    {105, 105, ValueKind::Handle},  {110, 149, ValueKind::Real},
    {160, 179, ValueKind::Integer}, {210, 239, ValueKind::Real},
    {270, 299, ValueKind::Integer}, {320, 369, ValueKind::Handle},
    {370, 389, ValueKind::Integer}, {390, 399, ValueKind::Handle},
    {400, 409, ValueKind::Integer}, {420, 429, ValueKind::Integer},
    {440, 459, ValueKind::Integer}, {460, 469, ValueKind::Real},
    {480, 481, ValueKind::Handle},  {1005, 1005, ValueKind::Handle},
    {1010, 1059, ValueKind::Real},  {1060, 1071, ValueKind::Integer},
}};

ValueKind valueKind(int code) {
    for (const CodeRange& range : kValueKinds) {
        if (code >= range.first && code <= range.last) {
            return range.kind;
        }
    }
    return ValueKind::Text;
}

/// A handle in hexadecimal, in either case; 0 is the null handle.
std::optional<std::uint64_t> handleValue(std::string_view text) {
    std::uint64_t value = 0;
    const char* end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value, 16);
    if (text.empty() || error != std::errc{} || stop != end) {
        return std::nullopt;
    }
    return value;
}

/// An integer written as io::readGroups() accepts it: `[+-] digits`, up to 64
/// bits.
std::optional<std::int64_t> integerValue(std::string_view text) {
    if (text.starts_with('+')) {
        text.remove_prefix(1);
    }
    std::int64_t value = 0;
    const char* end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value);
    if (text.empty() || error != std::errc{} || stop != end) {
        return std::nullopt;
    }
    return value;
}

/// True when the two integers are equal within the tolerances. Their
/// difference is taken before any conversion: two 64-bit integers can be the
/// same double.
bool integersMatch(std::int64_t a, std::int64_t b, const Tolerances& tolerances) {
    const std::int64_t low = std::min(a, b);
    const std::int64_t high = std::max(a, b);
    const auto difference =
        static_cast<double>(static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low));
    const double larger =
        std::max(std::abs(static_cast<double>(low)), std::abs(static_cast<double>(high)));
    return difference <= tolerances.absolute || difference <= tolerances.relative * larger;
}

/// The codes of the references the rule of the excluded ones takes away.
bool isExcludableReference(int code) {
    return code == 330 || code == 340 || code == 350 || code == 360;
}

/// An entry of a dictionary: its name (3), then the object (350 or 360).
bool isEntryReference(int code) {
    return code == 350 || code == 360;
}

bool isDictionary(std::string_view type) {
    return type == kDictionary || type == kDictionaryWithDefault;
}

// ---------------------------------------------------------------------------
// The objects of a file

/// Where an object falls (docs/tappe/0.8.3/PT4, point 4: the six cases).
enum class Outcome : std::uint8_t { Matched, Raw, Missing, NotInDwg, DwgOnly, Extra };

using Groups = std::vector<const RawGroup*>;

struct Object {
    std::string_view type;     ///< group 0
    std::string_view section;  ///< "TABLES", …
    std::uint64_t handle{0};
    Groups groups;  ///< after group 0, without the comments (999)
    /// A CELLSTYLEMAP outside the handle map of the DWG: matched by owner and
    /// entry name, never by the number of its handle.
    bool reserved{false};
    std::optional<std::size_t> match;  ///< its index in the other file
    Outcome outcome{Outcome::Matched};
};

/// A header variable or a class.
struct NamedGroups {
    std::string_view name;
    Groups groups;
};

struct File {
    std::vector<Object> objects;  ///< those with a handle, in file order
    std::unordered_map<std::uint64_t, std::size_t> byHandle;
    std::vector<NamedGroups> header;
    std::vector<NamedGroups> classes;

    [[nodiscard]] const Object* find(std::uint64_t handle) const {
        const auto found = byHandle.find(handle);
        return found == byHandle.end() ? nullptr : &objects[found->second];
    }
};

/// The handle of the object: 5, or 105 for a DIMSTYLE, before its first
/// subclass.
std::optional<std::uint64_t> ownHandle(std::string_view type, const Groups& groups) {
    const int code = type == "DIMSTYLE" ? 105 : 5;
    for (const RawGroup* group : groups) {
        if (group->code == code) {
            return handleValue(valueOf(*group));
        }
        if (group->code == kSubclassCode) {
            break;
        }
    }
    return std::nullopt;
}

/// The value of the first group with `code`, or "".
std::string_view firstValue(const Groups& groups, int code) {
    for (const RawGroup* group : groups) {
        if (group->code == code) {
            return valueOf(*group);
        }
    }
    return {};
}

/// Splits the groups of a file into variables, classes and objects.
File readFile(const io::GroupFile& source) {
    File file;
    const core::RawGroups& groups = source.groups;
    std::string_view section;
    std::size_t i = 0;
    while (i < groups.size()) {
        if (groups[i].code != 0) {
            ++i;  // before the first group 0, or a comment there
            continue;
        }
        const std::string_view type = valueOf(groups[i]);
        ++i;
        Groups own;
        for (; i < groups.size() && groups[i].code != 0; ++i) {
            if (groups[i].code != kCommentCode) {
                own.push_back(&groups[i]);
            }
        }
        if (type == "SECTION") {
            section = firstValue(own, kNameCode);
            if (section == kHeaderType) {
                for (const RawGroup* group : own) {
                    if (group->code == kVariableCode) {
                        file.header.push_back({valueOf(*group), {}});
                    } else if (!file.header.empty()) {
                        file.header.back().groups.push_back(group);
                    }
                }
            }
        } else if (type == "ENDSEC") {
            section = {};
        } else if (section == kClassesType) {
            const std::string_view name = firstValue(own, 1);
            file.classes.push_back({name, std::move(own)});
        } else if (contains(kObjectSections, section)) {
            if (const auto handle = ownHandle(type, own)) {
                file.byHandle.emplace(*handle, file.objects.size());
                Object& object = file.objects.emplace_back();
                object.type = type;
                object.section = section;
                object.handle = *handle;
                object.groups = std::move(own);
            }
        }
    }
    return file;
}

/// The index of the group that closes the wrapper opened at `i` (102 "{…"),
/// or std::nullopt if no wrapper opens there.
std::optional<std::size_t> wrapperEnd(const Groups& groups, std::size_t i) {
    if (groups[i]->code != kWrapperCode || !valueOf(*groups[i]).starts_with('{')) {
        return std::nullopt;
    }
    for (std::size_t end = i + 1; end < groups.size(); ++end) {
        if (groups[end]->code == kWrapperCode && valueOf(*groups[end]) == "}") {
            return end;
        }
    }
    return std::nullopt;
}

/// The owner of an object: the 330 outside the reactors, before the first
/// subclass.
std::optional<std::uint64_t> ownerOf(const Object& object) {
    for (std::size_t i = 0; i < object.groups.size(); ++i) {
        if (const auto end = wrapperEnd(object.groups, i)) {
            i = *end;
            continue;
        }
        if (object.groups[i]->code == kOwnerCode) {
            return handleValue(valueOf(*object.groups[i]));
        }
        if (object.groups[i]->code == kSubclassCode) {
            break;
        }
    }
    return std::nullopt;
}

/// The owner of a CELLSTYLEMAP and the name of the entry that points to it.
using MapKey = std::pair<std::uint64_t, std::string_view>;

/// The key of `map`: std::nullopt when its owner is no dictionary of the
/// file or has no entry that points to this very map.
std::optional<MapKey> mapKey(const File& file, const Object& map) {
    const std::optional<std::uint64_t> owner = ownerOf(map);
    if (!owner) {
        return std::nullopt;
    }
    const Object* dictionary = file.find(*owner);
    if (dictionary == nullptr || !isDictionary(dictionary->type)) {
        return std::nullopt;
    }
    const Groups& groups = dictionary->groups;
    for (std::size_t i = 0; i + 1 < groups.size(); ++i) {
        if (groups[i]->code == kEntryNameCode && isEntryReference(groups[i + 1]->code) &&
            handleValue(valueOf(*groups[i + 1])) == map.handle) {
            return MapKey{*owner, groups[i]->value};
        }
    }
    return std::nullopt;
}

// ---------------------------------------------------------------------------
// The comparison

class Comparison {
public:
    explicit Comparison(const TwinComparison& input)
        : m_input(input), m_ours(readFile(input.drawing)), m_twin(readFile(input.twin)) {
        reserveMaps(m_ours);
        reserveMaps(m_twin);
        matchObjects();
        matchMaps();
        classify();
    }

    [[nodiscard]] std::vector<std::string> run() {
        compareHeader();
        compareClasses();
        compareObjects();
        compareOrder();
        appendCounts();
        return std::move(m_items);
    }

private:
    [[nodiscard]] bool selected(std::string_view type) const {
        return m_input.types.empty() || contains(m_input.types, type);
    }

    [[nodiscard]] const core::DwgObject* dwgObject(std::uint64_t handle) const {
        const std::optional<core::DwgSource>& dwg = m_input.document.raw().dwg;
        return dwg ? dwg->find(core::EntityId{handle}) : nullptr;
    }

    // Matching: identity comes before the handles.

    void reserveMaps(File& file) const {
        for (Object& object : file.objects) {
            object.reserved = object.type == kCellStyleMap && dwgObject(object.handle) == nullptr;
        }
    }

    void pair(std::size_t ours, std::size_t twin) {
        m_ours.objects[ours].match = twin;
        m_twin.objects[twin].match = ours;
    }

    void matchObjects() {
        for (std::size_t i = 0; i < m_ours.objects.size(); ++i) {
            const Object& object = m_ours.objects[i];
            const auto found = m_twin.byHandle.find(object.handle);
            // A handle written twice matches once: the second object is one
            // more of ours, not the same object again.
            if (!object.reserved && found != m_twin.byHandle.end() &&
                !m_twin.objects[found->second].reserved && !m_twin.objects[found->second].match) {
                pair(i, found->second);
            }
        }
    }

    void matchMaps() {
        std::map<MapKey, std::size_t> ours;
        for (std::size_t i = 0; i < m_ours.objects.size(); ++i) {
            const Object& object = m_ours.objects[i];
            if (const auto key = object.reserved ? mapKey(m_ours, object) : std::nullopt) {
                ours.emplace(*key, i);
            }
        }
        for (std::size_t i = 0; i < m_twin.objects.size(); ++i) {
            const Object& object = m_twin.objects[i];
            const auto key = object.reserved ? mapKey(m_twin, object) : std::nullopt;
            const auto found = key ? ours.find(*key) : ours.end();
            if (found != ours.end()) {
                pair(found->second, i);
                ours.erase(found);
            }
        }
    }

    void classify() {
        for (Object& object : m_twin.objects) {
            if (!object.match) {
                const core::DwgObject* dwg = dwgObject(object.handle);
                if (dwg == nullptr) {
                    object.outcome = Outcome::NotInDwg;
                } else {
                    object.outcome = dwg->decoded ? Outcome::Missing : Outcome::Raw;
                }
            }
        }
        for (std::size_t i = 0; i < m_ours.objects.size(); ++i) {
            Object& object = m_ours.objects[i];
            if (!object.match) {
                // The second object with a handle is not in the DWG: its map
                // has one object for each.
                const bool first = m_ours.byHandle.at(object.handle) == i;
                object.outcome = first && dwgObject(object.handle) != nullptr ? Outcome::DwgOnly
                                                                              : Outcome::Extra;
            }
        }
    }

    // References.

    /// True when a reference to `handle` written in `file` leads to an object
    /// that only one of the two formats has (cases 4 and 5). The destination
    /// is looked for in the file, then by its number in the other one, where
    /// a reserved map has no number to be found by.
    [[nodiscard]] static bool isExcluded(const File& file, const File& other,
                                         std::uint64_t handle) {
        const Object* object = file.find(handle);
        if (object == nullptr) {
            object = other.find(handle);
            if (object != nullptr && object->reserved) {
                return false;
            }
        }
        return object != nullptr &&
               (object->outcome == Outcome::NotInDwg || object->outcome == Outcome::DwgOnly);
    }

    [[nodiscard]] static bool isExcluded(const File& file, const File& other,
                                         const RawGroup& group) {
        const auto handle = handleValue(valueOf(group));
        return isExcludableReference(group.code) && handle && isExcluded(file, other, *handle);
    }

    /// The groups of `object` without the references to excluded objects: a
    /// dictionary loses the whole entry, a wrapper of reactors or of the
    /// extension dictionary goes when it becomes empty.
    [[nodiscard]] static Groups comparedGroups(const File& file, const File& other,
                                               const Object& object) {
        const Groups& groups = object.groups;
        Groups kept;
        kept.reserve(groups.size());
        for (std::size_t i = 0; i < groups.size(); ++i) {
            const RawGroup& group = *groups[i];
            const std::string_view value = valueOf(group);
            const auto end =
                value.starts_with("{ACAD_XDICTIONARY") || value.starts_with("{ACAD_REACTORS")
                    ? wrapperEnd(groups, i)
                    : std::nullopt;
            if (end) {
                const std::size_t start = kept.size();
                kept.push_back(&group);
                for (std::size_t inner = i + 1; inner < *end; ++inner) {
                    if (!isExcluded(file, other, *groups[inner])) {
                        kept.push_back(groups[inner]);
                    }
                }
                const bool emptied = kept.size() == start + 1 && *end > i + 1;
                if (emptied) {
                    kept.pop_back();
                } else {
                    kept.push_back(groups[*end]);
                }
                i = *end;
            } else if (isDictionary(object.type) && group.code == kEntryNameCode &&
                       i + 1 < groups.size() && isEntryReference(groups[i + 1]->code) &&
                       isExcluded(file, other, *groups[i + 1])) {
                ++i;
            } else if (!isExcluded(file, other, group)) {
                kept.push_back(&group);
            }
        }
        return kept;
    }

    /// True when the two handles lead to the same object: the matched one
    /// when the files have it, whatever its number, else the same number.
    [[nodiscard]] bool sameDestination(std::uint64_t ours, std::uint64_t twin) const {
        const Object* object = m_ours.find(ours);
        const Object* expected = m_twin.find(twin);
        if (object != nullptr && object->match) {
            return expected == &m_twin.objects[*object->match];
        }
        if ((expected != nullptr && (expected->match || expected->reserved)) ||
            (object != nullptr && object->reserved)) {
            return false;
        }
        return ours == twin;
    }

    // Values.

    /// `tolerance`, when given, replaces the tolerances in force (N1 and N2,
    /// whose codes are all reals).
    [[nodiscard]] bool sameValue(const RawGroup& ours, const RawGroup& twin,
                                 std::optional<double> tolerance) const {
        const ValueKind kind = valueKind(twin.code);
        if (kind == ValueKind::Handle) {
            const auto a = handleValue(valueOf(ours));
            const auto b = handleValue(valueOf(twin));
            if (a && b) {
                return sameDestination(*a, *b);
            }
        } else if (kind == ValueKind::Integer) {
            const std::optional<std::int64_t> a = integerValue(valueOf(ours));
            const std::optional<std::int64_t> b = integerValue(valueOf(twin));
            if (a && b) {
                return integersMatch(*a, *b, m_input.tolerances);
            }
        } else if (kind == ValueKind::Real) {
            const std::optional<double> a = io::parseNumber(valueOf(ours));
            const std::optional<double> b = io::parseNumber(valueOf(twin));
            if (a && b) {
                return tolerance ? std::abs(*a - *b) <= *tolerance
                                 : numbersMatch(*b, *a, m_input.tolerances);
            }
        }
        return ours.value == twin.value;
    }

    /// The code of the first group that differs: that of the twin, or ours
    /// when the twin has ended. `toleranceOf(code)` gives the tolerance of a
    /// code with its own rule.
    template <typename ToleranceOf>
    [[nodiscard]] std::optional<int> firstDifference(const Groups& ours, const Groups& twin,
                                                     const ToleranceOf& toleranceOf) const {
        for (std::size_t i = 0; i < std::max(ours.size(), twin.size()); ++i) {
            if (i >= twin.size()) {
                return ours[i]->code;
            }
            if (i >= ours.size() || ours[i]->code != twin[i]->code ||
                !sameValue(*ours[i], *twin[i], toleranceOf(twin[i]->code))) {
                return twin[i]->code;
            }
        }
        return std::nullopt;
    }

    // Rule N1.

    /// The splines of the document by handle, those of the blocks included.
    [[nodiscard]] const core::Spline* findSpline(std::uint64_t handle) {
        if (!m_splines) {
            m_splines.emplace();
            const auto collect = [this](std::span<const core::EntityRecord> records) {
                for (const core::EntityRecord& record : records) {
                    if (const auto* spline = std::get_if<core::Spline>(&record.entity)) {
                        m_splines->emplace(record.id.value, spline);
                    }
                }
            };
            collect(m_input.document.entities());
            for (const core::BlockDefinition& block : m_input.document.blocks().definitions()) {
                collect(block.entities);
            }
        }
        const auto found = m_splines->find(handle);
        return found == m_splines->end() ? nullptr : found->second;
    }

    /// The largest absolute value of the groups with one of `codes`, or
    /// std::nullopt when there are none.
    static std::optional<double> largest(const Groups& groups, const std::array<int, 3>& codes) {
        std::optional<double> size;
        for (const RawGroup* group : groups) {
            const std::optional<double> value =
                contains(codes, group->code) ? io::parseNumber(valueOf(*group)) : std::nullopt;
            if (value) {
                size = std::max(size.value_or(0.0), std::abs(*value));
            }
        }
        return size;
    }

    /// The largest coordinate of the fit points of a spline, or of its
    /// control points when it has none: from the document, or from the groups
    /// of a spline the model does not handle.
    [[nodiscard]] double splineSize(const Object& ours) {
        if (const core::Spline* spline = findSpline(ours.handle)) {
            return splineMagnitude(*spline);
        }
        const std::optional<double> fit = largest(ours.groups, {11, 21, 31});
        return fit ? *fit : largest(ours.groups, {10, 20, 30}).value_or(0.0);
    }

    static double lastKnot(const Groups& groups) {
        double knot = 0.0;
        for (const RawGroup* group : groups) {
            if (group->code == 40) {
                knot = io::parseNumber(valueOf(*group)).value_or(knot);
            }
        }
        return knot;
    }

    // The answer.

    void compareNamed(std::string_view type, const std::vector<NamedGroups>& ours,
                      const std::vector<NamedGroups>& twin) {
        if (!selected(type)) {
            return;
        }
        // Without a handle map to say why a name is on one side only, it is a
        // difference of that name. A name repeated matches in file order.
        std::vector<bool> used(ours.size(), false);
        const auto report = [&](std::string_view name) {
            m_items.push_back("different " + std::string{type} + " " + std::string{name});
        };
        std::map<std::string_view, std::vector<std::size_t>> byName;
        for (std::size_t i = ours.size(); i-- > 0;) {
            byName[ours[i].name].push_back(i);
        }
        for (const NamedGroups& expected : twin) {
            const auto found = byName.find(expected.name);
            const NamedGroups* object = nullptr;
            if (found != byName.end() && !found->second.empty()) {
                used[found->second.back()] = true;
                object = &ours[found->second.back()];
                found->second.pop_back();
            }
            if (isSkippedVariable(type, expected)) {
                continue;
            }
            const bool date = type == kHeaderType && contains(kDateVariables, expected.name);
            const auto toleranceOf = [date](int /*code*/) {
                return date ? std::optional{kDateTolerance} : std::nullopt;
            };
            if (object == nullptr ||
                firstDifference(object->groups, expected.groups, toleranceOf)) {
                report(expected.name);
            }
        }
        for (std::size_t i = 0; i < ours.size(); ++i) {
            if (!used[i] && !(type == kHeaderType && ours[i].name == "$HANDSEED")) {
                report(ours[i].name);
            }
        }
    }

    /// $HANDSEED changes with every file (docs/adr/0018, point 6); the test
    /// DXF files have an empty $LASTSAVEDBY and the DWG files do not
    /// (docs/tappe/0.8.3/dxf-di-prova.md).
    static bool isSkippedVariable(std::string_view type, const NamedGroups& twin) {
        return type == kHeaderType &&
               (twin.name == "$HANDSEED" ||
                (twin.name == "$LASTSAVEDBY" && firstValue(twin.groups, 1).empty()));
    }

    void compareHeader() { compareNamed(kHeaderType, m_ours.header, m_twin.header); }

    void compareClasses() { compareNamed(kClassesType, m_ours.classes, m_twin.classes); }

    /// Why a matched pair differs: "0" for the type, "section", or the code
    /// of the first group; std::nullopt when it does not.
    [[nodiscard]] std::optional<std::string> difference(const Object& ours, const Object& twin) {
        if (ours.type != twin.type) {
            return "0";
        }
        if (ours.section != twin.section) {
            return "section";
        }
        std::optional<double> points;
        std::optional<double> knots;
        if (twin.type == "SPLINE") {
            points = kSplineBand * splineSize(ours);
            knots = kSplineBand * std::abs(lastKnot(ours.groups));
        }
        const auto toleranceOf = [&points, &knots](int code) -> std::optional<double> {
            if (code == 10 || code == 20 || code == 30) {
                return points;
            }
            return code == 40 ? knots : std::nullopt;
        };
        const std::optional<int> code =
            firstDifference(comparedGroups(m_ours, m_twin, ours),
                            comparedGroups(m_twin, m_ours, twin), toleranceOf);
        return code ? std::optional{std::to_string(*code)} : std::nullopt;
    }

    static std::string objectText(const Object& object) {
        return hexHandle(object.handle) + " " + std::string{object.type};
    }

    void compareObjects() {
        for (const Object& twin : m_twin.objects) {
            if (twin.match) {
                const Object& ours = m_ours.objects[*twin.match];
                if (selected(twin.type) || selected(ours.type)) {
                    if (const auto code = difference(ours, twin)) {
                        m_items.push_back("different " + objectText(twin) + " " + *code);
                    }
                }
            } else if (twin.outcome == Outcome::Missing && selected(twin.type)) {
                m_items.push_back("missing " + objectText(twin));
            }
        }
        for (const Object& ours : m_ours.objects) {
            if (ours.outcome == Outcome::Extra && selected(ours.type)) {
                m_items.push_back("extra " + objectText(ours));
            }
        }
    }

    /// The pairs compared and in the same section on both sides, for each
    /// section: the first place where the two orders part. A pair in two
    /// sections is already a difference of section.
    void compareOrder() {
        for (const std::string_view section : kObjectSections) {
            // The match of an object that takes part in the order, or nullptr.
            const auto partner = [&](const Object& object, const File& other) -> const Object* {
                if (!object.match) {
                    return nullptr;
                }
                const Object& match = other.objects[*object.match];
                const bool takesPart = object.section == section && match.section == section &&
                                       (selected(object.type) || selected(match.type));
                return takesPart ? &match : nullptr;
            };
            std::vector<const Object*> ours;  // as the objects of the twin they match
            for (const Object& object : m_ours.objects) {
                if (const Object* match = partner(object, m_twin)) {
                    ours.push_back(match);
                }
            }
            std::size_t place = 0;
            for (const Object& object : m_twin.objects) {
                if (partner(object, m_ours) == nullptr) {
                    continue;
                }
                if (ours[place] != &object) {
                    m_items.push_back("order " + std::string{section} + " " +
                                      hexHandle(object.handle));
                    break;
                }
                ++place;
            }
        }
    }

    void appendCounts() {
        constexpr std::array<std::pair<Outcome, std::string_view>, 3> kCounted{
            {{Outcome::Raw, "raw"},
             {Outcome::NotInDwg, "not-in-dwg"},
             {Outcome::DwgOnly, "dwg-only"}}};
        for (const auto& [outcome, name] : kCounted) {
            std::map<std::string_view, std::size_t> counts;
            for (const File* file : {&m_twin, &m_ours}) {
                for (const Object& object : file->objects) {
                    if (object.outcome == outcome && selected(object.type)) {
                        ++counts[object.type];
                    }
                }
            }
            for (const auto& [type, count] : counts) {
                m_items.push_back(std::string{name} + " " + std::string{type} + " " +
                                  std::to_string(count));
            }
        }
    }

    const TwinComparison& m_input;
    File m_ours;
    File m_twin;
    std::optional<std::unordered_map<std::uint64_t, const core::Spline*>> m_splines;
    std::vector<std::string> m_items;
};

}  // namespace

double splineMagnitude(const core::Spline& spline) {
    double size = 0.0;
    for (const core::Vec2& point :
         spline.fitPoints.empty() ? spline.controlPoints : spline.fitPoints) {
        size = std::max({size, std::abs(point.x), std::abs(point.y), std::abs(spline.z)});
    }
    return size;
}

std::vector<std::string> compareWithTwin(const TwinComparison& comparison) {
    return Comparison{comparison}.run();
}

std::string hexHandle(std::uint64_t value) {
    std::array<char, 16> buffer{};
    const auto [end, error] =
        std::to_chars(buffer.data(), buffer.data() + buffer.size(), value, 16);
    std::string text(buffer.data(), error == std::errc{} ? end : buffer.data());
    std::ranges::transform(text, text.begin(), [](char c) {
        return c >= 'a' && c <= 'f' ? static_cast<char>(c - 'a' + 'A') : c;
    });
    return text;
}

}  // namespace tg::script::detail
