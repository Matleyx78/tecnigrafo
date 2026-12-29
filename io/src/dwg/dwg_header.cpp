// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The numbers of the code pages follow LibreDWG 0.15 (a8f182c):
// src/codepages.h.
// Copyright (C) 2023-2025 Free Software Foundation, Inc. (GPL-3.0-or-later).
// Their DXF names follow the table in ezdxf 1.4.5 (84ae319):
// src/ezdxf/tools/codepage.py.
// Copyright (c) 2011-2018, Manfred Moitzi (MIT).
// The place of the variables that the twins do not have follows LibreDWG 0.15:
// src/header_variables_dxf.spec.
// Copyright (C) 2018-2025 Free Software Foundation, Inc. (GPL-3.0-or-later).
// The frame of the section is ported from ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgHeaderReader.cs.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#include "dwg_header.hpp"

#include "../dxf_entities.hpp"
#include "dwg_bits.hpp"
#include "dwg_crc.hpp"
#include "dwg_handles.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

constexpr std::string_view kWesternCodePage = "ANSI_1252";

// The DXF names of the code pages, each at the place of its number, which is
// the same in LibreDWG and ACadSharp (src/ACadSharp/CadUtils.cs). The names
// are those of the table in ezdxf, not the ones that LibreDWG writes
// ("CP850"), with the Windows pages in capitals as AutoCAD writes them.
// ISO 8859 has the hyphen of ACadSharp, where ezdxf has "iso8859_1". ezdxf
// gives no number to ANSI_1258. 0 is UTF-8 for LibreDWG and no code page for
// the other two: here it is a file that names none.
constexpr auto kCodePages = std::to_array<std::string_view>({
    kWesternCodePage,                                                           // 0
    "ascii",          "iso8859-1", "iso8859-2", "iso8859-3", "iso8859-4",       // 5
    "iso8859-5",      "iso8859-6", "iso8859-7", "iso8859-8", "iso8859-9",       // 10
    "dos437",         "dos850",    "dos852",    "dos855",    "dos857",          // 15
    "dos860",         "dos861",    "dos863",    "dos864",    "dos865",          // 20
    "dos869",         "dos932",    "mac-roman", "big5",      "ksc5601",         // 25
    "johab",          "dos866",    "ANSI_1250", "ANSI_1251", kWesternCodePage,  // 30
    "gb2312",         "ANSI_1253", "ANSI_1254", "ANSI_1255", "ANSI_1256",       // 35
    "ANSI_1257",      "ANSI_874",  "ANSI_932",  "ANSI_936",  "ANSI_949",        // 40
    "ANSI_950",       "ANSI_1361", "ANSI_1200", "ANSI_1258",                    // 44
});

/// A variable whose value is the name of a record.
struct RecordVariable {
    std::string_view name;
    std::string_view recordType;  ///< the DXF name of the record
};

// Every variable described with headerRecordName().
constexpr auto kRecordVariables = std::to_array<RecordVariable>({
    {"$CLAYER", "LAYER"},           {"$TEXTSTYLE", "STYLE"},     {"$CELTYPE", "LTYPE"},
    {"$DIMSTYLE", "DIMSTYLE"},      {"$CMLSTYLE", "MLINESTYLE"}, {"$PUCSNAME", "UCS"},
    {"$PUCSORTHOREF", "UCS"},       {"$PUCSBASE", "UCS"},        {"$UCSNAME", "UCS"},
    {"$UCSORTHOREF", "UCS"},        {"$UCSBASE", "UCS"},         {"$DIMTXSTY", "STYLE"},
    {"$DIMLDRBLK", "BLOCK_RECORD"}, {"$DIMBLK", "BLOCK_RECORD"}, {"$DIMBLK1", "BLOCK_RECORD"},
    {"$DIMBLK2", "BLOCK_RECORD"},   {"$DIMLTYPE", "LTYPE"},      {"$DIMLTEX1", "LTYPE"},
    {"$DIMLTEX2", "LTYPE"},
});

