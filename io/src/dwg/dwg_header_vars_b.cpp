// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The variables, their order in the bits and their encodings follow LibreDWG
// 0.15 (a8f182c): src/header_variables.spec.
// Copyright (C) 2010, 2018-2024 Free Software Foundation, Inc. (GPL-3.0-or-later).
// Checked with ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgHeaderReader.cs.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#include "../dxf_entities.hpp"
#include "dwg_common.hpp"
#include "dwg_header_vars.hpp"

namespace tg::io::dwg {
namespace {

template <class Io>
void describeDimensions(Io& io, HeaderVarsB& vars) {
    headerVariable(io, "$DIMSCALE", [&] { io.bd(vars.dimscale, 40); });
    headerVariable(io, "$DIMASZ", [&] { io.bd(vars.dimasz, 40); });
    headerVariable(io, "$DIMEXO", [&] { io.bd(vars.dimexo, 40); });
    headerVariable(io, "$DIMDLI", [&] { io.bd(vars.dimdli, 40); });
    headerVariable(io, "$DIMEXE", [&] { io.bd(vars.dimexe, 40); });
    headerVariable(io, "$DIMRND", [&] { io.bd(vars.dimrnd, 40); });
    headerVariable(io, "$DIMDLE", [&] { io.bd(vars.dimdle, 40); });
    headerVariable(io, "$DIMTP", [&] { io.bd(vars.dimtp, 40); });
    headerVariable(io, "$DIMTM", [&] { io.bd(vars.dimtm, 40); });
    headerVariable(io, "$DIMFXL", [&] { io.bd(vars.dimfxl, 40); });
    headerVariable(io, "$DIMJOGANG", [&] { io.bd(vars.dimjogang, 40); });
    headerVariable(io, "$DIMTFILL", [&] { io.bs(vars.dimtfill, 70); });
    headerVariable(io, "$DIMTFILLCLR",
                   [&] { io.color(vars.dimtfillclr, ColorGroups{70, kNoDxf, kNoDxf}); });
    headerVariable(io, "$DIMTOL", [&] { io.b(vars.dimtol, 70); });
    headerVariable(io, "$DIMLIM", [&] { io.b(vars.dimlim, 70); });
    headerVariable(io, "$DIMTIH", [&] { io.b(vars.dimtih, 70); });
    headerVariable(io, "$DIMTOH", [&] { io.b(vars.dimtoh, 70); });
    headerVariable(io, "$DIMSE1", [&] { io.b(vars.dimse1, 70); });
    headerVariable(io, "$DIMSE2", [&] { io.b(vars.dimse2, 70); });
    headerVariable(io, "$DIMTAD", [&] { io.bs(vars.dimtad, 70); });
    headerVariable(io, "$DIMZIN", [&] { io.bs(vars.dimzin, 70); });
    headerVariable(io, "$DIMAZIN", [&] { io.bs(vars.dimazin, 70); });
    headerVariable(io, "$DIMARCSYM", [&] { io.bs(vars.dimarcsym, 70); });
    headerVariable(io, "$DIMTXT", [&] { io.bd(vars.dimtxt, 40); });
    headerVariable(io, "$DIMCEN", [&] { io.bd(vars.dimcen, 40); });
    headerVariable(io, "$DIMTSZ", [&] { io.bd(vars.dimtsz, 40); });
    headerVariable(io, "$DIMALTF", [&] { io.bd(vars.dimaltf, 40); });
    headerVariable(io, "$DIMLFAC", [&] { io.bd(vars.dimlfac, 40); });
    headerVariable(io, "$DIMTVP", [&] { io.bd(vars.dimtvp, 40); });
    headerVariable(io, "$DIMTFAC", [&] { io.bd(vars.dimtfac, 40); });
    headerVariable(io, "$DIMGAP", [&] { io.bd(vars.dimgap, 40); });
    headerVariable(io, "$DIMALTRND", [&] { io.bd(vars.dimaltrnd, 40); });
    headerVariable(io, "$DIMALT", [&] { io.b(vars.dimalt, 70); });
    headerVariable(io, "$DIMALTD", [&] { io.bs(vars.dimaltd, 70); });
    headerVariable(io, "$DIMTOFL", [&] { io.b(vars.dimtofl, 70); });
    headerVariable(io, "$DIMSAH", [&] { io.b(vars.dimsah, 70); });
    headerVariable(io, "$DIMTIX", [&] { io.b(vars.dimtix, 70); });
    headerVariable(io, "$DIMSOXD", [&] { io.b(vars.dimsoxd, 70); });
    headerVariable(io, "$DIMCLRD",
                   [&] { io.color(vars.dimclrd, ColorGroups{70, kNoDxf, kNoDxf}); });
    headerVariable(io, "$DIMCLRE",
                   [&] { io.color(vars.dimclre, ColorGroups{70, kNoDxf, kNoDxf}); });
    headerVariable(io, "$DIMCLRT",
                   [&] { io.color(vars.dimclrt, ColorGroups{70, kNoDxf, kNoDxf}); });
    headerVariable(io, "$DIMADEC", [&] { io.bs(vars.dimadec, 70); });
    headerVariable(io, "$DIMDEC", [&] { io.bs(vars.dimdec, 70); });
    headerVariable(io, "$DIMTDEC", [&] { io.bs(vars.dimtdec, 70); });
    headerVariable(io, "$DIMALTU", [&] { io.bs(vars.dimaltu, 70); });
    headerVariable(io, "$DIMALTTD", [&] { io.bs(vars.dimalttd, 70); });
    headerVariable(io, "$DIMAUNIT", [&] { io.bs(vars.dimaunit, 70); });
    headerVariable(io, "$DIMFRAC", [&] { io.bs(vars.dimfrac, 70); });
    headerVariable(io, "$DIMLUNIT", [&] { io.bs(vars.dimlunit, 70); });
    headerVariable(io, "$DIMDSEP", [&] { io.bs(vars.dimdsep, 70); });
    headerVariable(io, "$DIMTMOVE", [&] { io.bs(vars.dimtmove, 70); });
    headerVariable(io, "$DIMJUST", [&] { io.bs(vars.dimjust, 70); });
    headerVariable(io, "$DIMSD1", [&] { io.b(vars.dimsd1, 70); });
    headerVariable(io, "$DIMSD2", [&] { io.b(vars.dimsd2, 70); });
    headerVariable(io, "$DIMTOLJ", [&] { io.bs(vars.dimtolj, 70); });
    headerVariable(io, "$DIMTZIN", [&] { io.bs(vars.dimtzin, 70); });
    headerVariable(io, "$DIMALTZ", [&] { io.bs(vars.dimaltz, 70); });
    headerVariable(io, "$DIMALTTZ", [&] { io.bs(vars.dimalttz, 70); });
    headerVariable(io, "$DIMUPT", [&] { io.b(vars.dimupt, 70); });
    headerVariable(io, "$DIMATFIT", [&] { io.bs(vars.dimatfit, 70); });
    headerVariable(io, "$DIMFXLON", [&] { io.b(vars.dimfxlon, 70); });
    headerVariable(io, "$DIMTXTDIRECTION", [&] { io.b(vars.dimtxtdirection, 70); });
    io.bd(vars.dimaltmzf, kNoDxf);
    io.bd(vars.dimmzf, kNoDxf);
    headerVariable(io, "$DIMLWD", [&] { io.bs(vars.dimlwd, 70); });
    headerVariable(io, "$DIMLWE", [&] { io.bs(vars.dimlwe, 70); });
}

template <class Io>
void describeSettings(Io& io, HeaderVarsB& vars) {
    constexpr std::int16_t kPlotStyleById = 3;
    constexpr std::uint32_t kLineweightMask = 0x1F;
    constexpr unsigned kEndcapsShift = 5;
    constexpr unsigned kJoinStyleShift = 7;
    constexpr std::uint32_t kStyleMask = 3;
    constexpr std::uint32_t kHideLineweight = 0x200;
    constexpr std::uint32_t kDisableXedit = 0x400;
    constexpr std::uint32_t kExtendedNames = 0x800;
    constexpr std::uint32_t kColorDependentPlotStyle = 0x2000;
    constexpr std::uint32_t kOleStartup = 0x4000;

    io.bs(vars.tstackalign, kNoDxf);
    io.bs(vars.tstacksize, kNoDxf);
    for (Handle& dictionary : vars.dictionaries) {
        io.handle(dictionary, kNoDxf);
    }
    if (io.since(Version::AC1027)) {
        io.handle(vars.lightList, kNoDxf);
    }
    io.bl(vars.flags, kNoDxf);
    const auto flags = static_cast<std::uint32_t>(vars.flags);
    headerVariable(io, "$CELWEIGHT", [&] {
        io.dxfOnly(370, lineweightValue(static_cast<std::uint8_t>(flags & kLineweightMask)));
    });
    headerVariable(io, "$ENDCAPS", [&] { io.dxfOnly(280, (flags >> kEndcapsShift) & kStyleMask); });
    headerVariable(io, "$JOINSTYLE",
                   [&] { io.dxfOnly(280, (flags >> kJoinStyleShift) & kStyleMask); });
    headerVariable(io, "$LWDISPLAY", [&] { io.dxfOnly(290, (flags & kHideLineweight) == 0); });
    headerVariable(io, "$XEDIT", [&] { io.dxfOnly(290, (flags & kDisableXedit) == 0); });
    headerVariable(io, "$EXTNAMES", [&] { io.dxfOnly(290, (flags & kExtendedNames) != 0); });
    headerVariable(io, "$PSTYLEMODE",
                   [&] { io.dxfOnly(290, (flags & kColorDependentPlotStyle) != 0); });
    headerVariable(io, "$OLESTARTUP", [&] { io.dxfOnly(290, (flags & kOleStartup) != 0); });
    headerVariable(io, "$INSUNITS", [&] { io.bs(vars.insunits, 70); });
    headerVariable(io, "$CEPSNTYPE", [&] { io.bs(vars.cepsntype, 380); });
    if (vars.cepsntype == kPlotStyleById) {
        headerVariable(io, "$CPSNID", [&] { io.handle(vars.cpsnid, 390); });
    }
    headerVariable(io, "$SORTENTS", [&] { io.rc(vars.sortents, 280); });
    headerVariable(io, "$INDEXCTL", [&] { io.rc(vars.indexctl, 280); });
    headerVariable(io, "$HIDETEXT", [&] { io.rc(vars.hidetext, 280); });
    headerVariable(io, "$XCLIPFRAME", [&] { io.rc(vars.xclipframe, 280); });
    headerVariable(io, "$DIMASSOC", [&] { io.rc(vars.dimassoc, 280); });
    headerVariable(io, "$HALOGAP", [&] { io.rc(vars.halogap, 280); });
    headerVariable(io, "$OBSCOLOR", [&] { io.bs(vars.obscolor, 70); });
    headerVariable(io, "$INTERSECTIONCOLOR", [&] { io.bs(vars.intersectioncolor, 70); });
    headerVariable(io, "$OBSLTYPE", [&] { io.rc(vars.obsltype, 280); });
    headerVariable(io, "$INTERSECTIONDISPLAY", [&] { io.rc(vars.intersectiondisplay, 280); });
    for (Handle& record : vars.spaceAndLinetypeRecords) {
        io.handle(record, kNoDxf);
    }
}

template <class Io>
void describeView(Io& io, HeaderVarsB& vars) {
    headerVariable(io, "$CAMERADISPLAY", [&] { io.b(vars.cameradisplay, 290); });
    io.bl(vars.unknowncamera1, kNoDxf);
    io.bl(vars.unknowncamera2, kNoDxf);
    io.bd(vars.unknowncamera3, kNoDxf);
    headerVariable(io, "$STEPSPERSEC", [&] { io.bd(vars.stepspersec, 40); });
    headerVariable(io, "$STEPSIZE", [&] { io.bd(vars.stepsize, 40); });
    headerVariable(io, "$3DDWFPREC", [&] { io.bd(vars.dwf3dprec, 40); });
    headerVariable(io, "$LENSLENGTH", [&] { io.bd(vars.lenslength, 40); });
    headerVariable(io, "$CAMERAHEIGHT", [&] { io.bd(vars.cameraheight, 40); });
    headerVariable(io, "$SOLIDHIST", [&] { io.rc(vars.solidhist, 280); });
    headerVariable(io, "$SHOWHIST", [&] { io.rc(vars.showhist, 280); });
    headerVariable(io, "$PSOLWIDTH", [&] { io.bd(vars.psolwidth, 40); });
    headerVariable(io, "$PSOLHEIGHT", [&] { io.bd(vars.psolheight, 40); });
    headerVariable(io, "$LOFTANG1", [&] { io.bd(vars.loftang1, 40); });
    headerVariable(io, "$LOFTANG2", [&] { io.bd(vars.loftang2, 40); });
    headerVariable(io, "$LOFTMAG1", [&] { io.bd(vars.loftmag1, 40); });
    headerVariable(io, "$LOFTMAG2", [&] { io.bd(vars.loftmag2, 40); });
    headerVariable(io, "$LOFTPARAM", [&] { io.bs(vars.loftparam, 70); });
    headerVariable(io, "$LOFTNORMALS", [&] { io.rc(vars.loftnormals, 280); });
    headerVariable(io, "$LATITUDE", [&] { io.bd(vars.latitude, 40); });
    headerVariable(io, "$LONGITUDE", [&] { io.bd(vars.longitude, 40); });
    headerVariable(io, "$NORTHDIRECTION", [&] { io.bd(vars.northdirection, 40); });
    headerVariable(io, "$TIMEZONE", [&] { io.bl(vars.timezone, 70); });
    headerVariable(io, "$LIGHTGLYPHDISPLAY", [&] { io.rc(vars.lightglyphdisplay, 280); });
    headerVariable(io, "$TILEMODELIGHTSYNCH", [&] { io.rc(vars.tilemodelightsynch, 280); });
    headerVariable(io, "$DWFFRAME", [&] { io.rc(vars.dwfframe, 280); });
    headerVariable(io, "$DGNFRAME", [&] { io.rc(vars.dgnframe, 280); });
    headerVariable(io, "$REALWORLDSCALE", [&] { io.b(vars.realworldscale, 290); });
    headerVariable(io, "$INTERFERECOLOR", [&] { io.color(vars.interferecolor, ColorGroups{}); });
    headerVariable(io, "$INTERFEREOBJVS", [&] { io.handle(vars.interfereobjvs, 345); });
    headerVariable(io, "$INTERFEREVPVS", [&] { io.handle(vars.interferevpvs, 346); });
    io.handle(vars.dragvs, kNoDxf);
    if (vars.dragvs.value != 0) {
        headerVariable(io, "$DRAGVS", [&] { io.dxfOnly(349, handleText(vars.dragvs.value)); });
    }
    headerVariable(io, "$CSHADOW", [&] { io.rc(vars.cshadow, 280); });
    headerVariable(io, "$SHADOWPLANELOCATION", [&] { io.bd(vars.shadowplanelocation, 40); });
}

template <class Io>
void describeStrings(Io& io, HeaderVarsB& vars) {
    headerVariable(io, "$DIMPOST", [&] { io.text(vars.dimpost, 1); });
    headerVariable(io, "$DIMAPOST", [&] { io.text(vars.dimapost, 1); });
    io.text(vars.dimaltmzs, kNoDxf);
    if (!vars.dimaltmzs.empty()) {
        headerVariable(io, "$DIMALTMZS", [&] { io.dxfOnly(1, vars.dimaltmzs); });
    }
    io.text(vars.dimmzs, kNoDxf);
    if (!vars.dimmzs.empty()) {
        headerVariable(io, "$DIMMZS", [&] { io.dxfOnly(1, vars.dimmzs); });
    }
    headerVariable(io, "$HYPERLINKBASE", [&] { io.text(vars.hyperlinkbase, 1); });
    headerVariable(io, "$STYLESHEET", [&] { io.text(vars.stylesheet, 1); });
    headerVariable(io, "$FINGERPRINTGUID", [&] { io.text(vars.fingerprintguid, 2); });
    headerVariable(io, "$VERSIONGUID", [&] { io.text(vars.versionguid, 2); });
    headerVariable(io, "$PROJECTNAME", [&] { io.text(vars.projectname, 1); });
}

}  // namespace

template <class Io>
void describe(Io& io, HeaderRootHandles& handles) {
    headerRecordName(io, "$DIMTXSTY", handles.dimtxsty, 7);
    headerRecordName(io, "$DIMLDRBLK", handles.dimldrblk, 1);
    headerRecordName(io, "$DIMBLK", handles.dimblk, 1);
    headerRecordName(io, "$DIMBLK1", handles.dimblk1, 1);
    headerRecordName(io, "$DIMBLK2", handles.dimblk2, 1);
    headerRecordName(io, "$DIMLTYPE", handles.dimltype, 6);
    headerRecordName(io, "$DIMLTEX1", handles.dimltex1, 6);
    headerRecordName(io, "$DIMLTEX2", handles.dimltex2, 6);
    for (Handle& handle : handles.tableControls) {
        io.handle(handle, kNoDxf);
    }
    io.handle(handles.groupDictionary, kNoDxf);
    io.handle(handles.mlineStyleDictionary, kNoDxf);
    io.handle(handles.rootDictionary, kNoDxf);
}

template <class Io>
void describe(Io& io, HeaderVarsB& vars) {
    describeDimensions(io, vars);
    describeSettings(io, vars);
    describeView(io, vars);
    describeStrings(io, vars);
}

template void describe(BitIn&, HeaderRootHandles&);
template void describe(BitOut&, HeaderRootHandles&);
template void describe(GroupsOut&, HeaderRootHandles&);
template void describe(BitIn&, HeaderVarsB&);
template void describe(BitOut&, HeaderVarsB&);
template void describe(GroupsOut&, HeaderVarsB&);

}  // namespace tg::io::dwg
