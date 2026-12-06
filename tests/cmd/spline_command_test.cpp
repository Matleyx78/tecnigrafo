// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace tg::cmd {
namespace {

class SplineCommandTest : public testing::Test {
protected:
    SplineCommandTest() {
        registerBuiltinCommands(m_registry);
        m_runner.setMessageSink(
            [this](std::string message) { m_messages.push_back(std::move(message)); });
    }

    void inputs(std::initializer_list<const char*> lines) {
        for (const char* line : lines) {
            m_runner.submitText(line);
        }
    }

    [[nodiscard]] const core::Spline& spline() const {
        const core::EntityId id = m_document.entities().back().id;
        return std::get<core::Spline>(m_document.find(id)->entity);
    }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] const core::Document& document() const { return m_document; }

    [[nodiscard]] const edit::Editor& editor() const { return m_editor; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

private:
    core::Document m_document;
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

TEST_F(SplineCommandTest, ControlVerticesAndDegreeRemainForTheNextCommand) {
    inputs({"SPLINE", "M", "CV", "D", "2", "12.4,11.7", "27.9,38.2", "44.6,15.3", "61.8,41.9",
            "78.3,19.6", ""});
    EXPECT_EQ(spline().degree, 2);
    EXPECT_EQ(spline().controlPoints,
              (std::vector<core::Vec2>{
                  {12.4, 11.7}, {27.9, 38.2}, {44.6, 15.3}, {61.8, 41.9}, {78.3, 19.6}}));
    EXPECT_EQ(spline().knots, (std::vector<double>{0, 0, 0, 1, 2, 3, 3, 3}));

    inputs({"SPL", "0,20", "10,30", ""});
    EXPECT_EQ(spline().degree, 1);
}

TEST_F(SplineCommandTest, InvalidDegreesRepeatAndUndoRemovesTheLastPoint) {
    inputs({"SPLINE", "M", "CV", "D", "0", "11", "2.5", "C", "3", "17.2,131.6", "33.5,162.8",
            "48.9,128.4", "U", "52.3,159.1", "76.8,134.7", ""});
    EXPECT_EQ(std::ranges::count(
                  messages(), "Requires an integer between -32768 and 32767, or option keyword."),
              2);
    EXPECT_EQ(
        spline().controlPoints,
        (std::vector<core::Vec2>{{17.2, 131.6}, {33.5, 162.8}, {52.3, 159.1}, {76.8, 134.7}}));
}

TEST_F(SplineCommandTest, CloseCreatesThePeriodicSpline) {
    inputs({"SPLINE", "M", "CV", "D", "3", "14.7,72.3", "39.8,63.4", "71.2,79.6", "58.3,104.7",
            "23.6,101.2", "C"});
    EXPECT_EQ(spline().flags,
              core::kSplinePlanar | core::kSplineClosed | core::kSplinePeriodic | 2048U);
    ASSERT_EQ(spline().controlPoints.size(), 8U);
    EXPECT_NEAR(spline().controlPoints.front().x, 54.66666666666665, 1e-12);
    EXPECT_NEAR(spline().controlPoints.front().y, 99.93333333333334, 1e-12);
    EXPECT_EQ(spline().controlPoints.back(), spline().controlPoints.front());
}

TEST_F(SplineCommandTest, CurrentDegreeIsAcceptedAndTheFirstPointHasAPreview) {
    inputs({"SPLINE", "M", "CV", "D", "3", "108.6,13.2"});
    runner().pointerMoved({121.7, 42.8});
    ASSERT_EQ(runner().preview().size(), 1U);
    const auto& preview = std::get<core::Spline>(runner().preview().front());
    EXPECT_EQ(preview.degree, 1);
    EXPECT_EQ(preview.controlPoints, (std::vector<core::Vec2>{{108.6, 13.2}, {121.7, 42.8}}));
}

TEST_F(SplineCommandTest, MethodAndKnotsTakeOnlyKeywordsAndEnterKeepsTheirDefaults) {
    inputs({"SPLINE", "M", "", "K", "12,34", "S", "M", "CV", "0,0", "10,10", ""});
    EXPECT_EQ(spline().controlPoints, (std::vector<core::Vec2>{{0, 0}, {10, 10}}));
    EXPECT_NE(std::ranges::find(messages(), "Current settings: Method=Fit   Knots=Square root"),
              messages().end());
}

TEST_F(SplineCommandTest, EscapeInTheCvMethodRollsBack) {
    inputs({"SPLINE", "M", "CV", "0,0"});
    runner().submit(CancelInput{});
    EXPECT_TRUE(document().isEmpty());
}

[[nodiscard]] bool contains(const std::vector<std::string>& lines, const std::string& line) {
    return std::ranges::find(lines, line) != lines.end();
}

// Object stays out of SPLINE (docs/adr/0059, points 5 and 9): as in PT10, the
// first question of the Fit method does not show it, like Parameter in
// ELLIPSE, and the word is refused as any other text that is not a point.
TEST_F(SplineCommandTest, FitFirstQuestionLeavesObjectOutAndRefusesIt) {
    inputs({"SPLINE"});
    EXPECT_EQ(runner().promptText(), "Specify first point or [Method/Knots]:");
    inputs({"Object"});
    EXPECT_EQ(messages().back(), "Invalid point or option.");
    inputs({"O"});
    EXPECT_EQ(messages().back(), "Invalid point or option.");
    EXPECT_EQ(runner().promptText(), "Specify first point or [Method/Knots]:");
    EXPECT_TRUE(document().isEmpty());
    inputs({"0,0", "10,5", ""});
    EXPECT_EQ(spline().fitPoints, (std::vector<core::Vec2>{{0, 0}, {10, 5}}));
}

// F1 of autocad-spline-cv-a-mano: toLerance at the third point, then the
// question of the point again; the control points are ours (decision D3).
TEST_F(SplineCommandTest, FitWithToleranceAsF1) {
    inputs({"SPLINE"});
    EXPECT_EQ(messages().back(), "Current settings: Method=Fit   Knots=Chord");
    EXPECT_EQ(runner().promptText(), "Specify first point or [Method/Knots]:");
    inputs({"111.8,133.4"});
    EXPECT_EQ(runner().promptText(), "Enter next point or [start Tangency/toLerance]:");
    inputs({"127.3,161.9"});
    EXPECT_EQ(runner().promptText(), "Enter next point or [end Tangency/toLerance/Undo]:");
    inputs({"143.6,129.7"});
    EXPECT_EQ(runner().promptText(), "Enter next point or [end Tangency/toLerance/Undo/Close]:");
    inputs({"L"});
    EXPECT_EQ(runner().promptText(), "Specify fit tolerance <0.0000>:");
    inputs({"0.7"});
    EXPECT_EQ(runner().promptText(), "Enter next point or [end Tangency/toLerance/Undo/Close]:");
    inputs({"158.2,163.5", "L"});
    EXPECT_EQ(runner().promptText(), "Specify fit tolerance <0.7000>:");
    inputs({"", "179.4,137.8", ""});
    ASSERT_EQ(document().entities().size(), 1U);
    EXPECT_EQ(spline().flags, 1064U);
    EXPECT_EQ(spline().fitTolerance, 0.7);
    EXPECT_TRUE(spline().fitByTecnigrafo);
    EXPECT_EQ(spline().fitPoints,
              (std::vector<core::Vec2>{
                  {111.8, 133.4}, {127.3, 161.9}, {143.6, 129.7}, {158.2, 163.5}, {179.4, 137.8}}));
    EXPECT_EQ(spline().controlPoints.size(), 7U);
}

// F2 and F3: Close gives the periodic spline (3115); Knots Square root
// stays for the next SPLINE.
TEST_F(SplineCommandTest, FitCloseAsF2AndSquareRootAsF3) {
    inputs({"SPLINE", "M", "F", "216.5,129.8", "248.1,138.6", "281.7,131.2", "268.4,166.3",
            "227.9,163.1", "C"});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(spline().flags, 3115U);
    ASSERT_EQ(spline().controlPoints.size(), 8U);
    EXPECT_NEAR(spline().controlPoints[1].x, 220.8067172343069, 7e-7);
    EXPECT_NEAR(spline().controlPoints[1].y, 126.935764194057, 7e-7);
    EXPECT_EQ(spline().fitPoints.size(), 5U);

    inputs({"SPLINE", "K", "S", "13.6,193.1", "29.4,219.8", "42.7,196.5", "63.2,224.7",
            "79.1,198.3", ""});
    EXPECT_EQ(spline().flags, 1096U);
    EXPECT_NEAR(spline().knots[4], 5.569979138649276, 2e-7);
    EXPECT_TRUE(contains(messages(), "Current settings: Method=Fit   Knots=Square root"));
    inputs({"SPLINE"});
    EXPECT_EQ(messages().back(), "Current settings: Method=Fit   Knots=Square root");
    runner().submit(CancelInput{});
}

// F4: Knots Uniform.
TEST_F(SplineCommandTest, FitUniformAsF4) {
    inputs({"SPLINE", "K", "U", "114.2,191.7", "132.8,223.6", "147.1,194.9", "166.5,221.2",
            "183.9,195.4", ""});
    EXPECT_EQ(spline().flags, 1160U);
    EXPECT_EQ(spline().knots, (std::vector<double>{0, 0, 0, 0, 1, 2, 3, 4, 4, 4, 4}));
}

TEST_F(SplineCommandTest, FitUndoRemovesTheLastPoint) {
    inputs({"SPLINE", "0,0", "10,0", "20,10", "U"});
    EXPECT_EQ(runner().promptText(), "Enter next point or [end Tangency/toLerance/Undo]:");
    inputs({"U"});
    EXPECT_EQ(runner().promptText(), "Enter next point or [start Tangency/toLerance]:");
    inputs({"15,5", "30,0", ""});
    EXPECT_EQ(spline().fitPoints, (std::vector<core::Vec2>{{0, 0}, {15, 5}, {30, 0}}));
}

// The sequence of the session by hand in LT 2026: start Tangency asks the
// point again, end Tangency ends the command with the spline.
TEST_F(SplineCommandTest, FitTangentsEndWithEndTangency) {
    inputs({"SPLINE", "20,20", "T"});
    EXPECT_EQ(runner().promptText(), "Specify start tangent:");
    inputs({"10,40"});
    EXPECT_EQ(runner().promptText(), "Enter next point or [start Tangency/toLerance]:");
    inputs({"40,30", "60,10", "T"});
    EXPECT_EQ(runner().promptText(), "Specify end tangent:");
    inputs({"90,30"});
    EXPECT_FALSE(runner().isActive());
    ASSERT_EQ(document().entities().size(), 1U);
    EXPECT_EQ(spline().flags, 1064U);
    EXPECT_EQ(spline().fitPoints, (std::vector<core::Vec2>{{20, 20}, {40, 30}, {60, 10}}));
    const core::Spline& entered = spline();
    if (!entered.startTangent.has_value() || !entered.endTangent.has_value()) {
        FAIL() << "Expected both tangents";
    }
    const double root5 = std::sqrt(5.0);
    EXPECT_NEAR(entered.startTangent->x, -1.0 / root5, 1e-15);
    EXPECT_NEAR(entered.startTangent->y, 2.0 / root5, 1e-15);
    const double root13 = std::sqrt(13.0);
    EXPECT_NEAR(entered.endTangent->x, 3.0 / root13, 1e-15);
    EXPECT_NEAR(entered.endTangent->y, 2.0 / root13, 1e-15);
}

TEST_F(SplineCommandTest, FitEnterAfterOnePointAndEscapeCreateNothing) {
    inputs({"SPLINE", "0,0", ""});
    EXPECT_FALSE(runner().isActive());
    EXPECT_TRUE(document().isEmpty());
    EXPECT_FALSE(contains(messages(), "Operation failed."));

    inputs({"SPLINE", "0,0", "10,0", "20,10", "U"});
    runner().submit(CancelInput{});
    EXPECT_FALSE(runner().isActive());
    EXPECT_TRUE(document().isEmpty());
    EXPECT_FALSE(editor().canUndo());
}

TEST_F(SplineCommandTest, FitRefusedPointsCreateNothingAndSayIt) {
    inputs({"SPLINE", "0,0", "10,0", "10,0", ""});
    EXPECT_FALSE(runner().isActive());
    EXPECT_TRUE(document().isEmpty());
    EXPECT_EQ(messages().back(), "Operation failed.");
}

// A zero tangent goes to the diagnosis: no NaN in the preview, and no entity.
TEST_F(SplineCommandTest, FitZeroTangentGivesNoNaN) {
    inputs({"SPLINE", "0,0", "T", "0,0", "10,0"});
    runner().pointerMoved({20, 10});
    ASSERT_EQ(runner().preview().size(), 1U);
    const auto* polyline = std::get_if<core::Polyline>(&runner().preview().front());
    ASSERT_NE(polyline, nullptr);
    EXPECT_EQ(polyline->vertexCount(), 3U);
    inputs({"20,10", ""});
    EXPECT_TRUE(document().isEmpty());
    EXPECT_EQ(messages().back(), "Operation failed.");
}

TEST_F(SplineCommandTest, FitPreviewAndNegativeTolerance) {
    inputs({"SPLINE", "0,0"});
    runner().pointerMoved({10, 5});
    ASSERT_EQ(runner().preview().size(), 1U);
    const auto& preview = std::get<core::Spline>(runner().preview().front());
    EXPECT_EQ(preview.fitPoints, (std::vector<core::Vec2>{{0, 0}, {10, 5}}));
    inputs({"L", "-1"});
    EXPECT_EQ(messages().back(), "Value must be positive.");
    EXPECT_EQ(runner().promptText(), "Specify fit tolerance <0.0000>:");
    runner().submit(CancelInput{});
    EXPECT_TRUE(document().isEmpty());
}

}  // namespace
}  // namespace tg::cmd