// The variables in the order of HEADER in the DXF files of AutoCAD: the twins
// dwg-*-2010-dxf, dwg-*-2013-dxf and dwg-*-2018-dxf all have this one, and
// those of 2010 lack only $REQUIREDVERSIONS. No twin has $DIMALTMZS,
// $DIMMZS, $CPSNID and $DRAGVS, which are here where LibreDWG writes them.
// $LASTSAVEDBY is not in AcDb:Header. $MEASUREMENT is in AcDb:Template.
constexpr auto kDxfOrder = std::to_array<std::string_view>({
    "$ACADVER",
    "$ACADMAINTVER",
    "$DWGCODEPAGE",
    "$LASTSAVEDBY",
    "$REQUIREDVERSIONS",
    "$INSBASE",
    "$EXTMIN",
    "$EXTMAX",
    "$LIMMIN",
    "$LIMMAX",
    "$ORTHOMODE",
    "$REGENMODE",
    "$FILLMODE",
    "$QTEXTMODE",
    "$MIRRTEXT",
    "$LTSCALE",
    "$ATTMODE",
    "$TEXTSIZE",
    "$TRACEWID",
    "$TEXTSTYLE",
    "$CLAYER",
    "$CELTYPE",
    "$CECOLOR",
    "$CELTSCALE",
    "$DISPSILH",
    "$DIMSCALE",
    "$DIMASZ",
    "$DIMEXO",
    "$DIMDLI",
    "$DIMRND",
    "$DIMDLE",
    "$DIMEXE",
    "$DIMTP",
    "$DIMTM",
    "$DIMTXT",
    "$DIMCEN",
    "$DIMTSZ",
    "$DIMTOL",
    "$DIMLIM",
    "$DIMTIH",
    "$DIMTOH",
    "$DIMSE1",
    "$DIMSE2",
    "$DIMTAD",
    "$DIMZIN",
    "$DIMBLK",
    "$DIMASO",
    "$DIMSHO",
    "$DIMPOST",
    "$DIMAPOST",
    "$DIMALTMZS",
    "$DIMMZS",
    "$DIMALT",
    "$DIMALTD",
    "$DIMALTF",
    "$DIMLFAC",
    "$DIMTOFL",
    "$DIMTVP",
    "$DIMTIX",
    "$DIMSOXD",
    "$DIMSAH",
    "$DIMBLK1",
    "$DIMBLK2",
    "$DIMSTYLE",
    "$DIMCLRD",
    "$DIMCLRE",
    "$DIMCLRT",
    "$DIMTFAC",
    "$DIMGAP",
    "$DIMJUST",
    "$DIMSD1",
    "$DIMSD2",
    "$DIMTOLJ",
    "$DIMTZIN",
    "$DIMALTZ",
    "$DIMALTTZ",
    "$DIMUPT",
    "$DIMDEC",
    "$DIMTDEC",
    "$DIMALTU",
    "$DIMALTTD",
    "$DIMTXSTY",
    "$DIMAUNIT",
    "$DIMADEC",
    "$DIMALTRND",
    "$DIMAZIN",
    "$DIMDSEP",
    "$DIMATFIT",
    "$DIMFRAC",
    "$DIMLDRBLK",
    "$DIMLUNIT",
    "$DIMLWD",
    "$DIMLWE",
    "$DIMTMOVE",
    "$DIMFXL",
    "$DIMFXLON",
    "$DIMJOGANG",
    "$DIMTFILL",
    "$DIMTFILLCLR",
    "$DIMARCSYM",
    "$DIMLTYPE",
    "$DIMLTEX1",
    "$DIMLTEX2",
    "$DIMTXTDIRECTION",
    "$LUNITS",
    "$LUPREC",
    "$SKETCHINC",
    "$FILLETRAD",
    "$AUNITS",
    "$AUPREC",
    "$MENU",
    "$ELEVATION",
    "$PELEVATION",
    "$THICKNESS",
    "$LIMCHECK",
    "$CHAMFERA",
    "$CHAMFERB",
    "$CHAMFERC",
    "$CHAMFERD",
    "$SKPOLY",
    "$TDCREATE",
    "$TDUCREATE",
    "$TDUPDATE",
    "$TDUUPDATE",
    "$TDINDWG",
    "$TDUSRTIMER",
    "$USRTIMER",
    "$ANGBASE",
    "$ANGDIR",
    "$PDMODE",
    "$PDSIZE",
    "$PLINEWID",
    "$SPLFRAME",
    "$SPLINETYPE",
    "$SPLINESEGS",
    "$HANDSEED",
    "$SURFTAB1",
    "$SURFTAB2",
    "$SURFTYPE",
    "$SURFU",
    "$SURFV",
    "$UCSBASE",
    "$UCSNAME",
    "$UCSORG",
    "$UCSXDIR",
    "$UCSYDIR",
    "$UCSORTHOREF",
    "$UCSORTHOVIEW",
    "$UCSORGTOP",
    "$UCSORGBOTTOM",
    "$UCSORGLEFT",
    "$UCSORGRIGHT",
    "$UCSORGFRONT",
    "$UCSORGBACK",
    "$PUCSBASE",
    "$PUCSNAME",
    "$PUCSORG",
    "$PUCSXDIR",
    "$PUCSYDIR",
    "$PUCSORTHOREF",
    "$PUCSORTHOVIEW",
    "$PUCSORGTOP",
    "$PUCSORGBOTTOM",
    "$PUCSORGLEFT",
    "$PUCSORGRIGHT",
    "$PUCSORGFRONT",
    "$PUCSORGBACK",
    "$USERI1",
    "$USERI2",
    "$USERI3",
    "$USERI4",
    "$USERI5",
    "$USERR1",
    "$USERR2",
    "$USERR3",
    "$USERR4",
    "$USERR5",
    "$WORLDVIEW",
    "$SHADEDGE",
    "$SHADEDIF",
    "$TILEMODE",
    "$MAXACTVP",
    "$PINSBASE",
    "$PLIMCHECK",
    "$PEXTMIN",
    "$PEXTMAX",
    "$PLIMMIN",
    "$PLIMMAX",
    "$UNITMODE",
    "$VISRETAIN",
    "$PLINEGEN",
    "$PSLTSCALE",
    "$TREEDEPTH",
    "$CMLSTYLE",
    "$CMLJUST",
    "$CMLSCALE",
    "$PROXYGRAPHICS",
    "$MEASUREMENT",
    "$CELWEIGHT",
    "$ENDCAPS",
    "$JOINSTYLE",
    "$LWDISPLAY",
    "$INSUNITS",
    "$HYPERLINKBASE",
    "$STYLESHEET",
    "$XEDIT",
    "$CEPSNTYPE",
    "$CPSNID",
    "$PSTYLEMODE",
    "$FINGERPRINTGUID",
    "$VERSIONGUID",
    "$EXTNAMES",
    "$PSVPSCALE",
    "$OLESTARTUP",
    "$SORTENTS",
    "$INDEXCTL",
    "$HIDETEXT",
    "$XCLIPFRAME",
    "$HALOGAP",
    "$OBSCOLOR",
    "$OBSLTYPE",
    "$INTERSECTIONDISPLAY",
    "$INTERSECTIONCOLOR",
    "$DIMASSOC",
    "$PROJECTNAME",
    "$CAMERADISPLAY",
    "$LENSLENGTH",
    "$CAMERAHEIGHT",
    "$STEPSPERSEC",
    "$STEPSIZE",
    "$3DDWFPREC",
    "$PSOLWIDTH",
    "$PSOLHEIGHT",
    "$LOFTANG1",
    "$LOFTANG2",
    "$LOFTMAG1",
    "$LOFTMAG2",
    "$LOFTPARAM",
    "$LOFTNORMALS",
    "$LATITUDE",
    "$LONGITUDE",
    "$NORTHDIRECTION",
    "$TIMEZONE",
    "$LIGHTGLYPHDISPLAY",
    "$TILEMODELIGHTSYNCH",
    "$CMATERIAL",
    "$SOLIDHIST",
    "$SHOWHIST",
    "$DWFFRAME",
    "$DGNFRAME",
    "$REALWORLDSCALE",
    "$INTERFERECOLOR",
    "$INTERFEREOBJVS",
    "$INTERFEREVPVS",
    "$DRAGVS",
    "$CSHADOW",
    "$SHADOWPLANELOCATION",
});

