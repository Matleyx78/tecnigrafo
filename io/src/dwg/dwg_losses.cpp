// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "../dxf_entities.hpp"
#include "../dxf_entity_common.hpp"
#include "dwg_order.hpp"
#include "dwg_read.hpp"
#include "dwg_write.hpp"
#include "tg/core/block_table.hpp"
#include "tg/core/document.hpp"
#include "tg/core/dwg_source.hpp"
#include "tg/core/raw_drawing.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// Losses when saving across drawing formats (PT7, PT24).
namespace tg::io::dwg {
namespace {

/// The version of a DWG format, "" for the others.
std::string_view versionName(SaveFormat format) {
    switch (format) {
        case SaveFormat::Dwg2010:
            return "AC1024";
        case SaveFormat::Dwg2013:
            return "AC1027";
        case SaveFormat::Dwg2018:
            return "AC1032";
        case SaveFormat::Cadx:
        case SaveFormat::Dxf:
            break;
    }
    return {};
}

/// The DXF version of a drawing read from a DWG, whose version is `name`.
DxfVersion dxfVersion(std::string_view name) {
    if (name == "AC1024") {
        return DxfVersion::R2010;
    }
    return name == "AC1027" ? DxfVersion::R2013 : DxfVersion::R2018;
}

/// Tells which entities kept only as bits the drawing no longer has. The
/// bits never change (core::DwgSource): an erased entity is missing from the
/// entities of the document, and the old content of a redefined block from
/// its definition. What the reader could not place counts as still there, so
/// that no loss is silent.
class ErasedEntities {
public:
    ErasedEntities(const core::Document& document, const core::DwgSource& source)
        : m_document(document), m_places(rawPlaces(source)) {
        for (const auto& entity : document.rawEntities()) {
            m_present.insert(entity.id.value);
        }
    }

    [[nodiscard]] bool contains(const core::DwgObject& object) const {
        const auto found = m_places.find(object.handle.value);
        if (found == m_places.end()) {
            return false;
        }
        const RawPlace& entity = found->second;
        if (entity.place == Place::Unknown) {
            return false;
        }
        if (entity.place != Place::Block) {
            // The document lists every entity of the two spaces.
            return !m_present.contains(entity.item);
        }
        // A redefined block keeps its record (edit::defineBlock()).
        const auto definitions = m_document.blocks().definitions();
        const auto block =
            std::ranges::find(definitions, entity.blockRecord, &core::BlockDefinition::recordId);
        return block != definitions.end() && block->rawDwgLayers.empty();
    }

private:
    const core::Document& m_document;
    std::unordered_map<std::uint64_t, RawPlace> m_places;
    std::unordered_set<std::uint64_t> m_present;
};

constexpr std::string_view kDictionaryWithDefault = "ACDBDICTIONARYWDFLT";

bool isDictionary(std::string_view type) {
    return type == "DICTIONARY" || type == kDictionaryWithDefault;
}

/// An object of the OBJECTS section.
struct SectionObject {
    std::string type;
    core::RawGroups groups;  ///< after group 0
    std::uint64_t handle{0};
    std::uint64_t owner{0};
    std::optional<std::size_t> ownerAt;  ///< where groups names the owner
};

std::vector<SectionObject> splitObjects(const core::RawGroups& section) {
    std::vector<SectionObject> objects;
    for (const core::RawGroup& group : section) {
        if (group.code == 0) {
            objects.push_back({std::string{trimDxf(group.value)}, {}, 0, 0, {}});
        } else if (!objects.empty()) {
            objects.back().groups.push_back(group);
        }
    }
    for (SectionObject& object : objects) {
        const auto own = dxf_groups::ownGroups(object.groups);
        const auto subclass =
            dxf_groups::firstOwn(object.groups, own, 100).value_or(object.groups.size());
        if (const auto at = dxf_groups::firstOwn(object.groups, own, 5); at && *at < subclass) {
            object.handle = parseHandle(object.groups[*at].value).value_or(0);
        }
        if (const auto at = dxf_groups::firstOwn(object.groups, own, 330); at && *at < subclass) {
            object.owner = parseHandle(object.groups[*at].value).value_or(0);
            object.ownerAt = at;
        }
    }
    return objects;
}

/// The handles of the objects in the DXF of the drawing. The model does not
/// tell them as well: BLOCK moves an entity into a definition with its handle.
Result<std::unordered_set<std::uint64_t>> writtenHandles(const core::Document& document) {
    const auto bytes = writeDxf(document, dxfVersion(document.raw().version));
    if (!bytes.ok()) {
        return bytes.error();
    }
    const auto file = readGroups(bytes.value());
    if (!file.ok()) {
        return file.error();
    }
    std::unordered_set<std::uint64_t> handles;
    int handleCode = 5;  // 0 once the object has its handle
    for (const core::RawGroup& group : file.value().groups) {
        if (group.code == 0) {
            handleCode = trimDxf(group.value) == "DIMSTYLE" ? 105 : 5;
        } else if (group.code == handleCode) {
            handles.insert(parseHandle(group.value).value_or(0));
            handleCode = 0;
        }
    }
    return handles;
}

/// The objects of a DWG that the file saved does not have: those kept only as
/// bits, those that the drawing has erased and those dropped with them. A
/// handle that the DWG did not have either is not one of them.
class MissingObjects {
public:
    MissingObjects(const core::DwgSource& source, std::unordered_set<std::uint64_t> written)
        : m_source(source), m_written(std::move(written)) {}

