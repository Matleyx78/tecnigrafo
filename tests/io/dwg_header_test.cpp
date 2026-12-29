// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// The header variables of a DWG (PT11 and PT12, "Test richiesti").

#include "dwg/dwg_header.hpp"

#include "dwg/dwg_common.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg/dwg_header_vars.hpp"
#include "dwg/dwg_read.hpp"
#include "dwg/dwg_types.hpp"
#include "dwg_build.hpp"
#include "dxf_read.hpp"
#include "tg/core/document.hpp"
#include "tg/core/math.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {
namespace {

using testing::Bytes;
using testing::DwgBuild;
using testing::headerSection;
using testing::objectOf;

struct VersionCase {
    std::string_view name;
    Version version;
};

constexpr std::array<VersionCase, 3> kVersions{
    {{"AC1024", Version::AC1024}, {"AC1027", Version::AC1027}, {"AC1032", Version::AC1032}}};

constexpr std::uint64_t kLayer = 0x12;
constexpr std::uint64_t kLinetype = 0x14;
constexpr std::uint64_t kTextStyle = 0x15;
constexpr std::uint64_t kDimStyle = 0x16;
constexpr std::uint64_t kMlineStyle = 0x17;
constexpr std::uint64_t kUcs = 0x18;

HeaderSpaceVars sampleSpace(double first) {
    HeaderSpaceVars space;
    space.insertionBase = {first, 0.5, 0.25};
    space.extentsMin = {first + 1.0, -2.0, 0.0};
    space.extentsMax = {first + 2.0, 200.0, 1.0};
    space.limitsMin = {first + 3.0, 1.5};
    space.limitsMax = {first + 4.0, 297.0};
    space.elevation = first + 5.0;
    space.ucsOrigin = {first + 6.0, 0.0, 0.0};
    space.ucsXDirection = {1.0, 0.0, 0.0};
    space.ucsYDirection = {0.0, 1.0, 0.0};
    space.ucsName = {5, kUcs};
    space.ucsOrthoReference = {5, 0};
    space.ucsOrthoView = 1;
    space.ucsBase = {5, 0};
    space.ucsOriginTop = {first + 7.0, 0.0, 0.0};
    space.ucsOriginBottom = {first + 8.0, 0.0, 0.0};
    space.ucsOriginLeft = {first + 9.0, 0.0, 0.0};
    space.ucsOriginRight = {first + 10.0, 0.0, 0.0};
    space.ucsOriginFront = {first + 11.0, 0.0, 0.0};
    space.ucsOriginBack = {first + 12.0, 0.0, 0.0};
    return space;
}

/// A header where neighbouring variables have different values.
HeaderVars sampleVars() {
    HeaderVars all;
    HeaderVarsA& vars = all.first;
    vars.requiredVersions = 7;
    vars.unitRatios = {412148564080.0, 1.0, 2.0, 3.0};
    vars.unitNames = {"m", "", "x", ""};
    vars.unknownAfterUnits = {24, 0};
    vars.dimaso = true;
    vars.plinegen = true;
    vars.regenmode = true;
    vars.qtextmode = true;
    vars.limcheck = true;
    vars.unknownFlag = true;
    vars.skpoly = true;
    vars.splframe = true;
    vars.worldview = true;
    vars.plimcheck = true;
    vars.dispsilh = true;
    vars.pellipse = true;
    vars.proxygraphics = 1;
    vars.treedepth = 3020;
    vars.lunits = 2;
    vars.luprec = 4;
    vars.aunits = 3;
    vars.auprec = 5;
    vars.attmode = 2;
    vars.pdmode = 35;
    vars.unknownAfterPdmode = {1, 2, 3};
    vars.useri = {11, 12, 13, 14, -15};
    vars.splinesegs = 8;
    vars.surfu = 21;
    vars.surfv = 22;
    vars.surftype = 6;
    vars.surftab1 = 23;
    vars.surftab2 = 24;
    vars.splinetype = 5;
    vars.shadedge = 3;
    vars.shadedif = 70;
    vars.unitmode = 1;
    vars.maxactvp = 64;
    vars.isolines = 9;
    vars.cmljust = 2;
    vars.textqlty = 50;
    vars.ltscale = 2.5;
    vars.textsize = 3.5;
    vars.tracewid = 1.25;
    vars.sketchinc = 0.1;
    vars.filletrad = 10.0;
    vars.thickness = 0.75;
    vars.angbase = core::kPi / 2.0;
    vars.pdsize = 1.85;
    vars.plinewid = 0.3;
    vars.userr = {31.5, 32.5, 33.5, 34.5, 35.5};
    vars.chamfera = 41.0;
    vars.chamferb = 42.0;
    vars.chamferc = 43.0;
    vars.chamferd = 44.0;
    vars.facetres = 0.6;
    vars.cmlscale = 20.0;
    vars.celtscale = 0.8;
    vars.menu = "acad.cuix";
    vars.created = {2461357, 0};
    vars.updated = {2461374, 86399999};
    vars.unknownAfterDates = {4, 5, 6};
    vars.editing = {0, 43200000};
    vars.userTimer = {2, 21600000};
    vars.cecolor.rgb = 0xC3000001;
    vars.handseed = {0, 0x2A0};
    vars.clayer = {5, kLayer};
    vars.textstyle = {5, kTextStyle};
    vars.celtype = {5, kLinetype};
    vars.cmaterial = {5, 0x99};
    vars.dimstyle = {5, kDimStyle};
    vars.cmlstyle = {5, kMlineStyle};
    vars.psvpscale = 0.125;
    vars.paper = sampleSpace(100.0);
    vars.model = sampleSpace(500.0);
    all.second.emplace().insunits = 6;
    all.root.mlineStyleDictionary = {5, 0x1D};
    all.root.rootDictionary = {5, 0xC};
    return all;
}

std::optional<std::string> nameOfRecord(std::uint64_t handle) {
    switch (handle) {
        case kLayer:
            return "Muri";
        case kLinetype:
            return "Tratteggio";
        case kTextStyle:
            return "Testo";
        case kDimStyle:
            return "ISO-25";
        case kMlineStyle:
            return "Linee";
        case kUcs:
            return "Pianta";
        default:
            return std::nullopt;
    }
}

GroupsContext allNames() {
    return {nameOfRecord, 0, 0, {}};
}

/// One line for each variable: its name and its groups.
std::string text(const core::RawGroups& groups) {
    std::string lines;
    for (const auto& group : groups) {
        if (group.code == 9) {
            lines += (lines.empty() ? "" : "\n") + group.value;
        } else {
            lines += " " + std::to_string(group.code) + "=" + group.value;
        }
    }
    return lines + "\n";
}

/// The header of sampleVars(), without the last `cut` bytes of its handles.
DwgHeader sampleHeader(const VersionCase& each, std::uint32_t cut = 0) {
    Bytes section = headerSection(sampleVars(), each.version);
    testing::cutHeaderHandles(section, cut);
    Container container;
    container.version = each.name;
    container.maintenanceVersion = 4;
    container.acadMaintenanceVersion = 378;
    container.codePage = 30;
    container.sections = {{"AcDb:Header", std::move(section)}};
    return readHeader(container, each.version, 0xFF);
}

/// The variables of sampleVars() after $ACADMAINTVER and before
/// $REQUIREDVERSIONS, and after it, as AutoCAD orders them.
constexpr std::string_view kSampleText =
    "$INSBASE 10=500.0 20=0.5 30=0.25\n"
    "$EXTMIN 10=501.0 20=-2.0 30=0.0\n"
    "$EXTMAX 10=502.0 20=200.0 30=1.0\n"
    "$LIMMIN 10=503.0 20=1.5\n"
    "$LIMMAX 10=504.0 20=297.0\n"
    "$ORTHOMODE 70=0\n"
    "$REGENMODE 70=1\n"
    "$FILLMODE 70=0\n"
    "$QTEXTMODE 70=1\n"
    "$MIRRTEXT 70=0\n"
    "$LTSCALE 40=2.5\n"
    "$ATTMODE 70=2\n"
    "$TEXTSIZE 40=3.5\n"
    "$TRACEWID 40=1.25\n"
    "$TEXTSTYLE 7=Testo\n"
    "$CLAYER 8=Muri\n"
    "$CELTYPE 6=Tratteggio\n"
    "$CECOLOR 62=1\n"
    "$CELTSCALE 40=0.8\n"
    "$DISPSILH 70=1\n"
    "$DIMASO 70=1\n"
    "$DIMSHO 70=0\n"
    "$DIMSTYLE 2=ISO-25\n"
    "$LUNITS 70=2\n"
    "$LUPREC 70=4\n"
    "$SKETCHINC 40=0.1\n"
    "$FILLETRAD 40=10.0\n"
    "$AUNITS 70=3\n"
    "$AUPREC 70=5\n"
    "$MENU 1=acad.cuix\n"
    "$ELEVATION 40=505.0\n"
    "$PELEVATION 40=105.0\n"
    "$THICKNESS 40=0.75\n"
    "$LIMCHECK 70=1\n"
    "$CHAMFERA 40=41.0\n"
    "$CHAMFERB 40=42.0\n"
    "$CHAMFERC 40=43.0\n"
    "$CHAMFERD 40=44.0\n"
    "$SKPOLY 70=1\n"
    "$TDCREATE 40=2461357.0\n"
    "$TDUCREATE 40=2461357.0\n"
    "$TDUPDATE 40=2461374.9999999884\n"
    "$TDUUPDATE 40=2461374.9999999884\n"
    "$TDINDWG 40=0.5\n"
    "$TDUSRTIMER 40=2.25\n"
    "$USRTIMER 70=0\n"
    "$ANGBASE 50=90.0\n"
    "$ANGDIR 70=0\n"
    "$PDMODE 70=35\n"
    "$PDSIZE 40=1.85\n"
    "$PLINEWID 40=0.3\n"
    "$SPLFRAME 70=1\n"
    "$SPLINETYPE 70=5\n"
    "$SPLINESEGS 70=8\n"
    "$HANDSEED 5=2A0\n"
    "$SURFTAB1 70=23\n"
    "$SURFTAB2 70=24\n"
    "$SURFTYPE 70=6\n"
    "$SURFU 70=21\n"
    "$SURFV 70=22\n"
    "$UCSBASE 2=\n"
    "$UCSNAME 2=Pianta\n"
    "$UCSORG 10=506.0 20=0.0 30=0.0\n"
    "$UCSXDIR 10=1.0 20=0.0 30=0.0\n"
    "$UCSYDIR 10=0.0 20=1.0 30=0.0\n"
    "$UCSORTHOREF 2=\n"
    "$UCSORTHOVIEW 70=1\n"
    "$UCSORGTOP 10=507.0 20=0.0 30=0.0\n"
    "$UCSORGBOTTOM 10=508.0 20=0.0 30=0.0\n"
    "$UCSORGLEFT 10=509.0 20=0.0 30=0.0\n"
    "$UCSORGRIGHT 10=510.0 20=0.0 30=0.0\n"
    "$UCSORGFRONT 10=511.0 20=0.0 30=0.0\n"
    "$UCSORGBACK 10=512.0 20=0.0 30=0.0\n"
    "$PUCSBASE 2=\n"
    "$PUCSNAME 2=Pianta\n"
    "$PUCSORG 10=106.0 20=0.0 30=0.0\n"
    "$PUCSXDIR 10=1.0 20=0.0 30=0.0\n"
    "$PUCSYDIR 10=0.0 20=1.0 30=0.0\n"
    "$PUCSORTHOREF 2=\n"
    "$PUCSORTHOVIEW 70=1\n"
    "$PUCSORGTOP 10=107.0 20=0.0 30=0.0\n"
    "$PUCSORGBOTTOM 10=108.0 20=0.0 30=0.0\n"
    "$PUCSORGLEFT 10=109.0 20=0.0 30=0.0\n"
    "$PUCSORGRIGHT 10=110.0 20=0.0 30=0.0\n"
    "$PUCSORGFRONT 10=111.0 20=0.0 30=0.0\n"
    "$PUCSORGBACK 10=112.0 20=0.0 30=0.0\n"
    "$USERI1 70=11\n"
    "$USERI2 70=12\n"
    "$USERI3 70=13\n"
    "$USERI4 70=14\n"
    "$USERI5 70=-15\n"
    "$USERR1 40=31.5\n"
    "$USERR2 40=32.5\n"
    "$USERR3 40=33.5\n"
    "$USERR4 40=34.5\n"
    "$USERR5 40=35.5\n"
    "$WORLDVIEW 70=1\n"
    "$SHADEDGE 70=3\n"
    "$SHADEDIF 70=70\n"
    "$TILEMODE 70=0\n"
    "$MAXACTVP 70=64\n"
    "$PINSBASE 10=100.0 20=0.5 30=0.25\n"
    "$PLIMCHECK 70=1\n"
    "$PEXTMIN 10=101.0 20=-2.0 30=0.0\n"
    "$PEXTMAX 10=102.0 20=200.0 30=1.0\n"
    "$PLIMMIN 10=103.0 20=1.5\n"
    "$PLIMMAX 10=104.0 20=297.0\n"
    "$UNITMODE 70=1\n"
    "$VISRETAIN 70=0\n"
    "$PLINEGEN 70=1\n"
    "$PSLTSCALE 70=0\n"
    "$TREEDEPTH 70=3020\n"
    "$CMLSTYLE 2=Linee\n"
    "$CMLJUST 70=2\n"
    "$CMLSCALE 40=20.0\n"
    "$PROXYGRAPHICS 70=1\n"
    "$PSVPSCALE 40=0.125\n"
    "$CMATERIAL 347=99\n";

TEST(DwgHeader, GivesTheFirstPartInTheOrderOfTheDxf) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        DwgHeader header = sampleHeader(each);
        if (!header.variables) {
            FAIL() << header.unreadable;
        }
        EXPECT_TRUE(header.variables->second);
        header.variables->second.reset();
        const HeaderGroups given = headerGroups(header, allNames());
        EXPECT_TRUE(given.unreadable.empty());
        std::string expected = "$ACADVER 1=" + std::string{each.name} + "\n$ACADMAINTVER ";
        expected += each.version == Version::AC1032 ? "90=378\n" : "70=378\n";
        expected += "$DWGCODEPAGE 3=ANSI_1252\n";
        expected += each.version == Version::AC1024 ? "" : "$REQUIREDVERSIONS 160=7\n";
        expected += kSampleText;
        EXPECT_EQ(text(given.groups), expected);
    }
}

