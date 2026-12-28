// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The variables, their order in the bits and their encodings follow LibreDWG
// 0.15 (a8f182c): src/header_variables.spec.
// Copyright (C) 2010, 2018-2024 Free Software Foundation, Inc. (GPL-3.0-or-later).
// Checked with ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgHeaderReader.cs.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#pragma once

#include "dwg_describe.hpp"
#include "dwg_io.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

// The fields of the AcDb:Header section, with the single description of
// dwg_describe.hpp: every variable is a unit, a group 9 with its name and its
// value groups. The groups come out in the order of the bits; headerGroups()
// (dwg_header.hpp) puts them in the order of AutoCAD.
namespace tg::io::dwg {

/// The group code of the name of a header variable.
inline constexpr Dxf kVariableName = 9;

/// Describes one variable: `value` describes its value groups. If the name of
/// a record it asks cannot be read, the whole variable has no groups.
template <class Io, class Value>
void headerVariable(Io& io, std::string_view name, const Value& value) {
    io.beginUnit();
    io.dxfOnly(kVariableName, name);
    value();
    io.endUnit();
}

/// Describes a variable whose value is the name of a record. The null handle
/// names no record: AutoCAD writes it as an empty name ($UCSNAME). The variable
/// has the type of its record, for the warning, in dwg_header.cpp.
template <class Io>
void headerRecordName(Io& io, std::string_view name, Handle& record, Dxf group) {
    headerVariable(io, name, [&io, &record, group] {
        io.onlyIf(record.value != 0);
        io.name(record, group);
        io.onlyIf(record.value == 0);
        io.dxfOnly(group, std::string_view{});
    });
}

/// A moment (a Julian day) or a length of time, as in the DWG.
struct HeaderTime {
    std::int32_t days{0};
    std::int32_t milliseconds{0};  ///< from the start of the day
};

/// The value of a time in the DXF, in days.
[[nodiscard]] double dxfTime(const HeaderTime& time);

/// The variables that the paper space and the model space both have: the
/// names of the ones of the paper space have a P ($PINSBASE and $INSBASE).
struct HeaderSpaceVars {
    Point3 insertionBase{};
    Point3 extentsMin{};
    Point3 extentsMax{};
    Point2 limitsMin{};
    Point2 limitsMax{};
    double elevation{0.0};
    Point3 ucsOrigin{};
    Point3 ucsXDirection{};
    Point3 ucsYDirection{};
    Handle ucsName;
    Handle ucsOrthoReference;
    std::int16_t ucsOrthoView{0};
    Handle ucsBase;
    Point3 ucsOriginTop{};
    Point3 ucsOriginBottom{};
    Point3 ucsOriginLeft{};
    Point3 ucsOriginRight{};
    Point3 ucsOriginFront{};
    Point3 ucsOriginBack{};
};

/// The first part of the section, in the order of the bits.
///
/// It goes from the start to $UCSORGBACK in the data and the handles, and to
/// $MENU in the strings. The second part (PT12) begins with $DIMSCALE in the
/// data, with $DIMTXSTY in the handles and with $DIMPOST in the strings.
/// $DIMASO, $DIMSHO, $DIMSTYLE and $CMLSTYLE are here, where their bits are.
struct HeaderVarsA {
    std::uint64_t requiredVersions{0};  ///< since AC1027
    std::array<double, 4> unitRatios{};
    std::array<std::string, 4> unitNames;
    std::array<std::int32_t, 2> unknownAfterUnits{};
    bool dimaso{false};
    bool dimsho{false};
    bool plinegen{false};
    bool orthomode{false};
    bool regenmode{false};
    bool fillmode{false};
    bool qtextmode{false};
    bool psltscale{false};
    bool limcheck{false};
    bool unknownFlag{false};
    bool usrtimer{false};
    bool skpoly{false};
    bool angdir{false};
    bool splframe{false};
    bool mirrtext{false};
    bool worldview{false};
    bool tilemode{false};
    bool plimcheck{false};
    bool visretain{false};
    bool dispsilh{false};
    bool pellipse{false};  ///< not in the DXF
    std::int16_t proxygraphics{0};
    std::int16_t treedepth{0};
    std::int16_t lunits{0};
    std::int16_t luprec{0};
    std::int16_t aunits{0};
    std::int16_t auprec{0};
    std::int16_t attmode{0};
    std::int16_t pdmode{0};
    std::array<std::int32_t, 3> unknownAfterPdmode{};
    std::array<std::int16_t, 5> useri{};
    std::int16_t splinesegs{0};
    std::int16_t surfu{0};
    std::int16_t surfv{0};
    std::int16_t surftype{0};
    std::int16_t surftab1{0};
    std::int16_t surftab2{0};
    std::int16_t splinetype{0};
    std::int16_t shadedge{0};
    std::int16_t shadedif{0};
    std::int16_t unitmode{0};
    std::int16_t maxactvp{0};
    std::int16_t isolines{0};  ///< not in the DXF
    std::int16_t cmljust{0};
    std::int16_t textqlty{0};  ///< not in the DXF
    double ltscale{0.0};
    double textsize{0.0};
    double tracewid{0.0};
    double sketchinc{0.0};
    double filletrad{0.0};
    double thickness{0.0};
    double angbase{0.0};  ///< radians; degrees in the DXF
    double pdsize{0.0};
    double plinewid{0.0};
    std::array<double, 5> userr{};
    double chamfera{0.0};
    double chamferb{0.0};
    double chamferc{0.0};
    double chamferd{0.0};
    double facetres{0.0};  ///< not in the DXF
    double cmlscale{0.0};
    double celtscale{0.0};
    std::string menu;
    HeaderTime created;  ///< universal time
    HeaderTime updated;  ///< universal time
    std::array<std::int32_t, 3> unknownAfterDates{};
    HeaderTime editing;
    HeaderTime userTimer;
    CmColor cecolor;
    Handle handseed;
    Handle clayer;
    Handle textstyle;
    Handle celtype;
    Handle cmaterial;
    Handle dimstyle;
    Handle cmlstyle;
    double psvpscale{0.0};
    HeaderSpaceVars paper;
    HeaderSpaceVars model;
};

/// Instantiated for the three adapters in dwg_header_vars_a.cpp.
template <class Io>
void describe(Io& io, HeaderVarsA& vars);

/// The handles from the first part to the root dictionary. The handles have a
/// stream of their own, so these are read before the data and the strings
/// between them: PT12 gives each one its place in the second part.
struct HeaderRootHandles {
    /// $DIMTXSTY, $DIMLDRBLK, $DIMBLK, $DIMBLK1, $DIMBLK2, $DIMLTYPE,
    /// $DIMLTEX1 and $DIMLTEX2; the control objects of BLOCK, LAYER, STYLE,
    /// LTYPE, VIEW, UCS, VPORT, APPID and DIMSTYLE; the dictionaries of the
    /// groups and of the multiline styles.
    std::array<Handle, 19> before{};
    Handle rootDictionary;  ///< of the named objects
};

template <class Io>
void describe(Io& io, HeaderRootHandles& handles) {
    for (auto& handle : handles.before) {
        io.handle(handle, kNoDxf);
    }
    io.handle(handles.rootDictionary, kNoDxf);
}

/// The whole section.
struct HeaderVars {
    HeaderVarsA first;
    /// All null if one of them cannot be read: no variable comes from them,
    /// only the order of OBJECTS.
    HeaderRootHandles root;
};

template <class Io>
void describe(Io& io, HeaderVars& vars) {
    describe(io, vars.first);
    describe(io, vars.root);
}

}  // namespace tg::io::dwg
