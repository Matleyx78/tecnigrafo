// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/edit/layer_rules.hpp"

#include <algorithm>
#include <optional>
#include <variant>
#include <vector>

namespace tg::edit {
namespace {

// XDATA starts at 1001 and ends with the entity, not at an arbitrary group.
// A group 8 within XDATA must not be treated as the entity's layer.
bool mentions(const core::RawGroups& groups, std::string_view name, bool layerGroups,
              bool otherGroups) {
    bool extended = false;
    for (const core::RawGroup& group : groups) {
        if (group.code == 0) {
            extended = false;
        } else if (group.code == 1001) {
            extended = true;
        }
        const bool layerGroup = layerGroups && group.code == 8 && !extended;
        if ((otherGroups != layerGroup) && core::sameTableName(group.value, name)) {
            return true;
        }
    }
    return false;
}

bool listsLayer(const std::vector<core::LayerId>& layers, core::LayerId id) {
    return std::ranges::find(layers, id) != layers.end();
}

/// True when an entity of a DWG kept only as bits is on layer `id`: the
/// lists of the drawing, of the block definitions and of the graphics of the
/// dimensions, in model space and in the blocks (PT3 of the 0.8.3, point 2).
/// They hold identifiers, so a rename changes nothing (docs/adr/0023,
/// point 5).
bool usedByDwgBits(const core::Document& doc, core::LayerId id) {
    const auto dimensionUses = [id](const core::EntityRecord& record) {
        const auto* dimension = std::get_if<core::Dimension>(&record.entity);
        return dimension != nullptr && listsLayer(dimension->rawDwgLayers, id);
    };
    const std::optional<core::DwgSource>& dwg = doc.raw().dwg;
    if (dwg.has_value() && listsLayer(dwg->rawDwgLayers, id)) {
        return true;
    }
    if (std::ranges::any_of(doc.entities(), dimensionUses)) {
        return true;
    }
    return std::ranges::any_of(doc.blocks().definitions(),
                               [id, &dimensionUses](const core::BlockDefinition& definition) {
                                   return listsLayer(definition.rawDwgLayers, id) ||
                                          std::ranges::any_of(definition.entities, dimensionUses);
                               });
}

bool extrasMention(const core::EntityExtras& extras, std::string_view name) {
    return mentions(extras.beforeEntity, name, false, true) ||
           mentions(extras.common, name, false, true) ||
           mentions(extras.specific, name, false, true) ||
           mentions(extras.placement, name, false, true) ||
           mentions(extras.extended, name, false, true);
}

}  // namespace

LayerProblem checkNewLayer(const core::Document& doc, std::string_view name) {
    if (!core::isValidTableName(name)) {
        return LayerProblem::InvalidName;
    }
    return doc.findLayer(name) != nullptr ? LayerProblem::NameInUse : LayerProblem::None;
}

LayerProblem checkRename(const core::Document& doc, core::LayerId id, std::string_view newName) {
    if (doc.layer(id) == nullptr) {
        return LayerProblem::NotFound;
    }
    if (id == doc.layerZero()) {
        return LayerProblem::LayerZero;
    }
    if (!core::isValidTableName(newName)) {
        return LayerProblem::InvalidName;
    }
    const core::Layer* other = doc.findLayer(newName);
    return other != nullptr && other->id != id ? LayerProblem::NameInUse : LayerProblem::None;
}

LayerProblem checkRemove(const core::Document& doc, core::LayerId id) {
    const core::Layer* layer = doc.layer(id);
    if (layer == nullptr) {
        return LayerProblem::NotFound;
    }
    if (id == doc.layerZero()) {
        return LayerProblem::LayerZero;
    }
    if (id == doc.current().layer) {
        return LayerProblem::Current;
    }
    if (std::ranges::any_of(doc.entities(), [id](const core::EntityRecord& entity) {
            return entity.properties.layer == id;
        })) {
        return LayerProblem::InUse;
    }
    for (const core::RawEntity& entity : doc.rawEntities()) {
        if (mentions(entity.groups, layer->name, true, false)) {
            return LayerProblem::InUse;
        }
    }
    if (usedByDwgBits(doc, id)) {
        return LayerProblem::InUse;
    }
    for (const core::RawSection& section : doc.raw().sections) {
        if (core::sameTableName(section.name, "BLOCKS") &&
            mentions(section.groups, layer->name, true, false)) {
            return LayerProblem::InUse;
        }
    }
    return LayerProblem::None;
}

LayerProblem checkFreeze(const core::Document& doc, core::LayerId id) {
    if (doc.layer(id) == nullptr) {
        return LayerProblem::NotFound;
    }
    return id == doc.current().layer ? LayerProblem::Current : LayerProblem::None;
}

bool namedInOtherUnhandledData(const core::Document& doc, core::LayerId id) {
    const core::Layer* layer = doc.layer(id);
    if (layer == nullptr) {
        return false;
    }
    const std::string_view name = layer->name;
    for (const core::RawSection& section : doc.raw().sections) {
        if (mentions(section.groups, name, core::sameTableName(section.name, "BLOCKS"), true)) {
            return true;
        }
    }
    for (const core::RawEntity& entity : doc.rawEntities()) {
        if (mentions(entity.groups, name, true, true)) {
            return true;
        }
    }
    for (const core::EntityRecord& entity : doc.entities()) {
        if (extrasMention(entity.extras, name)) {
            return true;
        }
    }
    for (const core::Layer& record : doc.layers()) {
        if (mentions(record.extras, name, false, true)) {
            return true;
        }
    }
    return std::ranges::any_of(doc.linetypes(), [name](const core::Linetype& record) {
        return mentions(record.extras, name, false, true);
    });
}

}  // namespace tg::edit
