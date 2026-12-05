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

    core::Document m_document;
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

TEST_F(SplineCommandTest, ControlVerticesAndDegreeRemainForTheNextCommand) {
    inputs({"SPLINE", "M", "CV", "D", "2", "0,0", "10,10", "20,0", ""});
    EXPECT_EQ(spline().degree, 2);
    EXPECT_EQ(spline().controlPoints, (std::vector<core::Vec2>{{0, 0}, {10, 10}, {20, 0}}));
    EXPECT_EQ(spline().knots, (std::vector<double>{0, 0, 0, 1, 1, 1}));

    inputs({"SPL", "0,20", "10,30", ""});
    EXPECT_EQ(spline().degree, 1);
}

TEST_F(SplineCommandTest, InvalidDegreesRepeatAndUndoRemovesTheLastPoint) {
    inputs({"SPLINE", "M", "CV", "D", "0", "11", "2.5", "C", "2", "0,0", "10,10", "20,0", "U",
            "30,0", ""});
    EXPECT_EQ(std::ranges::count(
                  m_messages, "Requires an integer between -32768 and 32767, or option keyword."),
              2);
    EXPECT_EQ(spline().controlPoints, (std::vector<core::Vec2>{{0, 0}, {10, 10}, {30, 0}}));
}

TEST_F(SplineCommandTest, CloseCreatesThePeriodicSpline) {
    inputs({"SPLINE", "M", "CV", "D", "2", "0,0", "10,0", "10,10", "0,10", "C"});
    EXPECT_EQ(spline().flags,
              core::kSplinePlanar | core::kSplineClosed | core::kSplinePeriodic | 2048U);
    ASSERT_EQ(spline().controlPoints.size(), 6U);
    EXPECT_EQ(spline().controlPoints.front(), (core::Vec2{5, 10}));
    EXPECT_EQ(spline().controlPoints.back(), spline().controlPoints.front());
}

TEST_F(SplineCommandTest, FitStopsWithoutDrawingAndEscapeRollsBack) {
    inputs({"SPLINE", "0,0"});
    EXPECT_TRUE(m_document.isEmpty());
    EXPECT_EQ(m_messages.back(), "The Fit method is not available yet.");

    inputs({"SPLINE", "M", "CV", "0,0"});
    m_runner.submit(CancelInput{});
    EXPECT_TRUE(m_document.isEmpty());
}

}  // namespace
}  // namespace tg::cmd
