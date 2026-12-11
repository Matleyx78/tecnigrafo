// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/arc.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/ellipse.hpp"
#include "tg/core/line.hpp"
#include "tg/core/offset.hpp"
#include "tg/core/polyline.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/text.hpp"
#include "tg/core/tolerance.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace tg::cmd {
namespace {

using core::Arc;
using core::Circle;
using core::Line;

Line horizontal(double y) {
    return {{0, y}, {20, y}};
}

core::Polyline openPolyline(double y) {
    core::Polyline polyline;
    polyline.addVertex({150, y});
    polyline.addVertex({170, y});
    return polyline;
}

class OffsetTest : public testing::Test {
protected:
    OffsetTest() {
        registerBuiltinCommands(m_registry);
        m_runner.setPixelSize(0.1);
        m_runner.setMessageSink(
            [this](std::string message) { m_messages.push_back(std::move(message)); });
        m_runner.setDescriptionCheck([](const std::string& error) { ADD_FAILURE() << error; });
    }

    void type(std::initializer_list<std::string_view> lines) {
        for (const std::string_view line : lines) {
            m_runner.submitText(line);
        }
    }

    void expectCopy(std::string_view object, std::string_view side, const core::Entity& expected) {
        const auto count = m_document.entities().size();
        type({object, side});
        ASSERT_EQ(m_document.entities().size(), count + 1);
        EXPECT_EQ(m_document.entities().back().entity, expected);
    }

    core::EntityId seed(core::Entity entity) { return m_document.add(std::move(entity)); }

