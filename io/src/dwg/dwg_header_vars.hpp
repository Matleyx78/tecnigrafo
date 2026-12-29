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
#include <optional>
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

/// The dimension references, table controls and dictionaries leading to the
/// root dictionary. Their separate handle stream allows the root to be read
/// even if the remaining variables cannot be decoded.
struct HeaderRootHandles {
    Handle dimtxsty;
    Handle dimldrblk;
    Handle dimblk;
    Handle dimblk1;
    Handle dimblk2;
    Handle dimltype;
    Handle dimltex1;
    Handle dimltex2;
    /// Controls for BLOCK, LAYER, STYLE, LTYPE, VIEW, UCS, VPORT, APPID and DIMSTYLE.
    std::array<Handle, 9> tableControls{};
    Handle groupDictionary;
    Handle mlineStyleDictionary;
    Handle rootDictionary;
};

template <class Io>
void describe(Io& io, HeaderRootHandles& handles);

/// The data and strings of the second part and the handles after the root.
struct HeaderVarsB {
    double dimscale{0.0};
    double dimasz{0.0};
    double dimexo{0.0};
    double dimdli{0.0};
    double dimexe{0.0};
    double dimrnd{0.0};
    double dimdle{0.0};
    double dimtp{0.0};
    double dimtm{0.0};
    double dimfxl{0.0};
    double dimjogang{0.0};
    std::int16_t dimtfill{0};
    CmColor dimtfillclr;
    bool dimtol{false};
    bool dimlim{false};
    bool dimtih{false};
    bool dimtoh{false};
    bool dimse1{false};
    bool dimse2{false};
    std::int16_t dimtad{0};
    std::int16_t dimzin{0};
    std::int16_t dimazin{0};
    std::int16_t dimarcsym{0};
    double dimtxt{0.0};
    double dimcen{0.0};
    double dimtsz{0.0};
    double dimaltf{0.0};
    double dimlfac{0.0};
    double dimtvp{0.0};
    double dimtfac{0.0};
    double dimgap{0.0};
    double dimaltrnd{0.0};
    bool dimalt{false};
    std::int16_t dimaltd{0};
    bool dimtofl{false};
    bool dimsah{false};
    bool dimtix{false};
    bool dimsoxd{false};
    CmColor dimclrd;
    CmColor dimclre;
    CmColor dimclrt;
    std::int16_t dimadec{0};
    std::int16_t dimdec{0};
    std::int16_t dimtdec{0};
    std::int16_t dimaltu{0};
    std::int16_t dimalttd{0};
    std::int16_t dimaunit{0};
    std::int16_t dimfrac{0};
    std::int16_t dimlunit{0};
    std::int16_t dimdsep{0};
    std::int16_t dimtmove{0};
    std::int16_t dimjust{0};
    bool dimsd1{false};
    bool dimsd2{false};
    std::int16_t dimtolj{0};
    std::int16_t dimtzin{0};
    std::int16_t dimaltz{0};
    std::int16_t dimalttz{0};
    bool dimupt{false};
    std::int16_t dimatfit{0};
    bool dimfxlon{false};
    bool dimtxtdirection{false};
    double dimaltmzf{0.0};
    double dimmzf{0.0};
    std::int16_t dimlwd{0};
    std::int16_t dimlwe{0};

    std::int16_t tstackalign{0};
    std::int16_t tstacksize{0};
    /// Layout, plot settings, plot styles, materials, colours, visual styles.
    std::array<Handle, 6> dictionaries{};
    Handle lightList;  ///< since AC1027
    std::int32_t flags{0};
    std::int16_t insunits{0};
    std::int16_t cepsntype{0};
    Handle cpsnid;
    std::uint8_t sortents{0};
    std::uint8_t indexctl{0};
    std::uint8_t hidetext{0};
    std::uint8_t xclipframe{0};
    std::uint8_t dimassoc{0};
    std::uint8_t halogap{0};
    std::int16_t obscolor{0};
    std::int16_t intersectioncolor{0};
    std::uint8_t obsltype{0};
    std::uint8_t intersectiondisplay{0};
    /// Paper space, model space, ByLayer, ByBlock and Continuous.
    std::array<Handle, 5> spaceAndLinetypeRecords{};

    bool cameradisplay{false};
    std::int32_t unknowncamera1{0};
    std::int32_t unknowncamera2{0};
    double unknowncamera3{0.0};
    double stepspersec{0.0};
    double stepsize{0.0};
    double dwf3dprec{0.0};
    double lenslength{0.0};
    double cameraheight{0.0};
    std::uint8_t solidhist{0};
    std::uint8_t showhist{0};
    double psolwidth{0.0};
    double psolheight{0.0};
    double loftang1{0.0};
    double loftang2{0.0};
    double loftmag1{0.0};
    double loftmag2{0.0};
    std::int16_t loftparam{0};
    std::uint8_t loftnormals{0};
    double latitude{0.0};
    double longitude{0.0};
    double northdirection{0.0};
    std::int32_t timezone{0};
    std::uint8_t lightglyphdisplay{0};
    std::uint8_t tilemodelightsynch{0};
    std::uint8_t dwfframe{0};
    std::uint8_t dgnframe{0};
    bool realworldscale{false};
    CmColor interferecolor;
    Handle interfereobjvs;
    Handle interferevpvs;
    Handle dragvs;
    std::uint8_t cshadow{0};
    double shadowplanelocation{0.0};

    std::string dimpost;
    std::string dimapost;
    std::string dimaltmzs;
    std::string dimmzs;
    std::string hyperlinkbase;
    std::string stylesheet;
    std::string fingerprintguid;
    std::string versionguid;
    std::string projectname;
};

template <class Io>
void describe(Io& io, HeaderVarsB& vars);

/// The whole section. If a tail is truncated, the first part can still be read.
struct HeaderVars {
    HeaderVarsA first;
    HeaderRootHandles root;
    std::optional<HeaderVarsB> second{std::in_place};
    /// Opaque bits after the last known handle, including byte alignment.
    BitWriter handleTail;
};

template <class Io>
void describe(Io& io, HeaderVars& vars) {
    describe(io, vars.first);
    if (vars.second) {
        describe(io, vars.root);
        describe(io, *vars.second);
    }
}

}  // namespace tg::io::dwg
