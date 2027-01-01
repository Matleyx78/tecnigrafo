// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_new_objects.hpp"

#include "../dxf_entities.hpp"
#include "../dxf_entity_common.hpp"
#include "dwg_types.hpp"
#include "tg/core/dim_style_table.hpp"
#include "tg/core/layer.hpp"
#include "tg/io/dxf_groups.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io::dwg {
namespace {

using Groups = std::span<const core::RawGroup>;
using Id = std::uint64_t;
using Sections = std::map<std::string_view, Groups, std::less<>>;

constexpr std::string_view kStandard = "Standard";

bool is(const core::RawGroup& group, int code, std::string_view value) {
    return group.code == code && trimDxf(group.value) == value;
}

const core::RawGroup* field(Groups record, int code) {
    const auto found = std::ranges::find(record, code, &core::RawGroup::code);
    return found == record.end() ? nullptr : &*found;
}

std::string_view text(Groups record, int code) {
    const auto* group = field(record, code);
    return group == nullptr ? std::string_view{} : trimDxf(group->value);
}

Id id(Groups record, int code) {
    return parseHandle(text(record, code)).value_or(0);
}

std::string_view type(Groups record) {
    return trimDxf(record.front().value);
}

Id recordId(Groups record) {
    return id(record, type(record) == "DIMSTYLE" ? 105 : 5);
}

std::string defaultDimValue(const core::DimVariableInfo& info) {
    static const auto kDefaults = core::dxfDefaultDimVariables();
    const auto value = core::dimValue(kDefaults, info.name);
    if (info.name == "DIMDSEP") {
        return std::to_string(static_cast<unsigned char>(std::get<std::string>(value).front()));
    }
    if (const auto* string = std::get_if<std::string>(&value)) {
        return *string;
    }
    const double number = std::get<double>(value);
    return info.headerCode == 40 ? formatNumber(number) : std::to_string(static_cast<int>(number));
}

bool isReference(int code) {
    return (code >= 320 && code <= 369) || (code >= 390 && code <= 399) || code == 480 ||
           code == 481 || code == 1005;
}

Sections sections(Groups groups) {
    Sections result;
    for (std::size_t begin = 0; begin + 1 < groups.size(); ++begin) {
        if (!is(groups[begin], 0, "SECTION") || groups[begin + 1].code != 2) {
            continue;
        }
        const auto name = trimDxf(groups[begin + 1].value);
        const auto body = groups.subspan(begin + 2);
        const auto end =
            std::ranges::find_if(body, [](const auto& group) { return is(group, 0, "ENDSEC"); });
        if (end == body.end()) {
            break;
        }
        const auto size = static_cast<std::size_t>(end - body.begin());
        result.emplace(name, body.first(size));
        begin += size + 2;
    }
    return result;
}

Groups body(const Sections& drawing, std::string_view name) {
    const auto found = drawing.find(name);
    return found == drawing.end() ? Groups{} : found->second;
}

// The same splitter serves section records and header variables.
std::vector<Groups> records(Groups groups, int marker = 0) {
    std::vector<Groups> result;
    auto start = groups.begin();
    while (start != groups.end()) {
        start = std::ranges::find(start, groups.end(), marker, &core::RawGroup::code);
        if (start != groups.end()) {
            const auto next =
                std::ranges::find(start + 1, groups.end(), marker, &core::RawGroup::code);
            result.emplace_back(start, next);
            start = next;
        }
    }
    return result;
}

const core::RawGroup* ownerField(Groups record) {
    // Reactor handles are 330 too. The owner is outside the 102 braces,
    // before the subclasses (which can also contain references of their own).
    int depth = 0;
    for (const auto& group : record) {
        if (group.code == 100) {
            break;
        }
        if (group.code == 102) {
            const auto value = trimDxf(group.value);
            if (value.starts_with("{")) {
                ++depth;
            } else if (value.ends_with("}")) {
                --depth;
            }
        }
        if (group.code == 330 && depth == 0) {
            return &group;
        }
    }
    return nullptr;
}

Id owner(Groups record) {
    const auto* group = ownerField(record);
    return group == nullptr ? 0 : parseHandle(group->value).value_or(0);
}

Id extensionDictionary(Groups record) {
    const auto found = std::ranges::find_if(
        record, [](const auto& group) { return is(group, 102, "{ACAD_XDICTIONARY"); });
    if (found == record.end() || found + 1 == record.end() || (found + 1)->code != 360) {
        return 0;
    }
    return parseHandle((found + 1)->value).value_or(0);
}

bool isDictionary(Groups object) {
    return type(object) == "DICTIONARY" || type(object) == "ACDBDICTIONARYWDFLT";
}

struct Entry {
    std::string_view name;
    Id target{0};
    std::int16_t code{350};
};

bool isEntry(Groups groups, std::size_t at) {
    return groups[at].code == 3 && at + 1 < groups.size() &&
           (groups[at + 1].code == 350 || groups[at + 1].code == 360);
}

std::vector<Entry> entries(Groups dictionary) {
    std::vector<Entry> result;
    for (std::size_t i = 0; i < dictionary.size(); ++i) {
        if (isEntry(dictionary, i)) {
            const auto& link = dictionary[i + 1];
            result.push_back(
                {trimDxf(dictionary[i].value), parseHandle(link.value).value_or(0), link.code});
        }
    }
    return result;
}

const core::RawGroup* endOfSubclass(Groups record, std::string_view name) {
    const auto subclass =
        std::ranges::find_if(record, [name](const auto& group) { return is(group, 100, name); });
    const auto start = subclass == record.end() ? record.begin() : subclass + 1;
    const auto end = std::ranges::find_if(start, record.end(), [](const auto& group) {
        return group.code == 100 || group.code >= 1000;
    });
    return record.data() + (end - record.begin());
}

struct Objects {
    std::vector<Groups> ordered;
    std::map<Id, Groups> byHandle;
    Groups root;

