// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The colours are the inverse of those of GroupsOut (dwg_io.cpp): LibreDWG
// 0.15 (a8f182c), src/out_dxf.c (dxf_CMC) and src/common_entity_data.spec (ENC).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).
// The colour methods also follow ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamWriters/DwgStreamWriterAC18.cs (WriteCmColor, WriteEnColor).
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#include "dwg_groups_in.hpp"

#include "../dxf_entities.hpp"
#include "../dxf_entity_common.hpp"
#include "dwg_entities_simple.hpp"
#include "tg/core/color.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/math.hpp"
#include "tg/io/dxf_groups.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <charconv>
#include <cstring>
#include <limits>
#include <set>
#include <system_error>
#include <type_traits>
#include <variant>

namespace tg::io::dwg {
namespace {

constexpr Dxf kMarker = 100;
constexpr Dxf kEmbeddedMarker = 101;
constexpr Dxf kBraces = 102;
constexpr Dxf kXdataApplication = 1001;
constexpr Dxf kXdataBase = 1000;
constexpr std::size_t kHighestText = std::numeric_limits<std::uint16_t>::max();
constexpr std::size_t kBinaryChunk = 127;  // as in dwg_io.cpp

// The ENC colour number and the CMC colour methods, as in dwg_io.cpp.
constexpr std::uint16_t kEnIndexMask = 0x1ff;
constexpr int kByLayer = 256;
constexpr int kByBlock = 0;
constexpr int kNoColor = 257;
constexpr int kLastIndex = 255;
constexpr std::uint32_t kByLayerRgb = 0xc0000000;
constexpr std::uint32_t kByBlockRgb = 0xc1000000;
constexpr std::uint32_t kTrueColorRgb = 0xc2000000;
constexpr std::uint32_t kIndexRgb = 0xc3000000;
constexpr std::uint32_t kNoColorRgb = 0xc8000000;
constexpr std::uint32_t kMethodMask = 0xff000000;
constexpr std::uint32_t kRgbMask = 0xffffff;

// The groups of a colour, in the order of ColorGroups.
constexpr std::size_t kIndexPiece = 0;
constexpr std::size_t kRgbPiece = 1;
constexpr std::size_t kNamePiece = 2;
constexpr std::size_t kTransparencyPiece = 3;
constexpr std::size_t kPieces = 4;

std::array<Dxf, kPieces> piecesOf(const ColorGroups& groups) {
    return {groups.index, groups.rgb, groups.name, groups.transparency};
}

/// Which groups of its colour an entity gives (GroupsOut::color).
std::array<bool, kPieces> givenPieces(const EnColor& color) {
    const bool rgb = (color.colorNumber & EnColor::kHasRgb) != 0;
    const bool book = (color.colorNumber & EnColor::kHasBookColor) != 0;
    const bool index = (color.colorNumber & kEnIndexMask) != kByLayer;
    return {index || rgb || book, rgb && !book, book,
            (color.colorNumber & EnColor::kHasTransparency) != 0};
}

std::array<bool, kPieces> givenPieces(const CmColor& color) {
    return {true, (color.rgb & kMethodMask) == kTrueColorRgb, color.name.has_value(), false};
}

core::Rgb rgbOf(std::uint32_t value) {
    constexpr unsigned kRedShift = 16;
    constexpr unsigned kGreenShift = 8;
    return {static_cast<std::uint8_t>(value >> kRedShift),
            static_cast<std::uint8_t>(value >> kGreenShift), static_cast<std::uint8_t>(value)};
}

/// The inverse of dxfText().
std::string undoDxfText(std::string_view text) {
    constexpr char kFirstControl = 0x40;
    constexpr char kLastControl = 0x5f;
    std::string out;
    out.reserve(text.size());
    for (std::size_t index = 0; index < text.size(); ++index) {
        const char c = text[index];
        const char next = index + 1 < text.size() ? text[index + 1] : '\0';
        if (c == '^' && next == ' ') {
            out += '^';
            ++index;
        } else if (c == '^' && next >= kFirstControl && next <= kLastControl) {
            out += static_cast<char>(next - kFirstControl);
            ++index;
        } else {
            out += c;
        }
    }
    return out;
}

std::optional<std::vector<std::uint8_t>> hexBytes(std::string_view text) {
    constexpr int kHexBase = 16;
    if (text.size() % 2 != 0) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> bytes(text.size() / 2);
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        const char* const digits = text.data() + 2 * index;
        const auto [end, error] = std::from_chars(digits, digits + 2, bytes[index], kHexBase);
        if (error != std::errc{} || end != digits + 2) {
            return std::nullopt;
        }
    }
    return bytes;
}

/// An integer of a group, exact up to 64 bits. Other programs write "+3" or
/// "3.0" too.
std::optional<std::int64_t> wholeNumber(std::string_view value) {
    const std::string_view text = trimDxf(value);
    std::string_view digits = text;
    if (digits.size() > 1 && digits[0] == '+' && digits[1] != '-') {
        digits.remove_prefix(1);
    }
    std::int64_t number = 0;
    const char* const last = digits.data() + digits.size();
    if (const auto [end, error] = std::from_chars(digits.data(), last, number);
        error == std::errc{} && end == last) {
        return number;
    }
    return dxf_groups::parseInteger(text);
}

std::string quoted(std::string_view text) {
    return "\"" + std::string(text) + "\"";
}

std::string_view defaultTable(Dxf code) {
    switch (code) {
        case 8:
            return "LAYER";
        case 6:
            return "LTYPE";
        case 7:
            return "STYLE";
        case 3:
            return "DIMSTYLE";
        case 2:
            return "BLOCK_RECORD";
        default:
            return {};
    }
}

/// What a record of a table is, for a message.
std::string_view recordNoun(std::string_view table) {
    struct Noun {
        std::string_view table;
        std::string_view noun;
    };

    constexpr std::array kNouns{
        Noun{"LAYER", "layer"},
        Noun{"LTYPE", "linetype"},
        Noun{"STYLE", "text style"},
        Noun{"DIMSTYLE", "dimension style"},
        Noun{"BLOCK_RECORD", "block"},
        Noun{"APPID", "application"},
        Noun{"UCS", "UCS"},
        Noun{"VPORT", "viewport configuration"},
        Noun{"DBCOLOR", "book colour"},
    };
    for (const Noun& each : kNouns) {
        if (each.table == table) {
            return each.noun;
        }
    }
    return table;
}

std::optional<std::uint64_t> recordOf(const GroupsInContext& context, std::string_view table,
                                      std::string_view name) {
    return context.handleOf ? context.handleOf(table, name) : std::nullopt;
}

const core::RawGroups* groupsOf(const GroupsInContext& context, std::uint64_t handle) {
    return context.groupsOf && handle != 0 ? context.groupsOf(handle) : nullptr;
}

/// True for a MATERIAL (its name is in group 1) named ByLayer.
bool hasByLayerName(const GroupsInContext& context, std::uint64_t material) {
    const auto* const groups = groupsOf(context, material);
    if (groups == nullptr) {
        return false;
    }
    const auto name = std::ranges::find(*groups, 1, &core::RawGroup::code);
    return name != groups->end() && core::sameTableName(name->value, "ByLayer");
}

/// What a description asks GroupsOut about the rest of the drawing.
GroupsContext tracingContext(const GroupsInContext& context) {
    GroupsContext tracing;
    tracing.isByLayerMaterial = [&context](std::uint64_t material) {
        return hasByLayerName(context, material);
    };
    tracing.polylineWidths = [&context](std::uint64_t parent) -> std::optional<PolylineWidths> {
        const auto* const groups = groupsOf(context, parent);
        if (groups == nullptr) {
            return std::nullopt;
        }
        const auto width = [groups](Dxf code) {
            const auto found = std::ranges::find(*groups, code, &core::RawGroup::code);
            return found == groups->end() ? 0.0 : parseNumber(trimDxf(found->value)).value_or(0.0);
        };
        constexpr Dxf kStart = 40;
        constexpr Dxf kEnd = 41;
        return PolylineWidths{width(kStart), width(kEnd)};
    };
    return tracing;
}

/// A group that the description gives, or leaves out.
struct Slot {
    std::size_t call{0};
    std::size_t piece{0};  ///< of a colour
    Dxf code{0};
    bool given{true};
    /// Of a binary: how many groups it gives now, one after the other.
    std::optional<std::size_t> chunks;
    Dxf part{kNoDxf};                   ///< the code of the groups of a long text before this one
    std::optional<std::string> marker;  ///< the value of a 100 or of a 102
    int rank{0};
};

/// The groups for a member of the description.
struct Pairing {
    std::array<std::optional<std::size_t>, kPieces> group{};  ///< in the new groups
    std::array<bool, kPieces> given{};
    std::size_t end{0};  ///< of a binary: the position after its last group
};

/// A visit that hears the same members as a visit before it.
class SameVisit : public FieldListener {
public:
    SameVisit(std::span<const FieldCall> calls, const GroupsInContext& context)
        : m_context(context), m_calls(calls) {}