constexpr std::string_view kDamagedPrefix = "damaged DWG file: ";
constexpr std::size_t kByteBits = 8;
constexpr std::size_t kCrcSize = 2;
constexpr std::uint16_t kCrcSeed = 0xC0C1;

constexpr Sentinel kStartSentinel{0xCF, 0x7B, 0x1F, 0x23, 0xFD, 0xDE, 0x38, 0xA9,
                                  0x5F, 0x7C, 0x68, 0xB8, 0x4E, 0x6D, 0x33, 0x5F};

constexpr Sentinel kEndSentinel{0x30, 0x84, 0xE0, 0xDC, 0x02, 0x21, 0xC7, 0x56,
                                0xA0, 0x83, 0x97, 0x47, 0xB1, 0x92, 0xCC, 0xA0};

// In 2010 and 2013 the size has its high 32 bits only after this maintenance
// version; in 2018 always.
constexpr std::uint8_t kLastShortSizeMaintenance = 3;

// The last handle that new objects can come after, as in the handle map
// (dwg_read.cpp).
constexpr auto kHighestHandle =
    static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());

Error damagedHeader() {
    return {Error::Kind::Malformed, 0,
            std::string{kDamagedPrefix}.append("the header section is damaged")};
}

// AcDb:Template stores an optional UTF-16 description and a raw short
// (LibreDWG 0.15, src/template.spec; Copyright (C) 2020, 2023 FSF).
std::optional<std::int16_t> readMeasurement(const Container& container) {
    const Section* section = container.section("AcDb:Template");
    if (section == nullptr) {
        return std::nullopt;
    }
    BitReader reader{section->bytes};
    const auto length = reader.readRS();
    if (!length.ok()) {
        return std::nullopt;
    }
    constexpr std::size_t kCodeUnitBits = 16;
    const std::size_t descriptionBits = static_cast<std::uint16_t>(length.value()) * kCodeUnitBits;
    if (descriptionBits > reader.remaining()) {
        return std::nullopt;
    }
    BitReader measurement{section->bytes, reader.position() + descriptionBits};
    const auto value = measurement.readRS();
    return value.ok() ? std::optional{value.value()} : std::nullopt;
}