    explicit Objects(Groups groups) : ordered{records(groups)} {
        for (const auto record : ordered) {
            const auto handle = recordId(record);
            if (handle != 0) {
                byHandle.emplace(handle, record);
            }
            if (root.empty() && type(record) == "DICTIONARY" && owner(record) == 0 && handle != 0) {
                root = record;
            }
        }
    }

    [[nodiscard]] Groups find(Id handle) const {
        const auto found = byHandle.find(handle);
        return found == byHandle.end() ? Groups{} : found->second;
    }
};

const GroupFile& referenceDrawing() {
    static const GroupFile kReference = [] {
        std::string dxf;
        for (const auto chunk : newDrawingDefaults()) {
            dxf += chunk;
        }
        return std::move(readGroups(dxf)).value();
    }();
    return kReference;
}

// Queue insertions while examining the original groups. Applying them in one
// pass keeps group spans stable and preserves the source line of each old group.
class Edits {
public:
    explicit Edits(GroupFile& file) : m_file{file} {}

    void insert(const core::RawGroup* before, core::RawGroups groups) {
        if (!groups.empty()) {
            auto& at = m_insertions[index(before)];
            at.insert(at.end(), std::make_move_iterator(groups.begin()),
                      std::make_move_iterator(groups.end()));
        }
    }

    void replace(const core::RawGroup& group, std::string value) {
        m_file.groups[index(&group)].value = std::move(value);
    }

    void apply() {
        if (m_insertions.empty()) {
            return;
        }
        std::size_t total = m_file.groups.size();
        for (const auto& [at, groups] : m_insertions) {
            total += groups.size();
        }
        core::RawGroups groups;
        std::vector<std::size_t> lines;
        groups.reserve(total);
        lines.reserve(total);
        std::size_t next = 0;
        const auto keepUntil = [&](std::size_t end) {
            while (next < end) {
                groups.push_back(std::move(m_file.groups[next]));
                lines.push_back(m_file.lines[next++]);
            }
        };
        for (auto& [at, added] : m_insertions) {
            keepUntil(at);
            lines.resize(lines.size() + added.size(), 0);
            groups.insert(groups.end(), std::make_move_iterator(added.begin()),
                          std::make_move_iterator(added.end()));
        }
        keepUntil(m_file.groups.size());
        m_file.groups = std::move(groups);
        m_file.lines = std::move(lines);
    }

private:
    std::size_t index(const core::RawGroup* at) const {
        return static_cast<std::size_t>(at - m_file.groups.data());
    }

