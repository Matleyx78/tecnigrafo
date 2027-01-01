// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// The registry of the decoded types (docs/tappe/0.8.3/PT10-read-dwg.md,
// point 2): one row for each type that has a description
// (dwg_describe.hpp). An object of any other type stays raw.
//
// A described type is a struct T with
//
//   - a member `common`, of type CommonEntity, CommonTableRecord or
//     CommonObject (dwg_common.hpp): it says whether T is an entity, a table
//     record with a name, or another object;
//   - template <class Io> void describe(Io& io, T& object);
//
// and, beside it, the functions its other objects need:
//
//   - std::vector<std::uint64_t> ownedObjects(const T& object): the handles
//     of the entities it lists, in their order (the entities of a
//     BLOCK_RECORD, the attributes and the end of an INSERT, the vertices
//     and the end of a POLYLINE). They tell where an entity belongs when its
//     own data do not (PT10, point 1.5). For the control object of a table,
//     its records in the order of the DXF (PT13, point 2);
//   - const std::string& nameOfRecord(const T& object): the whole name that
//     an object has for its record (the BLOCK for its BLOCK_RECORD, PT14);
//   - std::vector<std::uint64_t> listedObjects(const T& object): the handles
//     of the entries of a dictionary, in their order, for the order of
//     OBJECTS (dwg_order_objects.cpp);
//   - std::vector<DxfOnlyObject> dxfOnlyObjects(const T& object, Version
//     version, const GroupsContext& context, NewHandles& handles): the
//     objects that only the DXF has (PT10, point 5);
//   - void fromGroups(T& object, GroupsReader& groups): what GroupsIn cannot
//     match (dwg_groups_in.hpp). A type that has it can be written;
//   - bool isTypeOf(const T* type, const core::RawGroups& groups): true if an
//     object with these groups (after group 0) is a T, for types with the same
//     DXF name. `type` is only for the overload: it may be nullptr.

#include "dwg_common.hpp"
#include "dwg_describe.hpp"
#include "dwg_fixed_types.hpp"
#include "dwg_groups_in.hpp"
#include "dwg_handles.hpp"
#include "dwg_io.hpp"
#include "tg/core/raw_group.hpp"
#include "tg/io/result.hpp"

#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {

/// The section of the DXF where the objects of a type go.
enum class DxfSection : std::uint8_t {
    Tables,    ///< a table record or the control object of a table
    Blocks,    ///< BLOCK and ENDBLK
    Entities,  ///< an entity: in ENTITIES or inside its block
    Objects,
};

/// The handles of the objects that only the DXF has: new ones, from the seed
/// of the drawing on, in the order in which they are created.
class NewHandles {
public:
    explicit NewHandles(std::uint64_t seed) : m_next(seed) {}

    [[nodiscard]] std::uint64_t take() { return m_next++; }

    /// The first handle still free.
    [[nodiscard]] std::uint64_t next() const { return m_next; }

private:
    std::uint64_t m_next;
};

/// An object that only the DXF has: AutoCAD computes it from an object of
/// the DWG (docs/adr/0062, point 4). Without a dictionary entry, it goes
/// immediately after the object it comes from in OBJECTS.
struct DxfOnlyObject {
    std::string dxfName;     ///< group 0
    core::RawGroups groups;  ///< after group 0, with its handle

    struct DictionaryEntry {
        std::uint64_t owner{0};
        std::string name{};
        std::uint64_t handle{0};
    };

    /// Owner 0 when there is no entry. If an existing extension dictionary
    /// cannot be read, the reader warns and keeps the source's original DWG
    /// bits without emitting DXF groups for the source or its derived object.
    DictionaryEntry entry{};
    /// The new extension dictionary of the source, when the DWG has none.
    /// Its groups already contain entry; its handle is entry.owner.
    core::RawGroups newDictionary{};
};

/// The three streams of an object to write.
struct EncodedObject {
    BitWriter data;
    BitWriter strings;
    BitWriter handles;
};

/// An object read with the description of its type, or made to be written,
/// whatever the type.
class DecodedObject {
public:
    DecodedObject() = default;
    virtual ~DecodedObject() = default;
    DecodedObject(const DecodedObject&) = delete;
    DecodedObject& operator=(const DecodedObject&) = delete;
    DecodedObject(DecodedObject&&) = delete;
    DecodedObject& operator=(DecodedObject&&) = delete;

