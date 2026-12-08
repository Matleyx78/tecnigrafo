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

TEST_F(BreakCommandTest, BreaksEllipticalArcAndOpenSpline) {
    const core::Ellipse ellipse{{0, 0}, {10, 0}, 0.5, 5, 7};
    document().add(ellipse);
    type({"BREAK", "7.0867,-3.5277", "F", "7.0867,-3.5277", "8.7758,2.3971"});
    EXPECT_EQ(document().entityCount(), 2U);

    document() = core::Document::newDrawing();
    const core::Spline spline = core::controlSpline(
        std::array{core::Vec2{0, 0}, core::Vec2{3, 1}, core::Vec2{7, 1}, core::Vec2{10, 0}}, 3,
        false);
    document().add(spline);
    const auto limits = core::domain(spline);
    const core::Vec2 first = core::pointAt(spline, limits[0] + 0.25);
    const core::Vec2 second = core::pointAt(spline, limits[0] + 0.75);
    const auto pointText = [](core::Vec2 point) {
        return std::to_string(point.x) + "," + std::to_string(point.y);
    };
    type({"BREAK", pointText(first), "F", pointText(first), pointText(second)});
    EXPECT_EQ(document().entityCount(), 2U);
}

}  // namespace
}  // namespace tg::cmd
