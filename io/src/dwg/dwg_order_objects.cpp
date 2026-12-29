// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The root dictionary is found as in LibreDWG 0.15 (a8f182c): src/dwg.c
// (dwg_find_nod).
// Copyright (C) 2009-2010, 2018-2025 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_order.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <span>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io::dwg {
namespace {

// The visit of AutoCAD, found on the twins of Matleyx78/dxf-test-file at
// 7cd064d (docs/tappe/0.8.3/PT20-oggetti-di-struttura.md, point 2), breadth
// first. The queue begins with the root dictionary and then the extension
// dictionaries of the tables, of the blocks and of the entities, in the order
// of the DXF. An object that leaves it adds its extension dictionary, then
// the objects of its entries if it is a dictionary, or else those it owns.

/// The tables in the order of the DXF: the control object and its records.
constexpr std::array kTables{
    std::array{FixedType::VportControl, FixedType::Vport},
    std::array{FixedType::LtypeControl, FixedType::Ltype},
    std::array{FixedType::LayerControl, FixedType::Layer},
    std::array{FixedType::StyleControl, FixedType::Style},
    std::array{FixedType::ViewControl, FixedType::View},
    std::array{FixedType::UcsControl, FixedType::Ucs},
    std::array{FixedType::AppidControl, FixedType::Appid},
    std::array{FixedType::DimstyleControl, FixedType::Dimstyle},
    std::array{FixedType::BlockControl, FixedType::BlockHeader},
};

/// Where an object that is not in OBJECTS is in the DXF.
struct Rank {
    std::size_t group{0};  ///< its table, the blocks or the entities
    std::size_t kind{0};   ///< the control object before its records
    std::size_t place{0};  ///< in the lists of the orders; the raw ones after

    friend auto operator<=>(const Rank&, const Rank&) = default;
};

constexpr std::size_t kBlocks = kTables.size();
constexpr std::size_t kEntities = kBlocks + 1;
constexpr std::size_t kUnordered = std::numeric_limits<std::size_t>::max();

/// The table of an object of TABLES, kTables.size() for another object.
Rank tableRank(std::uint16_t type) {
    for (std::size_t table = 0; table < kTables.size(); ++table) {
        const auto& kinds = kTables.at(table);
        for (std::size_t kind = 0; kind < kinds.size(); ++kind) {
            if (static_cast<std::uint16_t>(kinds.at(kind)) == type) {
                return {table, kind, kUnordered};
            }
        }
    }
    return {kTables.size(), 0, kUnordered};
}

class ObjectVisit {
public:
    ObjectVisit(const Drawing& drawing, const DxfDictionaryChildren& children)
        : m_drawing(drawing), m_children(children), m_visited(drawing.objects.size(), false) {
        for (const DrawingObject& object : drawing.objects) {
            if (!object.raw && object.row->section == DxfSection::Objects) {
                m_owned[object.decoded->common().owner.value].push_back(object.handle);
            }
        }
    }

    [[nodiscard]] std::vector<OrderedDxfObject> run() {
        pushRoot();
        pushOutside();
        // The queue grows while it is followed.
        std::size_t next = 0;
        while (next < m_queue.size()) {
            const auto entry = m_queue[next++];
            if (const auto* object = std::get_if<const DrawingObject*>(&entry)) {
                follow(**object);
                pushDxfChildren((*object)->handle);
            } else {
                pushDxfChildren(std::get<const DxfOnlyObject*>(entry)->entry.handle);
            }
        }

        // As with the DWG-only visit, unreferenced objects come last.
        for (std::size_t index = 0; index < m_visited.size(); ++index) {
            const auto& object = m_drawing.objects[index];
            if (!m_visited[index] && inObjects(object)) {
                m_queue.emplace_back(&object);
                pushDxfChildren(object.handle);
            }
        }
        // A synthesized extension dictionary can itself own synthetic
        // entries, even if its source was outside the root's visit.
        while (next < m_queue.size()) {
            const auto entry = m_queue[next++];
            if (const auto* created = std::get_if<const DxfOnlyObject*>(&entry)) {
                pushDxfChildren((*created)->entry.handle);
            }
        }
        std::erase_if(m_queue, [](const auto& entry) {
            const auto* object = std::get_if<const DrawingObject*>(&entry);
            return object != nullptr && !inObjects(**object);
        });
        return std::move(m_queue);
    }

private:
    /// True for a decoded object of OBJECTS.
    [[nodiscard]] static bool inObjects(const DrawingObject& object) {
        return !object.raw && object.row->section == DxfSection::Objects;
    }

    /// True for an object of TABLES, BLOCKS or ENTITIES, raw or not.
    [[nodiscard]] static bool isOutside(const DrawingObject& object) {
        return object.entity || tableRank(object.type).group < kTables.size();
    }

    /// True for a DICTIONARY, raw or not.
    [[nodiscard]] static bool isDictionary(const DrawingObject& object) {
        return object.type == static_cast<std::uint16_t>(FixedType::Dictionary);
    }