    GroupFile& m_file;
    std::map<std::size_t, core::RawGroups> m_insertions;
};

class DrawingCompletion {
public:
    DrawingCompletion(GroupFile& drawing, NewHandles& handles)
        : m_drawing{drawing},
          m_handles{handles},
          m_edits{drawing},
          m_reference{sections(referenceDrawing().groups)},
          m_sections{sections(drawing.groups)},
          m_defaults{body(m_reference, "OBJECTS")},
          m_objects{body(m_sections, "OBJECTS")},
          m_tables{records(body(m_sections, "TABLES"))} {}

    void run() {
        assert(m_drawing.groups.size() == m_drawing.lines.size());
        assert(validHandles());
        bindTableRecords();
        if (m_objects.root.empty()) {
            addTree(m_defaults.root);
        } else {
            bindExisting(m_defaults.root, m_objects.root);
            addRootEntries();
        }
        // The empty drawing and the completion probe have the layer states
        // dictionary. Fully populated drawings may leave it out (autocad-quote).
        if (!m_added.empty()) {
            addLayerTableDictionary();
        }
        if (!m_objects.root.empty()) {
            addRequiredEntries("ACAD_MATERIAL");
            addRequiredEntries("ACAD_PLOTSTYLENAME");
        }
        auto objects = newObjects();
        completeHeader();
        completeClasses(objects);
        addToSection("OBJECTS", std::move(objects), {"ACDSDATA"});
        completeLayers();
        m_edits.apply();
    }

private:
    [[nodiscard]] bool validHandles() const {
        if (m_handles.next() == 0) {
            return false;
        }
        std::set<Id> used;
        for (const std::string_view name : {"TABLES", "BLOCKS", "ENTITIES", "OBJECTS"}) {
            for (const auto record : records(body(m_sections, name))) {
                const auto handle = recordId(record);
                if (handle != 0 && (handle >= m_handles.next() || !used.insert(handle).second)) {
                    return false;
                }
            }
        }
        return true;
    }

    void bindTableRecords() {
        // TABLE records use their table name. The other records use their
        // table type and group 2 name, including the names of the spaces.
        for (const auto original : records(body(m_reference, "TABLES"))) {
            const auto name = text(original, 2);
            if (name.empty()) {
                continue;
            }
            const auto found = std::ranges::find_if(m_tables, [&](Groups record) {
                return type(record) == type(original) && core::sameTableName(text(record, 2), name);
            });
            if (found != m_tables.end()) {
                m_handlesByRole.emplace(recordId(original), recordId(*found));
            }
        }
    }

    [[nodiscard]] Id mapped(Id reference) const {
        const auto found = m_handlesByRole.find(reference);
        return found == m_handlesByRole.end() ? 0 : found->second;
    }

    void bindExisting(Groups original, Groups existing) {
        std::vector<std::pair<Groups, Groups>> pending{{original, existing}};
        for (std::size_t next = 0; next < pending.size(); ++next) {
            const auto [source, target] = pending[next];
            const bool first = m_handlesByRole.emplace(recordId(source), recordId(target)).second;
            if (!first || !isDictionary(source) || !isDictionary(target)) {
                continue;
            }
            const auto present = entries(target);
            for (const auto& entry : entries(source)) {
                const auto match = std::ranges::find_if(present, [&](const auto& candidate) {
                    return core::sameTableName(entry.name, candidate.name);
                });
                if (match != present.end()) {
                    const auto from = m_defaults.find(entry.target);
                    const auto to = m_objects.find(match->target);
                    if (!from.empty() && !to.empty()) {
                        pending.emplace_back(from, to);
                    }
                }
            }
        }
    }

    void addTree(Groups root) {
        std::vector<Groups> pending{root};
        for (std::size_t next = 0; next < pending.size(); ++next) {
            const auto object = pending[next];
            if (type(object) == "LAYOUT") {
                // The final 330 in the template layout is its BLOCK_RECORD.
                const auto block =
                    std::ranges::find_if(object.rbegin(), object.rend(),
                                         [](const auto& group) { return group.code == 330; });
                assert(block != object.rend());
                if (mapped(parseHandle(block->value).value_or(0)) == 0) {
                    continue;
                }
            }
            const auto handle = recordId(object);
            m_handlesByRole.emplace(handle, m_handles.take());
            m_added.insert(handle);
            for (const auto child : m_defaults.ordered) {
                if (owner(child) == handle) {
                    pending.push_back(child);
                }
            }
        }
    }