    void field(const TracedField& field) final {
        const std::size_t call = m_next++;
        m_same = m_same &&
                 (call >= end() || (call < m_calls.size() &&
                                    m_calls[call] == FieldCall{field.target.index(), field.group}));
        if (m_same) {
            hear(call, field);
        }
    }

    void beginOrder() final {}

    void rank(int /*rank*/) final {}

    void endOrder() final {}

    [[nodiscard]] bool isApplication(std::uint64_t handle, std::string_view name) final {
        return recordOf(m_context, "APPID", name) == handle;
    }

    void taken(std::uint64_t application) final { m_takenXdata.insert(application); }

    /// True if the members up to end() were the same.
    [[nodiscard]] bool same() const {
        return m_same && (m_next == m_calls.size() || (end() < m_calls.size() && m_next >= end()));
    }

protected:
    virtual void hear(std::size_t call, const TracedField& field) = 0;

    /// The first member that may be another one.
    [[nodiscard]] virtual std::size_t end() const { return m_calls.size() + 1; }

    [[nodiscard]] bool isTaken(std::uint64_t application) const {
        return m_takenXdata.contains(application);
    }

private:
    const GroupsInContext& m_context;
    std::span<const FieldCall> m_calls;
    std::size_t m_next{0};
    bool m_same{true};
    std::set<std::uint64_t> m_takenXdata;
};

/// The default of a field: its value in T{}, or that of its own type for an
/// element of a list.
template <class Value>
Value defaultOf(const DescribedFields& fields, const Value& field) {
    const auto* const at = std::as_bytes(std::span(&field, 1)).data();
    const std::less<> before;
    const auto* const begin = fields.object.data();
    if (before(at, begin) || !before(at, begin + fields.object.size())) {
        return Value{};
    }
    // The same member of another object of the same type: a Value too.
    const void* const initial = fields.defaults.data() + (at - begin);
    return *static_cast<const Value*>(initial);
}

/// clearFields().
class Cleaner final : public SameVisit {
public:
    Cleaner(const DescribedFields& fields, std::span<const FieldCall> calls, std::size_t first,
            std::size_t last, const GroupsInContext& context)
        : SameVisit(calls, context), m_fields(fields), m_first(first), m_last(last) {}

    void list(std::size_t /*size*/, std::int64_t /*count*/) override {}

protected:
    void hear(std::size_t call, const TracedField& field) override {
        if (call < m_first || call >= m_last) {
            return;
        }
        std::visit(
            [this](auto target) {
                using Target = decltype(target);
                if constexpr (std::same_as<Target, Xdata*>) {
                    std::erase_if(*target, [this](const XdataApp& app) {
                        return !isTaken(app.application.value);
                    });
                } else if constexpr (!std::same_as<Target, std::monostate>) {
                    *target = defaultOf(m_fields, *target);
                }
            },
            field.target);
        if (field.book != nullptr) {
            *field.book = defaultOf(m_fields, *field.book);
        }
    }

    [[nodiscard]] std::size_t end() const override { return m_last; }

private:
    const DescribedFields& m_fields;
    std::size_t m_first;
    std::size_t m_last;
};

/// The first visit: the groups that the description would give, in the order
/// of the DXF.
class Recorder final : public FieldListener {
public:
    explicit Recorder(const GroupsInContext& context) : m_context(context) {}

    void field(const TracedField& field) override {
        const std::size_t call = m_calls.size();
        m_calls.emplace_back(field.target.index(), field.group);
        if (std::holds_alternative<Xdata*>(field.target)) {
            return;
        }
        if (const auto* const color = std::get_if<EnColor*>(&field.target)) {
            addColor(call, field, givenPieces(**color));
            return;
        }
        if (const auto* const color = std::get_if<CmColor*>(&field.target)) {
            addColor(call, field, givenPieces(**color));
            return;
        }
        Slot slot;
        slot.call = call;
        slot.code = field.group;
        slot.given = field.given && !isOmittedName(field);
        slot.part = field.part;
        if (const auto* const bytes = std::get_if<std::vector<std::uint8_t>*>(&field.target)) {
            slot.chunks = ((*bytes)->size() + kBinaryChunk - 1) / kBinaryChunk;
            slot.given = slot.given && !(*bytes)->empty();
        }
        if (field.group == kMarker || field.group == kBraces || field.group == kEmbeddedMarker) {
            // The items of an XRECORD can have these codes too.
            const auto* const text = std::get_if<std::string*>(&field.target);
            slot.marker = text == nullptr ? field.value : dxfValue(**text);
        }
        add(std::move(slot));
    }

