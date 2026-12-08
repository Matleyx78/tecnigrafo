// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/arc.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/line.hpp"
#include "tg/core/math.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace tg::cmd {
namespace {
class LengthenCommandTest : public testing::Test {
protected:
    LengthenCommandTest() {
        registerBuiltinCommands(m_registry);
        m_runner.setPixelSize(0.1);
        m_runner.setMessageSink(
            [this](std::string message) { m_messages.push_back(std::move(message)); });
    }

    core::Document& document() { return m_document; }

    edit::Editor& editor() { return m_editor; }

    CommandRunner& runner() { return m_runner; }

    const std::vector<std::string>& messages() { return m_messages; }

    void submit(std::initializer_list<const char*> inputs) {
        for (const char* input : inputs) {
            m_runner.submitText(input);
        }
    }

private:
    core::Document m_document = core::Document::newDrawing();
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

TEST_F(LengthenCommandTest, MeasuresChangesSeveralObjectsAndUndoesTheLast) {
    document().add(core::Line{.start = {0, 0}, .end = {10, 0}});
    document().add(core::Line{.start = {0, 10}, .end = {10, 10}});
    for (const char* text : {"LENGTHEN", "5,0", "DE", "2", "9,0", "9,10", "U", ""}) {
        runner().submitText(text);
    }
    EXPECT_NE(std::find(messages().begin(), messages().end(), "Current length: 10.0000"),
              messages().end());
    const core::Entity firstExpected = core::Line{.start = {0, 0}, .end = {12, 0}};
    const core::Entity secondExpected = core::Line{.start = {0, 10}, .end = {10, 10}};
    EXPECT_EQ(document().entities()[0].entity, firstExpected);
    EXPECT_EQ(document().entities()[1].entity, secondExpected);
    EXPECT_EQ(editor().undoName(), "Lengthen");
}

TEST_F(LengthenCommandTest, RejectsClosedObjectsAndValidatesTotalAngle) {
    document().add(core::Circle{.center = {0, 0}, .radius = 5});
    document().add(
        core::Arc{.center = {20, 0}, .radius = 5, .startAngle = 0, .endAngle = core::kPi / 2.0});
    for (const char* text : {"LEN", "T", "A", "360", "90", "5,0", ""}) {
        runner().submitText(text);
    }
    EXPECT_NE(std::find(messages().begin(), messages().end(),
                        "Value must be greater than 0 and less than 360."),
              messages().end());
    EXPECT_NE(std::find(messages().begin(), messages().end(), "Cannot LENGTHEN this object."),
              messages().end());
}

TEST_F(LengthenCommandTest, DynamicUsesTypedPointStationOnEndSegment) {
    core::Polyline polyline;
    polyline.addVertex({0, 0});
    polyline.addVertex({20, 0});
    polyline.addVertex({20, 14});
    document().add(polyline);

    submit({"LENGTHEN", "DY", "20,13", "25,6", ""});

    const auto changed = std::get<core::Polyline>(document().entities().front().entity);
    EXPECT_NEAR(changed.length(), 26.0, 1e-12);
    EXPECT_EQ(changed.vertices().back().position, (core::Vec2{20, 6}));
}

TEST_F(LengthenCommandTest, DynamicRefusesArcCenterAtBothEndsAndHasNoPreview) {
    const core::Entity original = core::Arc{
        .center = {0, 0}, .radius = 10, .startAngle = core::kPi / 2.0, .endAngle = core::kPi};
    document().add(original);

    submit({"LENGTHEN", "DY", "-10,0"});
    runner().pointerMoved({0, 0});
    EXPECT_TRUE(runner().preview().empty());
    submit({"0,0", "0,10", "0,0", ""});

    EXPECT_EQ(document().entities().front().entity, original);
    EXPECT_EQ(std::count(messages().begin(), messages().end(),
                         "Cannot LENGTHEN this object by dynamic point."),
              2);
}

TEST_F(LengthenCommandTest, DynamicRefusesPositiveBulgeCenterAtBothEnds) {
    core::Polyline polyline;
    polyline.addVertex({10, 0}, 1.0);
    polyline.addVertex({-10, 0});
    const core::Entity original = polyline;
    document().add(original);

    submit({"LENGTHEN", "DY", "-10,0", "0,0", "10,0", "0,0", ""});

    EXPECT_EQ(document().entities().front().entity, original);
    EXPECT_EQ(std::count(messages().begin(), messages().end(),
                         "Cannot LENGTHEN this object by dynamic point."),
              2);
}

TEST_F(LengthenCommandTest, DynamicRefusesNegativeBulgeCenterAtBothEnds) {
    core::Polyline polyline;
    polyline.addVertex({-10, 0}, -1.0);
    polyline.addVertex({10, 0});
    const core::Entity original = polyline;
    document().add(original);

    submit({"LENGTHEN", "DY", "10,0", "0,0", "-10,0", "0,0", ""});

    EXPECT_EQ(document().entities().front().entity, original);
    EXPECT_EQ(std::count(messages().begin(), messages().end(),
                         "Cannot LENGTHEN this object by dynamic point."),
              2);
}

TEST_F(LengthenCommandTest, DynamicDoesNotTreatNearCenterAsExactCenter) {
    core::Polyline polyline;
    polyline.addVertex({0, 10}, 0.41421356);
    polyline.addVertex({-10, 0});
    document().add(polyline);

    submit({"LENGTHEN", "DY", "-10,0", "0,0", ""});

    const auto changed = std::get<core::Polyline>(document().entities().front().entity);
    EXPECT_NEAR(changed.vertices().back().position.x, -7.0710678, 1e-7);
    EXPECT_NEAR(changed.vertices().back().position.y, 7.0710678, 1e-7);
    EXPECT_EQ(std::count(messages().begin(), messages().end(),
                         "Cannot LENGTHEN this object by dynamic point."),
              0);
}

TEST_F(LengthenCommandTest, RemembersModesAndLengthValuesForNextCommand) {
    submit({"LENGTHEN", "DE", "2.5", ""});
    runner().submitText("LENGTHEN");
    EXPECT_EQ(runner().promptText(),
              "Select an object to measure or [DElta/Percent/Total/DYnamic] <DElta>:");
    runner().submitText("DE");
    EXPECT_EQ(runner().promptText(), "Enter delta length or [Angle] <2.5000>:");
    submit({"3", ""});

    submit({"LENGTHEN", "P", "117", ""});
    runner().submitText("LENGTHEN");
    EXPECT_EQ(runner().promptText(),
              "Select an object to measure or [DElta/Percent/Total/DYnamic] <Percent>:");
    runner().submitText("P");
    EXPECT_EQ(runner().promptText(), "Enter percentage length <117.0000>:");
    submit({"118", ""});

    submit({"LENGTHEN", "T", "47.3", ""});
    runner().submitText("LENGTHEN");
    EXPECT_EQ(runner().promptText(),
              "Select an object to measure or [DElta/Percent/Total/DYnamic] <Total>:");
    runner().submitText("T");
    EXPECT_EQ(runner().promptText(), "Specify total length or [Angle] <47.3000>:");
}

TEST_F(LengthenCommandTest, RemembersAnglesAndDoesNotReduceRejectedValues) {
    submit({"LENGTHEN", "DE", "A", "-15", ""});
    submit({"LENGTHEN", "DE", "A"});
    EXPECT_EQ(runner().promptText(), "Enter delta angle <-15>:");
    submit({"20", ""});

    submit({"LENGTHEN", "T", "A", "57", ""});
    submit({"LENGTHEN", "T", "A"});
    EXPECT_EQ(runner().promptText(), "Specify total angle <57>:");
    runner().submitText("400");
    EXPECT_EQ(runner().promptText(), "Specify total angle <57>:");
    runner().submitText("360");
    EXPECT_EQ(runner().promptText(), "Specify total angle <57>:");
    EXPECT_EQ(std::count(messages().begin(), messages().end(),
                         "Value must be greater than 0 and less than 360."),
              2);
}

TEST_F(LengthenCommandTest, AcceptsFullCircleDeltaThenRefusesTheArc) {
    document().add(
        core::Arc{.center = {0, 0}, .radius = 10, .startAngle = 0, .endAngle = core::kPi / 2.0});
    submit({"LENGTHEN", "DE", "A", "360"});
    EXPECT_EQ(runner().promptText(), "Select an object to change or [Undo]:");
    runner().submitText("0,10");
    EXPECT_NE(std::find(messages().begin(), messages().end(), "Invalid angle."), messages().end());
    const auto unchanged = std::get<core::Arc>(document().entities().front().entity);
    EXPECT_DOUBLE_EQ(unchanged.endAngle, core::kPi / 2.0);
}

TEST_F(LengthenCommandTest, AppliesNegativeDeltaAngleAtStartAndEnd) {
    document().add(
        core::Arc{.center = {0, 0}, .radius = 10, .startAngle = 0, .endAngle = core::kPi / 2.0});
    document().add(
        core::Arc{.center = {30, 0}, .radius = 10, .startAngle = 0, .endAngle = core::kPi / 2.0});
    submit({"LENGTHEN", "DE", "A", "-15", "10,0", "30,10", ""});

    const auto& changedStart = std::get<core::Arc>(document().entities()[0].entity);
    const auto& changedEnd = std::get<core::Arc>(document().entities()[1].entity);
    EXPECT_NEAR(changedStart.startAngle, core::degreesToRadians(15), 1e-12);
    EXPECT_NEAR(changedEnd.endAngle, core::degreesToRadians(75), 1e-12);
}

TEST_F(LengthenCommandTest, MeasuresEveryCurveAndRefusesDynamicSpline) {
    document().add(core::Ellipse{{0, 0}, {10, 0}, 0.5, core::kPi / 3, 2 * core::kPi / 3});
    document().add(core::Ellipse{{30, 0}, {10, 0}, 0.5, 0, core::kTwoPi});
    document().add(core::controlSpline(
        std::array{core::Vec2{50, 0}, core::Vec2{53, 1}, core::Vec2{57, 1}, core::Vec2{60, 0}}, 3,
        false));
    document().add(core::controlSpline(
        std::array{core::Vec2{70, 0}, core::Vec2{74, 0}, core::Vec2{74, 4}, core::Vec2{70, 4}}, 3,
        true));
    submit({"LENGTHEN", "5,4.3", "30,5", "55,0.75", "70,0", "DY", "55,0.75", "60,2", ""});
    EXPECT_GE(std::count_if(messages().begin(), messages().end(),
                            [](const std::string& message) {
                                return message.starts_with("Current length:");
                            }),
              4);
    EXPECT_NE(std::find(messages().begin(), messages().end(),
                        "Cannot LENGTHEN this object by dynamic point."),
              messages().end());
}

TEST_F(LengthenCommandTest, DynamicEllipseCenterIsRefusedWithoutModification) {
    const core::Entity original =
        core::Ellipse{{0, 0}, {10, 0}, 0.5, core::kPi / 3, 2 * core::kPi / 3};
    document().add(original);
    submit({"LENGTHEN", "DY", "5,4.3", "0,0", ""});
    EXPECT_EQ(document().entities().front().entity, original);
    EXPECT_NE(std::find(messages().begin(), messages().end(),
                        "Cannot LENGTHEN this object by dynamic point."),
              messages().end());
}
}  // namespace
}  // namespace tg::cmd
