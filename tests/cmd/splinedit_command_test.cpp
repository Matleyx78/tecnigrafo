// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/splinedit.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace tg::cmd {
namespace {

core::Spline vertices() {
    const std::vector<core::Vec2> points{{0, 0}, {10, 10}, {20, 0}, {30, 10}, {40, 0}};
    return core::controlSpline(points, 3, false);
}

core::FitInput fitInput() {
    core::FitInput result;
    result.points = {{0, 0}, {10, 15}, {20, 2}, {30, 17}, {45, 0}};
    return result;
}

class SplineditCommandTest : public testing::Test {
protected:
    SplineditCommandTest() {
        registerBuiltinCommands(m_registry);
        m_runner.setMessageSink(
            [this](std::string message) { m_messages.push_back(std::move(message)); });
        m_runner.setDescriptionCheck(
            [](const std::string& diagnostic) { ADD_FAILURE() << diagnostic; });
    }

    void inputs(std::initializer_list<const char*> lines) {
        for (const char* line : lines) {
            m_runner.submitText(line);
        }
    }

    void insert(core::Spline spline, core::EntityExtras extras = {}) {
        m_document.insert({m_id, std::move(spline), std::move(extras), 1, m_document.current()});
    }

    void escape() { m_runner.submit(CancelInput{}); }

    [[nodiscard]] const core::EntityRecord& record() const { return *m_document.find(m_id); }

    [[nodiscard]] const core::Spline& spline() const {
        return std::get<core::Spline>(record().entity);
    }

    [[nodiscard]] bool offersFitData() const {
        return m_runner.promptText().find("Fit data/") != std::string::npos;
    }

    [[nodiscard]] bool said(const std::string& message) const {
        return std::ranges::find(m_messages, message) != m_messages.end();
    }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] edit::Editor& editor() { return m_editor; }

    [[nodiscard]] core::Document& document() { return m_document; }

    [[nodiscard]] core::EntityId id() const { return m_id; }

private:
    core::Document m_document = core::Document::newDrawing();
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    CommandRunner m_runner{m_registry, m_editor};
    core::EntityId m_id{257};
    std::vector<std::string> m_messages;
};

TEST_F(SplineditCommandTest, ReversesAndUndoesOneOptionWithoutUndoingClose) {
    const auto original = vertices();
    insert(original);
    inputs({"SPE", "L"});
    EXPECT_FALSE(offersFitData());
    inputs({"C"});
    EXPECT_NE(runner().promptText().find("[Open/"), std::string::npos);
    const auto closed = spline();
    inputs({"E", "U", "X"});
    EXPECT_TRUE(said("Spline has been reversed."));
    EXPECT_EQ(spline(), closed);
    EXPECT_FALSE(runner().isActive());
    ASSERT_TRUE(editor().undo());
    EXPECT_EQ(spline(), original);
    ASSERT_TRUE(editor().redo());
    EXPECT_EQ(spline(), closed);
}

TEST_F(SplineditCommandTest, OpenImmediatelyAfterCloseRestoresBothControlVertexDegrees) {
    for (const int degree : {2, 3}) {
        auto original = core::controlSpline(vertices().controlPoints, degree, false);
        original.z = 2.5;
        insert(original);
        inputs({"SPLINEDIT", "L", "C", "O", "X"});
        EXPECT_EQ(spline(), original);
        ASSERT_TRUE(document().remove(id()));
    }
}

TEST_F(SplineditCommandTest, SeparatelyOpenedClosedSplineUsesTheCoreOperation) {
    for (const int degree : {2, 3}) {
        const auto closed = core::controlSpline(vertices().controlPoints, degree, true);
        const auto expected = core::openedSpline(closed);
        if (!expected) {
            FAIL() << "Expected an opened spline";
        }
        insert(closed);
        inputs({"SPLINEDIT", "L", "O", ""});
        EXPECT_EQ(spline(), *expected);
        ASSERT_TRUE(document().remove(id()));
    }
}