TEST(DwgHeader, GivesTheSecondPartInTheOrderOfTheDxf) {
    HeaderVars vars = sampleVars();
    vars.root.dimtxsty = {5, kTextStyle};
    vars.root.dimblk = {5, 0x55};
    HeaderVarsB& second = vars.second.emplace();
    second.insunits = 6;
    second.dimscale = 1.5;
    second.dimpost = "<> mm";
    second.interferecolor.rgb = 0xC3000001;
    second.interfereobjvs = {5, 0x33};
    second.dragvs = {5, 0x34};
    second.cepsntype = 3;
    second.cpsnid = {5, 0xC0};
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        const auto read = readHeaderVars(headerSection(vars, each.version), each.version, 4);
        ASSERT_TRUE(read.ok()) << read.error().message;
        ASSERT_TRUE(read.value().second);
        DwgHeader header;
        header.version = each.name;
        header.format = each.version;
        header.variables = read.value();
        const HeaderGroups given = headerGroups(header, allNames());
        EXPECT_EQ(given.unreadable,
                  (std::vector<UnreadableVariable>{{"$DIMBLK", "BLOCK_RECORD", 0x55}}));

        const std::string groups = text(given.groups);
        std::size_t begin = 0;
        for (const std::string_view line :
             {"$DIMSCALE 40=1.5\n", "$DIMPOST 1=<> mm\n", "$DIMTXSTY 7=Testo\n", "$INSUNITS 70=6\n",
              "$CEPSNTYPE 380=3\n", "$CPSNID 390=C0\n", "$INTERFERECOLOR 62=1\n",
              "$INTERFEREOBJVS 345=33\n", "$DRAGVS 349=34\n"}) {
            const std::size_t found = groups.find(line, begin);
            ASSERT_NE(found, std::string::npos) << line;
            begin = found + line.size();
        }
        EXPECT_EQ(groups.find("$DIMBLK "), std::string::npos);
    }
}

