// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The comparison of a drawing with its DXF twin, handle by handle
// (docs/verifica/domande.md, "I DWG"; docs/tappe/0.8.3/PT4-domande-dwg.md,
// point 4), on DXF files written by hand.

#include "dxf_compare.hpp"

#include "solid_space/geom2d/spline_fit.hpp"
#include "tg/core/document.hpp"
#include "tg/core/dwg_source.hpp"
#include "tg/core/raw_drawing.hpp"
#include "tg/core/spline.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/script/compare.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::script::detail {
namespace {

// script cannot include solid-space (docs/adr/0030, point 5): its band of
// rule N1 is a copy, kept equal here.
static_assert(kSplineBand == solid_space::geom2d::kRelativeFitError);

using Types = std::vector<std::string>;

/// Groups written "0 LINE|5 20|10 0.5": the code up to the first blank, then
/// the value, separated by '|'.
std::string groupText(std::string_view compact) {
    std::string text;
    while (!compact.empty()) {
        const std::string_view group = compact.substr(0, compact.find('|'));
        const std::size_t blank = group.find(' ');
        text += std::string{group.substr(0, blank)} + "\n" +
                (blank == std::string_view::npos ? "" : std::string{group.substr(blank + 1)}) +
                "\n";
        compact.remove_prefix(std::min(group.size() + 1, compact.size()));
    }
    return text;
}

/// A DXF by section, each one in the compact form of groupText().
struct Dxf {
    std::string header;  ///< after $ACADVER
    std::string classes;
    std::string tables;
    std::string blocks;
    std::string entities;
    std::string objects;
};

io::GroupFile groupsOf(const Dxf& dxf) {
    std::string text = groupText("0 SECTION|2 HEADER|9 $ACADVER|1 AC1032") + groupText(dxf.header) +
                       groupText("0 ENDSEC");
    const std::initializer_list<std::pair<std::string_view, const std::string*>> sections{
        {"CLASSES", &dxf.classes},
        {"TABLES", &dxf.tables},
        {"BLOCKS", &dxf.blocks},
        {"ENTITIES", &dxf.entities},
        {"OBJECTS", &dxf.objects}};
    for (const auto& [name, content] : sections) {
        text += groupText("0 SECTION|2 " + std::string{name}) + groupText(*content) +
                groupText("0 ENDSEC");
    }
    const io::Result<io::GroupFile> groups = io::readGroups(text + groupText("0 EOF"));
    if (!groups.ok()) {
        ADD_FAILURE() << groups.error().message << "\n" << text;
        return {};
    }
    return groups.value();
}

/// A document whose DWG has the objects `decoded` and, only as bits, `raw`.
core::Document documentWith(const std::vector<std::uint64_t>& decoded,
                            const std::vector<std::uint64_t>& raw = {}) {
    core::DwgSource source;
    source.version = "AC1032";
    const auto append = [&source](const std::vector<std::uint64_t>& handles, bool isDecoded) {
        for (const std::uint64_t handle : handles) {
            core::DwgObject object;
            object.handle = core::EntityId{handle};
            object.decoded = isDecoded;
            source.objects.push_back(std::move(object));
        }
    };
    append(decoded, true);
    append(raw, false);
    std::ranges::sort(source.objects, {},
                      [](const core::DwgObject& object) { return object.handle.value; });
    core::Document document = core::Document::newDrawing();
    core::RawDrawing drawing = document.raw();
    drawing.dwg = std::move(source);
    document.setRaw(std::move(drawing));
    return document;
}

/// The items of the answer in alphabetical order, or "same".
std::string compare(const Dxf& ours, const Dxf& twin, const core::Document& document,
                    const Types& types = {}, const Tolerances& tolerances = {}) {
    const io::GroupFile a = groupsOf(ours);
    const io::GroupFile b = groupsOf(twin);
    std::vector<std::string> items = compareWithTwin({a, b, document, types, tolerances});
    std::ranges::sort(items);
    std::string text;
    for (const std::string& item : items) {
        text += (text.empty() ? "" : "; ") + item;
    }
    return text.empty() ? "same" : text;
}

Dxf entities(std::string content) {
    Dxf dxf;
    dxf.entities = std::move(content);
    return dxf;
}

Dxf objects(std::string content) {
    Dxf dxf;
    dxf.objects = std::move(content);
    return dxf;
}

Dxf header(std::string content) {
    Dxf dxf;
    dxf.header = std::move(content);
    return dxf;
}

const core::Document& plain() {
    static const core::Document kDocument = documentWith({0x20, 0x21, 0x22});
    return kDocument;
}

// ---------------------------------------------------------------------------
// Groups

TEST(DxfCompare, EqualObjectsAreTheSame) {
    Dxf dxf;
    dxf.header = "9 $LTSCALE|40 1.0";
    dxf.classes = "0 CLASS|1 SUN|2 AcDbSun|3 SCENEOE|90 1153";
    dxf.tables = "0 TABLE|2 DIMSTYLE|5 A|0 DIMSTYLE|105 27|330 A|2 ISO-25|0 ENDTAB";
    dxf.blocks = "0 BLOCK|5 B|2 PIN|0 ENDBLK|5 C";
    dxf.entities = "0 LINE|5 20|10 0.5|20 1.0";
    dxf.objects = "0 DICTIONARY|5 D|281 1";
    EXPECT_EQ(compare(dxf, dxf, plain()), "same");
}

TEST(DxfCompare, NumbersWithinTheToleranceInForce) {
    const Dxf twin = entities("0 LINE|5 20|10 1.0");
    EXPECT_EQ(compare(entities("0 LINE|5 20|10 1"), twin, plain()), "same");
    EXPECT_EQ(compare(entities("0 LINE|5 20|10 1.0000000005"), twin, plain()), "same");
    EXPECT_EQ(compare(entities("0 LINE|5 20|10 1.000000002"), twin, plain()),
              "different 20 LINE 10");
    EXPECT_EQ(compare(entities("0 LINE|5 20|10 1.25"), twin, plain(), {}, {0.5}), "same");
}

TEST(DxfCompare, IntegersOfSixtyFourBits) {
    // The two are the same double.
    const Dxf twin = objects("0 XRECORD|5 20|160 9007199254740992");
    EXPECT_EQ(compare(objects("0 XRECORD|5 20|160 9007199254740993"), twin, plain()),
              "different 20 XRECORD 160");
    EXPECT_EQ(compare(objects("0 XRECORD|5 20|160 +9007199254740992"), twin, plain()), "same");
    // The ends of the range, whose difference is no std::int64_t.
    EXPECT_EQ(compare(objects("0 XRECORD|5 20|160 -9223372036854775808"),
                      objects("0 XRECORD|5 20|160 9223372036854775807"), plain()),
              "different 20 XRECORD 160");
    // The tolerances in force are of the integers too.
    EXPECT_EQ(compare(objects("0 XRECORD|5 20|160 9007199254740993"), twin, plain(), {}, {1.0}),
              "same");
    EXPECT_EQ(compare(objects("0 XRECORD|5 20|70 101"), objects("0 XRECORD|5 20|70 100"), plain(),
                      {}, {0.0, 0.01}),
              "same");
}

TEST(DxfCompare, TextsAndHandles) {
    const Dxf twin = entities("0 LINE|5 1A|330 1F|8 Muri");
    EXPECT_EQ(compare(entities("0 LINE|5 1a|330 1f|8 Muri"), twin, plain()), "same");
    EXPECT_EQ(compare(entities("0 LINE|5 1A|330 1E|8 Muri"), twin, plain()),
              "different 1A LINE 330");
    EXPECT_EQ(compare(entities("0 LINE|5 1A|330 1F|8 muri"), twin, plain()), "different 1A LINE 8");
    // A text that looks like a number is a text.
    EXPECT_EQ(compare(entities("0 TEXT|5 20|1 1.0"), entities("0 TEXT|5 20|1 1"), plain()),
              "different 20 TEXT 1");
}

TEST(DxfCompare, AGroupMoreOneLessAndAnotherOrder) {
    const Dxf twin = entities("0 LINE|5 20|8 0|62 1|10 0.0");
    EXPECT_EQ(compare(entities("0 LINE|5 20|8 0|62 1|10 0.0|39 2.0"), twin, plain()),
              "different 20 LINE 39");
    EXPECT_EQ(compare(entities("0 LINE|5 20|8 0|10 0.0"), twin, plain()), "different 20 LINE 62");
    EXPECT_EQ(compare(entities("0 LINE|5 20|8 0|62 1"), twin, plain()), "different 20 LINE 10");
    EXPECT_EQ(compare(entities("0 LINE|5 20|62 1|8 0|10 0.0"), twin, plain()),
              "different 20 LINE 8");
}

TEST(DxfCompare, CommentsDoNotCount) {
    EXPECT_EQ(compare(entities("0 LINE|5 20|999 ours|8 0"), entities("0 LINE|5 20|8 0|999 twin"),
                      plain()),
              "same");
}

TEST(DxfCompare, TypeAndSectionComeBeforeTheGroups) {
    const Dxf twin = entities("0 LINE|5 20|8 0");
    EXPECT_EQ(compare(entities("0 ARC|5 20|8 0"), twin, plain()), "different 20 LINE 0");
    Dxf moved;
    moved.blocks = "0 LINE|5 20|8 0";
    // Once: not a difference of order too.
    EXPECT_EQ(compare(moved, twin, plain()), "different 20 LINE section");
    // One of the two types is enough for the pair to be compared.
    EXPECT_EQ(compare(entities("0 ARC|5 20|8 0"), twin, plain(), {"ARC"}), "different 20 LINE 0");
    EXPECT_EQ(compare(entities("0 ARC|5 20|8 0"), twin, plain(), {"LINE"}), "different 20 LINE 0");
    EXPECT_EQ(compare(entities("0 ARC|5 20|8 0"), twin, plain(), {"CIRCLE"}), "same");
}

// ---------------------------------------------------------------------------
// Rules N1 and N2, the variables

/// A document with the spline 20 through `fitPoints` (none: by control
/// points), whose largest control point is 1000 and largest fit point 4000.
core::Document documentWithSpline(bool fitPoints, bool inBlock = false) {
    core::Spline spline;
    spline.controlPoints = {{0.0, 0.0}, {1.0, 0.0}, {2.0, 0.0}, {1000.0, 0.0}};
    spline.knots = {0.0, 0.0, 0.0, 0.0, 8.0, 8.0, 8.0, 8.0};
    if (fitPoints) {
        spline.fitPoints = {{0.0, 0.0}, {0.0, -4000.0}};
    }
    core::Document document = documentWith({0x20});
    core::EntityRecord record{core::EntityId{0x20}, spline};
    if (inBlock) {
        core::BlockDefinition block{"PIN"};
        block.entities.push_back(std::move(record));
        document.replaceBlock("PIN", std::move(block));
    } else {
        document.insert(std::move(record));
    }
    return document;
}

Dxf splineFile(double knot, double point) {
    return entities("0 SPLINE|5 20|40 0.0|40 " + io::formatNumber(knot) + "|40 8.0|10 " +
                    io::formatNumber(point) + "|20 0.0|30 0.0|42 0.0000001");
}

TEST(DxfCompare, SplinePointsWithinTheBandOfTheFitPoints) {
    const Dxf twin = splineFile(4.0, 1.0);
    const double fit = kSplineBand * 4000.0;
    const double control = kSplineBand * 1000.0;
    for (const bool inBlock : {false, true}) {
        const core::Document withFit = documentWithSpline(true, inBlock);
        EXPECT_EQ(compare(splineFile(4.0, 1.0 + (fit * 0.99)), twin, withFit), "same");
        EXPECT_EQ(compare(splineFile(4.0, 1.0 + (fit * 1.01)), twin, withFit),
                  "different 20 SPLINE 10");
        const core::Document without = documentWithSpline(false, inBlock);
        EXPECT_EQ(compare(splineFile(4.0, 1.0 + (control * 0.99)), twin, without), "same");
        EXPECT_EQ(compare(splineFile(4.0, 1.0 + (control * 1.01)), twin, without),
                  "different 20 SPLINE 10");
    }
}

TEST(DxfCompare, SplineKnotsWithinTheBandOfTheLastOne) {
    const core::Document document = documentWithSpline(true);
    const Dxf twin = splineFile(4.0, 1.0);
    const double band = kSplineBand * 8.0;
    EXPECT_EQ(compare(splineFile(4.0 + (band * 0.9), 1.0), twin, document), "same");
    EXPECT_EQ(compare(splineFile(4.0 + (band * 1.1), 1.0), twin, document),
              "different 20 SPLINE 40");
    // The band is of SPLINE only, and of these groups only.
    EXPECT_EQ(
        compare(entities("0 LINE|5 20|10 1.0000000001"), entities("0 LINE|5 20|10 1.0"), document),
        "same");
}

TEST(DxfCompare, SplineOutsideTheModelTakesTheSizeFromItsGroups) {
    // Not handled: with a Z that changes the model has no spline 20.
    const auto file = [](double z, std::string_view fit) {
        return entities("0 SPLINE|5 20|40 1.0|10 1.0|20 0.0|30 " + io::formatNumber(z) +
                        std::string{fit});
    };
    const double z = 1.0 + (kSplineBand * 500.0);
    EXPECT_EQ(compare(file(z, "|11 1000.0"), file(1.0, "|11 1000.0"), plain()), "same");
    EXPECT_EQ(compare(file(z, ""), file(1.0, ""), plain()), "different 20 SPLINE 30");
}

TEST(DxfCompare, SplineMagnitude) {
    core::Spline spline;
    EXPECT_EQ(splineMagnitude(spline), 0.0);
    spline.controlPoints = {{1.0, -7.0}, {3.0, 2.0}};
    EXPECT_EQ(splineMagnitude(spline), 7.0);
    spline.fitPoints = {{-5.0, 1.0}};
    EXPECT_EQ(splineMagnitude(spline), 5.0);
    // The common Z is a coordinate of the ones and of the others.
    spline.z = -1000.0;
    EXPECT_EQ(splineMagnitude(spline), 1000.0);
    spline.fitPoints.clear();
    EXPECT_EQ(splineMagnitude(spline), 1000.0);
}

TEST(DxfCompare, TheCommonZIsInTheBandOfASpline) {
    core::Spline spline;
    spline.controlPoints = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}};
    spline.knots = {0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0};
    spline.z = 1000.0;
    core::Document document = documentWith({0x20});
    document.insert(core::EntityRecord{core::EntityId{0x20}, spline});
    const auto file = [](double x) {
        return entities("0 SPLINE|5 20|10 " + io::formatNumber(x) + "|20 0.0|30 1000.0");
    };
    // 2^-44 of 1000 is 5.7e-11, of 1 is 5.7e-14.
    EXPECT_EQ(compare(file(1.0 + 2e-11), file(1.0), document), "same");
    EXPECT_EQ(compare(file(1.0 + 6e-11), file(1.0), document), "different 20 SPLINE 10");
}