    void pushDxfChildren(std::uint64_t owner) {
        if (const auto children = m_children.find(owner); children != m_children.end()) {
            for (const auto& child : children->second) {
                m_queue.emplace_back(&child);
            }
        }
    }

    /// Adds an object to the queue, once. A raw one gives nothing to the
    /// DXF, but the objects it owns are visited at its place.
    void push(std::uint64_t handle) {
        const std::size_t index = m_drawing.find(handle);
        if (index < m_visited.size() && !m_visited[index] && !isOutside(m_drawing.objects[index])) {
            m_visited[index] = true;
            m_queue.emplace_back(&m_drawing.objects[index]);
        }
    }

    void pushOwned(std::uint64_t owner) {
        if (const auto owned = m_owned.find(owner); owned != m_owned.end()) {
            std::ranges::for_each(owned->second, [this](std::uint64_t handle) { push(handle); });
        }
    }

    /// The root dictionary is the one that the header names; if it names
    /// none, the first one that nothing owns.
    void pushRoot() {
        const std::size_t named = m_drawing.find(m_drawing.rootDictionary);
        if (named < m_drawing.objects.size() && isDictionary(m_drawing.objects[named])) {
            push(m_drawing.rootDictionary);
            return;
        }
        if (const auto owned = m_owned.find(0); owned != m_owned.end()) {
            for (const std::uint64_t handle : owned->second) {
                if (isDictionary(m_drawing.objects[m_drawing.find(handle)])) {
                    push(handle);
                    return;
                }
            }
        }
    }

    /// The objects that a table, a block or an entity owns: its extension
    /// dictionary. They tell their owner, which can be raw.
    void pushOutside() {
        std::map<std::size_t, std::size_t> places;  // of the owners, by position
        for (const auto& [owner, owned] : m_owned) {
            const std::size_t index = m_drawing.find(owner);
            if (index < m_visited.size() && isOutside(m_drawing.objects[index])) {
                places.emplace(index, kUnordered);
            }
        }
        if (places.empty()) {
            return;
        }
        std::size_t place = 0;
        const auto number = [this, &places, &place](const DrawingObject* object) {
            if (object != nullptr) {
                const auto index = static_cast<std::size_t>(object - m_drawing.objects.data());
                if (const auto found = places.find(index); found != places.end()) {
                    found->second = place;
                }
                ++place;
            }
        };
        for (const TableOrder& table : orderTables(m_drawing)) {
            std::ranges::for_each(table.records, number);
        }
        for (const BlockOrder& block : orderBlocks(m_drawing)) {
            number(block.frame.begin);
            std::ranges::for_each(block.entities, number);
            number(block.frame.end);
        }
        std::ranges::for_each(orderEntities(m_drawing), number);

        std::vector<std::tuple<Rank, std::size_t>> owners;
        for (const auto& [index, position] : places) {
            const DrawingObject& object = m_drawing.objects[index];
            Rank rank = tableRank(object.type);
            if (object.entity) {
                const bool space =
                    object.place == Place::ModelSpace || object.place == Place::PaperSpace;
                const bool frame = object.type == static_cast<std::uint16_t>(FixedType::Block) ||
                                   object.type == static_cast<std::uint16_t>(FixedType::Endblk);
                rank.group = space && !frame ? kEntities : kBlocks;
            }
            rank.place = position;
            owners.emplace_back(rank, index);
        }
        std::ranges::sort(owners);
        for (const auto& [rank, index] : owners) {
            pushOwned(m_drawing.objects[index].handle);
        }
    }

    void follow(const DrawingObject& object) {
        if (!object.raw) {
            const CommonObject& common = object.decoded->common();
            if (!common.noXdictionary) {
                push(common.xdictionary.value);
            }
            if (const auto listed = object.decoded->listed()) {
                std::ranges::for_each(*listed, [this](std::uint64_t handle) { push(handle); });
                return;
            }
        }
        pushOwned(object.handle);
    }

    const Drawing& m_drawing;
    const DxfDictionaryChildren& m_children;
    std::vector<bool> m_visited;  ///< by position in Drawing::objects
    std::vector<OrderedDxfObject> m_queue;
    /// The decoded objects of OBJECTS by owner, in handle order.
    std::map<std::uint64_t, std::vector<std::uint64_t>> m_owned;
};

}  // namespace

std::vector<const DrawingObject*> orderObjects(const Drawing& drawing) {
    std::vector<const DrawingObject*> result;
    for (const auto& entry : orderObjects(drawing, {})) {
        result.push_back(std::get<const DrawingObject*>(entry));
    }
    return result;
}

std::vector<OrderedDxfObject> orderObjects(const Drawing& drawing,
                                           const DxfDictionaryChildren& children) {
    return ObjectVisit{drawing, children}.run();
}

}  // namespace tg::io::dwg