TEST(DwgHeader, ReadsStringsInOrderWithColorBookNames) {
    HeaderVarsB expected;
    expected.dimpost = "<> mm";
    expected.dimclrd = {0, 0xC2CC0605, 0, u"RAL 3020", u"RAL CLASSIC"};
    expected.dimaltmzs = "ft";
    expected.dimmzs = "m";
    expected.hyperlinkbase = "drawings/";
    expected.stylesheet = "monochrome.ctb";
    expected.fingerprintguid = "{18064709-4224-466D-9CC9-BDCEEBA48DCB}";
    expected.versionguid = "{0718A3B4-6F55-4AB3-ADC2-CEF7D1E35227}";
    expected.projectname = "Survey";
    expected.interferecolor = {0, 0xC2206040, 0, u"Forest green", u"Survey colors"};

    // Write the strings independently of describe(), including the color
    // names interleaved with the header variables that use TV directly.
    BitWriter strings;
    strings.writeTV(u"<> mm");                                   // DIMPOST
    strings.writeTV(u"");                                        // DIMAPOST
    strings.writeTV(u"RAL 3020");                                // DIMCLRD name
    strings.writeTV(u"RAL CLASSIC");                             // DIMCLRD book
    strings.writeTV(u"ft");                                      // DIMALTMZS
    strings.writeTV(u"m");                                       // DIMMZS
    strings.writeTV(u"drawings/");                               // HYPERLINKBASE
    strings.writeTV(u"monochrome.ctb");                          // STYLESHEET
    strings.writeTV(u"{18064709-4224-466D-9CC9-BDCEEBA48DCB}");  // FINGERPRINTGUID
    strings.writeTV(u"{0718A3B4-6F55-4AB3-ADC2-CEF7D1E35227}");  // VERSIONGUID
    strings.writeTV(u"Survey");                                  // PROJECTNAME
    strings.writeTV(u"Forest green");                            // INTERFERECOLOR name
    strings.writeTV(u"Survey colors");                           // INTERFERECOLOR book

    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        BitWriter data;
        BitWriter encodedStrings;
        BitWriter handles;
        BitOut out(each.version, 0, data, encodedStrings, handles);
        describe(out, expected);

        BitReader dataReader(data.bytes(), 0, data.position());
        BitReader stringReader(strings.bytes(), 0, strings.position());
        BitReader handleReader(handles.bytes(), 0, handles.position());
        HeaderVarsB decoded;
        BitIn in(each.version, 0, dataReader, stringReader, handleReader);
        describe(in, decoded);
        ASSERT_TRUE(in.ok()) << in.error().message;
        EXPECT_EQ(stringReader.remaining(), 0U);
        EXPECT_EQ(decoded.dimpost, expected.dimpost);
        EXPECT_EQ(decoded.dimapost, expected.dimapost);
        EXPECT_EQ(decoded.dimclrd.name, expected.dimclrd.name);
        EXPECT_EQ(decoded.dimclrd.bookName, expected.dimclrd.bookName);
        EXPECT_EQ(decoded.dimaltmzs, expected.dimaltmzs);
        EXPECT_EQ(decoded.dimmzs, expected.dimmzs);
        EXPECT_EQ(decoded.hyperlinkbase, expected.hyperlinkbase);
        EXPECT_EQ(decoded.stylesheet, expected.stylesheet);
        EXPECT_EQ(decoded.fingerprintguid, expected.fingerprintguid);
        EXPECT_EQ(decoded.versionguid, expected.versionguid);
        EXPECT_EQ(decoded.projectname, expected.projectname);
        EXPECT_EQ(decoded.interferecolor.name, expected.interferecolor.name);
        EXPECT_EQ(decoded.interferecolor.bookName, expected.interferecolor.bookName);
        EXPECT_EQ(encodedStrings.position(), strings.position());
        EXPECT_TRUE(std::ranges::equal(encodedStrings.bytes(), strings.bytes()));
    }
}