TEST(DxfCompare, HeaderDates) {
    const Dxf twin = header("9 $TDCREATE|40 2461000.5|9 $LTSCALE|40 1.0");
    EXPECT_EQ(compare(header("9 $TDCREATE|40 2461000.500000007|9 $LTSCALE|40 1.0"), twin, plain()),
              "same");
    EXPECT_EQ(compare(header("9 $TDCREATE|40 2461000.50000002|9 $LTSCALE|40 1.0"), twin, plain()),
              "different HEADER $TDCREATE");
    // The wider tolerance is of the dates only.
    EXPECT_EQ(compare(header("9 $TDCREATE|40 2461000.5|9 $LTSCALE|40 1.000000007"), twin, plain()),
              "different HEADER $LTSCALE");
}

TEST(DxfCompare, HeaderVariablesByName) {
    const Dxf twin = header("9 $LTSCALE|40 1.0|9 $INSBASE|10 0.0|20 0.0|30 0.0");
    // By name, whatever the order.
    EXPECT_EQ(compare(header("9 $INSBASE|10 0.0|20 0.0|30 0.0|9 $LTSCALE|40 1.0"), twin, plain()),
              "same");
    EXPECT_EQ(compare(header("9 $LTSCALE|40 1.0|9 $INSBASE|10 0.0|20 5.0|30 0.0"), twin, plain()),
              "different HEADER $INSBASE");
    EXPECT_EQ(compare(header("9 $LTSCALE|40 1.0|9 $ORTHOMODE|70 0"), twin, plain()),
              "different HEADER $INSBASE; different HEADER $ORTHOMODE");
}

