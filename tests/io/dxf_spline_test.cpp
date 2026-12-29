// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dxf_entity_common.hpp"
#include "tg/core/document.hpp"
#include "tg/core/entity_properties.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/splinedit.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string_view>
#include <variant>

namespace tg::io {
namespace {

core::RawGroups body(std::uint32_t flags = core::kSplinePlanar) {
    return {
        {100, "AcDbSpline"}, {210, "0"},    {220, "0"},  {230, "1"},  {70, std::to_string(flags)},
        {71, "2"},           {72, "6"},     {73, "3"},   {74, "2"},   {42, "1e-9"},
        {43, "1e-10"},       {44, "1e-10"}, {12, "1"},   {22, "0"},   {32, "0"},
        {40, "0"},           {40, "0"},     {40, "0"},   {40, "1"},   {40, "1"},
        {40, "1"},           {10, "1"},     {20, "0"},   {30, "7.5"}, {10, "1"},
        {20, "1"},           {30, "7.5"},   {10, "0"},   {20, "1"},   {30, "7.5"},
        {11, "1"},           {21, "0"},     {31, "7.5"}, {11, "0"},   {21, "1"},
        {31, "7.5"}};
}

std::optional<core::EntityRecord> decode(const core::RawGroups& splineBody) {
    core::RawGroups groups{{5, "51"}, {100, "AcDbEntity"}, {8, "0"}};
    groups.insert(groups.end(), splineBody.begin(), splineBody.end());
    EntityReadContext context{"AC1032", "ANSI_1252", {0x20}, {0x51}, 1, 4};
    return decodeEntity(findCodec(std::string_view{"SPLINE"}), groups, context);
}

core::RawGroups written(const core::EntityRecord& record) {
    EntityWriteContext context{"AC1032", "ANSI_1252", {0x20}};
    core::RawGroups groups;
    findCodec(record.entity)->write(record, context, groups);
    return groups;
}

std::size_t occurrences(const core::RawGroups& groups, int code) {
    return static_cast<std::size_t>(std::ranges::count_if(
        groups, [code](const core::RawGroup& group) { return group.code == code; }));
}

struct FileSpline {
    std::string_view name;
    core::RawGroups groups;
};

std::vector<FileSpline> fileSplines() {
    return {
        {"S1",
         {{100, "AcDbSpline"},
          {210, "0.0"},
          {220, "0.0"},
          {230, "1.0"},
          {70, "1064"},
          {71, "3"},
          {72, "11"},
          {73, "7"},
          {74, "5"},
          {42, "0.000000001"},
          {43, "0.0000000001"},
          {44, "0.0000000001"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "23.2845442300252"},
          {40, "44.25905256752861"},
          {40, "68.52528424861168"},
          {40, "94.90576946022219"},
          {40, "94.90576946022219"},
          {40, "94.90576946022219"},
          {40, "94.90576946022219"},
          {10, "11.3"},
          {20, "12.7"},
          {30, "0.0"},
          {10, "15.37605064250071"},
          {20, "23.0529565688385"},
          {30, "0.0"},
          {10, "23.12377109913396"},
          {20, "42.73176344102557"},
          {30, "0.0"},
          {10, "42.79342043770851"},
          {20, "5.184076247216859"},
          {30, "0.0"},
          {10, "58.57494784841378"},
          {20, "49.99421936553621"},
          {30, "0.0"},
          {10, "68.38842763580744"},
          {20, "26.9191634863213"},
          {30, "0.0"},
          {10, "73.5"},
          {20, "14.9"},
          {30, "0.0"},
          {11, "11.3"},
          {21, "12.7"},
          {31, "0.0"},
          {11, "24.9"},
          {21, "31.6"},
          {31, "0.0"},
          {11, "41.2"},
          {21, "18.4"},
          {31, "0.0"},
          {11, "57.8"},
          {21, "36.1"},
          {31, "0.0"},
          {11, "73.5"},
          {21, "14.9"},
          {31, "0.0"}}},
        {"S2",
         {{100, "AcDbSpline"},
          {210, "0.0"},
          {220, "0.0"},
          {230, "1.0"},
          {70, "1064"},
          {71, "3"},
          {72, "10"},
          {73, "6"},
          {74, "4"},
          {42, "0.000000001"},
          {43, "0.0000000001"},
          {44, "0.0000000001"},
          {12, "-0.2445904627489805"},
          {22, "-0.9696264773263154"},
          {32, "0.0"},
          {13, "0.6032669379568075"},
          {23, "-0.7975393417056102"},
          {33, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "24.48040032352411"},
          {40, "46.48608140818949"},
          {40, "71.35875717900273"},
          {40, "71.35875717900273"},
          {40, "71.35875717900273"},
          {40, "71.35875717900273"},
          {10, "11.6"},
          {20, "52.3"},
          {30, "0.0"},
          {10, "9.604109185529647"},
          {20, "44.3877185569211"},
          {30, "0.0"},
          {10, "27.19662087371466"},
          {20, "92.31384074854263"},
          {30, "0.0"},
          {10, "44.6086756707811"},
          {20, "38.21256629136583"},
          {30, "0.0"},
          {10, "55.09837901631634"},
          {20, "83.51231248690384"},
          {30, "0.0"},
          {10, "60.1"},
          {20, "76.90000000000002"},
          {30, "0.0"},
          {11, "11.6"},
          {21, "52.3"},
          {31, "0.0"},
          {11, "26.4"},
          {21, "71.79999999999998"},
          {31, "0.0"},
          {11, "43.7"},
          {21, "58.2"},
          {31, "0.0"},
          {11, "60.1"},
          {21, "76.90000000000002"},
          {31, "0.0"}}},
        {"S5",
         {{100, "AcDbSpline"},
          {210, "0.0"},
          {220, "0.0"},
          {230, "1.0"},
          {70, "1064"},
          {71, "3"},
          {72, "11"},
          {73, "7"},
          {74, "5"},
          {42, "0.000000001"},
          {43, "0.0000000001"},
          {44, "0.85"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "24.75279522798464"},
          {40, "46.58171172812276"},
          {40, "70.82357830861056"},
          {40, "97.36615348299366"},
          {40, "97.36615348299366"},
          {40, "97.36615348299366"},
          {40, "97.36615348299366"},
          {10, "101.4"},
          {20, "12.2"},
          {30, "0.0"},
          {10, "106.8231517825816"},
          {20, "22.39781106764911"},
          {30, "0.0"},
          {10, "116.4286406845368"},
          {20, "42.31435982156821"},
          {30, "0.0"},
          {10, "135.7169570012571"},
          {20, "3.057768984416485"},
          {30, "0.0"},
          {10, "152.0183982643586"},
          {20, "48.1384768672459"},
          {30, "0.0"},
          {10, "161.8484320249399"},
          {20, "24.92078351550981"},
          {30, "0.0"},
          {10, "167.2"},
          {20, "13.1"},
          {30, "0.0"},
          {11, "101.4"},
          {21, "12.2"},
          {31, "0.0"},
          {11, "117.9"},
          {21, "29.8"},
          {31, "0.0"},
          {11, "134.6"},
          {21, "15.7"},
          {31, "0.0"},
          {11, "151.3"},
          {21, "33.4"},
          {31, "0.0"},
          {11, "167.2"},
          {21, "13.1"},
          {31, "0.0"}}},
        {"S6",
         {{100, "AcDbSpline"},
          {210, "0.0"},
          {220, "0.0"},
          {230, "1.0"},
          {70, "1067"},
          {71, "3"},
          {72, "11"},
          {73, "7"},
          {74, "5"},
          {42, "0.000000001"},
          {43, "0.0000000001"},
          {44, "0.0000000001"},
          {12, "0.2149137257182488"},
          {22, "0.976633037787429"},
          {32, "0.0"},
          {13, "0.2149137257182488"},
          {23, "0.976633037787429"},
          {33, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "26.32869157402244"},
          {40, "48.42416622382347"},
          {40, "69.95019697730888"},
          {40, "118.3867534197315"},
          {40, "118.3867534197315"},
          {40, "118.3867534197315"},
          {40, "118.3867534197315"},
          {10, "103.7"},
          {20, "55.4"},
          {30, "0.0"},
          {10, "105.5861323998199"},
          {20, "63.97115667763527"},
          {30, "0.0"},
          {10, "119.320093403089"},
          {20, "79.34151218711689"},
          {30, "0.0"},
          {10, "143.9444659971065"},
          {20, "72.78688079414236"},
          {30, "0.0"},
          {10, "166.1114251440496"},
          {20, "35.91864016775119"},
          {30, "0.0"},
          {10, "100.2301063979989"},
          {20, "39.63175291389148"},
          {30, "0.0"},
          {10, "103.7"},
          {20, "55.4"},
          {30, "0.0"},
          {11, "103.7"},
          {21, "55.4"},
          {31, "0.0"},
          {11, "121.5"},
          {21, "74.8"},
          {31, "0.0"},
          {11, "142.9"},
          {21, "69.29999999999999"},
          {31, "0.0"},
          {11, "151.8"},
          {21, "49.7"},
          {31, "0.0"},
          {11, "103.7"},
          {21, "55.4"},
          {31, "0.0"}}},
        {"R1",
         {{100, "AcDbSpline"},
          {210, "0.0"},
          {220, "0.0"},
          {230, "1.0"},
          {70, "12"},
          {71, "3"},
          {72, "9"},
          {73, "5"},
          {74, "0"},
          {42, "0.000000001"},
          {43, "0.0000000001"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "1.0"},
          {40, "2.0"},
          {40, "2.0"},
          {40, "2.0"},
          {40, "2.0"},
          {10, "11.7"},
          {20, "13.4"},
          {30, "0.0"},
          {41, "1.0"},
          {10, "25.2"},
          {20, "32.1"},
          {30, "0.0"},
          {41, "2.7"},
          {10, "39.8"},
          {20, "16.9"},
          {30, "0.0"},
          {41, "1.0"},
          {10, "54.1"},
          {20, "35.3"},
          {30, "0.0"},
          {41, "0.45"},
          {10, "68.59999999999999"},
          {20, "12.4"},
          {30, "0.0"},
          {41, "1.0"}}},
        {"VC",
         {{100, "AcDbSpline"},
          {210, "0.0"},
          {220, "0.0"},
          {230, "1.0"},
          {70, "11"},
          {71, "3"},
          {72, "12"},
          {73, "8"},
          {74, "0"},
          {42, "0.000000001"},
          {43, "0.0000000001"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "1.0"},
          {40, "2.0"},
          {40, "3.0"},
          {40, "4.0"},
          {40, "5.0"},
          {40, "5.0"},
          {40, "5.0"},
          {40, "5.0"},
          {10, "132.0166666666667"},
          {20, "17.08333333333333"},
          {30, "0.0"},
          {10, "137.1"},
          {20, "20.56666666666667"},
          {30, "0.0"},
          {10, "141.6999999999999"},
          {20, "33.5"},
          {30, "0.0"},
          {10, "122.3"},
          {20, "41.79999999999998"},
          {30, "0.0"},
          {10, "107.6"},
          {20, "29.4"},
          {30, "0.0"},
          {10, "111.2"},
          {20, "12.6"},
          {30, "0.0"},
          {10, "126.9333333333333"},
          {20, "13.6"},
          {30, "0.0"},
          {10, "132.0166666666667"},
          {20, "17.08333333333333"},
          {30, "0.0"}}},
        {"G1",
         {{100, "AcDbSpline"},
          {210, "0.0"},
          {220, "0.0"},
          {230, "1.0"},
          {70, "8"},
          {71, "1"},
          {72, "7"},
          {73, "5"},
          {74, "0"},
          {42, "0.000000001"},
          {43, "0.0000000001"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "1.0"},
          {40, "2.0"},
          {40, "3.0"},
          {40, "4.0"},
          {40, "4.0"},
          {10, "101.7"},
          {20, "12.4"},
          {30, "0.0"},
          {10, "118.3"},
          {20, "33.9"},
          {30, "0.0"},
          {10, "136.2"},
          {20, "16.8"},
          {30, "0.0"},
          {10, "152.9"},
          {20, "35.2"},
          {30, "0.0"},
          {10, "169.4"},
          {20, "14.6"},
          {30, "0.0"}}},
        {"K2",
         {{100, "AcDbSpline"},
          {210, "0.0"},
          {220, "0.0"},
          {230, "1.0"},
          {70, "1096"},
          {71, "3"},
          {72, "11"},
          {73, "7"},
          {74, "0"},
          {42, "0.000000001"},
          {43, "0.0000000001"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "4.825406120734832"},
          {40, "9.405199602705764"},
          {40, "14.331276305426"},
          {40, "19.46746995555354"},
          {40, "19.46746995555354"},
          {40, "19.46746995555354"},
          {40, "19.46746995555354"},
          {10, "11.3"},
          {20, "52.7"},
          {30, "0.0"},
          {10, "15.49453625632919"},
          {20, "62.93989787806291"},
          {30, "0.0"},
          {10, "23.67010733666647"},
          {20, "82.89848396280028"},
          {30, "0.0"},
          {10, "42.01136314913499"},
          {20, "44.88929220021304"},
          {30, "0.0"},
          {10, "58.30709532406316"},
          {20, "89.61757418429924"},
          {30, "0.0"},
          {10, "68.36568507789579"},
          {20, "66.63251349862207"},
          {30, "0.0"},
          {10, "73.5"},
          {20, "54.9"},
          {30, "0.0"}}},
        {"F2",
         {{100, "AcDbSpline"},
          {210, "0.0"},
          {220, "0.0"},
          {230, "1.0"},
          {70, "3115"},
          {71, "3"},
          {72, "12"},
          {73, "8"},
          {74, "0"},
          {42, "0.000000001"},
          {43, "0.0000000001"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "0.0"},
          {40, "32.80243893371344"},
          {40, "67.20767109395331"},
          {40, "104.7429877970264"},
          {40, "145.3692108555387"},
          {40, "180.5665118884304"},
          {40, "180.5665118884304"},
          {40, "180.5665118884304"},
          {40, "180.5665118884304"},
          {10, "216.5"},
          {20, "129.8"},
          {30, "0.0"},
          {10, "220.8067172343069"},
          {20, "126.935764194057"},
          {30, "0.0"},
          {10, "248.5582515911096"},
          {20, "149.857336445981"},
          {30, "0.0"},
          {10, "293.1408150597645"},
          {20, "115.5077999199478"},
          {30, "0.0"},
          {10, "271.8985515112385"},
          {20, "178.9242431610577"},
          {30, "0.0"},
          {10, "224.8369691658846"},
          {20, "174.3462712491211"},
          {30, "0.0"},
          {10, "211.8788551130066"},
          {20, "132.873349823002"},
          {30, "0.0"},
          {10, "216.5"},
          {20, "129.8"},
          {30, "0.0"}}},
    };
}

TEST(DxfSpline, FileExamplesRoundTripWithoutLoss) {
    for (const auto& example : fileSplines()) {
        SCOPED_TRACE(example.name);
        const auto record = decode(example.groups);
        ASSERT_TRUE(record.has_value());
        const core::EntityRecord first = record.value_or(core::EntityRecord{});
        const auto output = written(first);
        EntityReadContext context{"AC1032", "ANSI_1252", {0x20}, {0x51}, 1, 4};
        const auto reread = decodeEntity(findCodec(std::string_view{"SPLINE"}), output, context);
        ASSERT_TRUE(reread.has_value());
        EXPECT_EQ(std::get<core::Spline>(reread.value_or(core::EntityRecord{}).entity),
                  std::get<core::Spline>(first.entity));

        const auto writtenBody =
            std::ranges::find(output, std::string{"AcDbSpline"}, &core::RawGroup::value);
        ASSERT_NE(writtenBody, output.end());
        const core::RawGroups actualGroups(writtenBody, output.end());
        ASSERT_EQ(actualGroups.size(), example.groups.size());
        for (std::size_t i = 0; i < example.groups.size(); ++i) {
            EXPECT_EQ(actualGroups[i].code, example.groups[i].code);
            const auto expectedNumber = parseNumber(example.groups[i].value);
            const auto actualNumber = parseNumber(actualGroups[i].value);
            if (expectedNumber && actualNumber) {
                EXPECT_EQ(*actualNumber, *expectedNumber);
            } else {
                EXPECT_EQ(actualGroups[i].value, example.groups[i].value);
            }
        }
    }
}

TEST(DxfSpline, PreservesPlacementAndRejectsLaterSubclassWithoutLosingIt) {
    auto groups = body();
    groups.insert(groups.begin() + 1, {{38, "4.25"}, {39, "2.5"}});
    const auto record = decode(groups);
    ASSERT_TRUE(record.has_value());
    const auto output = written(record.value_or(core::EntityRecord{}));
    const auto elevation = std::ranges::find(output, 38, &core::RawGroup::code);
    const auto thickness = std::ranges::find(output, 39, &core::RawGroup::code);
    ASSERT_NE(elevation, output.end());
    ASSERT_NE(thickness, output.end());
    EXPECT_EQ(elevation->value, "4.25");
    EXPECT_EQ(thickness->value, "2.5");

    auto laterSubclass = body();
    laterSubclass.insert(laterSubclass.end(),
                         {{100, "AcDbTecnigrafoProbe"}, {1, "hello"}, {10, "5"}});
    EXPECT_FALSE(decode(laterSubclass).has_value());

    auto earlierSubclass = body();
    earlierSubclass.insert(earlierSubclass.begin(),
                           {{100, "AcDbTecnigrafoProbe"}, {1, "hello"}, {30, "5"}});
    EXPECT_FALSE(decode(earlierSubclass).has_value());
}

TEST(DxfSpline, RationalQuadraticPreservesWeightsAndRationalFlagOff) {
    auto groups = body();
    const auto at = std::ranges::find(groups, 10, &core::RawGroup::code);
    groups.insert(at, {{41, "1"}, {41, "0.7071067811865476"}, {41, "1"}});
    const auto record = decode(groups);
    ASSERT_TRUE(record.has_value());
    const core::EntityRecord decoded = record.value_or(core::EntityRecord{});
    const auto& spline = std::get<core::Spline>(decoded.entity);
    EXPECT_EQ(spline.degree, 2);
    EXPECT_EQ(spline.z, 7.5);
    EXPECT_EQ(spline.weights.size(), 3U);
    EXPECT_EQ(spline.flags & core::kSplineRational, 0U);
    EXPECT_NEAR(core::pointAt(spline, 0.5).x, 0.7071067811865476, 1e-15);
    EXPECT_NEAR(core::pointAt(spline, 0.5).y, 0.7071067811865476, 1e-15);
    const auto output = written(decoded);
    EXPECT_EQ(occurrences(output, 41), 3U);
    const auto flags = std::ranges::find(output, 70, &core::RawGroup::code);
    ASSERT_NE(flags, output.end());
    EXPECT_EQ(std::stoul(flags->value) & core::kSplineRational, 0U);
}

TEST(DxfSpline, InvalidValuesCountsWeightsCoordinatesNormalsAndShapeStayUnhandled) {
    const auto expectUnhandled = [](const core::RawGroups& groups) {
        EXPECT_FALSE(decode(groups).has_value());
    };
    auto notNumber = body();
    std::ranges::find(notNumber, 42, &core::RawGroup::code)->value = "bad";
    expectUnhandled(notNumber);
    auto missing = body();
    std::erase_if(missing, [](const core::RawGroup& group) { return group.code == 43; });
    expectUnhandled(missing);
    for (const int code : {72, 73, 74}) {
        auto wrongCount = body();
        std::ranges::find(wrongCount, code, &core::RawGroup::code)->value = "99";
        expectUnhandled(wrongCount);
    }
    auto weights = body();
    weights.insert(std::ranges::find(weights, 10, &core::RawGroup::code), {{41, "1"}, {41, "1"}});
    expectUnhandled(weights);
    auto pointZ = body();
    std::ranges::find(pointZ, 31, &core::RawGroup::code)->value = "8";
    expectUnhandled(pointZ);
    auto tangentZ = body();
    std::ranges::find(tangentZ, 32, &core::RawGroup::code)->value = "1";
    expectUnhandled(tangentZ);
    auto normal = body();
    std::ranges::find(normal, 230, &core::RawGroup::code)->value = "-1";
    expectUnhandled(normal);
    auto unsupported = body();
    std::ranges::find(unsupported, 71, &core::RawGroup::code)->value = "0";
    expectUnhandled(unsupported);
}

TEST(DxfSpline, CoordinatesAreValidatedPerPointInsteadOfOnlyByCount) {
    auto groups = body();
    groups.erase(std::ranges::find(groups, 30, &core::RawGroup::code));
    const auto secondZ = std::ranges::find(groups, 30, &core::RawGroup::code);
    groups.insert(secondZ, {30, "7.5"});
    EXPECT_EQ(occurrences(groups, 30), 3U);
    EXPECT_FALSE(decode(groups).has_value());
}

TEST(DxfSpline, NormalAbsenceRoundTripsAndNewSplineGetsDefaultNormal) {
    auto groups = body();
    std::erase_if(groups, [](const core::RawGroup& group) {
        return group.code == 210 || group.code == 220 || group.code == 230;
    });
    const auto record = decode(groups);
    ASSERT_TRUE(record.has_value());
    const auto output = written(record.value_or(core::EntityRecord{}));
    EXPECT_EQ(occurrences(output, 210), 0U);
    EXPECT_EQ(occurrences(output, 220), 0U);
    EXPECT_EQ(occurrences(output, 230), 0U);

    core::Spline spline;
    spline.degree = 2;
    spline.knots = {0, 0, 0, 1, 1, 1};
    spline.controlPoints = {{0, 0}, {1, 1}, {2, 0}};
    const core::EntityRecord created{{0x51}, spline, {}, 1};
    const auto createdGroups = written(created);
    EXPECT_EQ(occurrences(createdGroups, 210), 1U);
    EXPECT_EQ(occurrences(createdGroups, 220), 1U);
    EXPECT_EQ(occurrences(createdGroups, 230), 1U);
    EXPECT_EQ(occurrences(createdGroups, 44), 0U);
}

TEST(DxfSpline, FitDataRulesCoverD7D11D14AndThe1067Exception) {
    const auto kept = decode(body(1067));
    ASSERT_TRUE(kept.has_value());
    EXPECT_EQ(occurrences(written(kept.value_or(core::EntityRecord{})), 11), 2U);

    const auto examples = fileSplines();
    for (const std::string_view name : {std::string_view{"K2"}, std::string_view{"F2"}}) {
        const auto example = std::ranges::find(examples, name, &FileSpline::name);
        ASSERT_NE(example, examples.end());
        const auto record = decode(example->groups);
        ASSERT_TRUE(record.has_value());
        const auto output = written(record.value_or(core::EntityRecord{}));
        EXPECT_EQ(occurrences(output, 11), 0U);
        EXPECT_EQ(occurrences(output, 12), 0U);
        EXPECT_EQ(occurrences(output, 44), 0U);
        EntityReadContext context{"AC1032", "ANSI_1252", {0x20}, {0x51}, 1, 4};
        const auto reread = decodeEntity(findCodec(std::string_view{"SPLINE"}), output, context);
        ASSERT_TRUE(reread.has_value());
        EXPECT_EQ(std::get<core::Spline>(reread.value_or(core::EntityRecord{}).entity),
                  std::get<core::Spline>(record.value_or(core::EntityRecord{}).entity));
    }

    const auto s5 = std::ranges::find(examples, std::string_view{"S5"}, &FileSpline::name);
    ASSERT_NE(s5, examples.end());
    const auto source = decode(s5->groups);
    ASSERT_TRUE(source.has_value());
    core::EntityRecord generated = source.value_or(core::EntityRecord{});
    std::get<core::Spline>(generated.entity).fitByTecnigrafo = true;
    const auto output = written(generated);
    EXPECT_EQ(occurrences(output, 11), 0U);
    EntityReadContext context{"AC1032", "ANSI_1252", {0x20}, {0x51}, 1, 4};
    const auto reread = decodeEntity(findCodec(std::string_view{"SPLINE"}), output, context);
    ASSERT_TRUE(reread.has_value());
    core::Spline expected = std::get<core::Spline>(generated.entity);
    expected.fitPoints.clear();
    expected.startTangent.reset();
    expected.endTangent.reset();
    expected.fitTolerance.reset();
    expected.fitByTecnigrafo = false;
    EXPECT_EQ(std::get<core::Spline>(reread.value_or(core::EntityRecord{}).entity), expected);
}

// A closed spline of the model can leave out the closing point, as
// core::FitInput does: the DXF has it, as AutoCAD writes S6.
TEST(DxfSpline, TheClosingFitPointIsWrittenAlsoWhenTheModelLeavesItOut) {
    const auto examples = fileSplines();
    const auto s6 = std::ranges::find(examples, std::string_view{"S6"}, &FileSpline::name);
    ASSERT_NE(s6, examples.end());
    const auto read = decode(s6->groups);
    ASSERT_TRUE(read.has_value());
    const core::EntityRecord repeated = read.value_or(core::EntityRecord{});
    core::EntityRecord left = repeated;
    auto& spline = std::get<core::Spline>(left.entity);
    ASSERT_EQ(spline.fitPoints.size(), 5U);
    spline.fitPoints.pop_back();
    EXPECT_EQ(written(left), written(repeated));

    // Not of a spline that is not closed, nor when the curve does not end at
    // that point.
    spline.flags &= ~core::kSplineClosed;
    EXPECT_EQ(occurrences(written(left), 11), 4U);
    spline.flags |= core::kSplineClosed;
    spline.controlPoints.back().x += 1.0;
    EXPECT_EQ(occurrences(written(left), 11), 4U);
}

// Open of S6 (handle 91 of autocad-spline-passaggi), which has its first fit
// point again as the last one: that one goes, the other four stay in order and
// the curve ends at the fourth (docs/tappe/0.8.2/PT15-splinedit-core.md). The
// same through the property Closed, and for the spline without the repeated
// point, which keeps all of its points.
TEST(DxfSpline, OpenOfS6KeepsItsFourFitPointsAndEndsAtTheLast) {
    const auto examples = fileSplines();
    const auto s6 = std::ranges::find(examples, std::string_view{"S6"}, &FileSpline::name);
    ASSERT_NE(s6, examples.end());
    const auto read = decode(s6->groups);
    ASSERT_TRUE(read.has_value());
    core::EntityRecord record = read.value_or(core::EntityRecord{});
    auto& closed = std::get<core::Spline>(record.entity);
    ASSERT_EQ(closed.fitPoints.size(), 5U);
    ASSERT_EQ(closed.fitPoints.front(), closed.fitPoints.back());

    const std::vector<core::Vec2> points{
        {103.7, 55.4}, {121.5, 74.8}, {142.9, 69.29999999999999}, {151.8, 49.7}};
    const core::Document document;
    for (const bool repeated : {true, false}) {
        SCOPED_TRACE(repeated);
        if (!repeated) {
            closed.fitPoints.pop_back();
        }
        const std::optional<core::Spline> result = core::openedSpline(closed);
        ASSERT_TRUE(result.has_value());
        const core::Spline opened = result.value_or(core::Spline{});
        EXPECT_FALSE(core::isClosed(opened));
        EXPECT_EQ(opened.fitPoints, points);
        EXPECT_NEAR(opened.controlPoints.front().x, 103.7, 1e-9);
        EXPECT_NEAR(opened.controlPoints.front().y, 55.4, 1e-9);
        EXPECT_NEAR(opened.controlPoints.back().x, 151.8, 1e-9);
        EXPECT_NEAR(opened.controlPoints.back().y, 49.7, 1e-9);

        const core::PropertyChange change =
            core::withOwnProperty(document, record, "closed", false);
        ASSERT_TRUE(change.entity.has_value());
        EXPECT_EQ(change.entity, core::Entity{opened});
    }
}

TEST(DxfSpline, FitDataOmittedForSquareRootAndClosedPeriodicFitSplines) {
    for (const std::uint32_t flags : {1096U, 3115U}) {
        SCOPED_TRACE(flags);
        const auto record = decode(body(flags));
        ASSERT_TRUE(record.has_value());
        const core::EntityRecord first = record.value_or(core::EntityRecord{});
        ASSERT_FALSE(std::get<core::Spline>(first.entity).fitPoints.empty());
        const auto output = written(first);
        for (const int code : {11, 12, 13, 44}) {
            EXPECT_EQ(occurrences(output, code), 0U) << code;
        }
        EntityReadContext context{"AC1032", "ANSI_1252", {0x20}, {0x51}, 1, 4};
        const auto reread = decodeEntity(findCodec(std::string_view{"SPLINE"}), output, context);
        ASSERT_TRUE(reread.has_value());
        core::Spline expected = std::get<core::Spline>(first.entity);
        expected.fitPoints.clear();
        expected.startTangent.reset();
        expected.endTangent.reset();
        expected.fitTolerance.reset();
        expected.fitByTecnigrafo = false;
        EXPECT_EQ(std::get<core::Spline>(reread.value_or(core::EntityRecord{}).entity), expected);
    }
}

TEST(DxfSpline, ControlVertexSplineWithoutFitToleranceRoundTrips) {
    auto groups = body();
    std::erase_if(groups, [](const core::RawGroup& group) {
        return group.code == 11 || group.code == 21 || group.code == 31 || group.code == 12 ||
               group.code == 22 || group.code == 32 || group.code == 44;
    });
    std::ranges::find(groups, 74, &core::RawGroup::code)->value = "0";
    const auto record = decode(groups);
    ASSERT_TRUE(record.has_value());
    const auto output = written(record.value_or(core::EntityRecord{}));
    EXPECT_EQ(occurrences(output, 44), 0U);
    EXPECT_TRUE(decode(core::RawGroups(output.begin() + 3, output.end())).has_value());
}

}  // namespace
}  // namespace tg::io