TEST(DwgHeader, WritesAgainTheSameBits) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        // The size has its high half only after the maintenance version 3.
        for (const std::uint8_t maintenance : {std::uint8_t{0}, std::uint8_t{4}}) {
            HeaderVars vars = sampleVars();
            vars.handleTail.writeRC(0xAB);
            vars.handleTail.writeB(false);
            const Bytes section = headerSection(vars, each.version, maintenance);
            const auto read = readHeaderVars(section, each.version, maintenance);
            ASSERT_TRUE(read.ok()) << read.error().message;
            const HeaderVars& decoded = read.value();
            if (!decoded.second) {
                FAIL() << "the second part is lost";
            }
            EXPECT_EQ(decoded.second->insunits, 6);
            EXPECT_EQ(headerSection(decoded, each.version, maintenance), section);
            // What the DXF does not have.
            EXPECT_EQ(read.value().first.unitNames.at(2), "x");
            EXPECT_EQ(read.value().first.isolines, 9);
            EXPECT_EQ(read.value().first.facetres, 0.6);
            EXPECT_TRUE(read.value().first.pellipse);
            EXPECT_EQ(read.value().root.mlineStyleDictionary.value, 0x1DU);
            EXPECT_EQ(read.value().root.rootDictionary.value, 0xCU);
        }
    }
}