TEST(DxfCompare, SkippedVariables) {
    EXPECT_EQ(compare(header("9 $HANDSEED|5 200"), header("9 $HANDSEED|5 100"), plain()), "same");
    EXPECT_EQ(compare(header("9 $HANDSEED|5 200"), Dxf{}, plain()), "same");
    EXPECT_EQ(compare(Dxf{}, header("9 $HANDSEED|5 200"), plain()), "same");
    EXPECT_EQ(compare(header("9 $LASTSAVEDBY|1 utente"), header("9 $LASTSAVEDBY|1 "), plain()),
              "same");
    EXPECT_EQ(compare(header("9 $LASTSAVEDBY|1 utente"), header("9 $LASTSAVEDBY|1 altro"), plain()),
              "different HEADER $LASTSAVEDBY");
}

TEST(DxfCompare, ClassesByName) {
    Dxf ours;
    ours.classes = "0 CLASS|1 SUN|90 1|0 CLASS|1 MLEADER|90 2";
    Dxf twin;
    twin.classes = "0 CLASS|1 SUN|90 1|0 CLASS|1 MATERIAL|90 2";
    EXPECT_EQ(compare(ours, twin, plain()),
              "different CLASSES MATERIAL; different CLASSES MLEADER");
    twin.classes = "0 CLASS|1 MLEADER|90 3|0 CLASS|1 SUN|90 1";
    EXPECT_EQ(compare(ours, twin, plain()), "different CLASSES MLEADER");
}