    /// The common data of every object.
    [[nodiscard]] virtual const CommonObject& common() const = 0;
    /// The common data of an entity; nullptr for another object.
    [[nodiscard]] virtual const CommonEntity* entity() const = 0;
    /// The name of a table record, or nameOfRecord() of the type; nullptr for
    /// another object.
    [[nodiscard]] virtual const std::string* recordName() const = 0;
    /// ownedObjects() of the type, or none.
    [[nodiscard]] virtual std::vector<std::uint64_t> owned() const = 0;
    /// The indexed entries of LTYPE_CONTROL, including empty slots.
    [[nodiscard]] virtual std::span<const Handle> linetypeIndices() const = 0;
    [[nodiscard]] virtual std::optional<PolylineWidths> defaultPolylineWidths() const = 0;
    [[nodiscard]] virtual std::optional<MTextExtents> annotationExtents() const = 0;
    /// listedObjects() of the type; none for an object that is not a
    /// dictionary.
    [[nodiscard]] virtual std::optional<std::vector<std::uint64_t>> listed() const = 0;
    /// The DXF groups after group 0 (objectGroups()).
    [[nodiscard]] virtual DescribedGroups groups(Version version,
                                                 const GroupsContext& context) const = 0;
    /// dxfOnlyObjects() of the type, or none. The names they ask must be
    /// among those that groups() asks, which all have an answer here.
    [[nodiscard]] virtual std::vector<DxfOnlyObject> dxfOnly(Version version,
                                                             const GroupsContext& context,
                                                             NewHandles& handles) const = 0;
    /// The first bit that differs once written again (recodeObject()).
    [[nodiscard]] virtual std::optional<BitDifference> recode(Version version, std::uint64_t handle,
                                                              const ObjectBits& bits) const = 0;
    /// Fills the object with `groups` (after group 0), to be written in
    /// `target`. A decoded object keeps what has no group; one made by
    /// create() has the defaults. Returns the failure, Unsupported and
    /// "<TYPE> <handle>: <reason>", or std::nullopt; after a failure the
    /// object must be thrown away.
    [[nodiscard]] virtual std::optional<Error> update(const core::RawGroups& groups, Version target,
                                                      const GroupsInContext& context) = 0;
    /// The three streams in `target`. Precondition: update() with the same
    /// target succeeded, or the object was read from a drawing of that
    /// version.
    [[nodiscard]] virtual EncodedObject encode(Version target, std::uint64_t handle) const = 0;
    /// A copy with the default in every field that has a DXF group
    /// (dwg_groups_in.hpp, withoutGroups()): only rebuildDwg() needs it.
    [[nodiscard]] virtual std::unique_ptr<DecodedObject> blank(
        Version version, const GroupsInContext& context) const = 0;
};

/// One row of the registry: a type and the instances of its description
/// (docs/adr/0062, point 3).
struct ObjectType {
    std::string_view dxfName;  ///< group 0: "LINE", "ACDBDICTIONARYWDFLT"
    /// Its fixed number; none for a type that the file gives as a class, whose
    /// DXF name is dxfName.
    std::optional<FixedType> fixed;
    DxfSection section{DxfSection::Objects};
    /// Reads an object: `streams` is its frame, `handle` that of the map.
    std::function<Result<std::unique_ptr<DecodedObject>>(Version version, std::uint64_t handle,
                                                         ObjectStreams streams)>
        decode{};
    /// Makes an object with the defaults, without original bits.
    std::function<std::unique_ptr<DecodedObject>()> create{};
    /// True if the type can be filled from DXF groups (it has fromGroups()).
    bool ready{false};
    /// isTypeOf() of the type; empty for a type that does not have it.
    std::function<bool(const core::RawGroups& groups)> isTypeOf{};
};

namespace detail {

/// The failure of update(). `handle` is that of the object, or 0 for a new
/// one: then the groups tell it.
[[nodiscard]] Error updateError(std::string_view dxfName, std::uint64_t handle,
                                const core::RawGroups& groups, std::string_view reason);

template <class T>
class DescribedObject final : public DecodedObject {
public:
    /// `dxfName` is that of the row (ObjectType).
    DescribedObject(std::string_view dxfName, T object)
        : m_dxfName(dxfName), m_object(std::move(object)) {}

    [[nodiscard]] const CommonObject& common() const override {
        if constexpr (std::same_as<Common, CommonObject>) {
            return m_object.common;
        } else {
            return m_object.common.object;
        }
    }

    [[nodiscard]] const CommonEntity* entity() const override {
        if constexpr (std::same_as<Common, CommonEntity>) {
            return &m_object.common;
        } else {
            return nullptr;
        }
    }

    [[nodiscard]] const std::string* recordName() const override {
        if constexpr (std::same_as<Common, CommonTableRecord>) {
            return &m_object.common.name;
        } else if constexpr (requires(const T& object) { nameOfRecord(object); }) {
            return &nameOfRecord(m_object);
        } else {
            return nullptr;
        }
    }

    [[nodiscard]] std::vector<std::uint64_t> owned() const override {
        if constexpr (requires(const T& object) { ownedObjects(object); }) {
            return ownedObjects(m_object);
        } else {
            return {};
        }
    }

    [[nodiscard]] std::span<const Handle> linetypeIndices() const override {
        if constexpr (requires(const T& object) { indexedLinetypes(object); }) {
            return indexedLinetypes(m_object);
        } else {
            return {};
        }
    }

    [[nodiscard]] std::optional<PolylineWidths> defaultPolylineWidths() const override {
        if constexpr (requires(const T& object) { polylineWidths(object); }) {
            return polylineWidths(m_object);
        } else {
            return std::nullopt;
        }
    }

    [[nodiscard]] std::optional<MTextExtents> annotationExtents() const override {
        if constexpr (requires(const T& object) { textExtents(object); }) {
            return textExtents(m_object);
        } else {
            return std::nullopt;
        }
    }