TEST(DwgHeader, KeepsTheVariablesWhenTheRootCannotBeRead) {
    for (const VersionCase& each : kVersions) {
        SCOPED_TRACE(each.name);
        DwgHeader first = sampleHeader(each);
        if (!first.variables) {
            FAIL() << first.unreadable;
        }
        EXPECT_TRUE(first.variables->second);
        first.variables->second.reset();
        const std::string firstGroups = text(headerGroups(first, allNames()).groups);
        // The second part has one byte per null handle after the root.
        const std::uint32_t suffix = each.version == Version::AC1024 ? 14U : 15U;
        for (const std::uint32_t cut : {1U, 2U, 4U, 22U}) {
            SCOPED_TRACE(cut);
            const DwgHeader header = sampleHeader(each, suffix + cut);
            EXPECT_EQ(header.unreadable, "the second part of the header section is damaged");
            EXPECT_EQ(header.handleSeed, 0x2A0U);
            if (!header.variables) {
                FAIL() << "the variables are lost";
            }
            EXPECT_EQ(header.variables->root.mlineStyleDictionary.value, 0U);
            EXPECT_EQ(header.variables->root.rootDictionary.value, 0U);
            EXPECT_EQ(text(headerGroups(header, allNames()).groups), firstGroups);
        }
        // A handle of the first part is still needed.
        EXPECT_FALSE(sampleHeader(each, suffix + 24).variables.has_value());
    }
}

TEST(DwgHeader, TheTimesAreDays) {
    EXPECT_EQ(dxfTime({2461357, 0}), 2461357.0);
    EXPECT_EQ(dxfTime({2461374, 86399999}), 2461374.0 + 86399999.0 / 86400000.0);
    // dwg-vuoto-2018: $TDUCREATE of the twin is 2461357.738472222.
    EXPECT_NEAR(dxfTime({2461357, 63804000}), 2461357.738472222, 1e-9);
}

TEST(DwgHeader, TheVariablesOfTheSecondPartHaveTheirPlace) {
    // The place of the variables that PT12 reads is known already; one that
    // AutoCAD does not write goes last.
    const core::RawGroups groups{{9, "$OTHER"},    {70, "1"},     {9, "$INSUNITS"}, {70, "6"},
                                 {9, "$DIMSCALE"}, {40, "1.0"},   {9, "$LUNITS"},   {70, "2"},
                                 {9, "$ACADVER"},  {1, "AC1032"}, {9, "$INSBASE"},  {10, "1.0"},
                                 {20, "2.0"},      {30, "0.0"}};
    EXPECT_EQ(text(inHeaderOrder(groups)),
              "$ACADVER 1=AC1032\n$INSBASE 10=1.0 20=2.0 30=0.0\n$DIMSCALE 40=1.0\n"
              "$LUNITS 70=2\n$INSUNITS 70=6\n$OTHER 70=1\n");
    EXPECT_TRUE(inHeaderOrder({}).empty());
}