TEST(DxfCompare, TypesChooseWhatIsCompared) {
    Dxf ours = header("9 $LTSCALE|40 1.0");
    ours.classes = "0 CLASS|1 SUN|90 1";
    ours.entities = "0 LINE|5 20|10 0.0|0 CIRCLE|5 21|40 1.0";
    Dxf twin = header("9 $LTSCALE|40 2.0");
    twin.classes = "0 CLASS|1 SUN|90 2";
    twin.entities = "0 LINE|5 20|10 1.0|0 CIRCLE|5 21|40 2.0";
    EXPECT_EQ(compare(ours, twin, plain(), {"LINE"}), "different 20 LINE 10");
    EXPECT_EQ(compare(ours, twin, plain(), {"HEADER"}), "different HEADER $LTSCALE");
    EXPECT_EQ(compare(ours, twin, plain(), {"CLASSES"}), "different CLASSES SUN");
    EXPECT_EQ(compare(ours, twin, plain(), {"ARC"}), "same");
    EXPECT_EQ(compare(ours, twin, plain()),
              "different 20 LINE 10; different 21 CIRCLE 40; different CLASSES SUN; "
              "different HEADER $LTSCALE");
}

// The form without types= (docs/tappe/0.8.3/PT30-tempo-e-grezzi.md, point 0):
// what a filter does not ask for, it says.
TEST(DxfCompare, WithoutTypesTheWholeFileIsCompared) {
    const auto file = [](std::string_view scale, std::string_view instances, std::string_view color,
                         std::string_view objects) {
        Dxf dxf = header("9 $LTSCALE|40 " + std::string{scale});
        dxf.classes = "0 CLASS|1 SUN|90 " + std::string{instances};
        dxf.tables =
            "0 TABLE|2 LAYER|5 A|0 LAYER|5 B|2 Muri|62 " + std::string{color} + "|0 ENDTAB";
        dxf.blocks = "0 BLOCK|5 C|2 PIN|0 ENDBLK|5 D";
        dxf.entities = "0 LINE|5 20|10 0.0";
        dxf.objects = std::string{objects};
        return dxf;
    };
    const core::Document document = documentWith({0xA, 0xB, 0xC, 0xD, 0x20, 0x21, 0x22, 0x23});
    const std::string_view ordered = "0 DICTIONARY|5 21|281 1|0 LAYOUT|5 22|1 A|0 XRECORD|5 23";
    const std::string_view moved = "0 DICTIONARY|5 21|281 1|0 XRECORD|5 23|0 LAYOUT|5 22|1 A";
    const Dxf twin = file("1.0", "1", "7", ordered);
    EXPECT_EQ(compare(twin, twin, document), "same");
    // A type that types=LINE does not ask for.
    const Dxf colored = file("1.0", "1", "3", ordered);
    EXPECT_EQ(compare(colored, twin, document, {"LINE"}), "same");
    EXPECT_EQ(compare(colored, twin, document), "different B LAYER 62");
    // The two pseudo-types.
    EXPECT_EQ(compare(file("2.0", "2", "7", ordered), twin, document),
              "different CLASSES SUN; different HEADER $LTSCALE");
    // The order is of every object, also between two types.
    const Dxf shuffled = file("1.0", "1", "7", moved);
    EXPECT_EQ(compare(shuffled, twin, document, {"LAYOUT"}), "same");
    EXPECT_EQ(compare(shuffled, twin, document), "order OBJECTS 22");
}