    void addEntry(Groups dictionary, const Entry& entry) {
        if (const auto target = mapped(entry.target); target != 0) {
            m_edits.insert(endOfSubclass(dictionary, "AcDbDictionary"),
                           {{3, std::string{entry.name}}, {entry.code, handleText(target)}});
        }
    }

    void addRootEntries() {
        const auto present = entries(m_objects.root);
        for (const auto& entry : entries(m_defaults.root)) {
            if (std::ranges::none_of(present, [&](const Entry& existing) {
                    return core::sameTableName(entry.name, existing.name);
                })) {
                addTree(m_defaults.find(entry.target));
                addEntry(m_objects.root, entry);
            }
        }
    }

    [[nodiscard]] Id defaultDictionary(std::string_view name) const {
        for (const auto& entry : entries(m_defaults.root)) {
            if (entry.name == name) {
                return entry.target;
            }
        }
        return 0;
    }

    void addRequiredEntries(std::string_view name) {
        const auto original = m_defaults.find(defaultDictionary(name));
        const auto existing = m_objects.find(mapped(recordId(original)));
        if (existing.empty() || !isDictionary(existing)) {
            return;
        }
        // The reference dictionaries for these two roles contain just the
        // protected entries. Any other entries in the drawing stay as they are.
        const auto present = entries(existing);
        for (const auto& entry : entries(original)) {
            if (std::ranges::none_of(present, [&](const Entry& candidate) {
                    return core::sameTableName(entry.name, candidate.name);
                })) {
                addTree(m_defaults.find(entry.target));
                addEntry(existing, entry);
            }
        }
    }

    void addLayerTableDictionary() {
        const auto isLayerTable = [](Groups record) {
            return type(record) == "TABLE" && text(record, 2) == "LAYER";
        };
        const auto target = std::ranges::find_if(m_tables, isLayerTable);
        if (target == m_tables.end() || extensionDictionary(*target) != 0) {
            return;
        }
        const auto source = records(body(m_reference, "TABLES"));
        const auto layerTable = std::ranges::find_if(source, isLayerTable);
        assert(layerTable != source.end());
        const auto extension = extensionDictionary(*layerTable);
        addTree(m_defaults.find(extension));
        // The layer table control owns its extension dictionary.
        const auto* at = field(*target, 5);
        assert(at != nullptr);
        m_edits.insert(
            at + 1, {{102, "{ACAD_XDICTIONARY"}, {360, handleText(mapped(extension))}, {102, "}"}});
    }

    [[nodiscard]] core::RawGroups newObjects() const {
        core::RawGroups result;
        for (const auto object : m_defaults.ordered) {
            if (!m_added.contains(recordId(object))) {
                continue;
            }
            for (std::size_t i = 0; i < object.size(); ++i) {
                const auto& group = object[i];
                if (isDictionary(object) && isEntry(object, i) &&
                    mapped(parseHandle(object[i + 1].value).value_or(0)) == 0) {
                    ++i;  // The skipped layout has no corresponding block record.
                    continue;
                }
                if (group.code == 5 || isReference(group.code)) {
                    // A missing optional table record (for instance the active
                    // viewport of a layout) is represented by a null reference.
                    result.push_back(
                        {group.code, handleText(mapped(parseHandle(group.value).value_or(0)))});
                } else {
                    result.push_back(group);
                }
            }
        }
        return result;
    }

    [[nodiscard]] Id headerReference(Id reference) const {
        if (const auto named = mapped(reference); named != 0) {
            return named;
        }
        const auto source = m_defaults.find(reference);
        if (!source.empty()) {
            const auto dictionary = m_objects.find(mapped(owner(source)));
            for (const auto& entry : entries(dictionary)) {
                if (!m_objects.find(entry.target).empty()) {
                    return entry.target;
                }
            }
        }
        return 0;
    }

    [[nodiscard]] Groups tableRecord(std::string_view table, std::string_view name,
                                     bool useFirst) const {
        Groups first;
        for (const auto record : m_tables) {
            if (type(record) != table) {
                continue;
            }
            const auto candidate = text(record, 2);
            if (candidate.empty()) {
                continue;
            }
            if (core::sameTableName(candidate, name)) {
                return record;
            }
            if (first.empty()) {
                first = record;
            }
        }
        return useFirst ? first : Groups{};
    }