void spellCurrentMlineStyle(core::RawGroups& groups) {
    // The built-in record is STANDARD; AutoCAD writes Standard in HEADER.
    const auto variable = std::ranges::find(groups, core::RawGroup{kVariableName, "$CMLSTYLE"});
    if (variable != groups.end()) {
        const auto value = std::next(variable);
        if (value != groups.end() && *value == core::RawGroup{2, "STANDARD"}) {
            value->value = "Standard";
        }
    }
}

std::size_t dxfPlace(std::string_view name) {
    return static_cast<std::size_t>(std::ranges::find(kDxfOrder, name) - kDxfOrder.begin());
}

/// The type of the record that `variable` names.
std::string_view recordTypeOf(std::string_view variable) {
    for (const auto& [name, recordType] : kRecordVariables) {
        if (name == variable) {
            return recordType;
        }
    }
    return "record";  // never: kRecordVariables has them all
}

/// The names of the variables, in the order of the groups.
std::vector<std::string> variableNames(const core::RawGroups& groups) {
    std::vector<std::string> names;
    for (const auto& group : groups) {
        if (group.code == kVariableName) {
            names.push_back(group.value);
        }
    }
    return names;
}

/// The variables left out of `described`, which gives only the records they
/// name: those that the same header has when every name can be read.
std::vector<UnreadableVariable> unreadableVariables(const HeaderVars& variables, Version format,
                                                    const DescribedGroups& described,
                                                    GroupsContext context) {
    std::vector<UnreadableVariable> unreadable;
    if (described.droppedUnits.empty()) {
        return unreadable;
    }
    context.nameOf = [](std::uint64_t /*handle*/) {
        return std::optional{std::string{}};
    };
    const auto all = variableNames(objectGroups(variables, format, std::move(context)).groups);
    const auto given = variableNames(described.groups);
    std::size_t next = 0;
    for (const auto& name : all) {
        if (next < given.size() && given[next] == name) {
            ++next;
        } else {
            unreadable.push_back(
                {name, recordTypeOf(name), described.droppedUnits.at(unreadable.size())});
        }
    }
    return unreadable;
}

}  // namespace