    void beginOrder() override {
        m_orderStart = m_slots.size();
        m_rank = 0;
    }

    void rank(int rank) override { m_rank = rank; }

    void endOrder() override {
        const auto start = m_slots.begin() + static_cast<std::ptrdiff_t>(m_orderStart);
        std::stable_sort(start, m_slots.end(), [](const Slot& left, const Slot& right) {
            return left.rank < right.rank;
        });
        m_rank = 0;
    }

    void list(std::size_t /*size*/, std::int64_t /*count*/) override {}

    [[nodiscard]] bool isApplication(std::uint64_t handle, std::string_view name) override {
        return recordOf(m_context, "APPID", name) == handle;
    }

    void taken(std::uint64_t /*application*/) override {}

    [[nodiscard]] const std::vector<FieldCall>& calls() const { return m_calls; }

    [[nodiscard]] const std::vector<Slot>& slots() const { return m_slots; }

private:
    void add(Slot slot) {
        slot.rank = m_rank;
        m_slots.push_back(std::move(slot));
    }

    void addColor(std::size_t call, const TracedField& field,
                  const std::array<bool, kPieces>& given) {
        const auto codes = piecesOf(field.colors);
        for (std::size_t piece = 0; piece < kPieces; ++piece) {
            if (codes.at(piece) != kNoDxf) {
                Slot slot;
                slot.call = call;
                slot.piece = piece;
                slot.code = codes.at(piece);
                slot.given = field.given && given.at(piece);
                add(std::move(slot));
            }
        }
    }

    /// nameUnless() of the record that the DXF leaves out.
    [[nodiscard]] bool isOmittedName(const TracedField& field) const {
        if (field.omitted.empty()) {
            return false;
        }
        const auto* const handle = std::get_if<Handle*>(&field.target);
        constexpr std::array<std::string_view, 6> kTables{"LAYER",    "LTYPE",        "STYLE",
                                                          "DIMSTYLE", "BLOCK_RECORD", "UCS"};
        return handle != nullptr && std::ranges::any_of(kTables, [&](std::string_view table) {
                   return recordOf(m_context, table, field.omitted) == (*handle)->value;
               });
    }

    const GroupsInContext& m_context;
    std::vector<FieldCall> m_calls;
    std::vector<Slot> m_slots;
    std::size_t m_orderStart{0};
    int m_rank{0};
};

}  // namespace

// ---------------------------------------------------------------------------
// The sections
// ---------------------------------------------------------------------------

namespace {

bool startsEmbeddedObject(Dxf code, std::string_view value) {
    return code == kEmbeddedMarker && trimDxf(value) == kEmbeddedObject;
}

}  // namespace

const GroupSection& SectionWalker::next(Dxf code, std::string_view value) {
    if (m_closed) {
        m_current.braces.pop_back();
        m_closed = false;
    }
    if (code == kMarker) {
        m_current = afterMarker(trimDxf(value));
        ++m_seen[m_current.subclass];
    } else if (startsEmbeddedObject(code, value) && m_current.braces.empty()) {
        ++m_current.embedded;
    } else if (code == kBraces && trimDxf(value).starts_with('{')) {
        m_current.braces.emplace_back(trimDxf(value));
    } else if (code == kBraces) {
        m_closed = !m_current.braces.empty();
    }
    return m_current;
}

GroupSection SectionWalker::afterMarker(std::string_view marker) const {
    const auto seen = m_seen.find(marker);
    return {std::string(marker), seen == m_seen.end() ? 1 : seen->second + 1, {}};
}

// ---------------------------------------------------------------------------
// GroupsReader
// ---------------------------------------------------------------------------

GroupsReader::GroupsReader(const core::RawGroups& groups, Version version,
                           const GroupsInContext& context)
    : m_groups(&groups),
      m_version(version),
      m_context(&context),
      m_xdata(static_cast<std::size_t>(
          std::ranges::find(groups, kXdataApplication, &core::RawGroup::code) - groups.begin())),
      m_taken(groups.size()) {
    SectionWalker walker;
    std::map<GroupSection, std::size_t> known;
    m_sections.reserve(m_xdata);
    for (const auto& group : std::span(groups).first(m_xdata)) {
        if (!m_sections.empty() && group.code != kMarker && group.code != kBraces &&
            !startsEmbeddedObject(group.code, group.value) &&
            groups[m_sections.size() - 1].code != kBraces) {
            m_sections.push_back(m_sections.back());
            continue;
        }
        const GroupSection& section = walker.next(group.code, group.value);
        const auto [found, added] = known.try_emplace(section, m_names.size());
        if (added) {
            m_names.push_back(section);
        }
        m_sections.push_back(found->second);
    }
}

bool GroupsReader::isIn(std::size_t index, std::string_view subclass,
                        std::optional<int> embedded) const {
    if (isXdata(index)) {
        return subclass.empty() && !embedded;
    }
    const GroupSection& section = m_names[m_sections[index]];
    if (embedded && section.embedded != *embedded) {
        return false;
    }
    if (!section.braces.empty()) {
        return section.braces.back() == subclass;
    }
    return subclass.empty() || section.subclass == subclass;
}

std::vector<const core::RawGroup*> GroupsReader::all(Dxf code, std::string_view subclass,
                                                     std::optional<int> embedded) const {
    std::vector<const core::RawGroup*> found;
    for (std::size_t index = 0; index < m_groups->size(); ++index) {
        if ((*m_groups)[index].code == code && isIn(index, subclass, embedded)) {
            m_taken[index] = true;
            found.push_back(&(*m_groups)[index]);
        }
    }
    return found;
}

const core::RawGroup* GroupsReader::first(Dxf code, std::string_view subclass,
                                          std::optional<int> embedded) const {
    for (std::size_t index = 0; index < m_groups->size(); ++index) {
        if ((*m_groups)[index].code == code && isIn(index, subclass, embedded)) {
            m_taken[index] = true;
            return &(*m_groups)[index];
        }
    }
    return nullptr;
}

const core::RawGroup* GroupsReader::firstBeforeSubclasses(Dxf code) const {
    for (std::size_t index = 0; index < m_xdata; ++index) {
        const core::RawGroup& group = (*m_groups)[index];
        if (group.code == kMarker) {
            return nullptr;
        }
        if (group.code == code && isIn(index, {})) {
            m_taken[index] = true;
            return &group;
        }
    }
    return nullptr;
}