TEST(DwgHeader, LeavesOutTheVariablesWhoseNameCannotBeRead) {
    const DwgHeader header = sampleHeader(kVersions.back());
    // The handle of the UCS is that of two variables: each one is told.
    const GroupsContext context{
        [](std::uint64_t handle) {
            return handle == kLayer || handle == kUcs ? std::nullopt : nameOfRecord(handle);
        },
        0,
        0,
        {}};
    const HeaderGroups given = headerGroups(header, context);
    EXPECT_EQ(given.unreadable, (std::vector<UnreadableVariable>{{"$CLAYER", "LAYER", kLayer},
                                                                 {"$PUCSNAME", "UCS", kUcs},
                                                                 {"$UCSNAME", "UCS", kUcs}}));
    std::string expected = text(headerGroups(header, allNames()).groups);
    for (const std::string_view line :
         {"$CLAYER 8=Muri\n", "\n$PUCSNAME 2=Pianta", "\n$UCSNAME 2=Pianta"}) {
        const std::size_t at = expected.find(line);
        ASSERT_NE(at, std::string::npos) << line;
        expected.erase(at, line.size());
    }
    EXPECT_EQ(text(given.groups), expected);
}

TEST(DwgHeader, EveryVariableThatNamesARecordKnowsItsType) {
    HeaderVars vars = sampleVars();
    for (HeaderSpaceVars* space : {&vars.first.paper, &vars.first.model}) {
        space->ucsOrthoReference = {5, kUcs};
        space->ucsBase = {5, kUcs};
    }
    DwgHeader header = sampleHeader(kVersions.back());
    header.variables = vars;
    const GroupsContext noNames{[](std::uint64_t /*handle*/) { return std::nullopt; }, 0, 0, {}};
    EXPECT_EQ(headerGroups(header, noNames).unreadable,
              (std::vector<UnreadableVariable>{{"$CLAYER", "LAYER", kLayer},
                                               {"$TEXTSTYLE", "STYLE", kTextStyle},
                                               {"$CELTYPE", "LTYPE", kLinetype},
                                               {"$DIMSTYLE", "DIMSTYLE", kDimStyle},
                                               {"$CMLSTYLE", "MLINESTYLE", kMlineStyle},
                                               {"$PUCSNAME", "UCS", kUcs},
                                               {"$PUCSORTHOREF", "UCS", kUcs},
                                               {"$PUCSBASE", "UCS", kUcs},
                                               {"$UCSNAME", "UCS", kUcs},
                                               {"$UCSORTHOREF", "UCS", kUcs},
                                               {"$UCSBASE", "UCS", kUcs}}));
}

TEST(DwgHeader, TheSeedIsAfterEveryObject) {
    HeaderVars vars;
    Container container;
    container.version = "AC1032";
    const auto seedAfter = [&](std::uint64_t stored, std::uint64_t highest) {
        vars.first.handseed = {0, stored};
        container.sections = {{"AcDb:Header", headerSection(vars, Version::AC1032)}};
        return readHeader(container, Version::AC1032, highest).handleSeed;
    };
    EXPECT_EQ(seedAfter(0x2A0, 0xFF), 0x2A0U);
    EXPECT_EQ(seedAfter(0x20, 0xFF), 0x100U);
    EXPECT_EQ(seedAfter(0, 0xFF), 0x100U);
    EXPECT_EQ(seedAfter(std::numeric_limits<std::uint64_t>::max(), 0xFF), 0x100U);
}

TEST(DwgHeader, AnAngleWithoutDegreesIsZero) {
    DwgHeader header = sampleHeader(kVersions.back());
    HeaderVars vars = sampleVars();
    vars.first.angbase = std::numeric_limits<double>::max();
    header.variables = vars;
    const auto groups = headerGroups(header, allNames()).groups;
    EXPECT_NE(text(groups).find("\n$ANGBASE 50=0.0\n"), std::string::npos);
}