    [[nodiscard]] Groups currentDimStyle(const std::vector<Groups>& header) const {
        const auto current = std::ranges::find_if(
            header, [](Groups variable) { return type(variable) == "$DIMSTYLE"; });
        if (current != header.end()) {
            const auto named = tableRecord("DIMSTYLE", text(*current, 2), false);
            if (!named.empty()) {
                return named;
            }
        }
        // A missing or unknown $DIMSTYLE means Standard to the DXF reader.
        // When adding a name, use the first record if there is no Standard.
        return tableRecord("DIMSTYLE", kStandard, current == header.end());
    }

    [[nodiscard]] std::string_view mlineStyleName(std::string_view preferred) const {
        const auto reference = defaultDictionary("ACAD_MLINESTYLE");
        const bool added = m_added.contains(reference);
        const auto& objects = added ? m_defaults : m_objects;
        const auto dictionary = objects.find(added ? reference : mapped(reference));
        std::string_view first;
        for (const auto& entry : entries(dictionary)) {
            const auto style = objects.find(entry.target);
            if (style.empty() || type(style) != "MLINESTYLE") {
                continue;
            }
            const auto name = text(style, 2);
            if (core::sameTableName(name, preferred)) {
                return name;
            }
            if (first.empty()) {
                first = name;
            }
        }
        return first;
    }