const core::RawGroups& GroupsReader::groups() const {
    m_taken.assign(m_groups->size(), true);
    return *m_groups;
}

void GroupsReader::filled(const core::RawGroup& group) {
    const auto index = static_cast<std::size_t>(&group - m_groups->data());
    m_taken[index] = true;
    m_filledGroups.push_back(index);
}

bool GroupsReader::isByLayerMaterial(std::uint64_t material) const {
    return hasByLayerName(*m_context, material);
}

void GroupsReader::fail(std::string reason) {
    if (!m_failure) {
        m_failure = std::move(reason);
    }
}

namespace {

std::string wrongValue(const core::RawGroup& group) {
    return "group " + std::to_string(group.code) + " has the wrong value " + quoted(group.value);
}

}  // namespace

double GroupsReader::real(const core::RawGroup& group) {
    const auto value = parseNumber(trimDxf(group.value));
    if (!value) {
        fail(wrongValue(group));
    }
    return value.value_or(0.0);
}

std::int64_t GroupsReader::integer(const core::RawGroup& group, std::int64_t lowest,
                                   std::int64_t highest) {
    const auto value = wholeNumber(group.value);
    if (!value || *value < lowest || *value > highest) {
        fail(wrongValue(group));
        return 0;
    }
    return *value;
}

std::uint64_t GroupsReader::handle(const core::RawGroup& group) {
    const auto value = parseHandle(group.value);
    if (!value) {
        fail(wrongValue(group));
    }
    return value.value_or(0);
}

std::string GroupsReader::text(const core::RawGroup& group) {
    std::string value = undoDxfText(group.value);
    if (fromWtf8(value).size() > kHighestText) {
        fail("group " + std::to_string(group.code) + " is longer than " +
             std::to_string(kHighestText) + " characters");
        return {};
    }
    return value;
}

void GroupsReader::setAngle(double& radians, const core::RawGroup* degrees) {
    const double value = degrees == nullptr ? 0.0 : real(*degrees);
    if (detail::angleInDegrees(radians) != value) {
        radians = core::degreesToRadians(value);
    }
}

std::uint64_t GroupsReader::handleOf(std::string_view table, std::string_view name) {
    const auto found = recordOf(*m_context, table, name);
    if (!found) {
        fail("there is no " + std::string(recordNoun(table)) + " named " + quoted(name));
    }
    return found.value_or(0);
}

void GroupsReader::setTable(Dxf code, std::string_view table) {
    m_tables.emplace_back(code, table);
}

std::string_view GroupsReader::tableOf(Dxf code) const {
    const auto found = std::ranges::find(m_tables, code, &std::pair<Dxf, std::string>::first);
    return found == m_tables.end() ? defaultTable(code) : std::string_view(found->second);
}

bool GroupsReader::isKept(const void* field) const {
    return std::ranges::find(m_kept, field) != m_kept.end();
}

ValueKind valueKind(int code) {
    struct Range {
        int first;
        int last;
        ValueKind kind;
    };

    constexpr auto kRanges = std::to_array<Range>({
        {5, 5, ValueKind::Reference},     {10, 59, ValueKind::Real},
        {60, 79, ValueKind::Integer},     {90, 99, ValueKind::Integer},
        {105, 105, ValueKind::Reference}, {110, 149, ValueKind::Real},
        {160, 179, ValueKind::Integer},   {210, 239, ValueKind::Real},
        {270, 299, ValueKind::Integer},   {320, 369, ValueKind::Reference},
        {370, 389, ValueKind::Integer},   {390, 399, ValueKind::Reference},
        {400, 409, ValueKind::Integer},   {420, 429, ValueKind::Integer},
        {440, 459, ValueKind::Integer},   {460, 469, ValueKind::Real},
        {480, 481, ValueKind::Reference}, {1005, 1005, ValueKind::Reference},
        {1010, 1059, ValueKind::Real},    {1060, 1071, ValueKind::Integer},
    });
    for (const Range& range : kRanges) {
        if (code >= range.first && code <= range.last) {
            return range.kind;
        }
    }
    return ValueKind::Text;
}

bool sameGroupValue(int code, std::string_view left, std::string_view right) {
    if (left == right) {
        return true;
    }
    const auto same = [](const auto& a, const auto& b) {
        return a && b && *a == *b;
    };
    switch (valueKind(code)) {
        case ValueKind::Real:
            return same(parseNumber(trimDxf(left)), parseNumber(trimDxf(right)));
        case ValueKind::Integer:
            return trimDxf(left) == trimDxf(right) || same(wholeNumber(left), wholeNumber(right));
        case ValueKind::Reference:
            return same(parseHandle(left), parseHandle(right));
        case ValueKind::Text:
            break;
    }
    return false;
}

std::uint8_t handleCode(Dxf group) {
    constexpr std::uint8_t kSoftOwner = 2;
    constexpr std::uint8_t kHardOwner = 3;
    constexpr std::uint8_t kSoftPointer = 4;
    constexpr std::uint8_t kHardPointer = 5;
    constexpr int kFamily = 10;
    switch (group / kFamily) {
        case 32:
        case 33:
            return kSoftPointer;
        case 35:
            return kSoftOwner;
        case 36:
            return kHardOwner;
        default:
            return kHardPointer;
    }
}

// ---------------------------------------------------------------------------
// GroupsIn
// ---------------------------------------------------------------------------

/// The visits that fill an object: one finds the group of each field, one
/// changes the fields, one checks the result.
class GroupsIn {
public:
    GroupsIn(const DescribedFields& fields, const core::RawGroups& groups, Version version,
             const GroupsInContext& context)
        : m_fields(fields),
          m_groups(groups),
          m_context(context),
          m_reader(groups, version, context) {}

    [[nodiscard]] std::optional<std::string> fill() {
        m_fields.fromGroups(m_reader);
        if (m_reader.failure()) {
            return m_reader.failure();
        }
        Recorder recorder(m_context);
        visit(recorder);
        pair(recorder);
        requirePlaces();
        if (m_reader.failure()) {
            return m_reader.failure();
        }
        Filler filler(*this, recorder.calls());
        visit(filler);
        if (!filler.same()) {
            m_reader.fail("a group decides the others, and fromGroups() does not set it");
        }
        if (m_reader.failure()) {
            return m_reader.failure();
        }
        Checker checker(*this, recorder.calls());
        visit(checker);
        if (!checker.same()) {
            m_reader.fail("its groups change the groups that it has");
        }
        return m_reader.failure();
    }

private:
    class Filler final : public SameVisit {
    public:
        Filler(GroupsIn& owner, std::span<const FieldCall> calls)
            : SameVisit(calls, owner.m_context), m_owner(owner) {}