// ---------------------------------------------------------------------------
// The six outcomes, the references, the order

TEST(DxfCompare, EveryObjectHasOneOutcome) {
    // 20 in both and different; 21 raw; 22 missing; 23 not in the DWG; 24
    // only in the DWG; 25 made by our writer.
    const core::Document document = documentWith({0x20, 0x22, 0x24}, {0x21});
    const Dxf ours = entities("0 LINE|5 20|8 A|0 POINT|5 24|8 0|0 TEXT|5 25|8 0");
    const Dxf twin =
        entities("0 LINE|5 20|8 B|0 SURFACE|5 21|8 0|0 CIRCLE|5 22|8 0|0 ARC|5 23|8 0");
    EXPECT_EQ(compare(ours, twin, document),
              "different 20 LINE 8; dwg-only POINT 1; extra 25 TEXT; missing 22 CIRCLE; "
              "not-in-dwg ARC 1; raw SURFACE 1");
    // Only the types asked for.
    EXPECT_EQ(compare(ours, twin, document, {"POINT", "CIRCLE"}),
              "dwg-only POINT 1; missing 22 CIRCLE");
}

TEST(DxfCompare, CountsAloneWithoutSame) {
    const std::string line = "0 LINE|5 20|8 0";
    EXPECT_EQ(compare(entities(line), entities(line + "|0 ARC|5 90|8 0"), plain()),
              "not-in-dwg ARC 1");
    EXPECT_EQ(compare(entities(line), entities(line + "|0 ARC|5 90|8 0|0 ARC|5 91|8 0"), plain()),
              "not-in-dwg ARC 2");
}

