// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "dwg_header.hpp"
#include "dwg_io.hpp"
#include "dwg_order.hpp"
#include "dwg_types.hpp"
#include "tg/core/dwg_source.hpp"
#include "tg/core/entity_record.hpp"
#include "tg/io/dwg.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"
#include "tg/io/result.hpp"

#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// The DWG reader (docs/adr/0062, point 4;
// docs/tappe/0.8.3/PT10-read-dwg.md): from the bits to the DXF groups of the
// whole drawing, which the assembler of readDxf() turns into a document.
// Internal to io: for the insertion of a file as a block (PT28) and for the
// time bench (PT30).
namespace tg::io::dwg {

/// A raw DWG entity, kept only as bits or without groups.
struct RawDwgEntity {
    std::uint64_t handle{0};
    std::string dxfName;

    friend bool operator==(const RawDwgEntity&, const RawDwgEntity&) = default;
};

/// The time of each step of readDwg, for the bench (PT30).
struct DwgTimes {
    std::chrono::nanoseconds container{0};  ///< the container, the classes and the objects
    std::chrono::nanoseconds decoding{0};   ///< the bits of the objects
    std::chrono::nanoseconds groups{0};     ///< the DXF groups, in their order
    std::chrono::nanoseconds assembly{0};   ///< the document
};

/// What readDwg reads, with what io needs beyond the document.
struct DwgRead {
    ReadResult result;  ///< what readDwg() returns
    GroupFile groups;   ///< the DXF groups of point 1.3, in AutoCAD's order; every line is 0
    /// The raw entities by the handle of the block record that owns them
    /// (*Model_Space, *Paper_Space, a layout or a block, including a *D
    /// record after its graphics move to the dimension), in their order;
    /// one entry per entity item (an entire INSERT sequence counts
    /// as its INSERT), key 0 for unknown ownership (point 1.5).
    std::map<std::uint64_t, std::vector<RawDwgEntity>> rawByOwner;
    /// Where the reader placed the entities of rawByOwner, by handle: those
    /// of the model space, and those that nothing places. The key does not
    /// tell it when the record of a space cannot be read: its name is not in
    /// the groups and, if nothing else names the record, the key is 0.
    std::unordered_set<std::uint64_t> rawInModelSpace;
    std::unordered_set<std::uint64_t> rawUnplaced;
    /// The dimensions of the block definitions with their graphics, by handle
    /// (DwgAssembly::blockDimensions).
    std::unordered_map<std::uint64_t, core::EntityRecord> blockDimensions;
    DwgTimes times;
};

/// What `read`, a function that gives a Result<T>, gives, or TooLarge when
/// the memory ends: no exception leaves the function (PT10, point 7). The
/// error is ready before `read` begins, since there may be no memory left for
/// its message afterwards.
template <class T, class Read>
[[nodiscard]] Result<T> withinMemory(const Read& read) {
    try {
        Error tooLarge{Error::Kind::TooLarge, 0, "the DWG file is too large"};
        try {
            return read();
        } catch (const std::exception&) {
            return Result<T>{std::move(tooLarge)};
        }
    } catch (const std::exception&) {
        // Not even that message: this one is short enough for a std::string
        // to hold it without memory of its own.
        return Error{Error::Kind::TooLarge, 0, "out of memory"};
    }
}

/// Reads a DWG 2010, 2013 or 2018. The errors are those of the container
/// (dwg_container.hpp), of the classes and of the handles (dwg_classes.hpp,
/// dwg_handles.hpp); a section that is missing is Malformed, "damaged DWG
/// file: section <name> is missing". An object that cannot be read is not an
/// error: it stays raw, with a warning. No exception leaves the function.
[[nodiscard]] Result<DwgRead> readDwgFull(std::string_view bytes);

/// The same with the decoded types `types`, which the tests give.
[[nodiscard]] Result<DwgRead> readDwgFull(std::string_view bytes,
                                          std::span<const ObjectType> types);

/// Where the reader placed an entity that the document keeps only as bits.
struct RawPlace {
    /// The entity that the document lists for it: itself, or the INSERT that
    /// it is a member of.
    std::uint64_t item{0};
    Place place{Place::Unknown};
    std::uint64_t blockRecord{0};  ///< the BLOCK_RECORD of its place, 0 if unknown
};

/// The places of the entities of `source` kept only as bits, by handle,
/// without BLOCK and ENDBLK. They are those of readDwg(), which come from the
/// lists of the blocks too and not only from the data of the entities, which
/// may be unreadable. An edit of the drawing does not change them, since the
/// bits never change.
[[nodiscard]] std::unordered_map<std::uint64_t, RawPlace> rawPlaces(const core::DwgSource& source);

/// A decoded object of a drawing.
struct DecodedEntry {
    std::uint64_t handle{0};
    const ObjectType* type{nullptr};
    const DecodedObject* object{nullptr};
};

/// The decoded objects of a drawing, with what their DXF groups need.
struct DecodedDrawing {
    Version version{Version::AC1032};
    std::vector<DecodedEntry> objects;  ///< in handle order
    GroupsContext context;              ///< the one that gave the groups of readDwg()
    DwgHeader header;
};

/// Reads a DWG up to its groups and lends its decoded objects to `use`, for
/// rebuildDwg(). The errors are those of readDwgFull(), and `use` is not
/// called.
[[nodiscard]] std::optional<Error> withDecodedDrawing(
    std::string_view bytes, std::span<const ObjectType> registry,
    const std::function<void(const DecodedDrawing&)>& use);

/// tg::io::recodeDwg() with the decoded types `registry`. An object whose
/// bits cannot be read is left out; one that has no groups only because of a
/// name or of its sequence is not.
[[nodiscard]] Result<std::vector<RecodeDifference>> recodeDwg(std::string_view bytes,
                                                              std::span<const std::string> types,
                                                              std::span<const ObjectType> registry);

}  // namespace tg::io::dwg