        void list(std::size_t /*size*/, std::int64_t /*count*/) override {}

    protected:
        void hear(std::size_t call, const TracedField& field) override {
            const Pairing& pairing = m_owner.m_pairings[call];
            std::visit(
                [&](auto target) {
                    using Target = decltype(target);
                    if constexpr (std::same_as<Target, Xdata*>) {
                        m_owner.fillXdata(*target, [this](const XdataApp& app) {
                            return isTaken(app.application.value);
                        });
                    } else if constexpr (std::same_as<Target, EnColor*>) {
                        m_owner.fillColor(*target, *field.book, field.colors, pairing);
                    } else if constexpr (std::same_as<Target, CmColor*>) {
                        m_owner.fillColor(*target, field.colors, pairing);
                    } else if constexpr (!std::same_as<Target, std::monostate>) {
                        const auto& filled = m_owner.m_reader.m_filled;
                        if (std::ranges::find(filled, static_cast<const void*>(target)) !=
                            filled.end()) {
                            return;
                        }
                        if (pairing.group[0]) {
                            if constexpr (std::same_as<Target, std::vector<std::uint8_t>*>) {
                                m_owner.fillBytes(*target, *pairing.group[0], pairing.end);
                            } else {
                                m_owner.fillValue(*target, field, *pairing.group[0]);
                            }
                        } else if (pairing.given[0]) {
                            m_owner.reset(*target, field);
                        }
                    }
                },
                field.target);
        }

    private:
        GroupsIn& m_owner;
    };

    /// Checks what the bits need and the match does not see: the counts of
    /// the lists, and the computed groups that fromGroups() did not read.
    class Checker final : public SameVisit {
    public:
        Checker(GroupsIn& owner, std::span<const FieldCall> calls)
            : SameVisit(calls, owner.m_context), m_owner(owner) {}

        void list(std::size_t size, std::int64_t count) override {
            if (count < 0 || size != static_cast<std::size_t>(count)) {
                m_owner.m_reader.fail("a list of " + std::to_string(size) +
                                      " items has the count " + std::to_string(count));
            }
        }

    protected:
        void hear(std::size_t call, const TracedField& field) override {
            const auto& group = m_owner.m_pairings[call].group[0];
            if (!std::holds_alternative<std::monostate>(field.target) || !group ||
                m_owner.m_reader.m_taken[*group]) {
                return;
            }
            const core::RawGroup& wanted = m_owner.m_groups[*group];
            if (!field.given || !field.value ||
                !sameGroupValue(wanted.code, wanted.value, *field.value)) {
                m_owner.m_reader.fail("the value " + quoted(wanted.value) + " of group " +
                                      std::to_string(wanted.code) + " cannot be kept");
            }
        }

    private:
        GroupsIn& m_owner;
    };

    void visit(FieldListener& listener) {
        GroupsOut out(m_reader.version(), tracingContext(m_context), listener);
        m_fields.describe(out);
    }

    // --- The match ----------------------------------------------------------

    /// The slots and the new groups of one code in one section, in order.
    struct Code {
        std::vector<std::size_t> slots;
        std::vector<std::size_t> groups;
    };

    /// A section, by its position in the sections of the reader, and a code.
    using Key = std::pair<std::size_t, Dxf>;

    void pair(const Recorder& recorder) {
        const auto& slots = recorder.slots();
        m_pairings.assign(recorder.calls().size(), {});
        m_matched.assign(m_groups.size(), false);
        findRuns();
        std::map<Key, Code> codes;
        std::map<Key, Dxf> parts;  // the code of the text that the parts are of
        SectionWalker walker;
        std::size_t section = sectionOf(GroupSection{});
        bool walks = true;  // the section may change
        for (std::size_t index = 0; index < slots.size(); ++index) {
            const Slot& slot = slots[index];
            const std::string marker = slot.marker.value_or(std::string{});
            if (slot.code == kMarker && !slot.given &&
                sectionOf(walker.afterMarker(marker)) == m_reader.m_names.size()) {
                continue;  // a subclass that neither the object nor the groups have
            }
            const bool isBound = slot.code == kMarker || slot.code == kBraces ||
                                 startsEmbeddedObject(slot.code, marker);
            if (walks || isBound) {
                section = sectionOf(walker.next(slot.code, marker));
            }
            walks = isBound;
            codes[{section, slot.code}].slots.push_back(index);
            if (slot.part != kNoDxf) {
                parts.emplace(Key{section, slot.part}, slot.code);
            }
        }
        listGroups(codes, parts);
        for (const auto& [key, code] : codes) {
            pairCode(slots, code);
        }
    }

    /// The position of a section in those of the reader, or their number if
    /// the new groups do not have it: then it has no groups to match.
    [[nodiscard]] std::size_t sectionOf(const GroupSection& section) const {
        return static_cast<std::size_t>(std::ranges::find(m_reader.m_names, section) -
                                        m_reader.m_names.begin());
    }

    /// A run is a sequence of groups with the same code in the same section.
    void findRuns() {
        m_runEnds.resize(m_reader.m_xdata);
        for (std::size_t index = m_reader.m_xdata; index-- > 0;) {
            m_runEnds[index] = continuesRun(index + 1) ? m_runEnds[index + 1] : index + 1;
        }
    }

    [[nodiscard]] bool continuesRun(std::size_t index) const {
        return index > 0 && index < m_reader.m_xdata &&
               m_groups[index].code == m_groups[index - 1].code &&
               m_reader.m_sections[index] == m_reader.m_sections[index - 1];
    }

    /// Puts the new groups in `codes`, where there is a slot for them, except
    /// the parts of a long text.
    void listGroups(std::map<Key, Code>& codes, const std::map<Key, Dxf>& parts) {
        for (std::size_t index = 0; index < m_reader.m_xdata; ++index) {
            if (std::ranges::find(m_reader.m_filledGroups, index) !=
                m_reader.m_filledGroups.end()) {
                continue;
            }
            const std::size_t section = m_reader.m_sections[index];
            const Key key{section, m_groups[index].code};
            if (const auto part = parts.find(key); part != parts.end()) {
                const std::size_t end = m_runEnds[index];
                if (end < m_reader.m_xdata && m_reader.m_sections[end] == section &&
                    m_groups[end].code == part->second) {
                    continue;
                }
            }
            if (const auto code = codes.find(key); code != codes.end()) {
                code->second.groups.push_back(index);
            }
        }
    }

