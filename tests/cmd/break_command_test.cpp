// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/arc.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/line.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/solid.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

namespace tg::cmd {
namespace {

class BreakCommandTest : public testing::Test {
protected:
    BreakCommandTest() {
        registerBuiltinCommands(m_registry);
        m_runner.setPixelSize(0.01);
        m_runner.setMessageSink(
            [this](std::string text) { m_messages.push_back(std::move(text)); });
    }

    void type(std::initializer_list<std::string_view> lines) {
        for (const auto line : lines) {
            m_runner.submitText(line);
        }
    }

    core::Document& document() { return m_document; }

    edit::Editor& editor() { return m_editor; }

    CommandRunner& runner() { return m_runner; }

    const std::vector<std::string>& messages() const { return m_messages; }

private:
    core::Document m_document = core::Document::newDrawing();
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

TEST_F(BreakCommandTest, FirstPointSequenceIsOneUndoableTransaction) {
    const auto id = document().add(core::Line{{0, 0}, {10, 0}});
    type({"BREAK", "5,0", "F", "2,0", "8,0"});
    ASSERT_EQ(document().entityCount(), 2U);
    EXPECT_EQ(std::get<core::Line>(document().find(id)->entity), (core::Line{{0, 0}, {2, 0}}));
    EXPECT_EQ(editor().undoNames(), std::vector<std::string>{"Break"});
    type({"U"});
    EXPECT_EQ(document().entityCount(), 1U);
    type({"REDO"});
    EXPECT_EQ(document().entityCount(), 2U);
}

TEST_F(BreakCommandTest, WithoutFirstPointUsesTheObjectPick) {
    document().add(core::Line{{0, 0}, {10, 0}});
    type({"BR", "2,0", "8,0"});
    ASSERT_EQ(document().entityCount(), 2U);
    EXPECT_EQ(std::get<core::Line>(document().entities()[0].entity), (core::Line{{0, 0}, {2, 0}}));
}

TEST_F(BreakCommandTest, AtUsesObjectPickBitForBitAsSecondPoint) {
    const auto id = document().add(core::Line{{0, 0}, {10, 0}});
    type({"BREAK", "4,0", "@"});
    ASSERT_EQ(document().entityCount(), 2U);
    EXPECT_EQ(std::get<core::Line>(document().find(id)->entity), (core::Line{{0, 0}, {4, 0}}));
    EXPECT_EQ(std::get<core::Line>(document().entities()[1].entity), (core::Line{{4, 0}, {10, 0}}));
}

TEST_F(BreakCommandTest, AtUsesExplicitFirstPointBitForBitAsSecondPoint) {
    const auto id = document().add(core::Line{{0, 0}, {10, 0}});
    type({"BREAK", "6,0", "F", "4,0", "@"});
    ASSERT_EQ(document().entityCount(), 2U);
    EXPECT_EQ(std::get<core::Line>(document().find(id)->entity), (core::Line{{0, 0}, {4, 0}}));
    EXPECT_EQ(std::get<core::Line>(document().entities()[1].entity), (core::Line{{4, 0}, {10, 0}}));
}

TEST_F(BreakCommandTest, ArcKeepsBothOutsidePieces) {
    const auto id = document().add(core::Arc{{66.5, 2.4}, 15.3, 0.0, core::kPi});
    type({"BREAK", "66.5,17.7", "77.319,13.219"});
    ASSERT_EQ(document().entityCount(), 2U);
    const auto& first = std::get<core::Arc>(document().find(id)->entity);
    EXPECT_NEAR(first.startAngle, 0.0, 1e-12);
    EXPECT_NEAR(first.endAngle, core::kPi / 4.0, 1e-3);
}

TEST_F(BreakCommandTest, ArcWithExplicitFirstKeepsBothOutsidePieces) {
    const auto id = document().add(core::Arc{{85, 500}, 15, 0.0, core::kPi});
    type({"BREAK", "85,515", "F", "85,515", "95.607,510.607"});
    ASSERT_EQ(document().entityCount(), 2U);
    const auto& first = std::get<core::Arc>(document().find(id)->entity);
    EXPECT_NEAR(first.startAngle, 0.0, 1e-12);
    EXPECT_NEAR(first.endAngle, core::kPi / 4.0, 1e-3);
}

TEST_F(BreakCommandTest, UnsupportedObjectReturnsToSelection) {
    document().add(core::Solid{{{{0, 0}, {1, 0}, {1, 1}, {0, 1}}}, true});
    type({"BREAK", "0,0"});
    ASSERT_FALSE(messages().empty());
    EXPECT_EQ(messages().back(), "Object can't be broken");
    EXPECT_EQ(runner().promptText(), "Select object:");
    type({""});
    EXPECT_FALSE(runner().isActive());
}

TEST_F(BreakCommandTest, SingleVertexPolylineReturnsToSelectionUnchanged) {
    core::Polyline point;
    point.addVertex({3, 4});
    const auto id = document().add(point);
    type({"BREAK", "3,4"});
    ASSERT_FALSE(messages().empty());
    EXPECT_EQ(messages().back(), "Object can't be broken");
    EXPECT_EQ(runner().promptText(), "Select object:");
    ASSERT_EQ(document().entityCount(), 1U);
    EXPECT_EQ(std::get<core::Polyline>(document().find(id)->entity), point);
}

TEST_F(BreakCommandTest, AtSplitsAnEllipticalArcInOneUndoableTransaction) {
    const core::Entity original = core::Ellipse{{0, 0}, {10, 0}, 0.5, 0, core::kPi};
    const auto id = document().add(original);
    type({"BREAK", "0,5", "@"});
    ASSERT_EQ(document().entityCount(), 2U);
    const auto& first = std::get<core::Ellipse>(document().find(id)->entity);
    const auto& second = std::get<core::Ellipse>(document().entities()[1].entity);
    EXPECT_NEAR(first.endParameter, core::kPi / 2, 1e-12);
    EXPECT_NEAR(second.startParameter, core::kPi / 2, 1e-12);
    type({"U"});
    ASSERT_EQ(document().entityCount(), 1U);
    EXPECT_EQ(document().find(id)->entity, original);
}

TEST_F(BreakCommandTest, ExplicitFirstAndAtSplitSplineAndDropBothFitDataSets) {
    core::Spline spline;
    spline.degree = 2;
    spline.flags = core::kSplinePlanar | core::kSplineKnotsChord | core::kSplineFitMethod;
    spline.knots = {0, 0, 0, 1, 1, 1};
    spline.controlPoints = {{0, 0}, {5, 10}, {10, 0}};
    spline.fitPoints = {{0, 0}, {5, 5}, {10, 0}};
    spline.fitTolerance = 0;
    const auto id = document().add(spline);
    type({"BREAK", "0,0", "F", "5,5", "@"});
    ASSERT_EQ(document().entityCount(), 2U);
    for (const auto& record : document().entities()) {
        const auto& part = std::get<core::Spline>(record.entity);
        EXPECT_EQ(part.flags, 1288U);
        EXPECT_TRUE(part.fitPoints.empty());
        EXPECT_FALSE(part.fitTolerance);
    }
    EXPECT_EQ(std::get<core::Spline>(document().find(id)->entity).controlPoints.back(),
              (core::Vec2{5, 5}));
    EXPECT_EQ(std::get<core::Spline>(document().entities()[1].entity).controlPoints.front(),
              (core::Vec2{5, 5}));
    type({"U"});
    ASSERT_EQ(document().entityCount(), 1U);
    EXPECT_EQ(document().find(id)->entity, core::Entity{spline});
}

}  // namespace
}  // namespace tg::cmd