TEST(DwgHeader, RefusesADamagedSection) {
    const Bytes section = headerSection(sampleVars(), Version::AC1032);
    const Error damaged{Error::Kind::Malformed, 0,
                        "damaged DWG file: the header section is damaged"};
    const auto expectDamaged = [&damaged](const Bytes& bytes) {
        const auto read = readHeaderVars(bytes, Version::AC1032, 0);
        ASSERT_FALSE(read.ok());
        EXPECT_EQ(read.error(), damaged);
    };
    constexpr std::size_t kSizeAt = 16;
    constexpr std::size_t kHighSizeAt = 20;
    constexpr std::size_t kBitsAt = 24;
    for (const std::size_t length : {std::size_t{0}, std::size_t{15}, std::size_t{18},
                                     std::size_t{22}, std::size_t{26}, std::size_t{100}}) {
        SCOPED_TRACE(length);
        expectDamaged({section.begin(), section.begin() + static_cast<std::ptrdiff_t>(length)});
    }
    Bytes sentinel = section;
    sentinel[0] ^= 1U;
    expectDamaged(sentinel);
    Bytes crc = section;
    crc[crc.size() - 18] ^= 1U;
    expectDamaged(crc);
    Bytes end = section;
    end.back() ^= 1U;
    expectDamaged(end);
    Bytes extra = section;
    extra.push_back(0);
    expectDamaged(extra);
    Bytes highSize = section;
    highSize[kHighSizeAt] = 1;
    expectDamaged(highSize);
    for (const std::size_t at : {kSizeAt, kBitsAt}) {
        SCOPED_TRACE(at);
        Bytes size = section;
        testing::put32(size, at, 0xFFFFFFFFU);
        expectDamaged(size);
    }
    // The bits do not even hold their own size, or the flag of the strings.
    for (const std::uint32_t bits : {0U, 31U, 32U}) {
        SCOPED_TRACE(bits);
        Bytes size = section;
        testing::put32(size, kBitsAt, bits);
        expectDamaged(size);
    }
    // Room for the frame and not for the variables.
    Bytes shortData = section;
    testing::put32(shortData, kBitsAt, 200);
    const auto read = readHeaderVars(shortData, Version::AC1032, 0);
    ASSERT_FALSE(read.ok());
    EXPECT_TRUE(read.error().message.starts_with("damaged DWG file: ")) << read.error().message;
}

// ---------------------------------------------------------------------------
// The whole file
// ---------------------------------------------------------------------------

/// A LAYER or a LTYPE with what its record needs in the DXF.
struct SampleLayer {
    CommonTableRecord common;
};

template <class Io>
void describe(Io& io, SampleLayer& layer) {
    describe(io, layer.common, "AcDbLayerTableRecord");
    io.dxfOnly(70, 0);
    io.dxfOnly(62, 7);
    io.dxfOnly(6, "Continuous");
}

struct SampleLinetype {
    CommonTableRecord common;
};

template <class Io>
void describe(Io& io, SampleLinetype& linetype) {
    describe(io, linetype.common, "AcDbLinetypeTableRecord");
    io.dxfOnly(70, 0);
    io.dxfOnly(3, "");
    io.dxfOnly(72, 65);
    io.dxfOnly(73, 0);
    io.dxfOnly(40, 0.0);
}

template <class Record>
testing::ObjectBuild record(FixedType type, std::uint64_t handle, std::string name) {
    Record sample;
    sample.common.object.handle = {0, handle};
    sample.common.object.owner = {4, 2};
    sample.common.name = std::move(name);
    return objectOf(handle, static_cast<std::uint16_t>(type), std::move(sample));
}

std::span<const ObjectType> sampleTypes() {
    static const std::array kTypes{
        fixedType<SampleLayer>(FixedType::Layer, DxfSection::Tables),
        fixedType<SampleLinetype>(FixedType::Ltype, DxfSection::Tables),
    };
    return kTypes;
}

/// The current layer is LAYER 12, the current linetype LTYPE 14.
DwgBuild fileWithHeader() {
    HeaderVars vars = sampleVars();
    for (Handle* none : {&vars.first.textstyle, &vars.first.dimstyle, &vars.first.cmlstyle,
                         &vars.first.paper.ucsName, &vars.first.model.ucsName}) {
        *none = {5, 0};
    }
    DwgBuild file;
    file.header = headerSection(vars, Version::AC1032);
    file.objects.push_back(record<SampleLayer>(FixedType::Layer, 0x10, "0"));
    file.objects.push_back(record<SampleLayer>(FixedType::Layer, kLayer, "Muri"));
    file.objects.push_back(record<SampleLinetype>(FixedType::Ltype, kLinetype, "Tratteggio"));
    return file;
}

DwgRead readSample(const DwgBuild& file) {
    auto read = readDwgFull(file.build(), sampleTypes());
    if (!read.ok()) {
        ADD_FAILURE() << read.error().message;
        return {};
    }
    return std::move(read).value();
}

/// The groups of the HEADER section.
core::RawGroups headerOf(const GroupFile& file) {
    const auto begin = file.groups.begin() + 2;
    return {begin, std::ranges::find(file.groups, core::RawGroup{0, "ENDSEC"})};
}

/// The bytes of the AcDb:Header section that the document keeps.
Bytes storedHeader(const core::Document& document) {
    const auto& dwg = document.raw().dwg;
    return dwg ? dwg->header : Bytes{};
}

std::string currentLayer(const core::Document& document) {
    const core::Layer* layer = document.layer(document.current().layer);
    return layer == nullptr ? "" : layer->name;
}