    /// The new groups go to the slots that are given and, if they are more, to
    /// the first ones that are left out. A binary takes the whole run of its
    /// groups; where more binaries have the same code, as in an XRECORD, each
    /// one as many as its bytes need, and fromGroups() gives their sizes.
    void pairCode(const std::vector<Slot>& slots, const Code& code) {
        const bool alone = code.slots.size() == 1;
        const auto size = [&](const Slot& slot) -> std::size_t {
            if (!slot.chunks || code.groups.empty()) {
                return 1;
            }
            const std::size_t first = code.groups.front();
            return alone ? m_runEnds[first] - first : std::max<std::size_t>(*slot.chunks, 1);
        };
        std::size_t given = 0;
        for (const std::size_t index : code.slots) {
            given += slots[index].given ? size(slots[index]) : 0;
        }
        std::size_t extra = code.groups.size() > given ? code.groups.size() - given : 0;
        std::size_t next = 0;
        for (const std::size_t index : code.slots) {
            const Slot& slot = slots[index];
            Pairing& pairing = m_pairings[slot.call];
            pairing.given.at(slot.piece) = slot.given;
            if (!slot.given) {
                if (extra == 0) {
                    continue;
                }
                extra -= std::min(extra, size(slot));
            }
            if (next == code.groups.size()) {
                continue;
            }
            const std::size_t last = std::min(next + size(slot), code.groups.size());
            pairing.group.at(slot.piece) = code.groups[next];
            pairing.end = code.groups[last - 1] + 1;
            markMatched(slot, code.groups[next], pairing.end);
            next = last;
        }
    }

    void markMatched(const Slot& slot, std::size_t index, std::size_t end) {
        for (std::size_t group = index; group < end; ++group) {
            m_matched[group] = true;
        }
        if (slot.part != kNoDxf) {
            for (std::size_t part = firstPart(index, slot.part); part < index; ++part) {
                m_matched[part] = true;
            }
        }
    }

    /// The first of the groups `part` just before the group `index`.
    [[nodiscard]] std::size_t firstPart(std::size_t index, Dxf part) const {
        std::size_t first = index;
        while (first > 0 && m_groups[first - 1].code == part &&
               m_reader.m_sections[first - 1] == m_reader.m_sections[index]) {
            --first;
        }
        return first;
    }

    void requirePlaces() {
        for (std::size_t index = 0; index < m_reader.m_xdata; ++index) {
            if (!m_matched[index] && !m_reader.m_taken[index]) {
                m_reader.fail("there is no place for group " +
                              std::to_string(m_groups[index].code) + " " +
                              quoted(m_groups[index].value));
                return;
            }
        }
    }

    // --- The values ---------------------------------------------------------

    template <class Value>
    void reset(Value& value, const TracedField& field) {
        if (field.role == TracedField::Role::ObjectHandle || m_reader.isKept(&value)) {
            return;
        }
        if constexpr (std::same_as<Value, Handle>) {
            if (field.role == TracedField::Role::Name && !field.omitted.empty()) {
                setName(value, field.group, field.omitted);
                return;
            }
        }
        value = defaultOf(m_fields, value);
    }

    template <class Integer>
        requires std::integral<Integer>
    void fillValue(Integer& value, const TracedField& field, std::size_t index) {
        const core::RawGroup& group = m_groups[index];
        if constexpr (std::same_as<Integer, bool>) {
            value = m_reader.integer(group, 0, 1) != 0;
        } else if constexpr (std::is_signed_v<Integer>) {
            value = static_cast<Integer>(m_reader.integer(
                group, std::numeric_limits<Integer>::min(), std::numeric_limits<Integer>::max()));
        } else {
            constexpr auto kHighest =
                static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
            value = static_cast<Integer>(m_reader.integer(
                group, 0, static_cast<std::int64_t>(std::min(field.highest, kHighest))));
        }
    }

    void fillValue(double& value, const TracedField& /*field*/, std::size_t index) {
        // A zero keeps its sign: the two are the same value.
        if (const double number = m_reader.real(m_groups[index]); number != value) {
            value = number;
        }
    }

    void fillValue(Sentinel& value, const TracedField& /*field*/, std::size_t index) {
        const auto bytes = hexBytes(trimDxf(m_groups[index].value));
        if (!bytes || bytes->size() != value.size()) {
            m_reader.fail(wrongValue(m_groups[index]));
            return;
        }
        std::ranges::copy(*bytes, value.begin());
    }

    void fillValue(std::string& value, const TracedField& field, std::size_t index) {
        core::RawGroup whole = m_groups[index];
        if (field.part != kNoDxf) {
            std::string text;
            for (std::size_t part = firstPart(index, field.part); part < index; ++part) {
                text += m_groups[part].value;
            }
            whole.value.insert(0, text);
        }
        // The text of the DWG can say more: a "\U+00B0" is a character, and a
        // lone surrogate is U+FFFD.
        if (dxfValue(value) != whole.value) {
            value = m_reader.text(whole);
        }
    }

    void fillBytes(std::vector<std::uint8_t>& value, std::size_t index, std::size_t end) {
        std::vector<std::uint8_t> bytes;
        for (std::size_t chunk = index; chunk < end; ++chunk) {
            const auto part = hexBytes(trimDxf(m_groups[chunk].value));
            if (!part) {
                m_reader.fail(wrongValue(m_groups[chunk]));
                return;
            }
            bytes.insert(bytes.end(), part->begin(), part->end());
        }
        value = std::move(bytes);
    }

    void fillValue(Handle& value, const TracedField& field, std::size_t index) {
        const core::RawGroup& group = m_groups[index];
        if (field.role == TracedField::Role::Name) {
            setName(value, field.group, group.value);
            return;
        }
        const std::uint64_t handle = m_reader.handle(group);
        if (field.role == TracedField::Role::ObjectHandle) {
            if (value.value != 0 && handle != value.value) {
                m_reader.fail("its groups have the handle " + handleText(handle));
                return;
            }
            value.value = handle;
            return;
        }
        setHandle(value, field.group, handle);
    }

    static void setHandle(Handle& value, Dxf group, std::uint64_t handle) {
        // The same handle keeps its bits, also with the code 0. For another
        // one an absolute reference keeps its kind, if it has one; the code of
        // a relative one is only for the handle that it had.
        constexpr std::uint8_t kFirstRelative = 6;
        if (value.value == handle) {
            return;
        }
        if (value.code == 0 || value.code >= kFirstRelative) {
            value.code = handleCode(group);
        }
        value.value = handle;
    }