std::string_view codePageName(std::uint16_t number) {
    return number < kCodePages.size() ? kCodePages.at(number) : kWesternCodePage;
}

Result<HeaderVars> readHeaderVars(std::span<const std::uint8_t> section, Version version,
                                  std::uint8_t maintenanceVersion) {
    BitReader reader{section};
    const auto start = reader.readSN();
    if (!start.ok() || start.value() != kStartSentinel) {
        return damagedHeader();
    }
    const std::size_t crcBegin = reader.position() / kByteBits;
    const auto size = reader.readRL();
    if (!size.ok()) {
        return damagedHeader();
    }
    if (version == Version::AC1032 || maintenanceVersion > kLastShortSizeMaintenance) {
        const auto highSize = reader.readRL();
        if (!highSize.ok() || highSize.value() != 0) {
            return damagedHeader();
        }
    }
    const std::size_t begin = reader.position();
    const std::size_t dataSize = static_cast<std::uint32_t>(size.value());
    const std::size_t left = section.size() - begin / kByteBits;
    if (left < kCrcSize + kEndSentinel.size() ||
        dataSize != left - kCrcSize - kEndSentinel.size()) {
        return damagedHeader();
    }
    const std::size_t end = begin + dataSize * kByteBits;
    BitReader tail{section, end};
    const auto crc = tail.readRS();
    const auto sentinel = tail.readSN();
    if (!crc.ok() || !sentinel.ok() || sentinel.value() != kEndSentinel ||
        !checkCrc16(section.subspan(crcBegin, end / kByteBits - crcBegin), kCrcSeed,
                    static_cast<std::uint16_t>(crc.value()))) {
        return damagedHeader();
    }
    // The size in bits of data and strings counts its own 32 bits; the
    // handles come after them.
    const auto bits = reader.readRL();
    if (!bits.ok()) {
        return damagedHeader();
    }
    const std::uint64_t bitSize = static_cast<std::uint32_t>(bits.value());
    if (bitSize > end - begin || begin + bitSize < reader.position()) {
        return damagedHeader();
    }
    const std::size_t handlesBegin = begin + static_cast<std::size_t>(bitSize);
    auto streams = splitStrings(section, reader.position(), handlesBegin);
    if (!streams) {
        return damagedHeader();
    }
    BitReader handles{section, handlesBegin, end};
    auto first = decodeObject<HeaderVarsA>(version, 0, streams->data, streams->strings, handles);
    if (!first.ok()) {
        return first.error();
    }
    HeaderVars vars;
    vars.first = std::move(first).value();
    // Read apart: a failure here must not lose the variables.
    const auto root =
        decodeObject<HeaderRootHandles>(version, 0, streams->data, streams->strings, handles);
    vars.second.reset();
    if (!root.ok()) {
        return vars;
    }
    vars.root = root.value();
    auto second = decodeObject<HeaderVarsB>(version, 0, streams->data, streams->strings, handles);
    if (!second.ok() || streams->data.remaining() != 0 || streams->strings.remaining() != 0) {
        return vars;
    }
    // AutoCAD includes opaque bytes after the last handle, before the CRC.
    while (handles.remaining() >= kByteBits) {
        const auto byte = handles.readRC();
        if (!byte.ok()) {
            return vars;
        }
        vars.handleTail.writeRC(byte.value());
    }
    while (handles.remaining() != 0) {
        const auto bit = handles.readB();
        if (!bit.ok()) {
            return vars;
        }
        vars.handleTail.writeB(bit.value());
    }
    vars.second = std::move(second).value();
    return vars;
}