TEST(DxfCompare, ADocumentWithoutDwgHasNoMap) {
    const core::Document document = core::Document::newDrawing();
    EXPECT_EQ(compare(entities("0 LINE|5 20|8 0"), entities("0 LINE|5 21|8 0"), document),
              "extra 20 LINE; not-in-dwg LINE 1");
}

TEST(DxfCompare, AHandleWrittenTwiceIsExtra) {
    EXPECT_EQ(
        compare(entities("0 LINE|5 20|8 0|0 LINE|5 20|8 0"), entities("0 LINE|5 20|8 0"), plain()),
        "extra 20 LINE");
}

TEST(DxfCompare, FirstObjectOutOfOrder) {
    const std::string first = "0 LINE|5 20|8 0|";
    const std::string second = "0 LINE|5 21|8 0|";
    const std::string third = "0 ARC|5 22|8 0|";
    const Dxf twin = entities(first + second + third);
    EXPECT_EQ(compare(entities(first + third + second), twin, plain()), "order ENTITIES 21");
    EXPECT_EQ(compare(entities(third + second + first), twin, plain()), "order ENTITIES 20");
    // Among the objects compared only: the two LINE are in order.
    EXPECT_EQ(compare(entities(first + third + second), twin, plain(), {"LINE"}), "same");
    // An object on one side does not put the others out of place.
    EXPECT_EQ(compare(entities(first + third), twin, plain()), "missing 21 LINE");
}

TEST(DxfCompare, DictionaryEntriesToExcludedObjects) {
    // B1 only in the twin and outside the DWG, B2 only in the DWG.
    const core::Document document = documentWith({0xA, 0xB2, 0xB3});
    for (const std::string code : {"350", "360"}) {
        for (const std::string type : {"DICTIONARY", "ACDBDICTIONARYWDFLT"}) {
            // The entry `name` to `handle`, then one that both files have.
            const auto file = [&](std::string_view name, std::string_view handle,
                                  std::string_view target) {
                std::string text = "0 ";
                text.append(type).append("|5 A|330 0|281 1|3 ").append(name);
                text.append("|").append(code).append(" ").append(handle);
                text.append("|3 KEPT|").append(code).append(" B3|0 XRECORD|5 B3|330 A|280 1|0 ");
                text.append(target).append("|5 ").append(handle).append("|330 A");
                return objects(std::move(text));
            };
            const Dxf ours = file("OURS", "B2", "PLACEHOLDER");
            const Dxf twin = file("TWIN", "B1", "SUN");
            EXPECT_EQ(compare(ours, twin, document, {type}), "same") << code << " " << type;
            EXPECT_EQ(compare(ours, twin, document), "dwg-only PLACEHOLDER 1; not-in-dwg SUN 1")
                << code << " " << type;
        }
    }
}

TEST(DxfCompare, ReferencesToObjectsOfNeitherFileStay) {
    // Not excluded only because nobody has the object.
    EXPECT_EQ(compare(entities("0 LINE|5 20|330 F0|8 0"), entities("0 LINE|5 20|8 0"), plain()),
              "different 20 LINE 8");
    // A reference to a raw or missing object stays too.
    const core::Document document = documentWith({0x20}, {0x21});
    EXPECT_EQ(compare(entities("0 LINE|5 20|8 0"),
                      entities("0 LINE|5 20|330 21|8 0|0 SURFACE|5 21|8 0"), document, {"LINE"}),
              "different 20 LINE 330");
}