TEST_F(SplineditCommandTest, ConvertsInPlaceAndRemembersThePrecision) {
    auto original = vertices();
    original.z = 3.25;
    core::EntityExtras extras;
    extras.extended = {{1001, "MY_APP"}, {1000, "keep"}};
    insert(original, extras);
    const auto oldRecord = record();
    inputs({"SPE", "L", "P"});
    EXPECT_EQ(runner().promptText(), "Specify a precision <10>:");
    inputs({"4"});
    EXPECT_FALSE(runner().isActive());
    ASSERT_TRUE(std::holds_alternative<core::Polyline>(record().entity));
    EXPECT_EQ(record().order, oldRecord.order);
    EXPECT_EQ(record().properties, oldRecord.properties);
    EXPECT_EQ(record().extras.extended, extras.extended);
    EXPECT_EQ(record().extras.placement, (core::RawGroups{{38, "3.25"}}));
    ASSERT_TRUE(editor().undo());
    EXPECT_EQ(spline(), original);
    EXPECT_EQ(record().extras, extras);
    inputs({"SPE", "L", "P"});
    EXPECT_EQ(runner().promptText(), "Specify a precision <4>:");
    inputs({""});
    EXPECT_TRUE(std::holds_alternative<core::Polyline>(record().entity));
}

TEST_F(SplineditCommandTest, FitMenuClosesAndOpensThenPurgesTheFitData) {
    const auto original = core::fittedSpline(fitInput());
    if (!original) {
        FAIL() << "Expected a fitted spline";
    }
    insert(*original);
    inputs({"SPE", "L"});
    EXPECT_TRUE(offersFitData());
    inputs({"F", "C"});
    EXPECT_NE(runner().promptText().find("[Add/Open/"), std::string::npos);
    inputs({"O"});
    EXPECT_NE(runner().promptText().find("[Add/Close/"), std::string::npos);
    EXPECT_EQ(spline(), *original);
    inputs({"P"});
    EXPECT_FALSE(offersFitData());
    EXPECT_TRUE(spline().fitPoints.empty());
    inputs({"X"});
}

TEST_F(SplineditCommandTest, KinkReturnsToMainAndUndoRestoresFitData) {
    const auto original = core::fittedSpline(fitInput());
    if (!original) {
        FAIL() << "Expected a fitted spline";
    }
    insert(*original);
    inputs({"SPE", "L", "F", "K", "20,2"});
    EXPECT_FALSE(offersFitData());
    EXPECT_TRUE(spline().fitPoints.empty());
    inputs({"U"});
    EXPECT_TRUE(offersFitData());
    EXPECT_EQ(spline(), *original);
    inputs({"X"});
}

TEST_F(SplineditCommandTest, AFileSplineWithTheFitFlagButNoPointsHasNoFitMenu) {
    const auto original = core::fittedSpline(fitInput());
    if (!original) {
        FAIL() << "Expected a fitted spline";
    }
    auto noFit = core::kinkedSpline(*original, 2);
    if (!noFit) {
        FAIL() << "Expected a kinked spline";
    }
    EXPECT_EQ(noFit->flags, 1288U);
    insert(std::move(*noFit));
    inputs({"SPE", "L"});
    EXPECT_FALSE(offersFitData());
    inputs({"X"});
}

TEST_F(SplineditCommandTest, FitPointEditingAndTangentsStayInTheFitSubmenu) {
    const auto original = core::fittedSpline(fitInput());
    if (!original) {
        FAIL() << "Expected a fitted spline";
    }
    insert(*original);
    inputs({"SPE", "L", "F", "A", "0,0"});
    EXPECT_EQ(runner().promptText(), "Specify new point or [After/Before] <exit>:");
    inputs({"B", "-5,-5", "", "", "D", "10,15", ""});
    inputs({"M", "N", "1,1", "X", "T", "-8,-8", "50,0"});
    const std::vector<core::Vec2> expected{{-5, -5}, {1, 1}, {20, 2}, {30, 17}, {45, 0}};
    EXPECT_EQ(spline().fitPoints, expected);
    const auto startTangent = spline().startTangent;
    if (!startTangent) {
        FAIL() << "Expected a start tangent";
    }
    EXPECT_GT(startTangent->x, 0.0);
    EXPECT_EQ(spline().endTangent, (core::Vec2{1, 0}));
    inputs({"L"});
    EXPECT_EQ(runner().promptText(), "Enter fit tolerance <0.0000>:");
    inputs({"0.65", "X", "X"});
    EXPECT_EQ(spline().fitTolerance, 0.65);
    EXPECT_FALSE(runner().isActive());
}

TEST_F(SplineditCommandTest, RefineDeleteBreaksATieByChoosingTheFirstVertex) {
    insert(vertices());
    inputs({"SPE", "L", "R", "D", "15,5", "", "X", "X"});
    EXPECT_EQ(spline().controlPoints,
              (std::vector<core::Vec2>{{0, 0}, {20, 0}, {30, 10}, {40, 0}}));
}

