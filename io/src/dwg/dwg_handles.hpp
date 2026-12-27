// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgHandleReader.cs,
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.cs (getEntityType) and
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgStreamReaderBase.cs
// (SetPositionByFlag, applyFlagToPosition).
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).

#pragma once

#include "dwg_bits.hpp"
#include "dwg_classes.hpp"
#include "dwg_io.hpp"
#include "tg/io/result.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The handle map of a DWG file (AcDb:Handles) and the frame of every object
// of AcDb:AcDbObjects, whatever its type. Internal to io.
namespace tg::io::dwg {

/// Where the object with this handle begins in AcDb:AcDbObjects, in bytes.
struct HandleMapEntry {
    std::uint64_t handle{0};
    std::uint64_t position{0};

    friend bool operator==(const HandleMapEntry&, const HandleMapEntry&) = default;
};

/// Reads the AcDb:Handles section, decompressed; objectsSize is the size of
/// the AcDb:AcDbObjects section. The entries are in handle order.
///
/// A block with a wrong size or CRC, a missing last block, the handle 0, a
/// handle given twice and a position outside AcDb:AcDbObjects are Malformed,
/// with line 0: "damaged DWG file: the handle map is damaged".
[[nodiscard]] Result<std::vector<HandleMapEntry>> readHandleMap(
    std::span<const std::uint8_t> section, std::size_t objectsSize);

/// The two streams that share the bits before the handles, in an object and
/// in the sections of 2007 and later.
struct DataAndStrings {
    BitReader data;     ///< from the first bit to the strings
    BitReader strings;  ///< empty if there are none
};

/// Splits the bits from begin to end (exclusive): the last one says whether
/// there are strings, and before it is their size, in one or two words.
/// std::nullopt if there is no bit, or if the strings begin before begin.
/// Precondition: begin <= end <= bytes.size() * 8.
[[nodiscard]] std::optional<DataAndStrings> splitStrings(std::span<const std::uint8_t> bytes,
                                                         std::size_t begin, std::size_t end);

/// The frame of an object, over borrowed bytes.
struct ObjectStreams {
    std::uint16_t type{0};      ///< fixed (FixedType), or the number of a class
    std::uint64_t dataBits{0};  ///< the bits before the handles: data and strings
    BitReader data;             ///< after the type
    BitReader strings;
    /// Whole handles: the bits that pad the object to a byte, which AutoCAD
    /// sets to 1, are left out, since recodeObject() does not write them.
    BitReader handles;
    ObjectBits bits;  ///< the same three streams, for recodeObject()
};

/// Reads the frame of one object from its bytes as stored: its size, the size
/// of its handles, its bits and its CRC, and nothing after. The handle is
/// only for the message.
///
/// A frame that does not fit the bytes, or with a wrong CRC, is Malformed,
/// with line 0: "damaged DWG file: object <handle> is damaged", the handle
/// in hexadecimal as in the DXF.
[[nodiscard]] Result<ObjectStreams> readObjectStreams(std::span<const std::uint8_t> bytes,
                                                      std::uint64_t handle);

/// One object of the handle map as stored: what core::DwgObject keeps
/// (docs/tappe/0.8.3/PT3-bit-nel-documento.md), without its DXF name.
struct StoredObject {
    std::uint64_t handle{0};
    std::uint16_t type{0};            ///< its DXF name is in StoredObjects::dxfNames
    std::vector<std::uint8_t> bytes;  ///< from its size to its CRC
    std::uint64_t dataBits{0};        ///< ObjectStreams::dataBits

    friend bool operator==(const StoredObject&, const StoredObject&) = default;
};

/// The objects of a file.
struct StoredObjects {
    std::vector<StoredObject> objects;  ///< in the order of the map
    /// The DXF name of every type in objects: the one of the fixed type or of
    /// the class, "UNKNOWN_<type>" for a type that has neither. Once for each
    /// type and not for each object: the file gives the name of a class once,
    /// of any length, and many small objects would multiply its memory.
    std::map<std::uint16_t, std::string> dxfNames;

    friend bool operator==(const StoredObjects&, const StoredObjects&) = default;
};

/// Every object of the map; section is AcDb:AcDbObjects, decompressed.
///
/// A damaged object is an error, as in readObjectStreams(), for the first one
/// in the section; an unknown type is not. Two objects that share bytes are
/// Malformed, with line 0: "damaged DWG file: the handle map is damaged", so
/// the objects together are never larger than the section. The same goes for a
/// map with more entries than the objects that fit in the section, refused
/// before taking memory for them.
[[nodiscard]] Result<StoredObjects> readObjects(std::span<const std::uint8_t> section,
                                                std::span<const HandleMapEntry> map,
                                                std::span<const DwgClass> classes);

}  // namespace tg::io::dwg
