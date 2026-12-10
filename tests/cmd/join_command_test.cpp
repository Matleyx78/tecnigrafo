// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/spline.hpp"

#include <gtest/gtest.h>

#include <array>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::cmd {
namespace {

using core::Arc;
using core::Circle;
using core::Ellipse;
using core::Line;
using core::Polyline;
using core::Spline;

constexpr std::string_view kCircleQuestion =
    "Arc segments combined form a circle. Convert to circle? [Yes/No] <Yes>:";

class JoinCommandTest : public testing::Test {
protected:
    JoinCommandTest() {
        registerBuiltinCommands(m_registry);
        m_runner.setPixelSize(0.01);
        m_runner.setMessageSink(
            [this](std::string text) { m_messages.push_back(std::move(text)); });
        m_runner.setDescriptionCheck([](const std::string& text) { ADD_FAILURE() << text; });
    }

    void type(std::initializer_list<std::string_view> lines) {
        for (const auto line : lines) {
            m_runner.submitText(line);
        }
    }

    core::EntityId addArc(core::Vec2 center, double start, double end) {
        return m_document.add(Arc{center, 10, start * (core::kPi / 180), end * (core::kPi / 180)});
    }

    [[nodiscard]] core::Document& document() { return m_document; }

    [[nodiscard]] const edit::Editor& editor() const { return m_editor; }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

private:
    core::Document m_document = core::Document::newDrawing();
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

TEST_F(JoinCommandTest, MixedSelectionConsumesOnlyTheChainAndCopiesSourceProperties) {
    const auto source = document().add(Line{{0, 0}, {10, 0}});
    const auto detached = document().add(Line{{20, 0}, {30, 0}});
    const auto adjacent = document().add(Line{{10, 0}, {10, 10}});
    auto properties = document().current();
    properties.color = core::Color::fromIndex(3);
    document().setProperties(source, properties);

    type({"JOIN", "5,0", "25,0", "10,5", ""});
    EXPECT_EQ(messages().back(),
              "2 objects converted to 1 polyline, 1 object discarded from the operation.");
    ASSERT_EQ(document().entityCount(), 2U);
    EXPECT_EQ(document().find(source), nullptr);
    EXPECT_EQ(document().find(adjacent), nullptr);
    EXPECT_NE(document().find(detached), nullptr);
    EXPECT_EQ(document().entities().back().properties, properties);
    const auto entities = document().entities();
    const auto* polyline = std::get_if<Polyline>(&entities.back().entity);
    ASSERT_NE(polyline, nullptr);
    ASSERT_EQ(polyline->vertexCount(), 3U);
    EXPECT_EQ(polyline->vertices()[1].position, (core::Vec2{10, 0}));
    EXPECT_EQ(polyline->vertices()[2].position, (core::Vec2{10, 10}));
    EXPECT_EQ(editor().undoNames(), std::vector<std::string>{"Join"});

    type({"U"});
    EXPECT_EQ(document().entityCount(), 3U);
    type({"REDO"});
    EXPECT_EQ(document().entityCount(), 2U);
}

TEST_F(JoinCommandTest, AliasJStartsJoin) {
    document().add(Line{{0, 0}, {10, 0}});
    document().add(Line{{20, 0}, {30, 0}});

    type({"J", "5,0", "25,0", ""});
    EXPECT_EQ(messages().back(), "2 lines joined into 1 line");
    ASSERT_EQ(document().entityCount(), 1U);
    const auto entities = document().entities();
    const auto* line = std::get_if<Line>(&entities.front().entity);
    ASSERT_NE(line, nullptr);
    EXPECT_EQ(line->start, (core::Vec2{0, 0}));
    EXPECT_EQ(line->end, (core::Vec2{30, 0}));
    EXPECT_EQ(editor().undoNames(), std::vector<std::string>{"Join"});
}

TEST_F(JoinCommandTest, InteractiveCircleConversionCanBeDeclinedCancelledOrAccepted) {
    const auto source = addArc({0, 0}, 0, 90);
    const auto other = addArc({0, 0}, 270, 45);

    for (const std::string_view choice : {"No", "Esc", "Yes", ""}) {
        type({"JOIN", "0,10", "0,-10", ""});
        ASSERT_EQ(runner().promptText(), kCircleQuestion);
        EXPECT_EQ(document().entityCount(), 2U);
        EXPECT_FALSE(editor().canUndo());

        const auto messagesBefore = messages().size();
        if (choice == "Esc") {
            runner().submit(CancelInput{});
        } else {
            type({choice});
        }
        EXPECT_FALSE(runner().isActive());
        if (choice == "No" || choice == "Esc") {
            EXPECT_EQ(messages().size(), messagesBefore + (choice == "Esc" ? 1U : 0U));
            EXPECT_EQ(document().entityCount(), 2U);
            EXPECT_FALSE(editor().canUndo());
            continue;
        }

        ASSERT_EQ(document().entityCount(), 1U);
        EXPECT_EQ(document().entities().front().entity, (core::Entity{Circle{{0, 0}, 10}}));
        EXPECT_EQ(messages().back(), "2 arcs joined and converted to circle");
        EXPECT_EQ(editor().undoNames(), std::vector<std::string>{"Join"});
        type({"U"});
        EXPECT_NE(document().find(source), nullptr);
        EXPECT_NE(document().find(other), nullptr);
        type({"REDO"});
        ASSERT_EQ(document().entityCount(), 1U);
        EXPECT_TRUE(std::holds_alternative<Circle>(document().entities().front().entity));
        type({"U"});
    }
}

TEST_F(JoinCommandTest, InteractiveArcsThatDoNotReachAFullTurnJoinWithoutAQuestion) {
    const auto source = addArc({0, 0}, 0, 90);
    addArc({0, 0}, 200, 300);

    type({"JOIN", "0,10", "5,-8.660254", ""});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(messages().back(), "2 arcs joined into 1 arc");
    ASSERT_EQ(document().entityCount(), 1U);
    const auto* record = document().find(source);
    ASSERT_NE(record, nullptr);
    const auto* arc = std::get_if<Arc>(&record->entity);
    ASSERT_NE(arc, nullptr);
    EXPECT_DOUBLE_EQ(arc->startAngle, 0.0);
    EXPECT_NEAR(arc->endAngle, 300 * (core::kPi / 180), 1e-12);
}

TEST_F(JoinCommandTest, ScriptArcsAskBeforeConvertingAFullTurn) {
    runner().setScriptSequences(true);
    addArc({0, 0}, 0, 90);
    addArc({0, 0}, 300, 30);

    type({"JOIN", "0,10", "5,-8.660254", ""});
    ASSERT_EQ(runner().promptText(), kCircleQuestion);
    type({"N"});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(document().entityCount(), 2U);
    EXPECT_FALSE(editor().canUndo());

    type({"JOIN", "0,10", "5,-8.660254", ""});
    ASSERT_EQ(runner().promptText(), kCircleQuestion);
    type({"Y"});
    ASSERT_EQ(document().entityCount(), 1U);
    EXPECT_EQ(document().entities().front().entity, (core::Entity{Circle{{0, 0}, 10}}));
    EXPECT_EQ(messages().back(), "2 arcs joined and converted to circle");
    EXPECT_EQ(editor().undoNames(), std::vector<std::string>{"Join"});
}

TEST_F(JoinCommandTest, ScriptCloseReportsExactlyWhatWasAbsorbedOrDiscarded) {
    runner().setScriptSequences(true);
    const auto source = addArc({80, 0}, 0, 60);
    const auto other = addArc({80, 0}, 90, 150);
    const auto detached = addArc({50, 0}, 0, 180);

    struct Case {
        bool absorb;
        bool discard;
        std::string_view message;
    };

    const auto cases = std::to_array<Case>({
        {false, false, "Arc converted to circle."},
        {true, false, "2 arcs joined and converted to circle"},
        {false, true, "Arc converted to circle, 1 object discarded from the operation."},
        {true, true,
         "2 arcs joined and converted to circle, 1 object discarded from the operation."},
    });
    for (const auto& test : cases) {
        type({"JOIN", "88.660254,5"});
        if (test.absorb) {
            type({"75,8.660254"});
        }
        if (test.discard) {
            type({"50,10"});
        }
        ASSERT_EQ(runner().promptText(), "Select arcs to join to source or [cLose]:");
        type({"L"});
        EXPECT_FALSE(runner().isActive());
        EXPECT_EQ(messages().back(), test.message);
        EXPECT_EQ(document().find(source), nullptr);
        EXPECT_EQ(document().find(other) == nullptr, test.absorb);
        EXPECT_NE(document().find(detached), nullptr);
        EXPECT_EQ(document().entities().back().entity, (core::Entity{Circle{{80, 0}, 10}}));
        EXPECT_EQ(editor().undoNames(), std::vector<std::string>{"Join"});
        type({"U"});
    }
}

// docs/tappe/0.8.2/PT21-join.md, point 4: the prompts of AutoCAD
// (autocad-curve-modifica-2, history) and the final messages.

Spline straightSpline(core::Vec2 from, core::Vec2 to) {
    const core::Vec2 step = (to - from) * (1.0 / 3.0);
    const std::array points{from, from + step, to - step, to};
    return core::controlSpline(points, 3, false);
}

TEST_F(JoinCommandTest, ScriptSplineSourceAsksForAnyOpenCurves) {
    runner().setScriptSequences(true);
    const auto source = document().add(straightSpline({0, 0}, {30, 0}));
    const auto line = document().add(Line{{30, 0}, {30, 20}});

    type({"JOIN", "15,0"});
    EXPECT_EQ(runner().promptText(), "Select any open curves to join to source:");
    type({"30,10", ""});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(messages().back(), "1 object joined to source");
    ASSERT_EQ(document().entityCount(), 1U);
    EXPECT_EQ(document().find(line), nullptr);
    const auto* record = document().find(source);
    ASSERT_NE(record, nullptr);
    const auto* spline = std::get_if<Spline>(&record->entity);
    ASSERT_NE(spline, nullptr);
    EXPECT_EQ(spline->controlPoints.back(), (core::Vec2{30, 20}));
    EXPECT_NE(spline->flags & core::kSplineRational, 0U);
    EXPECT_EQ(editor().undoNames(), std::vector<std::string>{"Join"});
}

TEST_F(JoinCommandTest, ScriptEllipticalArcSourceJoinsArcsOrClosesIntoTheEllipse) {
    runner().setScriptSequences(true);
    constexpr std::string_view kPrompt = "Select elliptical arcs to join to source or [cLose]:";
    const Ellipse arc{{0, 0}, {20, 0}, 0.5, 0, core::kPi / 2};
    const auto source = document().add(arc);
    const auto other = document().add(Ellipse{{0, 0}, {20, 0}, 0.5, core::kPi, 1.5 * core::kPi});
    const auto line = document().add(Line{{0, 10}, {-5, 20}});

    // cLose alone: the whole ellipse.
    type({"JOIN", "20,0"});
    EXPECT_EQ(runner().promptText(), kPrompt);
    type({"L"});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(messages().back(), "Elliptical arc converted to ellipse.");
    EXPECT_EQ(document().find(source)->entity,
              (core::Entity{Ellipse{{0, 0}, {20, 0}, 0.5, 0, core::kTwoPi}}));
    EXPECT_NE(document().find(other), nullptr);
    type({"U"});
    EXPECT_EQ(document().find(source)->entity, (core::Entity{arc}));

    // An elliptical arc of the same ellipse fills the gap; the prompt stays.
    type({"JOIN", "20,0", "-20,0"});
    EXPECT_EQ(runner().promptText(), kPrompt);
    type({""});
    EXPECT_EQ(messages().back(), "1 elliptical arc joined to source");
    EXPECT_EQ(document().find(other), nullptr);
    const auto& joined = std::get<Ellipse>(document().find(source)->entity);
    EXPECT_EQ(joined.startParameter, 0.0);
    EXPECT_NEAR(joined.endParameter, 1.5 * core::kPi, 1e-12);
    type({"U"});

    // A line never joins an elliptical arc as source.
    type({"JOIN", "20,0", "-2.5,15", ""});
    EXPECT_EQ(messages().back(), "0 objects joined, 2 objects discarded from the operation.");
    EXPECT_NE(document().find(line), nullptr);
    EXPECT_EQ(document().find(source)->entity, (core::Entity{arc}));
}

TEST_F(JoinCommandTest, InteractiveLineAndSplineMakeANewSplineWithTheLinesProperties) {
    const auto source = document().add(Line{{10, 0}, {0, 0}});
    auto removed = document().remove(source);
    ASSERT_TRUE(removed.has_value());
    core::EntityRecord record = removed.value_or(core::EntityRecord{});
    record.extras.placement = {{30, "7.0"}, {31, "7.0"}};
    auto properties = document().current();
    properties.color = core::Color::fromIndex(1);
    record.properties = properties;
    document().restore(record);
    const auto spline = document().add(straightSpline({10, 0}, {20, 0}));

    type({"JOIN", "5,0", "15,0", ""});
    EXPECT_EQ(messages().back(), "2 objects converted to 1 spline");
    ASSERT_EQ(document().entityCount(), 1U);
    EXPECT_EQ(document().find(source), nullptr);
    EXPECT_EQ(document().find(spline), nullptr);
    const auto& created = document().entities().back();
    EXPECT_EQ(created.properties, properties);
    const auto* joined = std::get_if<Spline>(&created.entity);
    ASSERT_NE(joined, nullptr);
    EXPECT_EQ(joined->controlPoints.front(), (core::Vec2{20, 0}));
    EXPECT_EQ(joined->controlPoints.back(), (core::Vec2{0, 0}));
    EXPECT_EQ(joined->z, 7.0);
    type({"U"});
    EXPECT_EQ(document().entityCount(), 2U);

    // The spline chosen first stays the same entity.
    type({"JOIN", "15,0", "5,0", ""});
    EXPECT_EQ(messages().back(), "1 object joined to source");
    ASSERT_EQ(document().entityCount(), 1U);
    EXPECT_NE(document().find(spline), nullptr);
}

}  // namespace
}  // namespace tg::cmd