    [[nodiscard]] std::optional<std::string_view> headerRecordName(std::string_view variable,
                                                                   std::string_view preferred,
                                                                   Groups dimStyle) const {
        if (variable == "$DIMSTYLE") {
            return text(dimStyle, 2);
        }
        if (variable == "$CMLSTYLE") {
            return mlineStyleName(preferred);
        }
        for (const auto& [name, table] :
             {std::pair{"$CLAYER", "LAYER"}, {"$TEXTSTYLE", "STYLE"}, {"$CELTYPE", "LTYPE"}}) {
            if (variable == name) {
                return text(tableRecord(table, preferred, true), 2);
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] std::string_view dimTextStyleName(const core::RawGroup* inherited) const {
        if (inherited != nullptr) {
            const auto handle = parseHandle(inherited->value).value_or(0);
            const auto found = std::ranges::find_if(m_tables, [handle](Groups record) {
                return handle != 0 && type(record) == "STYLE" && recordId(record) == handle;
            });
            if (found != m_tables.end()) {
                return text(*found, 2);
            }
        }
        return text(tableRecord("STYLE", kStandard, true), 2);
    }

    void completeHeader() {
        const auto present = records(body(m_sections, "HEADER"), 9);
        const auto current = currentDimStyle(present);
        const core::RawGroups dimStyle{current.begin(), current.end()};
        const auto own = dxf_groups::ownGroups(dimStyle);
        core::RawGroups added;
        for (const auto variable : records(body(m_reference, "HEADER"), 9)) {
            const auto name = type(variable);
            const auto found = std::ranges::find_if(
                present, [name](Groups record) { return type(record) == name; });
            if (found != present.end()) {
                if (name == "$HANDSEED") {
                    if (const auto* seed = field(*found, 5); seed != nullptr) {
                        m_edits.replace(*seed, handleText(m_handles.next()));
                    } else {
                        m_edits.insert(found->data() + 1, {{5, handleText(m_handles.next())}});
                    }
                }
                continue;
            }

            core::RawGroups copy{variable.begin(), variable.end()};
            auto& value = copy.at(1);
            if (name == "$HANDSEED") {
                value.value = handleText(m_handles.next());
            } else if (name == "$INSUNITS") {
                // A DXF without insertion units is unitless.
                value.value = "0";
            } else if (name == "$ACADVER") {
                m_drawing.version = value.value;
            } else if (name == "$DWGCODEPAGE") {
                m_drawing.codePage = value.value;
            } else if (const auto recordName = headerRecordName(name, value.value, current)) {
                if (recordName->empty()) {
                    continue;
                }
                value.value = *recordName;
            } else if (const auto* info = core::findDimVariable(name.substr(1))) {
                // Omission in DXF already means inheritance from the current style.
                const auto at = dxf_groups::firstOwn(dimStyle, own, info->styleCode);
                if (info->name == "DIMTXSTY") {
                    const auto style = dimTextStyleName(at ? &dimStyle[*at] : nullptr);
                    if (style.empty()) {
                        continue;
                    }
                    value.value = style;
                } else {
                    value.value = at ? dimStyle[*at].value : defaultDimValue(*info);
                }
            } else if (isReference(value.code)) {
                const auto ref = headerReference(parseHandle(value.value).value_or(0));
                if (ref == 0) {
                    continue;
                }
                value.value = handleText(ref);
            }
            added.insert(added.end(), copy.begin(), copy.end());
        }
        addToSection("HEADER", std::move(added),
                     {"CLASSES", "TABLES", "BLOCKS", "ENTITIES", "OBJECTS", "ACDSDATA"});
    }

    void completeClasses(Groups newObjects) {
        const auto present = records(body(m_sections, "CLASSES"));
        std::map<std::string_view, std::size_t> used;
        const auto count = [&used](Groups groups) {
            for (const auto& group : groups) {
                if (group.code == 0) {
                    ++used[trimDxf(group.value)];
                }
            }
        };
        for (const std::string_view name : {"TABLES", "BLOCKS", "ENTITIES", "OBJECTS"}) {
            count(body(m_sections, name));
        }
        count(newObjects);

        core::RawGroups added;
        for (const auto candidate : records(body(m_reference, "CLASSES"))) {
            const auto name = text(candidate, 1);
            const auto instances = used.find(name);
            if (instances == used.end() ||
                std::ranges::any_of(present, [name](Groups old) { return text(old, 1) == name; })) {
                continue;
            }
            for (const auto& group : candidate) {
                if (group.code == 91) {
                    added.push_back({91, std::to_string(instances->second)});
                } else {
                    added.push_back(group);
                }
            }
        }
        addToSection("CLASSES", std::move(added),
                     {"TABLES", "BLOCKS", "ENTITIES", "OBJECTS", "ACDSDATA"});
    }

    void completeLayers() {
        const auto normal = namedDefault("ACAD_PLOTSTYLENAME", "Normal");
        const auto global = namedDefault("ACAD_MATERIAL", "Global");
        for (const auto layer : m_tables) {
            if (type(layer) != "LAYER") {
                continue;
            }
            if (const auto* plotStyle = field(layer, 390);
                normal != 0 && plotStyle != nullptr && parseHandle(plotStyle->value) == 0) {
                m_edits.replace(*plotStyle, handleText(normal));
            }
            if (global != 0 && field(layer, 347) == nullptr) {
                m_edits.insert(endOfSubclass(layer, "AcDbLayerTableRecord"),
                               {{347, handleText(global)}});
            }
        }
    }

    [[nodiscard]] Id namedDefault(std::string_view dictionary, std::string_view name) const {
        for (const auto& entry : entries(m_defaults.find(defaultDictionary(dictionary)))) {
            if (entry.name == name) {
                return mapped(entry.target);
            }
        }
        return 0;
    }

    void addToSection(std::string_view name, core::RawGroups added,
                      std::initializer_list<std::string_view> following) {
        if (added.empty()) {
            return;
        }
        if (const auto found = m_sections.find(name); found != m_sections.end()) {
            m_edits.insert(found->second.data() + found->second.size(), std::move(added));
            return;
        }
        added.insert(added.begin(), {{0, "SECTION"}, {2, std::string{name}}});
        added.push_back({0, "ENDSEC"});
        for (const auto after : following) {
            if (const auto found = m_sections.find(after); found != m_sections.end()) {
                m_edits.insert(found->second.data() - 2, std::move(added));
                return;
            }
        }
        const auto eof = std::ranges::find_if(
            m_drawing.groups, [](const auto& group) { return is(group, 0, "EOF"); });
        m_edits.insert(m_drawing.groups.data() + (eof - m_drawing.groups.begin()),
                       std::move(added));
    }

    GroupFile& m_drawing;
    NewHandles& m_handles;
    Edits m_edits;
    Sections m_reference;
    Sections m_sections;
    Objects m_defaults;
    Objects m_objects;
    std::vector<Groups> m_tables;
    std::map<Id, Id> m_handlesByRole;
    std::set<Id> m_added;
};

}  // namespace

void completeDrawing(GroupFile& drawing, NewHandles& handles) {
    DrawingCompletion{drawing, handles}.run();
}

}  // namespace tg::io::dwg
