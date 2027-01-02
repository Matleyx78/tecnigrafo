// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The fields of the control object of the blocks follow LibreDWG 0.15
// (a8f182c): src/dwg.spec (BLOCK_CONTROL).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_read.hpp"

#include "../dxf_entities.hpp"
#include "../dxf_read.hpp"
#include "dwg_annotations.hpp"
#include "dwg_blocks.hpp"
#include "dwg_classes.hpp"
#include "dwg_common.hpp"
#include "dwg_container.hpp"
#include "dwg_describe.hpp"
#include "dwg_fixed_types.hpp"
#include "dwg_handles.hpp"
#include "dwg_header.hpp"
#include "dwg_io.hpp"
#include "dwg_objects.hpp"
#include "dwg_order.hpp"
#include "tg/core/dwg_source.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>

namespace tg::io::dwg {
namespace {

constexpr std::string_view kDamagedPrefix = "damaged DWG file: ";

constexpr std::string_view kHeaderSection = "AcDb:Header";
constexpr std::string_view kClassesSection = "AcDb:Classes";
constexpr std::string_view kHandlesSection = "AcDb:Handles";
constexpr std::string_view kObjectsSection = "AcDb:AcDbObjects";

Error damaged(std::string_view what) {
    return {Error::Kind::Malformed, 0, std::string{kDamagedPrefix}.append(what)};
}

constexpr std::uint16_t number(FixedType type) {
    return static_cast<std::uint16_t>(type);
}

// ---------------------------------------------------------------------------
// The file, before any object is decoded (PT7, PT8)
// ---------------------------------------------------------------------------

struct StoredFile {
    Version version{Version::AC1032};
    Container container;  ///< without the sections of the handles and of the objects
    std::vector<DwgClass> classes;
    StoredObjects stored;

    [[nodiscard]] std::uint64_t highestHandle() const {
        return stored.objects.empty() ? 0 : stored.objects.back().handle;
    }
};

/// Precondition: `name` is one of the versions that readContainer() accepts.
Version versionOf(std::string_view name) {
    if (name == "AC1024") {
        return Version::AC1024;
    }
    return name == "AC1027" ? Version::AC1027 : Version::AC1032;
}

Result<StoredFile> readStored(std::string_view bytes) {
    const std::vector<std::uint8_t> file(bytes.begin(), bytes.end());
    auto container = readContainer(file);
    if (!container.ok()) {
        return container.error();
    }
    StoredFile result;
    result.container = std::move(container).value();
    result.version = versionOf(result.container.version);
    for (const auto name : {kHeaderSection, kClassesSection, kHandlesSection, kObjectsSection}) {
        if (result.container.section(name) == nullptr) {
            return damaged("section " + std::string{name} + " is missing");
        }
    }
    auto classes = readClasses(result.container.section(kClassesSection)->bytes,
                               result.container.version, result.container.maintenanceVersion);
    if (!classes.ok()) {
        return classes.error();
    }
    result.classes = std::move(classes).value();
    const auto& objects = result.container.section(kObjectsSection)->bytes;
    const auto map =
        readHandleMap(result.container.section(kHandlesSection)->bytes, objects.size());
    if (!map.ok()) {
        return map.error();
    }
    // The new objects take the handles after the last one: a map that comes
    // near the end of them is not of a real drawing.
    constexpr auto kHighestHandle =
        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    if (!map.value().empty() && map.value().back().handle > kHighestHandle) {
        return damaged("the handle map is damaged");
    }
    auto stored = readObjects(objects, map.value(), result.classes);
    if (!stored.ok()) {
        return stored.error();
    }
    result.stored = std::move(stored).value();
    std::erase_if(result.container.sections, [](const Section& section) {
        return section.name == kHandlesSection || section.name == kObjectsSection;
    });
    return result;
}

// ---------------------------------------------------------------------------
// What the type number says
// ---------------------------------------------------------------------------

bool isVertex(std::uint16_t type) {
    return type >= number(FixedType::Vertex2d) && type <= number(FixedType::VertexPfaceFace);
}

bool isPolyline(std::uint16_t type) {
    return type == number(FixedType::Polyline2d) || type == number(FixedType::Polyline3d) ||
           type == number(FixedType::PolylinePface) || type == number(FixedType::PolylineMesh);
}

/// An entity that belongs to another entity.
bool isMember(std::uint16_t type) {
    return type == number(FixedType::Attrib) || type == number(FixedType::Seqend) || isVertex(type);
}

/// True when a member of type `member` can belong to an entity of type
/// `parent`.
bool canOwn(std::uint16_t parent, std::uint16_t member) {
    if (member == number(FixedType::Attrib)) {
        return isInsert(parent);
    }
    return isPolyline(parent) || (member == number(FixedType::Seqend) && isInsert(parent));
}

// ---------------------------------------------------------------------------
// The spaces of the drawing
// ---------------------------------------------------------------------------

/// The control object of the blocks, which names the two spaces. It is read
/// here, whether its type is in the registry or not: every entity needs them.
struct SpacesObject {
    CommonObject common;
    std::int32_t blockCount{0};
    std::vector<Handle> blocks;
    Handle modelSpace;
    Handle paperSpace;
};

template <class Io>
void describe(Io& io, SpacesObject& object) {
    describe(io, object.common);
    io.bl(object.blockCount, kNoDxf);
    io.resize(object.blocks, object.blockCount, Stream::Handles, kMinHandleBits);
    for (auto& block : object.blocks) {
        io.handle(block, kNoDxf);
    }
    io.handle(object.modelSpace, kNoDxf);
    io.handle(object.paperSpace, kNoDxf);
}

/// What every block record begins with.
struct NamedRecord {
    CommonTableRecord common;
};

template <class Io>
void describe(Io& io, NamedRecord& record) {
    describe(io, record.common, std::string_view{});
}

/// What a MATERIAL begins with; the object stays raw until PT21.
struct NamedMaterial {
    CommonObject common;
    std::string name;
};

template <class Io>
void describe(Io& io, NamedMaterial& material) {
    describe(io, material.common);
    io.text(material.name, kNoDxf);
}

char lowerCase(char character) {
    return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a')
                                                : character;
}

/// True if `name` begins with `prefix`, given in lower case, whatever the
/// case of its ASCII letters.
bool startsWithNoCase(std::string_view name, std::string_view prefix) {
    return std::ranges::equal(name.substr(0, prefix.size()), prefix, {}, lowerCase);
}

template <class T>
std::optional<T> readAs(Version version, const StoredObject& object) {
    auto streams = readObjectStreams(object.bytes, object.handle);
    if (!streams.ok()) {
        return std::nullopt;
    }
    ObjectStreams frame = std::move(streams).value();
    auto read = decodeObject<T>(version, object.handle, frame.data, frame.strings, frame.handles);
    if (!read.ok()) {
        return std::nullopt;
    }
    return std::move(read).value();
}

// ---------------------------------------------------------------------------
// The objects, from the bits to the groups
// ---------------------------------------------------------------------------

/// Decides which objects give DXF groups and which stay raw, whatever the
/// order of the file (PT10, points 1.2 to 1.5), and gives the groups.
class DrawingReader {
public:
    DrawingReader(const StoredFile& file, std::span<const ObjectType> types)
        : m_file(file), m_types(types) {}

