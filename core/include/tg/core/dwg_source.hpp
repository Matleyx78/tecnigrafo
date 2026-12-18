// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/entity_id.hpp"
#include "tg/core/layer.hpp"

#include <cstdint>
#include <string>
#include <vector>

// What a DWG brought and the model does not represent (docs/adr/0062,
// point 4; docs/tappe/0.8.3/PT3-bit-nel-documento.md). core keeps these bits
// and gives them back unchanged; it never interprets them, as the raw groups
// (docs/adr/0018, point 1). No command changes them, so they are not part of
// undo.
namespace tg::core {

/// One object of the handle map of a DWG, as read (docs/adr/0062, point 4).
struct DwgObject {
    EntityId handle;        ///< from the handle map
    std::uint16_t type{0};  ///< the object type of the DWG: fixed, or 500 + class index
    std::string dxfName;    ///< "LINE", "ACSH_BOX_CLASS"; the class name for a class type
    std::vector<std::uint8_t>
        bytes;  ///< the object as stored: from its size to its CRC, whole bytes
    std::uint64_t dataBits{
        0};               ///< the size in bits of its data and strings (R2010+: from the object)
    bool decoded{false};  ///< true when readDwg turned it into DXF groups

    friend bool operator==(const DwgObject&, const DwgObject&) = default;
};

/// A section of the file kept as bytes, decompressed, in file order.
struct DwgSection {
    std::string name;  ///< "AcDb:Preview", "AcDb:AcDsPrototype_1b", …
    std::vector<std::uint8_t> bytes;

    friend bool operator==(const DwgSection&, const DwgSection&) = default;
};

/// What a DWG brought, tied to the version read (docs/adr/0062, points 4 and 10).
struct DwgSource {
    std::string version;  ///< "AC1024", "AC1027" or "AC1032"
    std::uint8_t maintenanceVersion{0};
    std::vector<std::uint8_t> header;   ///< the AcDb:Header section, decompressed
    std::vector<std::uint8_t> classes;  ///< the AcDb:Classes section, decompressed
    std::vector<DwgObject> objects;     ///< every object of the handle map, in handle order
    std::vector<DwgSection> sections;   ///< the sections not decoded, in file order
    /// The layers of the entities kept only as bits outside block definitions
    /// and dimension graphics (model space, paper space, other layouts,
    /// unknown owner), one per entity, LayerId{} when unknown (PT3, point 2).
    std::vector<LayerId> rawDwgLayers;

    /// The object with this handle, or nullptr; binary search on objects.
    [[nodiscard]] const DwgObject* find(EntityId handle) const;

    friend bool operator==(const DwgSource&, const DwgSource&) = default;
};

}  // namespace tg::core
