// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// The variables, their order in the bits and their encodings follow LibreDWG
// 0.15 (a8f182c): src/header_variables.spec.
// Copyright (C) 2010, 2018-2024 Free Software Foundation, Inc. (GPL-3.0-or-later).
// Checked with ACadSharp 4ef6c6a:
// src/ACadSharp/IO/DWG/DwgStreamReaders/DwgHeaderReader.cs.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).

#include "dwg_header_vars.hpp"
#include "tg/core/math.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace tg::io::dwg {
namespace {

// The value groups that most variables have.
constexpr Dxf kInteger = 70;
constexpr Dxf kReal = 40;
constexpr Dxf kAngle = 50;
constexpr Dxf kPoint = 10;
constexpr Dxf kRecord = 2;

template <class Io>
void flag(Io& io, std::string_view name, bool& value) {
    headerVariable(io, name, [&io, &value] { io.b(value, kInteger); });
}

template <class Io>
void integer(Io& io, std::string_view name, std::int16_t& value) {
    headerVariable(io, name, [&io, &value] { io.bs(value, kInteger); });
}

template <class Io>
void real(Io& io, std::string_view name, double& value) {
    headerVariable(io, name, [&io, &value] { io.bd(value, kReal); });
}

template <class Io>
void point(Io& io, std::string_view name, Point3& value) {
    headerVariable(io, name, [&io, &value] { io.bd3(value, kPoint); });
}

template <class Io>
void limits(Io& io, std::string_view name, Point2& value) {
    headerVariable(io, name, [&io, &value] { io.rd2(value, kPoint); });
}

/// An angle in degrees; 0 for one so large that its degrees are no number.
double dxfAngle(double radians) {
    const double degrees = core::radiansToDegrees(radians);
    return std::isfinite(degrees) ? degrees : 0.0;
}

/// The bits of a time, and nothing in the DXF.
template <class Io>
void timeBits(Io& io, HeaderTime& value) {
    io.bl(value.days, kNoDxf);
    io.bl(value.milliseconds, kNoDxf);
}

/// The variable `name` with a time already described with timeBits().
template <class Io>
void timeVariable(Io& io, std::string_view name, const HeaderTime& value) {
    headerVariable(io, name,
                   [&io, &value] { io.dxfOnly(kReal, [&value] { return dxfTime(value); }); });
}

template <class Io, std::size_t Size>
void unknown(Io& io, std::array<std::int32_t, Size>& values) {
    for (auto& value : values) {
        io.bl(value, kNoDxf);
    }
}

template <class Io>
void describeUnits(Io& io, HeaderVarsA& vars) {
    if (io.since(Version::AC1027)) {
        headerVariable(io, "$REQUIREDVERSIONS",
                       [&io, &vars] { io.bll(vars.requiredVersions, 160); });
    }
    for (auto& ratio : vars.unitRatios) {
        io.bd(ratio, kNoDxf);
    }
    for (auto& name : vars.unitNames) {
        io.text(name, kNoDxf);
    }
    unknown(io, vars.unknownAfterUnits);
}

template <class Io>
void describeFlags(Io& io, HeaderVarsA& vars) {
    flag(io, "$DIMASO", vars.dimaso);
    flag(io, "$DIMSHO", vars.dimsho);
    flag(io, "$PLINEGEN", vars.plinegen);
    flag(io, "$ORTHOMODE", vars.orthomode);
    flag(io, "$REGENMODE", vars.regenmode);
    flag(io, "$FILLMODE", vars.fillmode);
    flag(io, "$QTEXTMODE", vars.qtextmode);
    flag(io, "$PSLTSCALE", vars.psltscale);
    flag(io, "$LIMCHECK", vars.limcheck);
    io.b(vars.unknownFlag, kNoDxf);
    flag(io, "$USRTIMER", vars.usrtimer);
    flag(io, "$SKPOLY", vars.skpoly);
    flag(io, "$ANGDIR", vars.angdir);
    flag(io, "$SPLFRAME", vars.splframe);
    flag(io, "$MIRRTEXT", vars.mirrtext);
    flag(io, "$WORLDVIEW", vars.worldview);
    flag(io, "$TILEMODE", vars.tilemode);
    flag(io, "$PLIMCHECK", vars.plimcheck);
    flag(io, "$VISRETAIN", vars.visretain);
    flag(io, "$DISPSILH", vars.dispsilh);
    io.b(vars.pellipse, kNoDxf);
}

template <class Io>
void describeIntegers(Io& io, HeaderVarsA& vars) {
    integer(io, "$PROXYGRAPHICS", vars.proxygraphics);
    integer(io, "$TREEDEPTH", vars.treedepth);
    integer(io, "$LUNITS", vars.lunits);
    integer(io, "$LUPREC", vars.luprec);
    integer(io, "$AUNITS", vars.aunits);
    integer(io, "$AUPREC", vars.auprec);
    integer(io, "$ATTMODE", vars.attmode);
    integer(io, "$PDMODE", vars.pdmode);
    unknown(io, vars.unknownAfterPdmode);
    for (std::size_t index = 0; index < vars.useri.size(); ++index) {
        integer(io, "$USERI" + std::to_string(index + 1), vars.useri.at(index));
    }
    integer(io, "$SPLINESEGS", vars.splinesegs);
    integer(io, "$SURFU", vars.surfu);
    integer(io, "$SURFV", vars.surfv);
    integer(io, "$SURFTYPE", vars.surftype);
    integer(io, "$SURFTAB1", vars.surftab1);
    integer(io, "$SURFTAB2", vars.surftab2);
    integer(io, "$SPLINETYPE", vars.splinetype);
    integer(io, "$SHADEDGE", vars.shadedge);
    integer(io, "$SHADEDIF", vars.shadedif);
    integer(io, "$UNITMODE", vars.unitmode);
    integer(io, "$MAXACTVP", vars.maxactvp);
    io.bs(vars.isolines, kNoDxf);
    integer(io, "$CMLJUST", vars.cmljust);
    io.bs(vars.textqlty, kNoDxf);
}

template <class Io>
void describeReals(Io& io, HeaderVarsA& vars) {
    real(io, "$LTSCALE", vars.ltscale);
    real(io, "$TEXTSIZE", vars.textsize);
    real(io, "$TRACEWID", vars.tracewid);
    real(io, "$SKETCHINC", vars.sketchinc);
    real(io, "$FILLETRAD", vars.filletrad);
    real(io, "$THICKNESS", vars.thickness);
    headerVariable(io, "$ANGBASE", [&io, &vars] {
        io.bd(vars.angbase, kNoDxf);
        io.dxfOnly(kAngle, [&vars] { return dxfAngle(vars.angbase); });
    });
    real(io, "$PDSIZE", vars.pdsize);
    real(io, "$PLINEWID", vars.plinewid);
    for (std::size_t index = 0; index < vars.userr.size(); ++index) {
        real(io, "$USERR" + std::to_string(index + 1), vars.userr.at(index));
    }
    real(io, "$CHAMFERA", vars.chamfera);
    real(io, "$CHAMFERB", vars.chamferb);
    real(io, "$CHAMFERC", vars.chamferc);
    real(io, "$CHAMFERD", vars.chamferd);
    io.bd(vars.facetres, kNoDxf);
    real(io, "$CMLSCALE", vars.cmlscale);
    real(io, "$CELTSCALE", vars.celtscale);
    headerVariable(io, "$MENU", [&io, &vars] { io.text(vars.menu, 1); });
}

template <class Io>
void describeTimes(Io& io, HeaderVarsA& vars) {
    // The DWG has only the universal times. AutoCAD writes $TDCREATE and
    // $TDUPDATE in the time zone of its PC, which the file does not tell: here
    // they are the universal ones (docs/tappe/0.8.3/PT12-intestazione-2.md,
    // "Righe da controllare").
    timeBits(io, vars.created);
    timeVariable(io, "$TDCREATE", vars.created);
    timeVariable(io, "$TDUCREATE", vars.created);
    timeBits(io, vars.updated);
    timeVariable(io, "$TDUPDATE", vars.updated);
    timeVariable(io, "$TDUUPDATE", vars.updated);
    unknown(io, vars.unknownAfterDates);
    timeBits(io, vars.editing);
    timeVariable(io, "$TDINDWG", vars.editing);
    timeBits(io, vars.userTimer);
    timeVariable(io, "$TDUSRTIMER", vars.userTimer);
}

template <class Io>
void describeCurrent(Io& io, HeaderVarsA& vars) {
    headerVariable(io, "$CECOLOR", [&io, &vars] { io.color(vars.cecolor, ColorGroups{}); });
    // In the data and not among the handles. The seed of the DXF comes after
    // the objects that only the DXF has: headerGroups() writes it.
    io.objectHandle(vars.handseed, kNoDxf);
    headerRecordName(io, "$CLAYER", vars.clayer, 8);
    headerRecordName(io, "$TEXTSTYLE", vars.textstyle, 7);
    headerRecordName(io, "$CELTYPE", vars.celtype, 6);
    headerVariable(io, "$CMATERIAL", [&io, &vars] { io.handle(vars.cmaterial, 347); });
    headerRecordName(io, "$DIMSTYLE", vars.dimstyle, kRecord);
    headerRecordName(io, "$CMLSTYLE", vars.cmlstyle, kRecord);
    real(io, "$PSVPSCALE", vars.psvpscale);
}

/// `prefix` is "$P" for the paper space and "$" for the model space.
template <class Io>
void describeSpace(Io& io, std::string_view prefix, HeaderSpaceVars& vars) {
    const auto named = [prefix](std::string_view name) {
        return std::string{prefix}.append(name);
    };
    point(io, named("INSBASE"), vars.insertionBase);
    point(io, named("EXTMIN"), vars.extentsMin);
    point(io, named("EXTMAX"), vars.extentsMax);
    limits(io, named("LIMMIN"), vars.limitsMin);
    limits(io, named("LIMMAX"), vars.limitsMax);
    real(io, named("ELEVATION"), vars.elevation);
    point(io, named("UCSORG"), vars.ucsOrigin);
    point(io, named("UCSXDIR"), vars.ucsXDirection);
    point(io, named("UCSYDIR"), vars.ucsYDirection);
    headerRecordName(io, named("UCSNAME"), vars.ucsName, kRecord);
    headerRecordName(io, named("UCSORTHOREF"), vars.ucsOrthoReference, kRecord);
    integer(io, named("UCSORTHOVIEW"), vars.ucsOrthoView);
    headerRecordName(io, named("UCSBASE"), vars.ucsBase, kRecord);
    point(io, named("UCSORGTOP"), vars.ucsOriginTop);
    point(io, named("UCSORGBOTTOM"), vars.ucsOriginBottom);
    point(io, named("UCSORGLEFT"), vars.ucsOriginLeft);
    point(io, named("UCSORGRIGHT"), vars.ucsOriginRight);
    point(io, named("UCSORGFRONT"), vars.ucsOriginFront);
    point(io, named("UCSORGBACK"), vars.ucsOriginBack);
}

}  // namespace

double dxfTime(const HeaderTime& time) {
    constexpr double kDayMilliseconds = 86400000.0;
    return time.days + time.milliseconds / kDayMilliseconds;
}

template <class Io>
void describe(Io& io, HeaderVarsA& vars) {
    describeUnits(io, vars);
    describeFlags(io, vars);
    describeIntegers(io, vars);
    describeReals(io, vars);
    describeTimes(io, vars);
    describeCurrent(io, vars);
    describeSpace(io, "$P", vars.paper);
    describeSpace(io, "$", vars.model);
}

template void describe(BitIn& io, HeaderVarsA& vars);
template void describe(BitOut& io, HeaderVarsA& vars);
template void describe(GroupsOut& io, HeaderVarsA& vars);

}  // namespace tg::io::dwg