    [[nodiscard]] bool contains(std::uint64_t handle) const {
        return isDropped(handle) ||
               (m_source.find(core::EntityId{handle}) != nullptr && !m_written.contains(handle));
    }

    /// True when `group` names one of them.
    [[nodiscard]] bool contains(const core::RawGroup& group) const {
        return contains(parseHandle(group.value).value_or(0));
    }

    /// True for the owner of an extension dictionary that goes with it. Not
    /// for a dictionary: a named one that the DWG keeps as bits may own half
    /// of the drawing.
    [[nodiscard]] bool dropsItsDictionary(std::uint64_t owner) const {
        const core::DwgObject* object = m_source.find(core::EntityId{owner});
        return object != nullptr && !isDictionary(object->dxfName) && contains(owner);
    }

    void drop(std::uint64_t handle) { m_dropped.insert(handle); }

    [[nodiscard]] bool isDropped(std::uint64_t handle) const { return m_dropped.contains(handle); }

    [[nodiscard]] std::size_t droppedCount() const { return m_dropped.size(); }

private:
    const core::DwgSource& m_source;
    std::unordered_set<std::uint64_t> m_written;
    std::unordered_set<std::uint64_t> m_dropped;
};

/// Takes the missing entities out of a GROUP. True if it had no others.
bool emptyGroup(SectionObject& group, const MissingObjects& missing) {
    constexpr int kMember = 340;
    const auto own = dxf_groups::ownGroups(group.groups);
    core::RawGroups kept;
    kept.reserve(group.groups.size());
    bool removed = false;
    bool left = false;
    for (std::size_t i = 0; i < group.groups.size(); ++i) {
        const bool member = own[i] && group.groups[i].code == kMember;
        if (member && missing.contains(group.groups[i])) {
            removed = true;
            continue;
        }
        left = left || member;
        kept.push_back(std::move(group.groups[i]));
    }
    group.groups = std::move(kept);
    return removed && !left;
}

/// Takes out of `objects` what has no meaning without the missing ones: the
/// groups left empty, the extension dictionaries, and all that they own.
void dropWithMissing(std::vector<SectionObject>& objects, MissingObjects& missing) {
    for (SectionObject& object : objects) {
        if ((object.type == "GROUP" && emptyGroup(object, missing)) ||
            (isDictionary(object.type) && missing.dropsItsDictionary(object.owner))) {
            missing.drop(object.handle);
        }
    }
    // An object may come before its owner.
    for (std::size_t before = 0; before != missing.droppedCount();) {
        before = missing.droppedCount();
        for (const SectionObject& object : objects) {
            if (missing.isDropped(object.owner)) {
                missing.drop(object.handle);
            }
        }
    }
    std::erase_if(objects, [&missing](const SectionObject& object) {
        return missing.isDropped(object.handle);
    });
}

/// Takes the entries of the missing objects out of a dictionary, and its
/// owner and its default object if they are among them: the null handle "0"
/// takes their place, as for a DWG that names none.
void cleanDictionary(SectionObject& dictionary, const MissingObjects& missing) {
    core::RawGroups& groups = dictionary.groups;
    if (dictionary.ownerAt && missing.contains(dictionary.owner)) {
        groups[*dictionary.ownerAt].value = "0";
    }
    const auto own = dxf_groups::ownGroups(groups);
    core::RawGroups kept;
    kept.reserve(groups.size());
    for (std::size_t i = 0; i < groups.size(); ++i) {
        if (own[i] && groups[i].code == 3 && i + 1 < groups.size() &&
            (groups[i + 1].code == 350 || groups[i + 1].code == 360) &&
            missing.contains(groups[i + 1])) {
            ++i;
            continue;
        }
        if (own[i] && groups[i].code == 340 && dictionary.type == kDictionaryWithDefault &&
            missing.contains(groups[i])) {
            groups[i].value = "0";
        }
        kept.push_back(std::move(groups[i]));
    }
    groups = std::move(kept);
}

}  // namespace

SaveLosses saveLosses(const core::Document& document, SaveFormat format) {
    SaveLosses losses;
    const auto& source = document.raw().dwg;
    if (!source || versionName(format) == source->version) {
        return losses;
    }
    if (std::ranges::all_of(source->objects, &core::DwgObject::decoded)) {
        return losses;
    }
    const ErasedEntities erased{document, *source};
    for (const auto& object : source->objects) {
        if (!object.decoded && !erased.contains(object)) {
            ++losses.omitted[object.dxfName];
        }
    }
    return losses;
}

Result<core::Document> withoutOmitted(const core::Document& document) {
    core::Document result = document;
    const auto& source = document.raw().dwg;
    if (!source) {
        return result;
    }
    auto written = writtenHandles(document);
    if (!written.ok()) {
        return written.error();
    }
    MissingObjects missing{*source, std::move(written).value()};
    core::RawDrawing raw = document.raw();
    for (core::RawSection& section : raw.sections) {
        if (section.name != "OBJECTS") {
            continue;
        }
        std::vector<SectionObject> objects = splitObjects(section.groups);
        dropWithMissing(objects, missing);
        section.groups.clear();
        for (SectionObject& object : objects) {
            if (isDictionary(object.type)) {
                cleanDictionary(object, missing);
            }
            section.groups.push_back({0, std::move(object.type)});
            section.groups.insert(section.groups.end(),
                                  std::make_move_iterator(object.groups.begin()),
                                  std::make_move_iterator(object.groups.end()));
        }
    }
    result.setRaw(std::move(raw));
    return result;
}

}  // namespace tg::io::dwg
