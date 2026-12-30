// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/dwg_source.hpp"
#include "tg/core/entity_id.hpp"
#include "tg/core/entity_record.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/spline.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tg::io {

/// What a DWG gives the assembler beside its DXF groups
/// (docs/tappe/0.8.3/PT10-read-dwg.md, points 1.4 and 1.5).
struct DwgAssembly {
    /// An entity of ENTITIES kept only as bits: one for each entity item, an
    /// INSERT with its ATTRIB and SEQEND being one.
    struct RawItem {
        core::EntityId id;
        std::string type;
        /// The handle of the first entity with groups that follows it in
        /// ENTITIES; 0 when none does.
        std::uint64_t next{0};
    };

    std::vector<RawItem> rawItems;  ///< in the order of ENTITIES
    /// The splines with their fit data, which the groups may leave out, by
    /// handle.
    std::unordered_map<std::uint64_t, core::Spline> splines;
    /// The layers of the entities kept only as bits, by the BLOCK_RECORD that
    /// contains them directly: they go to its definition, or to the
    /// dimension that takes the block; those left go to source.rawDwgLayers.
    std::map<std::uint64_t, std::vector<core::LayerId>> rawLayers;
    core::DwgSource source;  ///< goes in core::RawDrawing::dwg
    /// Filled by readDrawing(), by handle: the dimensions of the block
    /// definitions as it reads those of ENTITIES, with the graphics of their
    /// blocks *D…. In the document they stay unhandled
    /// (docs/tappe/0.8/PT25-quote-dxf.md): this is for who takes a definition
    /// out of the drawing, where those blocks stay
    /// (docs/tappe/0.8.3/PT28-insert-dwg.md). Not here: a dimension that would
    /// stay unhandled in ENTITIES too.
    std::unordered_map<std::uint64_t, core::EntityRecord> blockDimensions;
};

/// Assembles the drawing of the groups of a DXF. `bytes` is the text they
/// were read from, to refuse data after EOF. `dwg` is for the groups of a
/// DWG, which have no text (`bytes` is empty) and whose lines are 0: it is
/// used up, but for its blockDimensions; nullptr for a DXF.
[[nodiscard]] Result<ReadResult> readDrawing(const GroupFile& file, std::string_view bytes,
                                             DwgAssembly* dwg = nullptr);

/// Gives a handled spline of a DWG, just read from its groups, the fit data
/// of dwg.splines under the handle `id`: fit points, tangents, fit tolerance
/// and the bits of group 70 of the method and of the knots, with
/// fitByTecnigrafo off. Knots, control points, the other properties and the
/// extras stay those of the groups. Nothing for another entity.
void takeFitData(core::EntityRecord& record, core::EntityId id, const DwgAssembly& dwg);

}  // namespace tg::io