// dwg-vuoto-2010 reduced (PT22): 6B refers to dictionaries that the filter
// leaves out, and the wrapper of the extension dictionary of the LAYOUT 73 is
// on one side only.
TEST(DxfCompare, WrappersEmptiedByExcludedReferences) {
    const core::Document document = documentWith({0x6B, 0x73});
    const std::string sort = "0 SORTENTSTABLE|5 6B|330 0|";
    const std::string layout = "0 LAYOUT|5 73|";
    const std::string rest = "330 0|100 AcDbPlotSettings|1 A4|";
    const Dxf with =
        objects(sort + "360 E1|360 E2|8 0|" + layout + "102 {ACAD_XDICTIONARY|360 E1|102 }|" +
                rest + "0 DICTIONARY|5 E1|330 73|0 DICTIONARY|5 E2|330 6B");
    const Dxf without = objects(sort + "8 0|" + layout + rest);
    const Types types{"SORTENTSTABLE", "LAYOUT"};
    EXPECT_EQ(compare(without, with, document, types), "same");
    EXPECT_EQ(compare(without, with, document, {"SORTENTSTABLE", "LAYOUT", "DICTIONARY"}),
              "not-in-dwg DICTIONARY 2");
    // From the other side: the two dictionaries only in the DWG.
    const core::Document mapped = documentWith({0x6B, 0x73, 0xE1, 0xE2});
    EXPECT_EQ(compare(with, without, mapped, types), "same");
    EXPECT_EQ(compare(with, without, mapped, {"SORTENTSTABLE", "LAYOUT", "DICTIONARY"}),
              "dwg-only DICTIONARY 2");
    // A wrapper that was empty in the file is not ours to remove.
    const Dxf empty = objects(sort + "8 0|" + layout + "102 {ACAD_XDICTIONARY|102 }|" + rest);
    EXPECT_EQ(compare(without, empty, document, types), "different 73 LAYOUT 102");
    EXPECT_EQ(compare(empty, empty, document, types), "same");
}

TEST(DxfCompare, ReactorsKeepTheOnesThatStay) {
    const core::Document document = documentWith({0x20, 0x21, 0x22});
    const std::string others = "|0 ARC|5 21|8 0|0 ARC|5 22|8 0";
    const auto line = [](const std::string& reactors) {
        return "0 LINE|5 20|102 {ACAD_REACTORS|" + reactors + "|102 }|330 1F";
    };
    const Dxf twin = entities(line("330 E1|330 21") + others + "|0 SUN|5 E1|330 0");
    EXPECT_EQ(compare(entities(line("330 21") + others), twin, document, {"LINE"}), "same");
    EXPECT_EQ(compare(entities(line("330 22") + others), twin, document, {"LINE"}),
              "different 20 LINE 330");
    // Without the valid one the wrapper goes: ours, which has it, differs.
    const Dxf emptied = entities(line("330 E1") + others + "|0 SUN|5 E1|330 0");
    EXPECT_EQ(compare(entities("0 LINE|5 20|330 1F" + others), emptied, document, {"LINE"}),
              "same");
    EXPECT_EQ(compare(entities(line("330 21") + others), emptied, document, {"LINE"}),
              "different 20 LINE 330");
}

// ---------------------------------------------------------------------------
// CELLSTYLEMAP, whose handles the DXF invents

/// The dictionaries 97 and 99, each with a map, as in
/// dwg-stile-tabella-base-2018.
std::string mapDictionaries(const std::string& of97, const std::string& of99) {
    return "0 DICTIONARY|5 97|330 0|281 1|3 ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP|360 " +
           of97 + "|0 DICTIONARY|5 99|330 0|281 1|3 ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP|" +
           "360 " + of99 + "|";
}

std::string cellStyleMap(const std::string& handle, const std::string& owner) {
    return "0 CELLSTYLEMAP|5 " + handle + "|102 {ACAD_REACTORS|330 " + owner + "|102 }|330 " +
           owner + "|100 AcDbCellStyleMap|90 3|300 " + (owner == "99" ? "Nuovo" : "Standard") + "|";
}

TEST(DxfCompare, CellStyleMapsMatchByOwnerNotByHandle) {
    const core::Document document = documentWith({0x97, 0x99});
    const Dxf twin = objects(mapDictionaries("160", "161") + cellStyleMap("161", "99") +
                             cellStyleMap("160", "97"));
    const Types types{"DICTIONARY", "CELLSTYLEMAP"};
    // The two numbers swapped, or new ones, with their references.
    EXPECT_EQ(compare(objects(mapDictionaries("161", "160") + cellStyleMap("160", "99") +
                              cellStyleMap("161", "97")),
                      twin, document, types),
              "same");
    EXPECT_EQ(compare(objects(mapDictionaries("201", "200") + cellStyleMap("200", "99") +
                              cellStyleMap("201", "97")),
                      twin, document, types),
              "same");
    // The same maps in the other order.
    EXPECT_EQ(compare(objects(mapDictionaries("161", "160") + cellStyleMap("161", "97") +
                              cellStyleMap("160", "99")),
                      twin, document, types),
              "order OBJECTS 161");
    // Another content.
    EXPECT_EQ(compare(objects(mapDictionaries("161", "160") + "0 CELLSTYLEMAP|5 160|" +
                              "102 {ACAD_REACTORS|330 99|102 }|330 99|100 AcDbCellStyleMap|" +
                              "90 4|300 Nuovo|" + cellStyleMap("161", "97")),
                      twin, document, types),
              "different 161 CELLSTYLEMAP 90");
}

