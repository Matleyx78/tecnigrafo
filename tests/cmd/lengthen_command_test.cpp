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

// L3, L4, L8 and L9 of autocad-break-lengthen, as recorded by RT22.
core::Ellipse measuredArc() {
    return {{88.3, 85.4}, {19.29999999999999, 0}, 0.4093264248704664, 0, 2.187519862270923};
}

core::Ellipse measuredEllipse() {
    return {{279.6, 87.3}, {15.79999999999994, 0}, 0.3924050632911404, 0, core::kTwoPi};
}

core::Spline measuredSpline(bool closed = false) {
    core::Spline spline;
    if (closed) {
        spline.flags |= core::kSplineClosed | core::kSplinePeriodic;
        const double inner1 = 22.2793626479754;
        const double inner2 = 42.57443594175781;
        const double last = 72.53474301628563;
        spline.knots = {0, 0, 0, 0, inner1, inner2, last, last, last, last};
        spline.controlPoints = {{309.2, 81.3},
                                {309.7507620605282, 88.7060031984131},
                                {322.2372139968228, 105.9928760255288},
                                {354.5898285846773, 76.97232563543268},
                                {308.4593594027285, 71.34073260419075},
                                {309.2, 81.3}};
    } else {
        const double inner1 = 18.38613608129777;
        const double inner2 = 35.58206583225921;
        const double last = 53.19598078606775;
        spline.knots = {0, 0, 0, 0, inner1, inner2, last, last, last, last};
        spline.controlPoints = {{121.4, 80.6},
                                {125.0922012897677, 88.20814332050263},
                                {132.2375932730297, 102.9319251577727},
                                {146.9705815474059, 76.09413461284541},
                                {155.1574255362783, 89.24540615194444},
                                {159.3, 95.9}};
    }
    return spline;
}

TEST_F(LengthenCommandTest, MeasuresL3L4L8L9WithoutIncludedAngles) {
    document().add(measuredArc());
    document().add(measuredSpline());
    document().add(measuredEllipse());
    document().add(measuredSpline(true));
    submit({"LENGTHEN", "88.3,93.3", "121.4,80.6", "295.4,87.3", "309.2,81.3", ""});
    for (const char* message : {"Current length: 33.6047", "Current length: 55.4623",
                                "Current length: 72.4463", "Current length: 82.5785"}) {
        EXPECT_EQ(std::count(messages().begin(), messages().end(), message), 1);
    }
}

TEST_F(LengthenCommandTest, DynamicRefusesSplineWithoutChangesOrUndoSteps) {
    const core::Entity original = measuredSpline();
    document().add(original);
    submit({"LENGTHEN", "DY", "159.3,95.9"});
    EXPECT_EQ(runner().promptText(), "Select an object to change or [Undo]:");
    EXPECT_EQ(std::count(messages().begin(), messages().end(),
                         "Cannot LENGTHEN this object by dynamic point."),
              1);
    submit({""});
    EXPECT_EQ(document().entities().front().entity, original);
    EXPECT_TRUE(editor().undoNames().empty());
}

TEST_F(LengthenCommandTest, DynamicRefusesEllipticalArcCenterAtBothEndsAndHasNoPreview) {
    const core::Entity original =
        core::Ellipse{{0, 0}, {10, 0}, 0.5, core::kPi / 3, 2 * core::kPi / 3};
    document().add(original);
    submit({"LENGTHEN", "DY", "-5,4.3301"});
    runner().pointerMoved({0, 0});
    EXPECT_TRUE(runner().preview().empty());
    submit({"0,0"});
    EXPECT_EQ(runner().promptText(), "Select an object to change or [Undo]:");
    submit({"5,4.3301", "0,0", ""});
    EXPECT_EQ(document().entities().front().entity, original);
    EXPECT_EQ(std::count(messages().begin(), messages().end(),
                         "Cannot LENGTHEN this object by dynamic point."),
              2);
    EXPECT_TRUE(editor().undoNames().empty());
}

TEST_F(LengthenCommandTest, DynamicRefusesTheFixedEndRayAtBothEndsOfAnEllipticalArc) {
    const core::Entity original = core::Ellipse{{0, 0}, {10, 0}, 0.5, 0, core::kPi};
    document().add(original);
    submit({"LENGTHEN", "DY", "-10,0"});
    runner().pointerMoved({20, 0});
    EXPECT_TRUE(runner().preview().empty());
    submit({"20,0"});
    EXPECT_EQ(document().entities().front().entity, original);
    EXPECT_EQ(runner().promptText(), "Select an object to change or [Undo]:");
    submit({"10,0"});
    runner().pointerMoved({-20, 0});
    EXPECT_TRUE(runner().preview().empty());
    submit({"-20,0", ""});
    EXPECT_EQ(document().entities().front().entity, original);
    EXPECT_EQ(std::count(messages().begin(), messages().end(), "Results in zero length geometry."),
              2);
    EXPECT_TRUE(editor().undoNames().empty());
}

TEST_F(LengthenCommandTest, DynamicRefusesFixedStartRayOnQuarterEllipse) {
    const core::Entity original = core::Ellipse{{0, 0}, {10, 0}, 0.5, 0, core::kPi / 2};
    document().add(original);
    submit({"LENGTHEN", "DY", "0,5", "20,0", ""});
    EXPECT_EQ(document().entities().front().entity, original);
    EXPECT_EQ(std::count(messages().begin(), messages().end(), "Results in zero length geometry."),
              1);
}

TEST_F(LengthenCommandTest, EllipticalArcDeltaAngleRejectsFullTurnAndBeyondAtEitherEnd) {
    const double start = core::degreesToRadians(50);
    const double end = core::degreesToRadians(160);
    const core::Entity original = core::Ellipse{{0, 0}, {10, 0}, 0.5, start, end};
    document().add(original);
    for (const char* delta : {"250", "260", "360", "400"}) {
        submit({"LENGTHEN", "DE", "A", delta});
        EXPECT_EQ(runner().promptText(), "Select an object to change or [Undo]:");
        submit({"6.4279,3.8302", "-9.3969,1.7101", ""});
        EXPECT_EQ(document().entities().front().entity, original);
    }
    EXPECT_EQ(std::count(messages().begin(), messages().end(), "Invalid angle."), 8);
    EXPECT_TRUE(editor().undoNames().empty());
}

}  // namespace
}  // namespace tg::cmd
