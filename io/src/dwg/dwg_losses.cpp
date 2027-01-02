// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "../dxf_entities.hpp"
#include "../dxf_entity_common.hpp"
#include "dwg_classes.hpp"
#include "dwg_common.hpp"
#include "dwg_fixed_types.hpp"
#include "dwg_handles.hpp"
#include "dwg_write.hpp"
#include "tg/core/block_table.hpp"
#include "tg/core/document.hpp"
#include "tg/core/dwg_source.hpp"
#include "tg/core/raw_drawing.hpp"
#include "tg/core/raw_group.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

// Losses when saving across drawing formats (PT7, PT24).
namespace tg::io::dwg {
namespace {

constexpr std::uint16_t number(FixedType type) {
    return static_cast<std::uint16_t>(type);
}

/// An entity that belongs to another entity.
bool isMember(std::uint16_t type) {
    return type == number(FixedType::Attrib) || type == number(FixedType::Seqend) ||
           (type >= number(FixedType::Vertex2d) && type <= number(FixedType::VertexPfaceFace));
}

Version versionOf(std::string_view name) {
    if (name == "AC1024") {
        return Version::AC1024;
    }
    return name == "AC1027" ? Version::AC1027 : Version::AC1032;
}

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

/// Tells which entities kept only as bits the drawing no longer has. The
/// bits never change (core::DwgSource): an erased entity is missing from the
/// entities of the document, and the old content of a redefined block from
/// its definition. What the bits do not tell counts as still there, so that
/// no loss is silent.
class ErasedEntities {
public:
    ErasedEntities(const core::Document& document, const core::DwgSource& source)
        : m_document(document), m_source(source), m_version(versionOf(source.version)) {
        for (const auto& entity : document.rawEntities()) {
            m_present.insert(entity.id.value);
        }
        // readDwg() has already accepted the section.
        const auto classes = readClasses(source.classes, source.version, source.maintenanceVersion);
        if (classes.ok()) {
            for (const auto& dwgClass : classes.value()) {
                if (dwgClass.isEntity) {
                    m_entityClasses.insert(dwgClass.number);
                }
            }
        }
    }

    [[nodiscard]] bool contains(const core::DwgObject& object) const {
        if (!isEntity(object.type) || object.type == number(FixedType::Block) ||
            object.type == number(FixedType::Endblk) || m_present.contains(object.handle.value)) {
            return false;
        }
        const EntityHeader header = headerOf(object);
        if (!isMember(object.type)) {
            return erased(header);
        }
        // A member goes with the entity it belongs to.
        const auto* parent = m_source.find(core::EntityId{header.owner.value_or(0)});
        return parent != nullptr && !parent->decoded && isEntity(parent->type) &&
               !isMember(parent->type) && !m_present.contains(parent->handle.value) &&
               erased(headerOf(*parent));
    }

private:
    [[nodiscard]] bool isEntity(std::uint16_t type) const {
        return isFixedEntity(type) || m_entityClasses.contains(type);
    }

    [[nodiscard]] EntityHeader headerOf(const core::DwgObject& object) const {
        const auto streams = readObjectStreams(object.bytes, object.handle.value);
        if (!streams.ok()) {
            return {};
        }
        return readEntityHeader(m_version, object.handle.value, streams.value().data,
                                streams.value().strings, streams.value().handles);
    }

    /// For an entity that is no member and that the document does not list.
    [[nodiscard]] bool erased(const EntityHeader& header) const {
        if (!header.mode) {
            return false;
        }
        if (*header.mode != CommonEntity::kOwned) {
            return true;  // the document lists every entity of the two spaces
        }
        // A redefined block keeps its record (edit::defineBlock()).
        const auto definitions = m_document.blocks().definitions();
        const auto block = std::ranges::find(definitions, header.owner.value_or(0),
                                             &core::BlockDefinition::recordId);
        return header.owner && block != definitions.end() && block->rawDwgLayers.empty();
    }

    const core::Document& m_document;
    const core::DwgSource& m_source;
    Version m_version;
    std::unordered_set<std::uint64_t> m_present;
    std::unordered_set<std::uint16_t> m_entityClasses;
};

bool isDictionary(std::string_view type) {
    return type == "DICTIONARY" || type == "ACDBDICTIONARYWDFLT";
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

/// Takes out of `objects` the extension dictionaries of the omitted objects
/// and all that they own, and adds them to `omitted`. Only they: a named
/// dictionary that the DWG keeps as bits may own half of the drawing.
void dropExtensionDictionaries(std::vector<SectionObject>& objects, const core::DwgSource& source,
                               std::unordered_set<std::uint64_t>& omitted) {
    std::unordered_set<std::uint64_t> dropped;
    for (const SectionObject& object : objects) {
        const core::DwgObject* owner = source.find(core::EntityId{object.owner});
        if (isDictionary(object.type) && owner != nullptr && !owner->decoded &&
            !isDictionary(owner->dxfName)) {
            dropped.insert(object.handle);
        }
    }
    // An object may come before its owner.
    for (std::size_t before = 0; before != dropped.size();) {
        before = dropped.size();
        for (const SectionObject& object : objects) {
            if (dropped.contains(object.owner)) {
                dropped.insert(object.handle);
            }
        }
    }
    std::erase_if(objects, [&dropped](const SectionObject& object) {
        return dropped.contains(object.handle);
    });
    omitted.insert(dropped.begin(), dropped.end());
}

/// Takes the entries of the omitted objects out of a dictionary, and its
/// owner if it is one of them.
void cleanDictionary(SectionObject& dictionary, const std::unordered_set<std::uint64_t>& omitted) {
    core::RawGroups& groups = dictionary.groups;
    if (dictionary.ownerAt && omitted.contains(dictionary.owner)) {
        groups[*dictionary.ownerAt].value = "0";
    }
    const auto own = dxf_groups::ownGroups(groups);
    core::RawGroups kept;
    kept.reserve(groups.size());
    for (std::size_t i = 0; i < groups.size(); ++i) {
        if (own[i] && groups[i].code == 3 && i + 1 < groups.size() &&
            (groups[i + 1].code == 350 || groups[i + 1].code == 360) &&
            omitted.contains(parseHandle(groups[i + 1].value).value_or(0))) {
            ++i;
            continue;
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
    const ErasedEntities erased{document, *source};
    for (const auto& object : source->objects) {
        if (!object.decoded && !erased.contains(object)) {
            ++losses.omitted[object.dxfName];
        }
    }
    return losses;
}

core::Document withoutOmitted(const core::Document& document) {
    core::Document result = document;
    const auto& source = document.raw().dwg;
    if (!source) {
        return result;
    }
    core::RawDrawing raw = document.raw();
    std::unordered_set<std::uint64_t> omitted;
    for (const auto& object : source->objects) {
        if (!object.decoded) {
            omitted.insert(object.handle.value);
        }
    }
    for (core::RawSection& section : raw.sections) {
        if (section.name != "OBJECTS") {
            continue;
        }
        std::vector<SectionObject> objects = splitObjects(section.groups);
        dropExtensionDictionaries(objects, *source, omitted);
        section.groups.clear();
        for (SectionObject& object : objects) {
            if (isDictionary(object.type)) {
                cleanDictionary(object, omitted);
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
