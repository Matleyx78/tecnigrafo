// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <algorithm>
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
    const core::Spline& preview = std::get<core::Spline>(runner().preview().front());
    EXPECT_EQ(preview.degree, 1);
    EXPECT_EQ(preview.controlPoints, (std::vector<core::Vec2>{{108.6, 13.2}, {121.7, 42.8}}));
}

TEST_F(SplineCommandTest, MethodAndKnotsTakeOnlyKeywordsAndEnterKeepsTheirDefaults) {
    inputs({"SPLINE", "M", "", "K", "12,34", "S", "M", "CV", "0,0", "10,10", ""});
    EXPECT_EQ(spline().controlPoints, (std::vector<core::Vec2>{{0, 0}, {10, 10}}));
    EXPECT_NE(std::ranges::find(messages(), "Current settings: Method=Fit   Knots=Square root"),
              messages().end());
}

TEST_F(SplineCommandTest, FitStopsWithoutDrawingAndEscapeRollsBack) {
    inputs({"SPLINE", "0,0"});
    EXPECT_TRUE(document().isEmpty());
    EXPECT_EQ(messages().back(), "The Fit method is not available yet.");

    inputs({"SPLINE", "M", "CV", "0,0"});
    runner().submit(CancelInput{});
    EXPECT_TRUE(document().isEmpty());
}

}  // namespace
}  // namespace tg::cmd