    void setName(Handle& value, Dxf group, std::string_view name) {
        const std::string_view table = m_reader.tableOf(group);
        if (table.empty()) {
            m_reader.fail("the table of the name in group " + std::to_string(group) +
                          " is not known");
            return;
        }
        const std::uint64_t handle = m_reader.handleOf(table, name);
        if (!m_reader.failure()) {
            setHandle(value, group, handle);
        }
    }

    // --- The colours --------------------------------------------------------

    [[nodiscard]] const core::RawGroup* piece(const Pairing& pairing, std::size_t index) const {
        const auto& group = pairing.group.at(index);
        return group ? &m_groups[*group] : nullptr;
    }

    /// True when the colour was left out, and it still is.
    [[nodiscard]] static bool isAbsent(const Pairing& pairing) {
        return std::ranges::none_of(pairing.given, std::identity{}) &&
               std::ranges::none_of(pairing.group,
                                    [](const auto& group) { return group.has_value(); });
    }

    [[nodiscard]] std::uint32_t rgb(const core::RawGroup& group) {
        return static_cast<std::uint32_t>(m_reader.integer(group, 0, kRgbMask));
    }

    void fillColor(EnColor& color, Handle& book, const ColorGroups& groups,
                   const Pairing& pairing) {
        if (isAbsent(pairing)) {
            return;
        }
        EnColor next = color;
        const auto flag = [&next](std::uint16_t bit, bool on) {
            next.colorNumber =
                static_cast<std::uint16_t>(on ? next.colorNumber | bit : next.colorNumber & ~bit);
        };
        const core::RawGroup* const trueColor = piece(pairing, kRgbPiece);
        const core::RawGroup* const name = piece(pairing, kNamePiece);
        if (groups.name != kNoDxf) {
            flag(EnColor::kHasBookColor, name != nullptr);
            if (name != nullptr) {
                const std::uint64_t handle = m_reader.handleOf("DBCOLOR", name->value);
                setHandle(book, groups.name, handle);
            }
        }
        // The true colour of a book colour is in its DBCOLOR object.
        if (groups.rgb != kNoDxf && name == nullptr) {
            const bool had = (color.colorNumber & EnColor::kHasRgb) != 0;
            flag(EnColor::kHasRgb, trueColor != nullptr);
            next.rgb = trueColor == nullptr
                           ? 0
                           : (had ? color.rgb & kMethodMask : kTrueColorRgb) | rgb(*trueColor);
        }
        if (groups.index != kNoDxf) {
            int index = kByLayer;
            if (const auto* const group = piece(pairing, kIndexPiece)) {
                index = static_cast<int>(m_reader.integer(*group, kByBlock, kNoColor));
            } else if (trueColor != nullptr) {
                index = core::nearestAci(rgbOf(next.rgb));
            }
            next.colorNumber =
                static_cast<std::uint16_t>((next.colorNumber & ~kEnIndexMask) | index);
        }
        if (groups.transparency != kNoDxf) {
            const auto* const group = piece(pairing, kTransparencyPiece);
            flag(EnColor::kHasTransparency, group != nullptr);
            next.transparency = group == nullptr
                                    ? 0
                                    : static_cast<std::uint32_t>(m_reader.integer(
                                          *group, std::numeric_limits<std::int32_t>::min(),
                                          std::numeric_limits<std::uint32_t>::max()));
        }
        color = next;
    }

    void fillColor(CmColor& color, const ColorGroups& groups, const Pairing& pairing) {
        if (isAbsent(pairing)) {
            return;
        }
        const core::RawGroup* const index = piece(pairing, kIndexPiece);
        const core::RawGroup* const trueColor = piece(pairing, kRgbPiece);
        const bool hasRgb = (color.rgb & kMethodMask) == kTrueColorRgb;
        const std::int64_t number =
            index == nullptr ? 0 : m_reader.integer(*index, kByBlock, kNoColor);
        const std::uint32_t value = trueColor == nullptr ? 0 : rgb(*trueColor);
        const bool sameIndex = groups.index == kNoDxf ||
                               (index != nullptr && number == colorIndex(color)) ||
                               (index == nullptr && !pairing.given[kIndexPiece]);
        const bool sameRgb = groups.rgb == kNoDxf || (trueColor != nullptr) == hasRgb;
        if (!sameIndex || !sameRgb || (trueColor != nullptr && value != (color.rgb & kRgbMask))) {
            setColor(color, index == nullptr ? std::nullopt : std::optional{number},
                     trueColor == nullptr ? std::nullopt : std::optional{value});
        }
        if (groups.name != kNoDxf) {
            fillColorName(color, piece(pairing, kNamePiece));
        }
    }

    /// The colour as AutoCAD writes it: the raw index is 0, except beside a
    /// true colour when it is not the nearest one.
    void setColor(CmColor& color, std::optional<std::int64_t> index,
                  std::optional<std::uint32_t> trueColor) {
        color.index = 0;
        if (trueColor) {
            color.rgb = kTrueColorRgb | *trueColor;
            if (index && *index >= 1 && *index <= kLastIndex && *index != colorIndex(color)) {
                color.index = static_cast<std::int16_t>(*index);
            }
        } else if (!index) {
            const CmColor initial = defaultOf(m_fields, color);
            color.index = initial.index;
            color.rgb = initial.rgb;
        } else if (*index == kByLayer) {
            color.rgb = kByLayerRgb;
        } else if (*index == kByBlock) {
            color.rgb = kByBlockRgb;
        } else if (*index == kNoColor) {
            color.rgb = kNoColorRgb;
        } else {
            color.rgb = kIndexRgb | static_cast<std::uint32_t>(*index);
        }
    }

    void fillColorName(CmColor& color, const core::RawGroup* group) {
        if (group == nullptr) {
            color.name.reset();
            color.bookName.reset();
            return;
        }
        std::u16string current = color.bookName ? *color.bookName + u"$" : u"";
        current += color.name.value_or(u"");
        if (color.name && dxfValue(toWtf8(current)) == group->value) {
            return;
        }
        const std::u16string name = fromWtf8(m_reader.text(*group));
        const std::size_t separator = name.find(u'$');
        if (separator == std::u16string::npos) {
            color.bookName.reset();
            color.name = name;
        } else {
            color.bookName = name.substr(0, separator);
            color.name = name.substr(separator + 1);
        }
    }

    // --- The extended data --------------------------------------------------