TEST_F(SplineditCommandTest, RefineAddsAKnotElevatesMovesAndSetsTheSelectedWeight) {
    auto original = vertices();
    original.knots = {0, 0, 0, 0, 1, 2, 2, 2, 2};
    insert(original);
    inputs({"SPE", "L", "R", "A", "15,5", "", "E"});
    EXPECT_EQ(runner().promptText(), "Enter new order <4>:");
    inputs({"6", "M", "12,3", "X", "W", "N", "1.95", "X", "X", "X"});
    EXPECT_EQ(spline().degree, 5);
    EXPECT_GT(spline().controlPoints.size(), original.controlPoints.size() + 1);
    EXPECT_EQ(spline().controlPoints.front(), (core::Vec2{12, 3}));
    EXPECT_EQ(spline().weights.at(1), 1.95);
}

TEST_F(SplineditCommandTest, MovePreviewFollowsTheVertexAndEscapeKeepsTheEdit) {
    insert(vertices());
    inputs({"SPE", "L", "M", "N"});
    ASSERT_EQ(runner().preview().size(), 1U);
    EXPECT_EQ(std::get<core::Circle>(runner().preview().front()).center, (core::Vec2{10, 10}));
    inputs({"13,12"});
    escape();
    EXPECT_EQ(spline().controlPoints.at(1), (core::Vec2{13, 12}));
    EXPECT_TRUE(editor().canUndo());
}

TEST_F(SplineditCommandTest, JoinUndoRestoresEveryAbsorbedCurve) {
    const auto original = vertices();
    insert(original);
    const auto first = document().add(core::Line{{40, 0}, {50, 0}});
    const auto second = document().add(core::Line{{50, 0}, {60, 0}});
    inputs({"SPE", "0,0", "J", "45,0", "55,0", ""});
    ASSERT_EQ(document().entities().size(), 1U);
    inputs({"U", "X"});
    EXPECT_NE(document().find(first), nullptr);
    EXPECT_NE(document().find(second), nullptr);
    EXPECT_EQ(spline(), original);
    EXPECT_FALSE(editor().canUndo());
}

TEST_F(SplineditCommandTest, RejectsInvalidGeometryWithoutRecordingAnEdit) {
    auto invalid = core::controlSpline(std::vector<core::Vec2>{{0, 0}, {10, 0}}, 1, false);
    invalid.controlPoints.back() = invalid.controlPoints.front();
    insert(invalid);
    inputs({"SPE", "0,0"});
    EXPECT_FALSE(said("Cannot edit this spline."));
    EXPECT_EQ(runner().promptText(), "Select spline:");
    inputs({"L", ""});
    EXPECT_TRUE(said("Cannot edit this spline."));
    EXPECT_FALSE(editor().canUndo());
    ASSERT_TRUE(document().remove(id()));

    auto linear = invalid;
    linear.controlPoints.back() = {10, 0};
    insert(linear);
    inputs({"SPE", "L", "M", "N", "0,0", "X", "U", "X"});
    EXPECT_EQ(spline(), linear);
    EXPECT_TRUE(said("Nothing to undo."));
    EXPECT_FALSE(editor().canUndo());
}

TEST_F(SplineditCommandTest, RejectsAnExcessiveWeightWithoutRecordingAnEdit) {
    const auto original = vertices();
    insert(original);
    inputs({"SPE", "L", "R", "W", "2000000"});
    escape();
    EXPECT_TRUE(said("Cannot edit this spline."));
    EXPECT_EQ(spline(), original);
    EXPECT_FALSE(editor().canUndo());
}

TEST_F(SplineditCommandTest, RejectsOpeningAClosedSplineWithoutARepeatedEndpoint) {
    core::Spline original;
    original.degree = 2;
    original.flags = core::kSplineClosed | core::kSplinePeriodic | core::kSplinePlanar;
    original.knots = {0, 1, 2, 3, 4, 5, 6};
    original.controlPoints = {{-10, 0}, {10, 0}, {0, 10}, {0, -10}};
    insert(original);
    inputs({"SPE", "L", "O", "X"});
    EXPECT_TRUE(said("Cannot edit this spline."));
    EXPECT_EQ(spline(), original);
    EXPECT_FALSE(editor().canUndo());
}

}  // namespace
}  // namespace tg::cmd
