// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "json.hpp"
#include "tg/core/grips.hpp"
#include "tg/core/line.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/io/io.hpp"
#include "zip.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io {
namespace {

class FixtureNumbers {
public:
    explicit FixtureNumbers(std::uint32_t seed) : m_engine(seed) {}

    double next() { return static_cast<double>(m_engine() % 100000) / 100.0; }

private:
    std::mt19937 m_engine;
};

std::vector<detail::ZipPart> fixture() {
    const auto drawing = writeDxf(core::Document{}, DxfVersion::R2018);
    EXPECT_TRUE(drawing.ok());
    return {{"mimetype", "application/vnd.tecnigrafo.cadx", true},
            {"manifest.json",
             R"({"format":1,"generator":"test","parts":["mimetype","drawing.dxf"]})", false},
            {"drawing.dxf", drawing.ok() ? drawing.value() : std::string{}, false}};
}

TEST(Cadx, LayersAndPropertiesTravelInTheDrawing) {
    // The .cadx does not change: the tables are in drawing.dxf (package
    // 0.6-P10).
    core::Document document = core::Document::newDrawing();
    core::Layer walls;
    walls.name = "Walls";
    walls.color = core::Color::fromRgb({10, 20, 30});
    walls.linetype = document.continuousLinetype();
    walls.lineweight = 50;
    walls.locked = true;
    const core::LayerId layer = document.addLayer(walls);
    const core::LinetypeId dashed = document.addLinetype(
        core::Linetype{{}, "ACAD_ISO02W100", "ISO dash", core::LinetypePattern{{12.0, -3.0}}, {}});
    core::CurrentProperties current = document.current();
    current.layer = layer;
    current.color = core::Color::fromIndex(3);
    document.setCurrent(current);
    const auto id = document.add(core::Line{{0.0, 0.0}, {1.0, 1.0}});
    core::EntityProperties properties = document.find(id)->properties;
    properties.linetype = dashed;
    properties.linetypeScale = 2.0;
    properties.lineweight = 18;
    document.setProperties(id, properties);
    document.setLtscale(4.0);

    const auto written = writeCadx(document);
    ASSERT_TRUE(written.ok()) << written.error().message;
    const auto read = readCadx(written.value());
    ASSERT_TRUE(read.ok()) << read.error().message;
    const auto& copy = read.value().document;
    ASSERT_NE(copy.findLayer("Walls"), nullptr);
    EXPECT_EQ(copy.findLayer("Walls")->color, walls.color);
    EXPECT_TRUE(copy.findLayer("Walls")->locked);
    EXPECT_EQ(copy.findLayer("Walls")->lineweight, 50);
    ASSERT_NE(copy.findLinetype("ACAD_ISO02W100"), nullptr);
    EXPECT_EQ(copy.findLinetype("ACAD_ISO02W100")->pattern.elements,
              (std::vector<double>{12.0, -3.0}));
    ASSERT_NE(copy.find(id), nullptr);
    EXPECT_EQ(copy.find(id)->properties, properties);
    EXPECT_EQ(copy.current(), document.current());
    EXPECT_EQ(copy.ltscale(), 4.0);
    const auto again = writeCadx(copy);
    ASSERT_TRUE(again.ok());
    EXPECT_EQ(again.value(), written.value());
}

TEST(Cadx, CurrentRgbTravelsAsAciAndEntityRgbSurvives) {
    const auto rgb = core::Color::fromRgb({254, 0, 0});
    auto newDrawing = core::Document::newDrawing();
    auto current = newDrawing.current();
    current.color = rgb;
    newDrawing.setCurrent(current);

    auto parts = fixture();
    parts[2].bytes =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1032\n"
        "9\n$CECOLOR\n62\n3\n420\n16646144\n0\nENDSEC\n0\nEOF\n";
    auto legacy = readCadx(detail::writeZip(parts));
    ASSERT_TRUE(legacy.ok()) << legacy.error().message;
    ASSERT_EQ(legacy.value().document.current().color, rgb);

    for (auto* document : {&newDrawing, &legacy.value().document}) {
        const auto id = document->add(core::Line{{0.0, 0.0}, {1.0, 1.0}});

        const auto written = writeCadx(*document);
        ASSERT_TRUE(written.ok()) << written.error().message;
        EXPECT_EQ(document->current().color, rgb);
        const auto archive = detail::readZip(written.value());
        ASSERT_TRUE(archive.ok());
        const auto drawing =
            std::ranges::find(archive.value(), "drawing.dxf", &detail::ZipPart::name);
        ASSERT_NE(drawing, archive.value().end());
        const auto decoded = readGroups(drawing->bytes);
        ASSERT_TRUE(decoded.ok());
        const auto& groups = decoded.value().groups;
        const auto variable = std::ranges::find(groups, core::RawGroup{9, "$CECOLOR"});
        ASSERT_NE(variable, groups.end());
        const auto end = std::find_if(variable + 1, groups.end(), [](const core::RawGroup& group) {
            return group.code == 9 || group.code == 0;
        });
        EXPECT_EQ(core::RawGroups(variable + 1, end), (core::RawGroups{{62, "1"}}));

        const auto read = readCadx(written.value());
        ASSERT_TRUE(read.ok()) << read.error().message;
        EXPECT_EQ(read.value().document.current().color, core::Color::fromIndex(1));
        ASSERT_NE(read.value().document.find(id), nullptr);
        EXPECT_EQ(read.value().document.find(id)->properties.color, rgb);
    }
}

TEST(Cadx, GridAndAttdispTravelInTheDrawing) {
    // The state travels in drawing.dxf (the VPORT table and $ATTMODE): the
    // native format does not move standard DXF data (docs/formati/cadx.md).
    core::Document document = core::Document::newDrawing();
    core::GridSettings grid;
    grid.snapOn = true;
    grid.gridOn = false;
    grid.gridUnit = {0, 10};
    grid.snapBase = {3, 4};
    grid.ucsIcon = 1;
    document.setGrid(grid);
    document.setAttributeDisplay(core::AttributeDisplay::On);
    const auto written = writeCadx(document);
    ASSERT_TRUE(written.ok()) << written.error().message;
    const auto read = readCadx(written.value());
    ASSERT_TRUE(read.ok()) << read.error().message;
    EXPECT_EQ(read.value().document.grid(), grid);
    EXPECT_EQ(read.value().document.attributeDisplay(), core::AttributeDisplay::On);
    const auto again = writeCadx(read.value().document);
    ASSERT_TRUE(again.ok());
    EXPECT_EQ(again.value(), written.value());
}

TEST(Cadx, WritesDeterministicOrderedArchiveAndPreservesOpaqueData) {
    core::Document document;
    core::RawDrawing raw;
    raw.nativeParts = {
        {"z-data", std::string("\0\xff\n", 3)},
        {"extensions.json", " {\"opaque\": 2} \n"},
        {"thumbnail.png", "opaque PNG bytes"},
        {"manifest.json",
         R"({"unknown":{"z":1e999,"a":[true,null,"中"]},"format":1,"generator":"old","parts":[]})"}};
    document.setRaw(raw);
    const auto first = writeCadx(document);
    ASSERT_TRUE(first.ok()) << first.error().message;
    const auto second = writeCadx(document);
    ASSERT_TRUE(second.ok());
    EXPECT_EQ(first.value(), second.value());
    const auto parts = detail::readZip(first.value());
    ASSERT_TRUE(parts.ok());
    ASSERT_EQ(parts.value().size(), 6);
    EXPECT_EQ(parts.value()[0].name, "mimetype");
    EXPECT_TRUE(parts.value()[0].stored);
    EXPECT_EQ(parts.value()[1].name, "manifest.json");
    EXPECT_EQ(parts.value()[2].name, "drawing.dxf");
    EXPECT_EQ(parts.value()[3].name, "extensions.json");
    EXPECT_EQ(parts.value()[4].name, "thumbnail.png");
    EXPECT_EQ(parts.value()[5].name, "z-data");
    const auto reread = readCadx(first.value());
    ASSERT_TRUE(reread.ok());
    for (const auto& part : raw.nativeParts) {
        if (part.name != "manifest.json") {
            const auto& actual = reread.value().document.raw().nativeParts;
            const auto found = std::ranges::find(actual, part.name, &core::NativePart::name);
            ASSERT_NE(found, actual.end());
            EXPECT_EQ(found->bytes, part.bytes);
        }
    }
    const auto manifest = detail::readJson(parts.value()[1].bytes);
    ASSERT_TRUE(manifest.ok());
    EXPECT_EQ(manifest.value().members.front().first, "unknown");
    const auto rewritten = writeCadx(reread.value().document);
    ASSERT_TRUE(rewritten.ok());
    EXPECT_EQ(rewritten.value(), first.value());
}

TEST(Cadx, RejectsInvalidMimetypeAndMissingParts) {
    for (int variation = 0; variation < 8; ++variation) {
        auto parts = fixture();
        switch (variation) {
            case 0:
                parts.erase(parts.begin());
                break;
            case 1:
                parts[0].stored = false;
                break;
            case 2:
                std::swap(parts[0], parts[1]);
                break;
            case 3:
                parts[0].bytes += '\n';
                break;
            case 4:
                parts.erase(parts.begin() + 1);
                break;
            case 5:
                parts.pop_back();
                break;
            case 6:
                parts[2].bytes = "damaged DXF";
                break;
            case 7:
                parts[1].bytes = "{";
                break;
            default:
                break;
        }
        const auto result = readCadx(detail::writeZip(parts));
        ASSERT_FALSE(result.ok()) << variation;
        EXPECT_EQ(result.error().kind, Error::Kind::Malformed);
        if (variation < 4) {
            EXPECT_EQ(result.error().message, "not a Tecnigrafo drawing (no valid mimetype)");
        }
        if (variation == 6) {
            EXPECT_TRUE(result.error().message.starts_with("drawing.dxf: line "));
        }
    }
}

TEST(Cadx, ValidatesManifestAndReportsFutureVersions) {
    for (const auto* json :
         {"null", "[]", "{}", R"({"format":0})", R"({"format":-1})", R"({"format":1.5})",
          R"({"format":"1"})", R"({"format":true})", R"({"format":1,"generator":1,"parts":[]})",
          R"({"format":1,"generator":"g","parts":["mimetype"]})",
          R"({"format":1,"generator":"g","parts":["mimetype","mimetype"]})"}) {
        auto parts = fixture();
        parts[1].bytes = json;
        EXPECT_FALSE(readCadx(detail::writeZip(parts)).ok()) << json;
    }
    for (const auto* version : {"2", "3", "999999999999999999999999999999999"}) {
        auto parts = fixture();
        parts[1].bytes = std::string{R"({"format":)"} + version + '}';
        const auto result = readCadx(detail::writeZip(parts));
        ASSERT_FALSE(result.ok());
        EXPECT_EQ(result.error().kind, Error::Kind::Unsupported);
        EXPECT_EQ(result.error().message,
                  std::string{"written by a newer version of Tecnigrafo (format "} + version +
                      "; this version reads up to 1)");
    }
}

TEST(Cadx, RandomModelsSurviveWithHandlesAndTolerance) {
    FixtureNumbers random{20261024};
    const auto number = [&random] {
        return random.next();
    };
    constexpr double kTolerance = 1e-9;
    for (int trial = 0; trial < 100; ++trial) {
        const double x = number();
        const double y = number();
        const double radius = number() + 1;
        // P11's codecs may not yet be merged. Import all three base entities:
        // whether managed or opaque, CADX must preserve the same model.
        const std::string source =
            "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1032\n0\nENDSEC\n"
            "0\nSECTION\n2\nENTITIES\n0\nLINE\n5\n100\n10\n" +
            std::to_string(x) + "\n20\n" + std::to_string(y) + "\n11\n" +
            std::to_string(x + radius) + "\n21\n" + std::to_string(y - radius) +
            "\n0\nCIRCLE\n5\n101\n10\n" + std::to_string(x) + "\n20\n" + std::to_string(y) +
            "\n40\n" + std::to_string(radius) + "\n0\nARC\n5\n102\n10\n" + std::to_string(x) +
            "\n20\n" + std::to_string(y) + "\n40\n" + std::to_string(radius) +
            "\n50\n15\n51\n145\n0\nENDSEC\n0\nEOF\n";
        auto imported = readDxf(source);
        ASSERT_TRUE(imported.ok());
        auto document = std::move(imported).value().document;
        core::Polyline polyline{{{{x, y}, 0.5, 0.25, 0.75}, {{x + 10, y - 5}, -0.5, 1, 2}},
                                trial % 2 == 0};
        polyline.setConstantWidth(0.125);
        document.add(polyline);
        core::Text text;
        text.position = {x, y};
        text.alignmentPoint = {x + 20, y + 10};
        text.rotation = 0.25;
        text.obliqueAngle = -0.125;
        text.horizontal = core::TextHorizontal::Center;
        text.vertical = core::TextVertical::Top;
        text.mirroredX = trial % 2 == 0;
        text.value = "è 中 %%d";
        document.add(text);
        const auto archive = writeCadx(document);
        ASSERT_TRUE(archive.ok()) << archive.error().message;
        const auto read = readCadx(archive.value());
        ASSERT_TRUE(read.ok());
        ASSERT_EQ(read.value().document.entities().size(), document.entities().size());
        for (const auto& expected : document.entities()) {
            const auto* actual = read.value().document.find(expected.id);
            ASSERT_NE(actual, nullptr);
            EXPECT_EQ(actual->entity.index(), expected.entity.index());
            const auto before = core::boundingBox(expected.entity);
            const auto after = core::boundingBox(actual->entity);
            EXPECT_NEAR(before.min().x, after.min().x, kTolerance);
            EXPECT_NEAR(before.min().y, after.min().y, kTolerance);
            EXPECT_NEAR(before.max().x, after.max().x, kTolerance);
            EXPECT_NEAR(before.max().y, after.max().y, kTolerance);
        }
        EXPECT_EQ(std::vector<core::RawEntity>(document.rawEntities().begin(),
                                               document.rawEntities().end()),
                  std::vector<core::RawEntity>(read.value().document.rawEntities().begin(),
                                               read.value().document.rawEntities().end()));
        const auto entities = read.value().document.entities();
        const auto& actualPolyline = std::get<core::Polyline>(entities[entities.size() - 2].entity);
        EXPECT_EQ(polyline, actualPolyline);
        const auto& actualText = std::get<core::Text>(entities.back().entity);
        EXPECT_EQ(actualText.value, text.value);
        EXPECT_EQ(actualText.mirroredX, text.mirroredX);
        EXPECT_NEAR(actualText.rotation, text.rotation, kTolerance);
        EXPECT_NEAR(actualText.obliqueAngle, text.obliqueAngle, kTolerance);
    }
}

TEST(Cadx, KeepsTheVersionAndTheEncodingOfTheDrawing) {
    core::Document document;
    core::Text text;
    text.value = "café 中";
    document.add(text);
    const auto current = writeDxf(document, DxfVersion::R2018);
    ASSERT_TRUE(current.ok());
    for (const std::string version : {"AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"}) {
        SCOPED_TRACE(version);
        auto source = current.value();
        const auto versionAt = source.find("AC1032");
        ASSERT_NE(versionAt, std::string::npos);
        source.replace(versionAt, version.size(), version);
        // Without non-ASCII bytes the source is right in every encoding.
        const auto textAt = source.find(text.value);
        ASSERT_NE(textAt, std::string::npos);
        source.replace(textAt, text.value.size(), R"(caf\U+00E9 \U+4E2D)");
        const auto read = readDxf(source);
        ASSERT_TRUE(read.ok()) << read.error().message;
        const auto archive = writeCadx(read.value().document);
        ASSERT_TRUE(archive.ok()) << archive.error().message;

        // Before AutoCAD 2007 in the code page of the file, ANSI_1252, with an
        // escape for the character it lacks (docs/adr/0017, point 3).
        const auto parts = detail::readZip(archive.value());
        ASSERT_TRUE(parts.ok());
        ASSERT_EQ(parts.value().size(), 3U);
        ASSERT_EQ(parts.value()[2].name, "drawing.dxf");
        const std::string stored = version < "AC1021" ? "caf\xE9 \\U+4E2D" : text.value;
        EXPECT_NE(parts.value()[2].bytes.find(stored), std::string::npos);

        const auto native = readCadx(archive.value());
        ASSERT_TRUE(native.ok()) << native.error().message;
        EXPECT_EQ(native.value().document.raw().version, version);
        EXPECT_EQ(std::get<core::Text>(native.value().document.entities()[0].entity).value,
                  text.value);
        const auto again = writeCadx(native.value().document);
        ASSERT_TRUE(again.ok());
        EXPECT_EQ(again.value(), archive.value());
    }
}

TEST(Cadx, WritesTheCodePageTheDrawingDeclares) {
    struct Case {
        std::string codePage;
        std::string source;  // the bytes of the TEXT in the file
        std::string value;   // the same in the model
        std::string stored;  // the bytes written, in the DXF and in the .cadx
        std::string added;   // the bytes of "è й", a TEXT added to the drawing
    };

    // 0xE9 is "й" in ANSI_1251 and "é" in ANSI_1252: an escape must not become
    // that byte.
    const std::vector<Case> cases{
        {"ANSI_1251", "\xE9 caf\\U+00E9 \\U+4E2D", "й café 中", "\xE9 caf\\U+00E9 \\U+4E2D",
         "\\U+00E8 \xE9"},
        {"ansi_1251", "\xE9 caf\\U+00E9", "й café", "\xE9 caf\\U+00E9", "\\U+00E8 \xE9"},
        {"ANSI_1250", "\xE8 \\U+00E8", "č è", "\xE8 \\U+00E8", R"(\U+00E8 \U+0439)"},
        {"ansi_1250", "\xE8 \\U+010D \\U+00E8", "č č è", "\xE8 \xE8 \\U+00E8",
         R"(\U+00E8 \U+0439)"},
        {"ANSI_1252", "\xE8 \\U+010D", "è č", "\xE8 \\U+010D", "\xE8 \\U+0439"},
        {"ansi_1252", "\xE8 \\U+00E8 \\U+010D", "è è č", "\xE8 \xE8 \\U+010D", "\xE8 \\U+0439"},
    };
    const std::vector<std::pair<std::string, DxfVersion>> versions{{"AC1015", DxfVersion::R2000},
                                                                   {"AC1018", DxfVersion::R2004}};
    const auto valueLines = [](const std::string& bytes) {
        return "\r\n  1\r\n" + bytes + "\r\n";
    };
    for (const auto& [name, version] : versions) {
        for (const Case& c : cases) {
            SCOPED_TRACE(name + " " + c.codePage);
            auto read = readDxf("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n" + name +
                                "\n9\n$DWGCODEPAGE\n3\n" + c.codePage +
                                "\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nTEXT\n5\n100\n"
                                "100\nAcDbEntity\n8\n0\n100\nAcDbText\n"
                                "10\n0.0\n20\n0.0\n40\n1.0\n1\n" +
                                c.source + "\n0\nENDSEC\n0\nEOF\n");
            ASSERT_TRUE(read.ok()) << read.error().message;
            core::Document& document = read.value().document;
            ASSERT_EQ(document.entities().size(), 1U);
            EXPECT_EQ(std::get<core::Text>(document.entities()[0].entity).value, c.value);
            core::Text added;
            added.value = "è й";
            document.add(added);

            const auto dxf = writeDxf(document, version);
            ASSERT_TRUE(dxf.ok()) << dxf.error().message;
            EXPECT_NE(dxf.value().find("$DWGCODEPAGE\r\n  3\r\n" + c.codePage + "\r\n"),
                      std::string::npos);
            EXPECT_NE(dxf.value().find(valueLines(c.stored)), std::string::npos);
            EXPECT_NE(dxf.value().find(valueLines(c.added)), std::string::npos);

            const auto archive = writeCadx(document);
            ASSERT_TRUE(archive.ok()) << archive.error().message;
            const auto parts = detail::readZip(archive.value());
            ASSERT_TRUE(parts.ok());
            ASSERT_EQ(parts.value().size(), 3U);
            EXPECT_EQ(parts.value()[2].bytes, dxf.value());

            const auto native = readCadx(archive.value());
            ASSERT_TRUE(native.ok()) << native.error().message;
            EXPECT_EQ(std::get<core::Text>(native.value().document.entities()[0].entity).value,
                      c.value);
            const auto again = writeDxf(native.value().document, version);
            ASSERT_TRUE(again.ok());
            EXPECT_EQ(again.value(), dxf.value());
        }
    }
}

TEST(Cadx, RefusesACodePageWithoutATable) {
    const auto read = [](const std::string& version, const std::string& codePage) {
        auto result =
            readDxf("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n" + version + "\n9\n$DWGCODEPAGE\n3\n" +
                    codePage + "\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\nEOF\n");
        EXPECT_TRUE(result.ok());
        return std::move(result).value().document;
    };
    for (const std::string version : {"AC1015", "AC1018"}) {
        for (const std::string codePage : {"ANSI_932", "ANSI_1253"}) {
            SCOPED_TRACE(::testing::Message{} << version << ' ' << codePage);
            const core::Document document = read(version, codePage);
            const auto archive = writeCadx(document);
            ASSERT_FALSE(archive.ok());
            EXPECT_EQ(archive.error().kind, Error::Kind::Unsupported);
            EXPECT_EQ(archive.error().message, "cannot safely convert code page " + codePage);
            EXPECT_EQ(unsupportedCodePage(document), archive.error());
        }
    }
    // From AutoCAD 2007 the text is UTF-8, whatever the code page; before it, a
    // file without a code page is read as ANSI_1252.
    EXPECT_TRUE(writeCadx(read("AC1021", "ANSI_932")).ok());
    EXPECT_TRUE(writeCadx(read("AC1015", "")).ok());
    EXPECT_FALSE(unsupportedCodePage(core::Document::newDrawing()).has_value());
}

TEST(Cadx, ANewDrawingIsR2018) {
    const auto archive = writeCadx(core::Document::newDrawing());
    ASSERT_TRUE(archive.ok()) << archive.error().message;
    const auto native = readCadx(archive.value());
    ASSERT_TRUE(native.ok()) << native.error().message;
    EXPECT_EQ(native.value().document.raw().version, "AC1032");
}

TEST(Cadx, RejectsADrawingOfAnotherVersion) {
    const auto messageFor = [](const std::string& header) {
        auto parts = fixture();
        parts[2].bytes = header + "0\nSECTION\n2\nENTITIES\n0\nENDSEC\n0\nEOF\n";
        const auto result = readCadx(detail::writeZip(parts));
        EXPECT_FALSE(result.ok()) << header;
        return result.ok() ? std::string{} : result.error().message;
    };
    for (const std::string version : {"AC1009", "AC1014", "AC1033"}) {
        const std::string message =
            messageFor("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n" + version + "\n0\nENDSEC\n");
        EXPECT_TRUE(message.starts_with("drawing.dxf: line ")) << message;
        EXPECT_NE(message.find(version), std::string::npos) << message;
    }
    EXPECT_EQ(messageFor(""),
              "drawing.dxf: missing $ACADVER, expected AC1015 (AutoCAD 2000) to AC1032 "
              "(AutoCAD 2018)");
}

// The four points of S6 of autocad-spline-passaggi: drawing.dxf has the
// closing point too, but the junction keeps one grip.
TEST(Cadx, AClosedFitSplineKeepsOneGripForItsJunction) {
    core::FitInput fit;
    fit.points = {{103.7, 55.4}, {121.5, 74.8}, {142.9, 69.3}, {151.8, 49.7}};
    fit.closed = true;
    fit.startTangent = core::Vec2{0.2149137257182488, 0.976633037787429};
    const auto drawn = core::fittedSpline(fit);
    ASSERT_TRUE(drawn.has_value());
    core::Document document = core::Document::newDrawing();
    document.add(drawn.value_or(core::Spline{}));

    // Twice: neither the first saving nor the next one adds a grip.
    for (int round = 0; round < 2; ++round) {
        SCOPED_TRACE(round);
        const auto written = writeCadx(document);
        ASSERT_TRUE(written.ok()) << written.error().message;
        const auto read = readCadx(written.value());
        ASSERT_TRUE(read.ok()) << read.error().message;
        document = read.value().document;
        ASSERT_EQ(document.entities().size(), 1U);
        const auto* spline = std::get_if<core::Spline>(&document.entities()[0].entity);
        ASSERT_NE(spline, nullptr);
        EXPECT_EQ(core::gripPointsOf(*spline), fit.points);
    }

    const core::Vec2 junction = fit.points.front();
    const core::Vec2 target{100.2, 51.6};
    const core::GripResult result = core::moveGripOf(
        document, std::get<core::Spline>(document.entities()[0].entity), 0, target);
    ASSERT_EQ(result.outcome, core::GripOutcome::Moved);
    const auto* moved = std::get_if<core::Spline>(&result.entity);
    ASSERT_NE(moved, nullptr);
    fit.points.front() = target;
    EXPECT_EQ(moved->fitPoints, fit.points);
    EXPECT_GT(core::distance(*moved, junction), 0.1);
}

TEST(Cadx, ReadsArchiveConstructedWithIndependentZipTool) {
    // This seed was assembled with Info-ZIP, not with writeZip.
    const std::ifstream stream{std::string{TG_IO_TEST_DATA} + "/../../fuzz/corpus/cadx/manual.cadx",
                               std::ios::binary};
    ASSERT_TRUE(stream);
    // Not std::istreambuf_iterator: GCC 13 at -O3 warns of a false null
    // dereference in it (-Wnull-dereference).
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    const std::string bytes = std::move(buffer).str();
    const auto result = readCadx(bytes);
    ASSERT_TRUE(result.ok()) << result.error().message;
}

TEST(Cadx, RejectsInvalidNativePartsWithoutLosingThem) {
    for (const auto* name : {"../escape", "mimetype", "drawing.dxf", "/absolute"}) {
        core::Document document;
        core::RawDrawing raw;
        raw.nativeParts.push_back({name, "data"});
        document.setRaw(raw);
        EXPECT_FALSE(writeCadx(document).ok());
        EXPECT_EQ(document.raw().nativeParts, raw.nativeParts);
    }
}

}  // namespace
}  // namespace tg::io