    template <class IsTaken>
    void fillXdata(Xdata& xdata, const IsTaken& isTaken) {
        Xdata old;
        std::vector<std::pair<std::size_t, XdataApp>> taken;
        for (std::size_t index = 0; index < xdata.size(); ++index) {
            if (isTaken(xdata[index])) {
                taken.emplace_back(index, std::move(xdata[index]));
            } else {
                old.push_back(std::move(xdata[index]));
            }
        }
        xdata = readXdataGroups(std::move(old));
        for (auto& [index, app] : taken) {
            xdata.insert(xdata.begin() + static_cast<std::ptrdiff_t>(std::min(index, xdata.size())),
                         std::move(app));
        }
    }

    /// The applications of the new groups. What `old` has with the same value
    /// keeps its bits: the kind of a reference and the characters of a text.
    [[nodiscard]] Xdata readXdataGroups(Xdata old) {
        Xdata xdata;
        std::size_t index = m_reader.m_xdata;
        while (index < m_groups.size() && !m_reader.failure()) {
            const core::RawGroup& application = m_groups[index];
            if (application.code != kXdataApplication) {
                m_reader.fail("there is no place for group " + std::to_string(application.code) +
                              " " + quoted(application.value));
                break;
            }
            XdataApp app{
                {handleCode(kXdataApplication), m_reader.handleOf("APPID", application.value)}, {}};
            ++index;
            while (index < m_groups.size() && m_groups[index].code != kXdataApplication &&
                   !m_reader.failure()) {
                app.items.push_back(readXdataItem(index));
            }
            const auto before = std::ranges::find(old, app.application.value, [](const auto& each) {
                return each.application.value;
            });
            if (before != old.end()) {
                keepBits(app, *before);
                old.erase(before);
            }
            if (xdataBytes(app) > kHighestXdataBytes) {
                m_reader.fail("the extended data of " + quoted(application.value) +
                              " are longer than " + std::to_string(kHighestXdataBytes) + " bytes");
            }
            // In the DWG the size 0 ends the list of the applications.
            if (app.items.empty()) {
                m_reader.fail("the application " + quoted(application.value) +
                              " has no extended data, and the DWG cannot hold it");
            }
            xdata.push_back(std::move(app));
        }
        return xdata;
    }

    static void keepBits(XdataApp& app, const XdataApp& old) {
        app.application = old.application;
        for (std::size_t index = 0; index < std::min(app.items.size(), old.items.size()); ++index) {
            XdataItem& item = app.items[index];
            const XdataItem& before = old.items[index];
            if (item.code == XdataItem::kString && before.code == XdataItem::kString &&
                dxfValue(before.text) == dxfText(item.text)) {
                item.text = before.text;
            }
        }
    }

    /// The item at `index`, which moves after it.
    [[nodiscard]] XdataItem readXdataItem(std::size_t& index) {
        const core::RawGroup& group = m_groups[index++];
        XdataItem item;
        const int code = group.code - kXdataBase;
        if (code < 0 || code > XdataItem::kLong) {
            m_reader.fail("there is no place for group " + std::to_string(group.code) + " " +
                          quoted(group.value));
            return item;
        }
        item.code = static_cast<std::uint8_t>(code);
        switch (item.code) {
            case XdataItem::kString:
                item.text = m_reader.text(group);
                return item;
            case XdataItem::kBrace:
                item.closing = trimDxf(group.value) == "}";
                if (!item.closing && trimDxf(group.value) != "{") {
                    m_reader.fail(wrongValue(group));
                }
                return item;
            case XdataItem::kLayer:
                item.handle = m_reader.handleOf("LAYER", group.value);
                return item;
            case XdataItem::kBinary: {
                auto bytes = hexBytes(trimDxf(group.value));
                if (!bytes || bytes->size() > std::numeric_limits<std::uint8_t>::max()) {
                    m_reader.fail(wrongValue(group));
                    return item;
                }
                item.bytes = *std::move(bytes);
                return item;
            }
            case XdataItem::kHandle:
                item.handle = m_reader.handle(group);
                return item;
            case XdataItem::kShort:
                item.shortValue = static_cast<std::int16_t>(
                    m_reader.integer(group, std::numeric_limits<std::int16_t>::min(),
                                     std::numeric_limits<std::int16_t>::max()));
                return item;
            case XdataItem::kLong:
                item.longValue = static_cast<std::int32_t>(
                    m_reader.integer(group, std::numeric_limits<std::int32_t>::min(),
                                     std::numeric_limits<std::int32_t>::max()));
                return item;
            case XdataItem::kReal:
            case XdataItem::kDistance:
            case XdataItem::kScale:
                item.real = m_reader.real(group);
                return item;
            default:
                break;
        }
        if (item.code >= XdataItem::kPoint && item.code <= XdataItem::kDirection) {
            readXdataPoint(item, group, index);
            return item;
        }
        m_reader.fail("there is no place for group " + std::to_string(group.code) + " " +
                      quoted(group.value));
        return item;
    }

    /// The point whose X is `group`; the others follow, from `index` on.
    void readXdataPoint(XdataItem& item, const core::RawGroup& group, std::size_t& index) {
        constexpr int kAxisStep = 10;
        item.point[0] = m_reader.real(group);
        for (std::size_t axis = 1; axis < item.point.size(); ++axis) {
            const int code = group.code + kAxisStep * static_cast<int>(axis);
            if (index == m_groups.size() || m_groups[index].code != code) {
                m_reader.fail("a point of the extended data has no group " + std::to_string(code));
                return;
            }
            item.point.at(axis) = m_reader.real(m_groups[index++]);
        }
    }

    const DescribedFields& m_fields;
    const core::RawGroups& m_groups;
    const GroupsInContext& m_context;
    GroupsReader m_reader;
    std::vector<Pairing> m_pairings;  ///< of every member of the description
    std::vector<bool> m_matched;      ///< the new groups that have a slot
    /// For every new group, the position after the run that it is in.
    std::vector<std::size_t> m_runEnds;
};

std::optional<std::string> fillFields(const DescribedFields& fields, const core::RawGroups& groups,
                                      Version version, const GroupsInContext& context) {
    return GroupsIn(fields, groups, version, context).fill();
}

std::vector<FieldCall> fieldCalls(const DescribedFields& fields, Version version,
                                  const GroupsInContext& context) {
    Recorder recorder(context);
    GroupsOut out(version, tracingContext(context), recorder);
    fields.describe(out);
    return recorder.calls();
}

bool clearFields(const DescribedFields& fields, std::span<const FieldCall> calls, std::size_t first,
                 std::size_t last, Version version, const GroupsInContext& context) {
    Cleaner cleaner(fields, calls, first, last, context);
    GroupsOut out(version, tracingContext(context), cleaner);
    fields.describe(out);
    return cleaner.same();
}

}  // namespace tg::io::dwg