    [[nodiscard]] const core::Document& document() const { return m_document; }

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

TEST_F(OffsetTest, OffsetsEveryCurveTypeOnEitherSideByDistanceAndThrough) {
    constexpr double kQuarterTurn = std::numbers::pi / 2.0;
    seed(horizontal(0));
    seed(Circle{{50, 0}, 10});
    seed(Arc{{100, 0}, 10, 0, kQuarterTurn});
    seed(openPolyline(0));

    type({"O", "2"});
    expectCopy("10,0", "10,8", horizontal(2));
    expectCopy("10,0", "10,-8", horizontal(-2));
    expectCopy("60,0", "50,20", Circle{{50, 0}, 12});
    expectCopy("60,0", "50,5", Circle{{50, 0}, 8});
    expectCopy("110,0", "100,20", Arc{{100, 0}, 12, 0, kQuarterTurn});
    expectCopy("110,0", "100,5", Arc{{100, 0}, 8, 0, kQuarterTurn});
    expectCopy("160,0", "160,8", openPolyline(2));
    expectCopy("160,0", "160,-8", openPolyline(-2));
    type({""});

    type({"OFFSET", "Through"});
    expectCopy("10,0", "10,4", horizontal(4));
    expectCopy("10,0", "10,-6", horizontal(-6));
    expectCopy("60,0", "50,15", Circle{{50, 0}, 15});
    expectCopy("60,0", "50,6", Circle{{50, 0}, 6});
    expectCopy("110,0", "100,15", Arc{{100, 0}, 15, 0, kQuarterTurn});
    expectCopy("110,0", "100,6", Arc{{100, 0}, 6, 0, kQuarterTurn});
    expectCopy("160,0", "160,4", openPolyline(4));
    expectCopy("160,0", "160,-6", openPolyline(-6));
    type({"Exit"});
    EXPECT_EQ(editor().undoName(), "Offset");
    EXPECT_FALSE(runner().isActive());
}

TEST_F(OffsetTest, RejectsAnInvalidDistanceAndRemembersTheLastMode) {
    seed(horizontal(0));
    type({"OFFSET", "0", "-1"});
    ASSERT_EQ(messages().size(), 3U);
    EXPECT_EQ(messages()[1], "Value must be positive and nonzero.");
    EXPECT_EQ(messages()[2], messages()[1]);

    // Two points specify a distance without using a previous command's last point.
    type({"0,5", "3,9"});
    expectCopy("10,0", "10,1", horizontal(5));
    type({"", "OFFSET", ""});
    expectCopy("10,0", "10,-1", horizontal(-5));
    type({"", "OFFSET", "T", "", "OFFSET", ""});
    expectCopy("10,0", "10,3", horizontal(3));
    type({"Exit"});
}

TEST_F(OffsetTest, FailedAttemptsCreateNoCopyOrUndoStep) {
    constexpr double kQuarterTurn = std::numbers::pi / 2.0;
    seed(horizontal(0));
    seed(Arc{{50, 0}, 10, 0, kQuarterTurn});
    seed(Line{{80, 0}, {80, 0}});
    core::Text text;
    text.position = {100, 0};
    text.value = "Text";
    seed(text);

    type({"OFFSET", "10", "60,0", "50,5", "80,0", "80,5", "100,0", ""});
    type({"OFFSET", "T", "10,0", "5,0", ""});
    EXPECT_EQ(document().entities().size(), 4U);
    EXPECT_FALSE(editor().canUndo());
    ASSERT_EQ(messages().size(), 6U);
    EXPECT_EQ(messages()[1], "Cannot offset that object.");
    EXPECT_EQ(messages()[2], messages()[1]);
    EXPECT_EQ(messages()[3], messages()[1]);
    EXPECT_EQ(messages()[5], messages()[1]);
}

TEST_F(OffsetTest, EraseAndCurrentLayerCarryOverAndUndoRestoresTheSource) {
    const auto source = seed(horizontal(0));
    type({"-LAYER", "Make", "Target", "", "OFFSET", "E", "Y", "L", "C", "5"});
    type({"10,0", "10,6"});
    EXPECT_EQ(document().find(source), nullptr);
    ASSERT_EQ(document().entities().size(), 1U);
    EXPECT_EQ(document().entities().front().entity, core::Entity{horizontal(5)});
    EXPECT_EQ(document().entities().front().properties.layer, document().current().layer);

    type({"U"});
    ASSERT_EQ(document().entities().size(), 1U);
    EXPECT_EQ(document().entities().front().id, source);
    type({"", "OFFSET", ""});
    type({"10,0", "10,-6", ""});
    ASSERT_EQ(document().entities().size(), 1U);
    EXPECT_EQ(document().entities().front().entity, core::Entity{horizontal(-5)});
    EXPECT_EQ(document().entities().front().properties.layer, document().current().layer);
}

TEST_F(OffsetTest, MultipleUndoUsesThePreviousCopyAndEscapeCommitsBoth) {
    seed(horizontal(0));
    type({"OFFSET", "5", "10,0", "M", "10,5", "10,10", "U", "10,10"});
    ASSERT_EQ(document().entities().size(), 3U);
    EXPECT_EQ(document().entities()[1].entity, core::Entity{horizontal(5)});
    EXPECT_EQ(document().entities()[2].entity, core::Entity{horizontal(10)});

    runner().submit(CancelInput{});
    ASSERT_FALSE(runner().isActive());
    EXPECT_EQ(editor().undoName(), "Offset");
    EXPECT_EQ(document().entities().size(), 3U);
    type({"U"});
    EXPECT_EQ(document().entities().size(), 1U);
    type({"REDO"});
    ASSERT_EQ(document().entities().size(), 3U);
    EXPECT_EQ(document().entities()[1].entity, core::Entity{horizontal(5)});
    EXPECT_EQ(document().entities()[2].entity, core::Entity{horizontal(10)});
}

// O5 of autocad-curve-modifica-2 (docs/tappe/0.8.2/PT19-offset.md, point 3):
// inside, the ellipse gives two pieces, added in one step with the
// properties of the source, and Undo removes both.
TEST_F(OffsetTest, TwoPiecesOfAnEllipseAreAddedAndUndoneTogether) {
    const auto source = seed(core::Ellipse{
        {320.4, 220.7}, {22.20000000000005, 0}, 0.2747747747747742, 0, 2.0 * std::numbers::pi});
    type({"OFFSET", "3.8", "342.6,220.7", "320.4,224", ""});
    ASSERT_EQ(document().entities().size(), 3U);
    EXPECT_EQ(document().entities().front().id, source);
    for (std::size_t i = 1; i < 3; ++i) {
        const auto* piece = std::get_if<core::Spline>(&document().entities()[i].entity);
        ASSERT_NE(piece, nullptr);
        EXPECT_EQ(piece->degree, 3);
        EXPECT_EQ(piece->flags, core::kSplinePlanar);
        EXPECT_EQ(document().entities()[i].properties, document().entities().front().properties);
    }
    EXPECT_EQ(editor().undoName(), "Offset");

    type({"U"});
    ASSERT_EQ(document().entities().size(), 1U);
    EXPECT_EQ(document().entities().front().id, source);
    EXPECT_FALSE(editor().canUndo());
    type({"REDO"});
    EXPECT_EQ(document().entities().size(), 3U);
}

// With Erase and Layer Current both pieces go to the current layer, and the
// source goes away in the same step.
TEST_F(OffsetTest, TwoPiecesWithEraseAndCurrentLayer) {
    const auto source = seed(core::Ellipse{
        {320.4, 220.7}, {22.20000000000005, 0}, 0.2747747747747742, 0, 2.0 * std::numbers::pi});
    type({"-LAYER", "Make", "Target", "", "OFFSET", "E", "Y", "L", "C", "3.8"});
    type({"342.6,220.7", "320.4,224", ""});
    EXPECT_EQ(document().find(source), nullptr);
    ASSERT_EQ(document().entities().size(), 2U);
    for (const auto& record : document().entities()) {
        EXPECT_TRUE(std::holds_alternative<core::Spline>(record.entity));
        EXPECT_EQ(record.properties.layer, document().current().layer);
    }
    type({"U"});
    ASSERT_EQ(document().entities().size(), 1U);
    EXPECT_EQ(document().entities().front().id, source);
}

// Through on an ellipse and a spline (docs/tappe/0.8.2/PT19-offset.md,
// point 1): the command asks the facade for the copy through the point, and
// the copy is the one of core::offsetThrough, with the distance of the same
// projection that gives the side. A point on the curve makes no copy.
TEST_F(OffsetTest, ThroughOnAnEllipseAndASplineUsesOneProjection) {
    const core::Entity ellipse = core::Ellipse{{40, 200}, {25, 0}, 0.4, 0, 2.0 * std::numbers::pi};
    core::Spline curve;
    curve.degree = 2;
    curve.knots = {0, 0, 0, 1, 2, 3, 3, 3};
    curve.controlPoints = {
        {152.3, 205.7}, {166.8, 233.9}, {182.4, 206.8}, {197.1, 235.2}, {211.5, 207.4}};
    const core::Entity spline = curve;
    seed(ellipse);
    seed(spline);
    const core::ToleranceRule rule = core::ToleranceRule::of(document());
    const std::optional<core::Entity> ring = core::offsetThrough(ellipse, {80, 200}, rule).entity;
    const std::optional<core::Entity> below = core::offsetThrough(spline, {180, 190}, rule).entity;
    EXPECT_TRUE(ring.has_value());
    EXPECT_TRUE(below.has_value());

    type({"OFFSET", "Through", "65,200", "80,200"});
    ASSERT_EQ(document().entities().size(), 3U);
    EXPECT_EQ(ring, document().entities().back().entity);
    type({"152.3,205.7", "180,190"});
    ASSERT_EQ(document().entities().size(), 4U);
    EXPECT_EQ(below, document().entities().back().entity);
    const auto count = document().entities().size();
    type({"65,200", "65,200"});
    EXPECT_EQ(document().entities().size(), count);
    EXPECT_EQ(messages().back(), "Cannot offset that object.");
    type({"Exit"});
    EXPECT_EQ(editor().undoName(), "Offset");
}

}  // namespace
}  // namespace tg::cmd