    /// Reads the bits of the objects (point 1.2) and finds where each entity
    /// belongs (point 1.5).
    void decode();

    /// The groups of the drawing (point 1.3); once, after decode().
    [[nodiscard]] GroupFile groups();

    // After groups():

    [[nodiscard]] const Drawing& drawing() const { return m_drawing; }

    /// What the groups of an object need from the others. It borrows the
    /// reader.
    [[nodiscard]] GroupsContext context() const;

    /// What readDrawing() needs beside the groups; without the bits, which
    /// are in the file (moveSource()).
    [[nodiscard]] DwgAssembly assembly() const;
    /// Gives `read` its rawByOwner, rawInModelSpace and rawUnplaced.
    void listRaw(DwgRead& read) const;

    /// rawPlaces() of `source`, whose objects are those of the file; after
    /// decode().
    [[nodiscard]] std::unordered_map<std::uint64_t, RawPlace> places(
        const core::DwgSource& source) const;

private:
    void decodeObject(const StoredObject& stored, DrawingObject& object);
    void readLists();
    void findSpaces();
    void findByLayerMaterials();
    void findViewportNumbers();
    void numberViewports(const LayoutObject& layout);
    void numberFirstViewport(std::uint64_t blockRecord);
    [[nodiscard]] std::uint64_t activeLayout() const;
    [[nodiscard]] std::uint64_t listOwner(std::uint64_t handle) const;
    [[nodiscard]] bool isBlockRecord(std::uint64_t handle) const;
    [[nodiscard]] std::uint64_t recordOf(const DrawingObject& entity) const;
    [[nodiscard]] std::size_t parentOf(const DrawingObject& member) const;
    void place(DrawingObject& entity) const;
    void placeEntities();
    void placeMembers();
    void keepUnplaced();
    [[nodiscard]] const std::string* nameInBlock(std::uint64_t record) const;
    void keepUnnamedBlocks();

    [[nodiscard]] std::optional<std::string> nameOf(std::uint64_t handle) const;
    [[nodiscard]] bool inPaperSpace(std::uint64_t owner) const;
    [[nodiscard]] std::optional<BlockData> dataOfBlock(std::uint64_t record) const;
    void describeObjects();
    void keepWithoutNames(std::vector<std::size_t> failed,
                          std::vector<std::pair<std::uint64_t, std::size_t>> asked);
    [[nodiscard]] std::string missingName(std::uint64_t handle) const;
    [[nodiscard]] std::string missingRecord(const UnreadableVariable& variable) const;
    void keepUnordered();
    void describeLeaders();
    [[nodiscard]] std::string missingFrame(const DrawingObject& entity) const;
    void keepSequences();
    void finishVertexWidths();
    [[nodiscard]] std::vector<std::string> warnings() const;
    [[nodiscard]] std::unordered_set<const DrawingObject*> insertedMembers() const;

    /// Leaves the object raw; `reason` is for its warning, "" for none. The
    /// first reason stays.
    void keepRaw(std::size_t index, const std::string& reason) {
        m_drawing.objects[index].raw = true;
        if (!reason.empty()) {
            m_reasons.try_emplace(index, reason);
        }
    }

    [[nodiscard]] std::size_t indexOf(const DrawingObject& object) const {
        return static_cast<std::size_t>(&object - m_drawing.objects.data());
    }

    void addObject(core::RawGroups& groups, const DrawingObject& object);
    [[nodiscard]] core::RawGroups tablesSection();
    [[nodiscard]] core::RawGroups blocksSection();
    [[nodiscard]] core::RawGroups entitiesSection();
    [[nodiscard]] core::RawGroups objectsSection(NewHandles& handles);