DwgHeader readHeader(const Container& container, Version format, std::uint64_t highestHandle) {
    assert(highestHandle <= kHighestHandle);
    DwgHeader header;
    header.version = container.version;
    header.format = format;
    header.acadMaintenanceVersion = container.acadMaintenanceVersion;
    header.codePage = codePageName(container.codePage);
    header.handleSeed = highestHandle + 1;
    header.measurement = readMeasurement(container);
    const Section* section = container.section("AcDb:Header");
    if (section == nullptr) {
        return header;  // never: readDwg() refuses the file for this
    }
    auto variables = readHeaderVars(section->bytes, format, container.maintenanceVersion);
    if (!variables.ok()) {
        std::string_view reason = variables.error().message;
        if (reason.starts_with(kDamagedPrefix)) {
            reason.remove_prefix(kDamagedPrefix.size());
        }
        header.unreadable = reason;
        return header;
    }
    header.variables = std::move(variables).value();
    if (!header.variables->second) {
        header.unreadable = "the second part of the header section is damaged";
    }
    // The seed of a damaged file may be the handle of an object, or too high
    // to be a handle.
    const std::uint64_t seed = header.variables->first.handseed.value;
    if (seed <= kHighestHandle) {
        header.handleSeed = std::max(header.handleSeed, seed);
    }
    return header;
}

HeaderGroups headerGroups(const DwgHeader& header, const GroupsContext& context) {
    // AutoCAD writes the maintenance version as a 32-bit integer since 2018.
    constexpr std::int16_t kShortMaintenance = 70;
    constexpr std::int16_t kLongMaintenance = 90;
    HeaderGroups result;
    result.groups = {
        {kVariableName, "$ACADVER"},
        {1, header.version},
        {kVariableName, "$ACADMAINTVER"},
        {header.format == Version::AC1032 ? kLongMaintenance : kShortMaintenance,
         std::to_string(header.acadMaintenanceVersion)},
        {kVariableName, "$DWGCODEPAGE"},
        {3, header.codePage},
        {kVariableName, "$HANDSEED"},
        {5, handleText(header.handleSeed)},
    };
    if (header.measurement) {
        result.groups.push_back({kVariableName, "$MEASUREMENT"});
        result.groups.push_back({70, std::to_string(*header.measurement)});
    }
    if (header.variables) {
        auto described = objectGroups(*header.variables, header.format, context);
        result.unreadable =
            unreadableVariables(*header.variables, header.format, described, context);
        result.groups.insert(result.groups.end(), std::make_move_iterator(described.groups.begin()),
                             std::make_move_iterator(described.groups.end()));
    }
    spellCurrentMlineStyle(result.groups);
    result.groups = inHeaderOrder(std::move(result.groups));
    return result;
}

core::RawGroups inHeaderOrder(core::RawGroups groups) {
    assert(groups.empty() || groups.front().code == kVariableName);

    struct Variable {
        std::size_t place;
        std::size_t begin;
        std::size_t end;
    };

    std::vector<Variable> variables;
    for (std::size_t index = 0; index < groups.size(); ++index) {
        if (groups[index].code == kVariableName) {
            variables.push_back({dxfPlace(groups[index].value), index, index});
        }
        variables.back().end = index + 1;
    }
    std::ranges::stable_sort(variables, {}, &Variable::place);
    core::RawGroups ordered;
    ordered.reserve(groups.size());
    for (const Variable& variable : variables) {
        for (std::size_t index = variable.begin; index < variable.end; ++index) {
            ordered.push_back(std::move(groups[index]));
        }
    }
    return ordered;
}

}  // namespace tg::io::dwg