    [[nodiscard]] std::optional<std::vector<std::uint64_t>> listed() const override {
        if constexpr (requires(const T& object) { listedObjects(object); }) {
            return listedObjects(m_object);
        } else {
            return std::nullopt;
        }
    }

    [[nodiscard]] DescribedGroups groups(Version version,
                                         const GroupsContext& context) const override {
        return objectGroups(m_object, version, context);
    }

    [[nodiscard]] std::vector<DxfOnlyObject> dxfOnly(Version version, const GroupsContext& context,
                                                     NewHandles& handles) const override {
        if constexpr (requires(const T& object) {
                          dxfOnlyObjects(object, version, context, handles);
                      }) {
            return dxfOnlyObjects(m_object, version, context, handles);
        } else {
            return {};
        }
    }

    [[nodiscard]] std::optional<BitDifference> recode(Version version, std::uint64_t handle,
                                                      const ObjectBits& bits) const override {
        return recodeObject(m_object, version, handle, bits);
    }

    [[nodiscard]] std::optional<Error> update(const core::RawGroups& groups, Version target,
                                              const GroupsInContext& context) override {
        const std::uint64_t handle = common().handle.value;  // before the groups fill it
        std::optional<std::string> reason = "objects of this type cannot be written yet";
        if constexpr (HasFromGroups<T>) {
            reason = fillFields(describedFields(m_object), groups, target, context);
        }
        return reason ? std::optional{updateError(m_dxfName, handle, groups, *reason)}
                      : std::nullopt;
    }

    [[nodiscard]] EncodedObject encode(Version target, std::uint64_t handle) const override {
        T object = m_object;
        if constexpr (std::same_as<Common, CommonObject>) {
            object.common.handle.value = handle;
        } else {
            object.common.object.handle.value = handle;
        }
        EncodedObject encoded;
        BitOut out(target, handle, encoded.data, encoded.strings, encoded.handles);
        describe(out, object);
        return encoded;
    }

    [[nodiscard]] std::unique_ptr<DecodedObject> blank(
        Version version, const GroupsInContext& context) const override {
        return std::make_unique<DescribedObject>(m_dxfName,
                                                 withoutGroups(m_object, version, context));
    }

private:
    using Common = decltype(T::common);

    std::string_view m_dxfName;
    T m_object;
};

/// The row of the type T with the functions of its description.
template <class T>
[[nodiscard]] ObjectType describedType(std::string_view dxfName, std::optional<FixedType> fixed,
                                       DxfSection section) {
    ObjectType type{dxfName, fixed, section};
    type.decode = [dxfName](Version version, std::uint64_t handle,
                            ObjectStreams streams) -> Result<std::unique_ptr<DecodedObject>> {
        auto object =
            decodeObject<T>(version, handle, streams.data, streams.strings, streams.handles);
        if (!object.ok()) {
            return object.error();
        }
        return std::unique_ptr<DecodedObject>{
            std::make_unique<DescribedObject<T>>(dxfName, std::move(object).value())};
    };
    type.create = [dxfName]() -> std::unique_ptr<DecodedObject> {
        return std::make_unique<DescribedObject<T>>(dxfName, T{});
    };
    type.ready = HasFromGroups<T>;
    if constexpr (HasIsTypeOf<T>) {
        type.isTypeOf = [](const core::RawGroups& groups) {
            return isTypeOf(static_cast<const T*>(nullptr), groups);
        };
    }
    return type;
}

}  // namespace detail

/// The row of the type T with a fixed number; its DXF name is the one of
/// fixedTypeName().
template <class T>
[[nodiscard]] ObjectType fixedType(FixedType type, DxfSection section) {
    return detail::describedType<T>(
        fixedTypeName(static_cast<std::uint16_t>(type)).value_or(std::string_view{}), type,
        section);
}

/// The row of the type T that the files give as the class `dxfName`.
template <class T>
[[nodiscard]] ObjectType classType(std::string_view dxfName, DxfSection section) {
    return detail::describedType<T>(dxfName, std::nullopt, section);
}

/// The decoded types, in alphabetical order of their DXF name.
[[nodiscard]] std::span<const ObjectType> objectTypes();

/// The row of `types` for the objects of the type number `type`, whose DXF
/// name is `dxfName` (StoredObjects::dxfNames), or nullptr.
[[nodiscard]] const ObjectType* findObjectType(std::span<const ObjectType> types,
                                               std::uint16_t type, std::string_view dxfName);

/// The row for an object to write, from its DXF name and its groups; nullptr if
/// the type is unknown or not ready. More than one row can have the name: the 70
/// of a POLYLINE, VERTEX or DIMENSION, and the 2 of a TABLE, choose, with the
/// isTypeOf() of the types. A row without isTypeOf() is for the objects that
/// no other row takes.
[[nodiscard]] const ObjectType* typeToWrite(std::span<const ObjectType> types,
                                            std::string_view dxfName,
                                            const core::RawGroups& groups);

}  // namespace tg::io::dwg