    const StoredFile& m_file;
    std::span<const ObjectType> m_types;
    Drawing m_drawing;
    std::map<std::size_t, std::string> m_reasons;                   ///< why an object stays raw
    std::unordered_map<std::uint64_t, std::uint64_t> m_listOwners;  ///< from the lists read
    std::set<std::uint64_t> m_paperLayouts;  ///< the block records of the layouts
    std::set<std::uint64_t> m_byLayerMaterials;
    std::unordered_map<std::uint64_t, ViewportNumbers> m_viewportNumbers;
    std::span<const Handle> m_linetypeIndices;
    std::vector<DescribedGroups> m_described;  ///< of m_drawing.objects
};

void DrawingReader::decode() {
    struct TypeData {
        const ObjectType* row{nullptr};
        bool entity{false};
    };

    std::map<std::uint16_t, TypeData> types;
    for (const auto& [type, name] : m_file.stored.dxfNames) {
        types[type] = {findObjectType(m_types, type, name), isFixedEntity(type)};
    }
    for (const auto& dwgClass : m_file.classes) {
        const auto found = types.find(dwgClass.number);
        if (found != types.end() && !fixedTypeName(dwgClass.number)) {
            found->second.entity = dwgClass.isEntity;
        }
    }
    m_drawing.objects.reserve(m_file.stored.objects.size());
    for (const auto& stored : m_file.stored.objects) {
        const TypeData& type = types.at(stored.type);
        DrawingObject object;
        object.handle = stored.handle;
        object.type = stored.type;
        object.dxfName = m_file.stored.dxfNames.at(stored.type);
        object.row = type.row;
        object.entity = type.entity;
        decodeObject(stored, object);
        m_drawing.objects.push_back(std::move(object));
    }
    readLists();
    findSpaces();
    findByLayerMaterials();
    placeEntities();
    findViewportNumbers();
}

/// Reads the bits of the next object of m_drawing.
void DrawingReader::decodeObject(const StoredObject& stored, DrawingObject& object) {
    const std::size_t index = m_drawing.objects.size();
    const auto streams = readObjectStreams(stored.bytes, stored.handle);
    if (!streams.ok()) {
        return;  // never: readObjects() refuses the file for this
    }
    if (object.row != nullptr) {
        auto decoded = object.row->decode(m_file.version, stored.handle, streams.value());
        if (!decoded.ok()) {
            std::string_view reason = decoded.error().message;
            if (reason.starts_with(kDamagedPrefix)) {
                reason.remove_prefix(kDamagedPrefix.size());
            }
            m_reasons.emplace(index, reason);
        } else if (decoded.value()->common().handle.value != stored.handle) {
            m_reasons.emplace(index, "its data have the handle " +
                                         handleText(decoded.value()->common().handle.value));
        } else {
            object.decoded = std::move(decoded).value();
            object.raw = false;
        }
    }
    if (!object.entity) {
        return;
    }
    if (const CommonEntity* entity = object.decoded ? object.decoded->entity() : nullptr) {
        object.header.mode = entity->mode;
        if (entity->mode == CommonEntity::kOwned) {
            object.header.owner = entity->object.owner.value;
        }
        object.header.layer = entity->layer.value;
    } else {
        object.header = readEntityHeader(m_file.version, stored.handle, streams.value().data,
                                         streams.value().strings, streams.value().handles);
    }
}

bool DrawingReader::isBlockRecord(std::uint64_t handle) const {
    const std::size_t index = m_drawing.find(handle);
    return index < m_drawing.objects.size() &&
           m_drawing.objects[index].type == number(FixedType::BlockHeader);
}

void DrawingReader::findSpaces() {
    std::uint64_t namedModel = 0;
    for (const auto& stored : m_file.stored.objects) {
        if (stored.type == number(FixedType::BlockControl)) {
            const auto control = readAs<SpacesObject>(m_file.version, stored);
            if (control && m_drawing.modelSpace == 0 && isBlockRecord(control->modelSpace.value)) {
                m_drawing.modelSpace = control->modelSpace.value;
            }
            if (control && m_drawing.paperSpace == 0 && isBlockRecord(control->paperSpace.value)) {
                m_drawing.paperSpace = control->paperSpace.value;
            }
        } else if (stored.type == number(FixedType::BlockHeader)) {
            const auto record = readAs<NamedRecord>(m_file.version, stored);
            if (record && startsWithNoCase(record->common.name, "*paper_space")) {
                m_paperLayouts.insert(stored.handle);
            } else if (record && startsWithNoCase(record->common.name, "*model_space")) {
                namedModel = namedModel == 0 ? stored.handle : namedModel;
            }
        }
    }
    m_drawing.modelSpace = m_drawing.modelSpace == 0 ? namedModel : m_drawing.modelSpace;
    m_drawing.paperSpace = m_drawing.paperSpace == 0 ? activeLayout() : m_drawing.paperSpace;
    if (m_drawing.paperSpace != 0) {
        m_paperLayouts.insert(m_drawing.paperSpace);
    }
}

/// Finds the materials that an entity of the DXF does not write (PT14, point
/// 5): their name tells them, not their handle.
void DrawingReader::findByLayerMaterials() {
    constexpr std::string_view kByLayerName = "bylayer";
    for (const auto& stored : m_file.stored.objects) {
        if (m_file.stored.dxfNames.at(stored.type) != "MATERIAL") {
            continue;
        }
        const auto material = readAs<NamedMaterial>(m_file.version, stored);
        if (material && material->name.size() == kByLayerName.size() &&
            startsWithNoCase(material->name, kByLayerName)) {
            m_byLayerMaterials.insert(stored.handle);
        }
    }
}

void DrawingReader::findViewportNumbers() {
    for (const auto& stored : m_file.stored.objects) {
        if (stored.type != number(FixedType::Layout)) {
            continue;
        }
        const auto layout = readAs<LayoutObject>(m_file.version, stored);
        if (!layout || !m_paperLayouts.contains(layout->blockRecord.value)) {
            continue;
        }
        if (layout->viewports.empty()) {
            numberFirstViewport(layout->blockRecord.value);
        } else {
            numberViewports(*layout);
        }
    }
}

void DrawingReader::numberViewports(const LayoutObject& layout) {
    int id = 0;
    int stack = 0;
    for (const auto& handle : layout.viewports) {
        ++id;
        const std::size_t index = m_drawing.find(handle.value);
        if (index == m_drawing.objects.size()) {
            continue;
        }
        const auto& object = m_drawing.objects[index];
        if (object.type != number(FixedType::Viewport) ||
            object.blockRecord != layout.blockRecord.value ||
            m_viewportNumbers.contains(handle.value)) {
            continue;
        }
        const auto viewport = readAs<ViewportEntity>(m_file.version, m_file.stored.objects[index]);
        if (viewport) {
            m_viewportNumbers.emplace(handle.value,
                                      ViewportNumbers{viewport->isOn() ? ++stack : 0, id});
        }
    }
}

void DrawingReader::numberFirstViewport(std::uint64_t blockRecord) {
    const std::size_t record = m_drawing.find(blockRecord);
    if (record == m_drawing.objects.size() || !m_drawing.objects[record].decoded) {
        return;
    }
    for (const auto handle : m_drawing.objects[record].decoded->owned()) {
        const std::size_t index = m_drawing.find(handle);
        if (index < m_drawing.objects.size() &&
            m_drawing.objects[index].type == number(FixedType::Viewport) &&
            m_drawing.objects[index].blockRecord == blockRecord) {
            m_viewportNumbers.emplace(handle, ViewportNumbers{0, 1});
            break;
        }
    }
}

/// The active layout when no control object tells it. The DWG gives every
/// layout the same name, but only the entities of the active one have the
/// mode of the paper space. A layout that the data of an entity name as its
/// owner is never the active one. Of the others it is the one whose list
/// names an entity of the paper space, or else the first one that no list
/// gives an owned entity; 0 if there is none.
std::uint64_t DrawingReader::activeLayout() const {
    std::vector<const DrawingObject*> entities;  // a member is where its parent is
    std::set<std::uint64_t> layouts = m_paperLayouts;
    for (const auto& object : m_drawing.objects) {
        if (!object.header.mode || isMember(object.type)) {
            continue;
        }
        entities.push_back(&object);
        if (*object.header.mode == CommonEntity::kOwned) {
            layouts.erase(object.header.owner.value_or(0));
        }
    }
    std::set<std::uint64_t> withoutOwned = layouts;
    for (const DrawingObject* entity : entities) {
        if (entity->header.mode == CommonEntity::kPaperSpace) {
            const std::uint64_t layout = listOwner(entity->handle);
            if (layouts.contains(layout)) {
                return layout;
            }
        } else if (entity->header.mode == CommonEntity::kOwned) {
            withoutOwned.erase(recordOf(*entity));
        }
    }
    return withoutOwned.empty() ? 0 : *withoutOwned.begin();
}

void DrawingReader::readLists() {
    for (const auto& object : m_drawing.objects) {
        if (object.decoded) {
            if (object.type == number(FixedType::LtypeControl) && m_linetypeIndices.empty()) {
                m_linetypeIndices = object.decoded->linetypeIndices();
            }
            for (const std::uint64_t handle : object.decoded->owned()) {
                m_listOwners.try_emplace(handle, object.handle);
            }
        }
    }
}

/// The object whose list names the entity, or 0.
std::uint64_t DrawingReader::listOwner(std::uint64_t handle) const {
    const auto found = m_listOwners.find(handle);
    return found == m_listOwners.end() ? 0 : found->second;
}

/// The block record that owns an entity without the mode of a space, or 0: the
/// one its data name and, only if they name none, the one whose list names it.
std::uint64_t DrawingReader::recordOf(const DrawingObject& entity) const {
    for (const std::uint64_t record : {entity.header.owner.value_or(0), listOwner(entity.handle)}) {
        if (isBlockRecord(record)) {
            return record;
        }
    }
    return 0;
}

/// The position of the entity a member belongs to, or the number of the
/// objects when nothing tells it.
std::size_t DrawingReader::parentOf(const DrawingObject& member) const {
    for (const std::uint64_t owner : {member.header.owner.value_or(0), listOwner(member.handle)}) {
        const std::size_t parent = m_drawing.find(owner);
        if (parent < m_drawing.objects.size() &&
            canOwn(m_drawing.objects[parent].type, member.type)) {
            return parent;
        }
    }
    return m_drawing.objects.size();
}

/// Gives its place to an entity that is not a member.
void DrawingReader::place(DrawingObject& entity) const {
    if (entity.header.mode && *entity.header.mode != CommonEntity::kOwned) {
        const bool paper = *entity.header.mode == CommonEntity::kPaperSpace;
        entity.place = paper ? Place::PaperSpace : Place::ModelSpace;
        entity.blockRecord = paper ? m_drawing.paperSpace : m_drawing.modelSpace;
        return;
    }
    const std::uint64_t record = recordOf(entity);
    if (record == 0) {
        return;
    }
    entity.blockRecord = record;
    if (record == m_drawing.modelSpace) {
        entity.place = Place::ModelSpace;
    } else {
        entity.place = record == m_drawing.paperSpace ? Place::PaperSpace : Place::Block;
    }
}

void DrawingReader::placeEntities() {
    for (std::size_t index = 0; index < m_drawing.objects.size(); ++index) {
        DrawingObject& entity = m_drawing.objects[index];
        if (!entity.entity) {
            continue;
        }
        if (isMember(entity.type)) {
            const std::size_t parent = parentOf(entity);
            if (parent < m_drawing.objects.size()) {
                m_drawing.members[parent].push_back(index);
            } else {
                m_drawing.unknownEntities.push_back(index);
            }
            continue;
        }
        place(entity);
        if (entity.type == number(FixedType::Block) || entity.type == number(FixedType::Endblk)) {
            if (entity.place != Place::Unknown) {
                BlockFrame& frame = m_drawing.frames[entity.blockRecord];
                auto& side = entity.type == number(FixedType::Block) ? frame.begin : frame.end;
                side = side == nullptr ? &entity : side;
            }
            continue;
        }
        switch (entity.place) {
            case Place::ModelSpace:
                m_drawing.modelEntities.push_back(index);
                break;
            case Place::PaperSpace:
                m_drawing.paperEntities.push_back(index);
                break;
            case Place::Block:
                m_drawing.blockEntities[entity.blockRecord].push_back(index);
                break;
            case Place::Unknown:
                m_drawing.unknownEntities.push_back(index);
                break;
        }
    }
    placeMembers();
}

/// A member is where the entity it belongs to is.
void DrawingReader::placeMembers() {
    auto& objects = m_drawing.objects;
    for (auto& [parent, members] : m_drawing.members) {
        if (objects[parent].decoded) {
            const auto listed = objects[parent].decoded->owned();
            std::unordered_map<std::uint64_t, std::size_t> position;
            position.reserve(listed.size());
            for (std::size_t i = 0; i < listed.size(); ++i) {
                position.try_emplace(listed[i], i);
            }
            std::ranges::stable_sort(members, {}, [&](std::size_t member) {
                const auto found = position.find(objects[member].handle);
                return found == position.end() ? listed.size() : found->second;
            });
        }
        std::ranges::stable_partition(members, [&objects](std::size_t member) {
            return objects[member].type != number(FixedType::Seqend);
        });
        for (const std::size_t member : members) {
            objects[member].place = objects[parent].place;
            objects[member].blockRecord = objects[parent].blockRecord;
        }
    }
}

/// An entity that nothing tells where it belongs stays raw, with its
/// members.
void DrawingReader::keepUnplaced() {
    for (const std::size_t index : m_drawing.unknownEntities) {
        keepRaw(index, "its owner cannot be read");
        if (const auto found = m_drawing.members.find(index); found != m_drawing.members.end()) {
            for (const std::size_t member : found->second) {
                keepRaw(member, {});
            }
        }
    }
}

/// The whole name of a block record, which is in its BLOCK, or nullptr if the
/// BLOCK does not tell it.
const std::string* DrawingReader::nameInBlock(std::uint64_t record) const {
    const auto frame = m_drawing.frames.find(record);
    if (frame == m_drawing.frames.end() || frame->second.begin == nullptr ||
        !frame->second.begin->decoded) {
        return nullptr;
    }
    const std::string* name = frame->second.begin->decoded->recordName();
    return name == nullptr || name->empty() ? nullptr : name;
}

/// True for the name that the DWG gives to the record of an anonymous block
/// or of a layout: "*D" for every "*D1", "*D2"...
bool lacksItsNumber(std::string_view name) {
    return name.starts_with('*') && (name.back() < '0' || name.back() > '9');
}

/// A block record without its whole name stays raw: two of them would have
/// the same name in the DXF. The model space and the active layout have no
/// number.
void DrawingReader::keepUnnamedBlocks() {
    for (std::size_t index = 0; index < m_drawing.objects.size(); ++index) {
        const DrawingObject& object = m_drawing.objects[index];
        if (object.raw || object.type != number(FixedType::BlockHeader)) {
            continue;
        }
        const bool space =
            object.handle == m_drawing.modelSpace || object.handle == m_drawing.paperSpace;
        const std::string name = nameOf(object.handle).value_or("");
        if (!name.empty() && (space || !lacksItsNumber(name))) {
            continue;
        }
        const auto frame = m_drawing.frames.find(object.handle);
        std::string reason = "its block has no BLOCK";
        if (frame != m_drawing.frames.end() && frame->second.begin != nullptr) {
            const DrawingObject& begin = *frame->second.begin;
            reason = begin.decoded ? "BLOCK " + handleText(begin.handle) + " has no whole name"
                                   : missingName(begin.handle);
        }
        keepRaw(index, reason);
    }
}

std::optional<std::string> DrawingReader::nameOf(std::uint64_t handle) const {
    const std::size_t index = m_drawing.find(handle);
    if (index == m_drawing.objects.size() || m_drawing.objects[index].raw) {
        return std::nullopt;
    }
    // The whole name of a block, "*D1", is in its BLOCK: the record has "*D".
    const std::string* whole = nameInBlock(handle);
    const std::string* name =
        whole == nullptr ? m_drawing.objects[index].decoded->recordName() : whole;
    return name == nullptr ? std::nullopt : std::optional{*name};
}

bool DrawingReader::inPaperSpace(std::uint64_t owner) const {
    const std::size_t index = m_drawing.find(owner);
    if (index == m_drawing.objects.size()) {
        return false;
    }
    const DrawingObject& object = m_drawing.objects[index];
    return m_paperLayouts.contains(object.entity ? object.blockRecord : owner);
}

/// What a BLOCK takes from its record, or std::nullopt if it cannot be read.
std::optional<BlockData> DrawingReader::dataOfBlock(std::uint64_t record) const {
    if (!isBlockRecord(record)) {
        return std::nullopt;
    }
    // The stored objects have the same positions as those of the drawing.
    const auto block =
        readAs<BlockRecord>(m_file.version, m_file.stored.objects[m_drawing.find(record)]);
    return block ? std::optional{blockData(*block)} : std::nullopt;
}

GroupsContext DrawingReader::context() const {
    GroupsContext context;
    context.nameOf = [this](std::uint64_t handle) {
        return nameOf(handle);
    };
    context.modelSpace = m_drawing.modelSpace;
    context.paperSpace = m_drawing.paperSpace;
    context.inPaperSpace = [this](std::uint64_t owner) {
        return inPaperSpace(owner);
    };
    context.isByLayerMaterial = [this](std::uint64_t material) {
        return m_byLayerMaterials.contains(material);
    };
    context.blockData = [this](std::uint64_t record) {
        return dataOfBlock(record);
    };
    context.viewportNumbers = [this](std::uint64_t handle) {
        const auto found = m_viewportNumbers.find(handle);
        return found == m_viewportNumbers.end() ? ViewportNumbers{} : found->second;
    };
    context.linetypeIndices = m_linetypeIndices;
    context.polylineWidths = [this](std::uint64_t handle) -> std::optional<PolylineWidths> {
        const auto index = m_drawing.find(handle);
        if (index >= m_drawing.objects.size() || m_drawing.objects[index].raw) {
            return std::nullopt;
        }
        return m_drawing.objects[index].decoded->defaultPolylineWidths();
    };
    context.mtextExtents = [this](std::uint64_t handle) -> std::optional<MTextExtents> {
        const auto index = m_drawing.find(handle);
        if (index >= m_drawing.objects.size() || m_drawing.objects[index].raw) {
            return std::nullopt;
        }
        return m_drawing.objects[index].decoded->annotationExtents();
    };
    return context;
}

/// Gives the groups of every object that is not raw, and leaves raw those
/// that ask the name of a raw record.
void DrawingReader::describeObjects() {
    const auto& objects = m_drawing.objects;
    std::vector<std::pair<std::uint64_t, std::size_t>> asked;  // the record, and who asks it
    std::vector<std::size_t> failed;
    std::size_t index = 0;
    GroupsContext recording = context();
    recording.nameOf = [this, &asked, &index](std::uint64_t handle) {
        asked.emplace_back(handle, index);
        return nameOf(handle);
    };
    m_described.resize(objects.size());
    for (; index < objects.size(); ++index) {
        // LEADER needs the final status of its annotation, including placement.
        if (objects[index].raw || objects[index].type == number(FixedType::Leader)) {
            continue;
        }
        m_described[index] = objects[index].decoded->groups(m_file.version, recording);
        if (m_described[index].unreadableName) {
            failed.push_back(index);
        }
    }
    keepWithoutNames(std::move(failed), std::move(asked));
}

/// Follows the requests of names from the objects that failed until none is
/// left, and only then finds the first name that each one lacks: the reason
/// does not depend on the order in which they were found.
void DrawingReader::keepWithoutNames(std::vector<std::size_t> failed,
                                     std::vector<std::pair<std::uint64_t, std::size_t>> asked) {
    std::ranges::sort(asked);
    for (const std::size_t index : failed) {
        keepRaw(index, {});
    }
    for (std::size_t next = 0; next < failed.size(); ++next) {
        const std::uint64_t record = m_drawing.objects[failed[next]].handle;
        const auto requests = std::ranges::equal_range(
            asked, record, {}, &std::pair<std::uint64_t, std::size_t>::first);
        for (const auto& [handle, asker] : requests) {
            if (!m_drawing.objects[asker].raw) {
                keepRaw(asker, {});
                failed.push_back(asker);
            }
        }
    }
    const GroupsContext settled = context();
    for (const std::size_t index : failed) {
        const auto described = m_drawing.objects[index].decoded->groups(m_file.version, settled);
        keepRaw(index, missingName(described.unreadableName.value_or(0)));
        m_described[index] = {};
    }
}

std::string unreadableRecord(std::string_view type, std::uint64_t handle) {
    return std::string{type} + " " + handleText(handle) + " cannot be read";
}

std::string DrawingReader::missingName(std::uint64_t handle) const {
    const std::size_t index = m_drawing.find(handle);
    if (index == m_drawing.objects.size()) {
        return "the record " + handleText(handle) + " it names is not in the file";
    }
    return unreadableRecord(m_drawing.objects[index].dxfName, handle);
}

/// As missingName(), but a record that is not in the file has the type that
/// the variable asks for: the warning has one form (PT11, point 3).
std::string DrawingReader::missingRecord(const UnreadableVariable& variable) const {
    if (m_drawing.find(variable.record) == m_drawing.objects.size()) {
        return unreadableRecord(variable.recordType, variable.record);
    }
    return missingName(variable.record);
}

/// Leaves raw what is decoded but has no place in the DXF: above all the
/// entities of a block without its BLOCK or its ENDBLK.
void DrawingReader::keepUnordered() {
    std::vector<bool> ordered(m_drawing.objects.size(), false);
    const auto mark = [this, &ordered](const DrawingObject* object) {
        if (object != nullptr) {
            ordered[indexOf(*object)] = true;
        }
    };
    for (const auto& table : orderTables(m_drawing)) {
        mark(table.control);
        std::ranges::for_each(table.records, mark);
    }
    for (const auto& block : orderBlocks(m_drawing)) {
        mark(block.frame.begin);
        mark(block.frame.end);
        std::ranges::for_each(block.entities, mark);
    }
    std::ranges::for_each(orderEntities(m_drawing), mark);
    std::ranges::for_each(orderObjects(m_drawing), mark);
    std::vector<std::pair<std::size_t, std::string>> unordered;
    for (std::size_t index = 0; index < m_drawing.objects.size(); ++index) {
        const DrawingObject& object = m_drawing.objects[index];
        if (!object.raw && !ordered[index]) {
            unordered.emplace_back(index, missingFrame(object));
        }
    }
    for (const auto& [index, reason] : unordered) {
        keepRaw(index, reason);
    }
}

void DrawingReader::describeLeaders() {
    const auto settled = context();
    const auto& objects = m_drawing.objects;
    for (std::size_t index = 0; index < objects.size(); ++index) {
        const auto& object = objects[index];
        if (object.raw || object.type != number(FixedType::Leader)) {
            continue;
        }
        auto described = object.decoded->groups(m_file.version, settled);
        if (described.unreadableName) {
            keepRaw(index, missingName(*described.unreadableName));
        } else {
            m_described[index] = std::move(described);
        }
    }
}

/// Why an object is in no section of the DXF.
std::string DrawingReader::missingFrame(const DrawingObject& entity) const {
    if (const auto found = m_drawing.frames.find(entity.blockRecord);
        entity.place == Place::Block || (entity.entity && found != m_drawing.frames.end())) {
        const BlockFrame frame = found == m_drawing.frames.end() ? BlockFrame{} : found->second;
        for (const DrawingObject* side : {frame.begin, frame.end}) {
            if (side != nullptr && side->raw) {
                return missingName(side->handle);
            }
        }
        if (frame.begin == nullptr || frame.end == nullptr) {
            return "its block has no " + std::string{frame.begin == nullptr ? "BLOCK" : "ENDBLK"};
        }
    }
    return "it has no place in the DXF";
}

/// An INSERT and its members are one entity: all with groups, or none. The
/// SEQEND of a polyline that stays raw stays raw too: without its polyline,
/// the DXF would give it to an INSERT that comes before.
void DrawingReader::keepSequences() {
    const auto isRaw = [this](std::size_t index) {
        return m_drawing.objects[index].raw;
    };
    for (const auto& [parent, members] : m_drawing.members) {
        if (isInsert(m_drawing.objects[parent].type)) {
            if (isRaw(parent) || std::ranges::any_of(members, isRaw)) {
                keepRaw(parent, {});
                for (const std::size_t member : members) {
                    keepRaw(member, {});
                }
            }
        } else if (isRaw(parent)) {
            for (const std::size_t member : members) {
                if (m_drawing.objects[member].type == number(FixedType::Seqend)) {
                    keepRaw(member, {});
                }
            }
        }
    }
}

// A parent may lose its groups after the initial description, for example
// if its layer could not be read. Its surviving vertices then need both widths.
void DrawingReader::finishVertexWidths() {
    const GroupsContext settled = context();
    for (const auto& [parent, members] : m_drawing.members) {
        if (m_drawing.objects[parent].type != number(FixedType::Polyline2d) ||
            !m_drawing.objects[parent].raw) {
            continue;
        }
        for (const auto member : members) {
            const auto& vertex = m_drawing.objects[member];
            if (!vertex.raw && vertex.type == number(FixedType::Vertex2d)) {
                m_described[member] = vertex.decoded->groups(m_file.version, settled);
            }
        }
    }
}

std::vector<std::string> DrawingReader::warnings() const {
    std::vector<std::string> texts;
    texts.reserve(m_reasons.size());
    for (const auto& [index, reason] : m_reasons) {
        const DrawingObject& object = m_drawing.objects[index];
        texts.push_back("object " + handleText(object.handle) + " (" + std::string{object.dxfName} +
                        ") kept as DWG data: " + reason);
    }
    return texts;
}

// --- The sections of the DXF -----------------------------------------------

void append(core::RawGroups& groups, core::RawGroups more) {
    groups.insert(groups.end(), std::make_move_iterator(more.begin()),
                  std::make_move_iterator(more.end()));
}

/// Appends a section with its marks.
void addSection(core::RawGroups& groups, std::string_view name, core::RawGroups content) {
    groups.push_back({0, "SECTION"});
    groups.push_back({2, std::string{name}});
    append(groups, std::move(content));
    groups.push_back({0, "ENDSEC"});
}

/// Appends the groups of an object that is not raw; once for each object,
/// which gives them away.
void DrawingReader::addObject(core::RawGroups& groups, const DrawingObject& object) {
    groups.push_back({0, std::string{object.dxfName}});
    append(groups, std::move(m_described[indexOf(object)].groups));
}

core::RawGroups DrawingReader::tablesSection() {
    core::RawGroups groups;
    for (const auto& table : orderTables(m_drawing)) {
        if (table.control != nullptr) {
            addObject(groups, *table.control);
        } else {
            groups.push_back({0, "TABLE"});
            groups.push_back({2, std::string{table.name}});
            groups.push_back({70, std::to_string(table.records.size())});
        }
        for (const DrawingObject* record : table.records) {
            addObject(groups, *record);
        }
        groups.push_back({0, "ENDTAB"});
    }
    return groups;
}

core::RawGroups DrawingReader::blocksSection() {
    core::RawGroups groups;
    for (const auto& block : orderBlocks(m_drawing)) {
        addObject(groups, *block.frame.begin);
        for (const DrawingObject* entity : block.entities) {
            if (!entity->raw) {
                addObject(groups, *entity);
            }
        }
        addObject(groups, *block.frame.end);
    }
    return groups;
}

core::RawGroups DrawingReader::entitiesSection() {
    core::RawGroups groups;
    for (const DrawingObject* entity : orderEntities(m_drawing)) {
        if (!entity->raw) {
            addObject(groups, *entity);
        }
    }
    return groups;
}

/// Adds an entry to the DXF dictionary before any XDATA. Its original
/// entries and its DWG bits stay in their original order.
bool addDictionaryEntry(core::RawGroups& groups, const DxfOnlyObject::DictionaryEntry& entry) {
    const auto subclass = std::ranges::find(groups, core::RawGroup{100, "AcDbDictionary"});
    if (subclass == groups.end()) {
        return false;
    }
    const auto dataEnd = std::find_if(subclass + 1, groups.end(), [](const core::RawGroup& group) {
        return group.code == 100 || group.code >= 1000;
    });
    const auto hardOwner = std::find_if(subclass + 1, dataEnd, [](const core::RawGroup& group) {
        return group.code == 280 && group.value != "0";
    });
    const Dxf referenceCode = hardOwner == dataEnd ? 350 : 360;
    groups.insert(dataEnd, {{3, entry.name}, {referenceCode, handleText(entry.handle)}});
    return true;
}

core::RawGroups DrawingReader::objectsSection(NewHandles& handles) {
    core::RawGroups groups;
    const GroupsContext settled = context();
    const auto ordered = orderObjects(m_drawing);
    std::map<std::uint64_t, std::vector<DxfOnlyObject>> afterSource;
    DxfDictionaryChildren children;
    const auto collect = [&](const DrawingObject& object) {
        for (auto& created : object.decoded->dxfOnly(m_file.version, settled, handles)) {
            if (created.entry.owner == 0) {
                afterSource[object.handle].push_back(std::move(created));
                continue;
            }

            const auto owner = created.entry.owner;
            if (!created.newDictionary.empty()) {
                // A new extension dictionary is a child of the source in
                // the visit. Its single entry links it to the synthetic map.
                auto& source = m_described[indexOf(object)].groups;
                const auto extension = source.begin() + 1;
                if (*extension == core::RawGroup{102, "{ACAD_XDICTIONARY"}) {
                    (extension + 1)->value = handleText(owner);
                } else {
                    source.insert(
                        extension,
                        {{102, "{ACAD_XDICTIONARY"}, {360, handleText(owner)}, {102, "}"}});
                }
                children[object.handle].push_back(
                    {"DICTIONARY", std::move(created.newDictionary), {.handle = owner}});
            } else {
                const auto index = m_drawing.find(owner);
                if (index == m_drawing.objects.size() || m_drawing.objects[index].raw ||
                    !addDictionaryEntry(m_described[index].groups, created.entry)) {
                    keepRaw(indexOf(object),
                            "extension dictionary " + handleText(owner) + " cannot be read");
                    continue;
                }
            }
            children[owner].push_back(std::move(created));
        }
    };
    for (const auto* object : ordered) {
        collect(*object);
    }

    const auto emit = [&](const DxfOnlyObject& object) {
        groups.push_back({0, object.dxfName});
        groups.insert(groups.end(), object.groups.begin(), object.groups.end());
    };
    const auto emitSource = [&](const DrawingObject& object) {
        if (object.raw) {
            return;
        }
        addObject(groups, object);
        if (const auto extra = afterSource.find(object.handle); extra != afterSource.end()) {
            std::ranges::for_each(extra->second, emit);
        }
    };
    if (children.empty()) {
        for (const auto* object : ordered) {
            emitSource(*object);
        }
    } else {
        for (const auto& entry : orderObjects(m_drawing, children)) {
            if (const auto* source = std::get_if<const DrawingObject*>(&entry)) {
                emitSource(**source);
            } else {
                emit(*std::get<const DxfOnlyObject*>(entry));
            }
        }
    }
    for (const DrawingObject& object : m_drawing.objects) {
        if (!object.raw && object.row->section != DxfSection::Objects) {
            for (const auto& created : object.decoded->dxfOnly(m_file.version, settled, handles)) {
                emit(created);
            }
        }
    }
    return groups;
}

GroupFile DrawingReader::groups() {
    DwgHeader header = readHeader(m_file.container, m_file.version, m_file.highestHandle());
    if (header.variables) {
        m_drawing.rootDictionary = header.variables->root.rootDictionary.value;
    }

    keepUnplaced();
    keepUnnamedBlocks();
    describeObjects();
    keepUnordered();
    keepSequences();
    describeLeaders();
    finishVertexWidths();

    NewHandles handles{header.handleSeed};
    auto objects = objectsSection(handles);
    header.handleSeed = handles.next();

    GroupFile file;
    HeaderGroups variables = headerGroups(header, context());
    addSection(file.groups, "HEADER", std::move(variables.groups));
    addSection(file.groups, "CLASSES", classGroups(m_file.classes));
    addSection(file.groups, "TABLES", tablesSection());
    addSection(file.groups, "BLOCKS", blocksSection());
    addSection(file.groups, "ENTITIES", entitiesSection());
    addSection(file.groups, "OBJECTS", std::move(objects));
    file.groups.push_back({0, "EOF"});
    file.lines.assign(file.groups.size(), 0);
    file.version = header.version;
    file.codePage = header.codePage;
    file.warnings = warnings();
    if (!header.unreadable.empty()) {
        file.warnings.push_back("header variables kept as DWG data: " + header.unreadable);
    }
    for (const auto& variable : variables.unreadable) {
        file.warnings.push_back("header variable " + variable.name +
                                " kept as DWG data: " + missingRecord(variable));
    }
    return file;
}

// --- What goes beside the groups -------------------------------------------

/// The members of the INSERTs, which make one entity with them.
std::unordered_set<const DrawingObject*> DrawingReader::insertedMembers() const {
    std::unordered_set<const DrawingObject*> inserted;
    for (const auto& [parent, members] : m_drawing.members) {
        if (isInsert(m_drawing.objects[parent].type)) {
            for (const std::size_t member : members) {
                inserted.insert(&m_drawing.objects[member]);
            }
        }
    }
    return inserted;
}

DwgAssembly DrawingReader::assembly() const {
    DwgAssembly dwg;
    const auto inserted = insertedMembers();
    // Backwards, so that the next entity with groups is known.
    auto entities = orderEntities(m_drawing);
    std::ranges::reverse(entities);
    std::uint64_t next = 0;
    for (const DrawingObject* entity : entities) {
        if (inserted.contains(entity)) {
            continue;
        }
        if (entity->raw) {
            dwg.rawItems.push_back(
                {core::EntityId{entity->handle}, std::string{entity->dxfName}, next});
        } else {
            next = entity->handle;
        }
    }
    std::ranges::reverse(dwg.rawItems);
    for (std::size_t index = 0; index < m_drawing.objects.size(); ++index) {
        const DrawingObject& object = m_drawing.objects[index];
        if (!object.raw) {
            if (const auto& spline = m_described[index].spline) {
                dwg.splines.emplace(object.handle, *spline);
            }
        } else if (object.entity) {
            auto& layers = object.place == Place::Block ? dwg.rawLayers[object.blockRecord]
                                                        : dwg.source.rawDwgLayers;
            layers.push_back(core::LayerId{object.header.layer.value_or(0)});
        }
    }
    return dwg;
}

void DrawingReader::listRaw(DwgRead& read) const {
    const auto inserted = insertedMembers();
    const auto add = [this, &read, &inserted](const Contents& contents) {
        for (const DrawingObject* object : orderContents(m_drawing, contents)) {
            if (!object->raw || inserted.contains(object)) {
                continue;
            }
            read.rawByOwner[object->blockRecord].push_back(
                {object->handle, std::string{object->dxfName}});
            if (object->place == Place::ModelSpace) {
                read.rawInModelSpace.insert(object->handle);
            } else if (object->place == Place::Unknown) {
                read.rawUnplaced.insert(object->handle);
            }
        }
    };
    add(m_drawing.modelEntities);
    add(m_drawing.paperEntities);
    for (const auto& [record, contents] : m_drawing.blockEntities) {
        add(contents);
    }
    add(m_drawing.unknownEntities);
}

std::unordered_map<std::uint64_t, RawPlace> DrawingReader::places(
    const core::DwgSource& source) const {
    std::unordered_map<std::uint64_t, RawPlace> places;
    // The objects of the drawing have the same positions as those of source.
    for (std::size_t index = 0; index < m_drawing.objects.size(); ++index) {
        const DrawingObject& object = m_drawing.objects[index];
        if (object.entity && !source.objects[index].decoded &&
            object.type != number(FixedType::Block) && object.type != number(FixedType::Endblk)) {
            places.insert(
                {object.handle, RawPlace{object.handle, object.place, object.blockRecord}});
        }
    }
    for (const auto& [parent, members] : m_drawing.members) {
        const DrawingObject& owner = m_drawing.objects[parent];
        if (!isInsert(owner.type)) {
            continue;
        }
        for (const std::size_t member : members) {
            const auto found = places.find(m_drawing.objects[member].handle);
            if (found != places.end()) {
                found->second.item = owner.handle;
            }
        }
    }
    return places;
}

// ---------------------------------------------------------------------------
// The document
// ---------------------------------------------------------------------------

/// Moves the bits of the file into those of the document (PT10, point 1.6).
void moveSource(StoredFile& file, const Drawing& drawing, core::DwgSource& source) {
    source.version = file.container.version;
    source.maintenanceVersion = file.container.maintenanceVersion;
    for (auto& section : file.container.sections) {
        if (section.name == kHeaderSection) {
            source.header = std::move(section.bytes);
        } else if (section.name == kClassesSection) {
            source.classes = std::move(section.bytes);
        } else {
            source.sections.push_back({std::move(section.name), std::move(section.bytes)});
        }
    }
    source.objects.reserve(file.stored.objects.size());
    for (std::size_t index = 0; index < file.stored.objects.size(); ++index) {
        StoredObject& stored = file.stored.objects[index];
        source.objects.push_back({core::EntityId{stored.handle}, stored.type,
                                  file.stored.dxfNames.at(stored.type), std::move(stored.bytes),
                                  stored.dataBits, !drawing.objects[index].raw});
    }
}

/// Measures the steps one after the other.
class Stopwatch {
public:
    /// The time since the last lap, or since the start.
    [[nodiscard]] std::chrono::nanoseconds lap() {
        const auto now = std::chrono::steady_clock::now();
        return now - std::exchange(m_last, now);
    }

private:
    std::chrono::steady_clock::time_point m_last{std::chrono::steady_clock::now()};
};

Result<DwgRead> readWhole(std::string_view bytes, std::span<const ObjectType> types) {
    Stopwatch watch;
    auto stored = readStored(bytes);
    if (!stored.ok()) {
        return stored.error();
    }
    StoredFile file = std::move(stored).value();
    DwgRead read;
    read.times.container = watch.lap();

    DrawingReader reader{file, types};
    reader.decode();
    read.times.decoding = watch.lap();

    read.groups = reader.groups();
    reader.listRaw(read);
    read.times.groups = watch.lap();

    DwgAssembly dwg = reader.assembly();
    moveSource(file, reader.drawing(), dwg.source);
    std::map<std::string, int> raw;
    for (const auto& object : dwg.source.objects) {
        if (!object.decoded) {
            ++raw[object.dxfName];
        }
    }
    auto result = readDrawing(read.groups, {}, &dwg);
    if (!result.ok()) {
        const Error& error = result.error();
        return error.kind == Error::Kind::Malformed ? damaged(error.message) : error;
    }
    read.result = std::move(result).value();
    read.result.report.raw = std::move(raw);
    read.blockDimensions = std::move(dwg.blockDimensions);
    read.times.assembly = watch.lap();
    return read;
}

std::string_view streamName(Stream stream) {
    switch (stream) {
        case Stream::Strings:
            return "strings";
        case Stream::Handles:
            return "handles";
        case Stream::Data:
            break;
    }
    return "data";
}

Result<std::vector<RecodeDifference>> recodeWhole(std::string_view bytes,
                                                  std::span<const std::string> types,
                                                  std::span<const ObjectType> registry) {
    const auto stored = readStored(bytes);
    if (!stored.ok()) {
        return stored.error();
    }
    const StoredFile& file = stored.value();
    std::vector<RecodeDifference> differences;
    for (const auto& object : file.stored.objects) {
        const std::string& name = file.stored.dxfNames.at(object.type);
        const ObjectType* row = findObjectType(registry, object.type, name);
        if (row == nullptr || (!types.empty() && std::ranges::find(types, name) == types.end())) {
            continue;
        }
        const auto streams = readObjectStreams(object.bytes, object.handle);
        if (!streams.ok()) {
            return streams.error();
        }
        const auto decoded = row->decode(file.version, object.handle, streams.value());
        if (!decoded.ok()) {
            continue;
        }
        if (const auto difference =
                decoded.value()->recode(file.version, object.handle, streams.value().bits)) {
            differences.push_back({object.handle, name, std::string{streamName(difference->stream)},
                                   difference->bit});
        }
    }
    return differences;
}

}  // namespace

std::optional<Error> withDecodedDrawing(std::string_view bytes,
                                        std::span<const ObjectType> registry,
                                        const std::function<void(const DecodedDrawing&)>& use) {
    const auto stored = readStored(bytes);
    if (!stored.ok()) {
        return stored.error();
    }
    const StoredFile& file = stored.value();
    DrawingReader reader{file, registry};
    reader.decode();
    // The names and the sizes that the objects ask each other are settled
    // while the groups are given.
    static_cast<void>(reader.groups());
    DecodedDrawing drawing;
    drawing.version = file.version;
    drawing.context = reader.context();
    drawing.header = readHeader(file.container, file.version, file.highestHandle());
    for (const DrawingObject& object : reader.drawing().objects) {
        if (object.decoded) {
            drawing.objects.push_back({object.handle, object.row, object.decoded.get()});
        }
    }
    use(drawing);
    return std::nullopt;
}

std::unordered_map<std::uint64_t, RawPlace> rawPlaces(const core::DwgSource& source) {
    StoredFile file;
    file.version = versionOf(source.version);
    // readDwg() has already accepted the section.
    auto classes = readClasses(source.classes, source.version, source.maintenanceVersion);
    if (classes.ok()) {
        file.classes = std::move(classes).value();
    }
    file.stored.objects.reserve(source.objects.size());
    for (const core::DwgObject& object : source.objects) {
        file.stored.objects.push_back(
            {object.handle.value, object.type, object.bytes, object.dataBits});
        file.stored.dxfNames.try_emplace(object.type, object.dxfName);
    }
    DrawingReader reader{file, objectTypes()};
    reader.decode();
    return reader.places(source);
}

std::size_t Drawing::find(std::uint64_t handle) const {
    const auto found = std::ranges::lower_bound(objects, handle, {}, &DrawingObject::handle);
    return found == objects.end() || found->handle != handle
               ? objects.size()
               : static_cast<std::size_t>(found - objects.begin());
}

bool isInsert(std::uint16_t type) {
    return type == number(FixedType::Insert) || type == number(FixedType::Minsert);
}

Result<DwgRead> readDwgFull(std::string_view bytes) {
    return withinMemory<DwgRead>([bytes] { return readWhole(bytes, objectTypes()); });
}

Result<DwgRead> readDwgFull(std::string_view bytes, std::span<const ObjectType> types) {
    return withinMemory<DwgRead>([bytes, types] { return readWhole(bytes, types); });
}

Result<std::vector<RecodeDifference>> recodeDwg(std::string_view bytes,
                                                std::span<const std::string> types,
                                                std::span<const ObjectType> registry) {
    return withinMemory<std::vector<RecodeDifference>>(
        [bytes, types, registry] { return recodeWhole(bytes, types, registry); });
}

}  // namespace tg::io::dwg
