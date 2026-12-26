// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// Ported from ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgClassesReader.cs and
// src/ACadSharp/IO/DXF/DxfStreamWriter/DxfClassesSectionWriter.cs.
// ACadSharp is Copyright (c) 2021 Albert Domenech, under the MIT License:
// see LICENSE.ACadSharp in this folder (docs/adr/0062, point 17).

#pragma once

#include "tg/core/raw_group.hpp"
#include "tg/io/result.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The classes of a DWG file (AcDb:Classes): the types of its objects that
// have no fixed number. Internal to io.
namespace tg::io::dwg {

/// One class of the file. The texts are UTF-8.
struct DwgClass {
    std::uint16_t number{0};  ///< the type of its objects, from kFirstClassType on
    std::string dxfName;      ///< "ACDBDICTIONARYWDFLT"
    std::string cppName;      ///< "AcDbDictionaryWithDefault"
    std::string application;  ///< "ObjectDBX Classes"
    std::uint16_t proxyFlags{0};
    bool wasProxy{false};  ///< the class was not loaded when the file was written
    bool isEntity{false};
    std::int32_t instanceCount{0};
    std::int32_t dwgVersion{0};
    std::int32_t maintenanceVersion{0};

    friend bool operator==(const DwgClass&, const DwgClass&) = default;
};

/// Reads the AcDb:Classes section, decompressed, of a file with this version
/// and maintenance version (Container). The classes keep the order of the
/// file.
///
/// A wrong sentinel, size or CRC, a class that ends beyond the data, and a
/// number below kFirstClassType or given twice are Malformed, with line 0:
/// "damaged DWG file: the classes section is damaged".
[[nodiscard]] Result<std::vector<DwgClass>> readClasses(std::span<const std::uint8_t> section,
                                                        std::string_view version,
                                                        std::uint8_t maintenanceVersion);

/// The CLASSES section of the DXF as AutoCAD writes it, in the order of the
/// classes, without the 0 SECTION / 2 CLASSES / 0 ENDSEC groups
/// (core::RawSection): the integers are padded as AutoCAD pads them, so the
/// groups are the ones readGroups() reads from its DXF.
[[nodiscard]] core::RawGroups classGroups(std::span<const DwgClass> classes);

}  // namespace tg::io::dwg