TEST(DwgHeader, TheDrawingTakesTheVariablesOfTheFile) {
    const DwgBuild file = fileWithHeader();
    const DwgRead read = readSample(file);
    EXPECT_EQ(read.result.report.warnings, std::vector<std::string>{});
    const core::Document& document = read.result.document;
    EXPECT_EQ(currentLayer(document), "Muri");
    const core::Linetype* linetype = document.linetype(document.current().linetype);
    ASSERT_NE(linetype, nullptr);
    EXPECT_EQ(linetype->name, "Tratteggio");
    EXPECT_EQ(document.current().color, core::Color::fromIndex(1));
    EXPECT_EQ(document.current().linetypeScale, 0.8);
    EXPECT_EQ(document.ltscale(), 2.5);
    EXPECT_EQ(document.nextId(), 0x2A0U);
    EXPECT_EQ(storedHeader(document), file.header);
}

TEST(DwgHeader, ACurrentLayerThatCannotBeReadLeavesTheOtherVariables) {
    const DwgBuild whole = fileWithHeader();
    DwgBuild file = whole;
    CommonObject cut;  // the record without its name
    cut.handle = {0, kLayer};
    file.objects[1] = objectOf(kLayer, static_cast<std::uint16_t>(FixedType::Layer), cut);
    const DwgRead read = readSample(file);

    std::string expected = text(headerOf(readSample(whole).groups));
    constexpr std::string_view kCurrent = "$CLAYER 8=Muri\n";
    const std::size_t at = expected.find(kCurrent);
    ASSERT_NE(at, std::string::npos);
    expected.erase(at, kCurrent.size());
    EXPECT_EQ(text(headerOf(read.groups)), expected);

    const auto& warnings = read.result.report.warnings;
    ASSERT_EQ(warnings.size(), 2U);
    EXPECT_TRUE(warnings[0].starts_with("object 12 (LAYER) kept as DWG data: ")) << warnings[0];
    EXPECT_EQ(warnings[1], "header variable $CLAYER kept as DWG data: LAYER 12 cannot be read");

    const core::Document& document = read.result.document;
    EXPECT_EQ(currentLayer(document), "0");
    EXPECT_EQ(document.ltscale(), 2.5);
    EXPECT_EQ(document.current().linetypeScale, 0.8);
    EXPECT_EQ(document.current().color, core::Color::fromIndex(1));
    EXPECT_EQ(document.units(), 6);
}

TEST(DwgHeader, ACurrentLayerThatIsNotInTheFileHasTheSameWarning) {
    const DwgBuild whole = fileWithHeader();
    DwgBuild file = whole;
    file.objects.erase(file.objects.begin() + 1);  // the LAYER 12
    const DwgRead read = readSample(file);
    EXPECT_EQ(read.result.report.warnings,
              (std::vector<std::string>{
                  "header variable $CLAYER kept as DWG data: LAYER 12 cannot be read"}));
    std::string expected = text(headerOf(readSample(whole).groups));
    constexpr std::string_view kCurrent = "$CLAYER 8=Muri\n";
    const std::size_t at = expected.find(kCurrent);
    ASSERT_NE(at, std::string::npos);
    expected.erase(at, kCurrent.size());
    EXPECT_EQ(text(headerOf(read.groups)), expected);
    EXPECT_EQ(currentLayer(read.result.document), "0");
}

TEST(DwgHeader, TheDrawingKeepsItsCodePage) {
    struct Case {
        std::uint16_t number;
        std::string name;
    };

    DwgBuild file = fileWithHeader();
    for (const auto& [number, name] :
         {Case{12, "dos850"}, Case{31, "gb2312"}, Case{42, "ANSI_1361"}}) {
        SCOPED_TRACE(name);
        file.codePage = number;
        const DwgRead read = readSample(file);
        EXPECT_NE(text(headerOf(read.groups)).find("\n$DWGCODEPAGE 3=" + name + "\n"),
                  std::string::npos);
        EXPECT_EQ(read.result.document.raw().codePage, name);
        EXPECT_EQ(read.result.report.warnings, std::vector<std::string>{});
    }
}

TEST(DwgHeader, AFileWhoseHeaderCannotBeReadOpens) {
    DwgBuild file = fileWithHeader();
    file.header = {0x11, 0x22, 0x33};
    const DwgRead read = readSample(file);
    EXPECT_EQ(read.result.report.warnings,
              (std::vector<std::string>{
                  "header variables kept as DWG data: the header section is damaged"}));
    EXPECT_EQ(text(headerOf(read.groups)),
              "$ACADVER 1=AC1032\n$ACADMAINTVER 90=0\n$DWGCODEPAGE 3=ANSI_1252\n$HANDSEED 5=15\n");
    EXPECT_EQ(storedHeader(read.result.document), file.header);
}

}  // namespace
}  // namespace tg::io::dwg