TEST(DxfCompare, AnEntryToTheMapOfAnotherOwnerFails) {
    const core::Document document = documentWith({0x97, 0x99});
    const Dxf twin = objects(mapDictionaries("160", "161") + cellStyleMap("161", "99") +
                             cellStyleMap("160", "97"));
    // Both entries of ours lead to the map of 97: that of 99 has no pair.
    const Dxf one = objects(mapDictionaries("160", "160") + cellStyleMap("161", "99") +
                            cellStyleMap("160", "97"));
    EXPECT_EQ(compare(one, twin, document, {"DICTIONARY"}), "different 99 DICTIONARY 3");
    // Each entry to the map of the other: the numbers of the twin, the
    // identities wrong.
    const Dxf crossed = objects(mapDictionaries("160", "161") + cellStyleMap("161", "97") +
                                cellStyleMap("160", "99"));
    EXPECT_NE(compare(crossed, twin, document, {"DICTIONARY"}), "same");
    EXPECT_EQ(compare(crossed, twin, document, {"CELLSTYLEMAP"}),
              "extra 160 CELLSTYLEMAP; extra 161 CELLSTYLEMAP; not-in-dwg CELLSTYLEMAP 2");
}

TEST(DxfCompare, AReferenceToAMapFollowsItsIdentity) {
    const core::Document document = documentWith({0x20, 0x97, 0x99});
    const std::string twinMaps =
        mapDictionaries("160", "161") + cellStyleMap("161", "99") + cellStyleMap("160", "97");
    const std::string ourMaps =
        mapDictionaries("161", "160") + cellStyleMap("160", "99") + cellStyleMap("161", "97");
    const Dxf twin = objects(twinMaps + "0 TABLESTYLE|5 20|360 161");
    EXPECT_EQ(compare(objects(ourMaps + "0 TABLESTYLE|5 20|360 160"), twin, document), "same");
    // The same number is another map.
    EXPECT_EQ(compare(objects(ourMaps + "0 TABLESTYLE|5 20|360 161"), twin, document),
              "different 20 TABLESTYLE 360");
}

TEST(DxfCompare, AMapOfTheDwgKeepsItsHandle) {
    // In the handle map of the DWG: an object as the others.
    const core::Document document = documentWith({0x97, 0x99, 0x160, 0x161});
    const Dxf twin = objects(mapDictionaries("160", "161") + cellStyleMap("161", "99") +
                             cellStyleMap("160", "97"));
    EXPECT_EQ(compare(twin, twin, document), "same");
    const Dxf swapped = objects(mapDictionaries("161", "160") + cellStyleMap("160", "99") +
                                cellStyleMap("161", "97"));
    EXPECT_NE(compare(swapped, twin, document), "same");
}

// dwg-vuoto-2018 before and after PT23 writes the maps.
TEST(DxfCompare, DictionaryWithAMapNotWrittenYet) {
    const core::Document document = documentWith({0x95, 0x96});
    const auto file = [](const std::string& entry, const std::string& map) {
        return objects("0 DICTIONARY|5 95|330 0|281 1" + entry + "|3 OTHER|360 96|" + map +
                       "0 DICTIONARY|5 96|330 95|281 1");
    };
    const Dxf twin = file("|3 CELLS|360 159", "0 CELLSTYLEMAP|5 159|330 95|90 3|");
    const Types types{"DICTIONARY"};
    EXPECT_EQ(compare(file("", ""), twin, document, types), "same");
    const Dxf written = file("|3 CELLS|360 200", "0 CELLSTYLEMAP|5 200|330 95|90 3|");
    EXPECT_EQ(compare(written, twin, document, types), "same");
    const Dxf wrong = file("|3 CELLS|360 96", "0 CELLSTYLEMAP|5 200|330 95|90 3|");
    EXPECT_NE(compare(wrong, twin, document, types), "same");
}

TEST(DxfCompare, HexHandle) {
    EXPECT_EQ(hexHandle(0), "0");
    EXPECT_EQ(hexHandle(0x1aF), "1AF");
    EXPECT_EQ(hexHandle(0xFFFFFFFFFFFFFFFFU), "FFFFFFFFFFFFFFFF");
}

}  // namespace
}  // namespace tg::script::detail
