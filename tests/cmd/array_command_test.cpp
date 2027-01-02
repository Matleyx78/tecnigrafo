// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <initializer_list>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace tg::cmd {
namespace {

using core::Circle;
using core::EntityId;
using core::Line;
using core::Vec2;

class ArrayTest : public testing::Test {
protected:
    ArrayTest() {
        registerBuiltinCommands(m_registry);
        m_runner.setMessageSink(
            [this](std::string message) { m_messages.push_back(std::move(message)); });
    }

    void enter(std::initializer_list<std::string> answers) {
        for (const auto& answer : answers) {
            m_runner.submitText(answer);
        }
    }

    void start(std::vector<EntityId> selection, const std::string& command = "ARRAY") {
        ASSERT_TRUE(m_runner.replaceSelection(std::move(selection)));
        m_runner.submitText(command);
    }

    void expectCenters(std::initializer_list<Vec2> expected) {
        ASSERT_EQ(m_document.entities().size(), expected.size());
        std::size_t index = 0;
        for (const auto& center : expected) {
            EXPECT_EQ(std::get<Circle>(m_document.entities()[index].entity).center, center)
                << index;
            ++index;
        }
    }

    void expectNoCopies(std::size_t originals = 1) {
        EXPECT_FALSE(m_runner.isActive());
        EXPECT_EQ(m_document.entities().size(), originals);
        EXPECT_TRUE(m_editor.undoName().empty());
    }

    [[nodiscard]] core::Document& document() { return m_document; }

    [[nodiscard]] edit::Editor& editor() { return m_editor; }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

    static void expectHatchVertex(const core::Hatch& hatch, std::size_t index, Vec2 expected) {
        ASSERT_FALSE(hatch.loops.empty());
        const auto& boundary = hatch.loops.front().polyline;
        if (!boundary) {
            ADD_FAILURE() << "Missing polyline boundary";
            return;
        }
        ASSERT_GT(boundary->vertexCount(), index);
        EXPECT_EQ(boundary->vertices()[index].position, expected);
    }

private:
    core::Document m_document{core::Document::newDrawing()};
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

TEST_F(ArrayTest, NegativeGridSpacingsAndSingleUndoStep) {
    const EntityId id = document().add(Circle{{1, 2}, 1});
    start({id});
    enter({"R", "3", "4", "-5", "-10"});
    expectCenters({{1, 2},
                   {1, -3},
                   {1, -8},
                   {-9, 2},
                   {-9, -3},
                   {-9, -8},
                   {-19, 2},
                   {-19, -3},
                   {-19, -8},
                   {-29, 2},
                   {-29, -3},
                   {-29, -8}});
    EXPECT_EQ(editor().undoName(), "Array");
    const auto lastId = document().entities().back().id;
    enter({"U"});
    expectCenters({{1, 2}});
    enter({"REDO"});
    ASSERT_EQ(document().entities().size(), 12);
    EXPECT_EQ(document().entities().back().id, lastId);
}

TEST_F(ArrayTest, UnitCellUsesBothComponentsOfTheTwoCorners) {
    const EntityId id = document().add(Circle{{1, 2}, 1});
    start({id}, "-ARRAY");
    enter({"R", "2", "3", "8,3", "@-6,9"});
    expectCenters({{1, 2}, {1, 11}, {-5, 2}, {-5, 11}, {-11, 2}, {-11, 11}});
}

TEST_F(ArrayTest, OneColumnAsksOnlyForRowSpacing) {
    const EntityId id = document().add(Circle{{1, 2}, 1});
    start({id});
    enter({"R", "3", "", "-5"});
    expectCenters({{1, 2}, {1, -3}, {1, -8}});
    EXPECT_FALSE(runner().isActive());
}

TEST_F(ArrayTest, OneElementEndsWithoutUndoHistory) {
    const EntityId id = document().add(Circle{{1, 2}, 1});
    start({id});
    enter({"", "", ""});
    expectNoCopies();
    ASSERT_FALSE(messages().empty());
    EXPECT_EQ(messages().back(), "One-element array, nothing to do.");
}

TEST_F(ArrayTest, CopiesFollowSelectionWithinEachCellAndKeepPropertiesAndExtras) {
    const EntityId line = document().add(Line{{0, 0}, {2, 0}});
    const EntityId circle = document().add(Circle{{4, 0}, 1});
    auto removed = document().remove(circle);
    if (!removed) {
        ADD_FAILURE() << "Missing source circle";
        return;
    }
    auto& record = *removed;
    record.properties.linetypeScale = 2.5;
    record.extras.extended = {{1001, "TEST_APP"}, {1000, "source data"}};
    const auto properties = record.properties;
    const auto extras = record.extras;
    document().restore(std::move(record));

    start({circle, line}, "AR");
    enter({"R", "2", "3", "10", "20"});
    const auto entities = document().entities();
    ASSERT_EQ(entities.size(), 12);
    const std::vector<Vec2> offsets{{0, 10}, {20, 0}, {20, 10}, {40, 0}, {40, 10}};
    for (std::size_t cell = 0; cell < offsets.size(); ++cell) {
        const auto& circleCopy = entities[2 + 2 * cell];
        const auto& lineCopy = entities[3 + 2 * cell];
        EXPECT_EQ(std::get<Circle>(circleCopy.entity).center, (Vec2{4, 0} + offsets[cell]));
        EXPECT_EQ(std::get<Line>(lineCopy.entity).start, offsets[cell]);
        EXPECT_EQ(circleCopy.properties, properties);
        EXPECT_EQ(circleCopy.extras, extras);
    }
}

TEST_F(ArrayTest, FullTurnsGiveExactQuarterTurnsInEitherDirection) {
    const EntityId id = document().add(Circle{{10, 0}, 1});
    start({id});
    enter({"P", "0,0", "4", "360", "Y"});
    expectCenters({{10, 0}, {0, 10}, {-10, 0}, {0, -10}});
    enter({"U"});
    start({id});
    EXPECT_EQ(runner().promptText(), "Enter the type of array [Rectangular/Polar] <P>:");
    enter({"", "0,0", "4", "-360", ""});
    expectCenters({{10, 0}, {0, -10}, {-10, 0}, {0, 10}});
}

TEST_F(ArrayTest, NegativeNinetyAndPositiveTwoSeventyFillDifferentSweeps) {
    const EntityId id = document().add(Circle{{10, 0}, 1});
    start({id});
    enter({"P", "0,0", "4", "-90", "Y"});
    ASSERT_EQ(document().entities().size(), 4);
    EXPECT_NEAR(std::get<Circle>(document().entities()[1].entity).center.y, -5.0, 1e-12);
    EXPECT_EQ(std::get<Circle>(document().entities().back().entity).center, (Vec2{0, -10}));
    enter({"U"});
    start({id});
    enter({"P", "0,0", "4", "270", "Y"});
    expectCenters({{10, 0}, {0, 10}, {-10, 0}, {0, -10}});
}

TEST_F(ArrayTest, PartialSweepIncludesItsEndAndAcceptsAnAngleFromAClick) {
    const EntityId id = document().add(Circle{{15, 5}, 1});
    start({id});
    enter({"P", "5,5", "3"});
    runner().click({5, 15}, PickAction::Add);
    enter({"Y"});
    ASSERT_EQ(document().entities().size(), 3);
    const auto middle = std::get<Circle>(document().entities()[1].entity);
    EXPECT_NEAR(middle.center.x, 5 + std::sqrt(50.0), 1e-12);
    EXPECT_NEAR(middle.center.y, 5 + std::sqrt(50.0), 1e-12);
    EXPECT_EQ(std::get<Circle>(document().entities().back().entity).center, (Vec2{5, 15}));
}

TEST_F(ArrayTest, OverflowingPolarDisplacementsRollBackEarlierCopies) {
    const EntityId id = document().add(Circle{{50, 0}, 5});
    start({id});
    enter({"P", "1e308,0", "3", "180", "Y"});
    expectNoCopies();
    ASSERT_FALSE(messages().empty());
    EXPECT_EQ(messages().back(), "Array displacement is out of range.");

    start({id});
    enter({"P", "B", "1e308,0", "0,0", "3", "180", "N"});
    expectNoCopies();
    ASSERT_FALSE(messages().empty());
    EXPECT_EQ(messages().back(), "Array displacement is out of range.");
}

TEST_F(ArrayTest, AngleBetweenItemsDeterminesTheCountAndSpacing) {
    const EntityId id = document().add(Circle{{10, 0}, 1});
    start({id});
    enter({"P", "0,0", "", "150", "37.5", "Y"});
    ASSERT_EQ(document().entities().size(), 5);
    const auto last = std::get<Circle>(document().entities().back().entity);
    EXPECT_NEAR(last.center.x, -5 * std::sqrt(3.0), 1e-12);
    EXPECT_NEAR(last.center.y, 5.0, 1e-12);
    enter({"U"});
    start({id});
    enter({"P", "0,0", "", "360", "90", "Y"});
    expectCenters({{10, 0}, {0, 10}, {-10, 0}, {0, -10}});
    enter({"U"});
    start({id});
    enter({"P", "0,0", "", "-150", "45", "Y"});
    ASSERT_EQ(document().entities().size(), 4);
    EXPECT_EQ(std::get<Circle>(document().entities()[2].entity).center, (Vec2{0, -10}));
}

TEST_F(ArrayTest, DecimalSpacingIncludesTheEndOfAPartialSweep) {
    const EntityId id = document().add(Circle{{10, 0}, 1});
    start({id});
    enter({"P", "0,0", "", "33", "2.2", "Y"});
    ASSERT_EQ(document().entities().size(), 16);
    enter({"U"});

    start({id});
    enter({"P", "0,0", "", "110", "4.4", "Y"});
    EXPECT_EQ(document().entities().size(), 26);
}

TEST_F(ArrayTest, FullTurnDoesNotDuplicateTheOriginalWhenTheQuotientRoundsUp) {
    const EntityId id = document().add(Circle{{10, 0}, 1});
    start({id});
    enter({"P", "0,0", "", "360", "89.99999999999999", "Y"});
    EXPECT_EQ(document().entities().size(), 4);
}

TEST_F(ArrayTest, TextAndInsertUseTheirInsertionPointsAndCanKeepTheirOrientation) {
    core::Text text;
    text.position = {10, 0};
    text.value = "Text";
    const EntityId textId = document().add(text);
    core::BlockDefinition block{"Array block"};
    block.entities.push_back({{}, Line{{0, 0}, {1, 0}}});
    document().insertBlock(std::move(block), 0);
    const EntityId blockId = document().add(core::Insert{"Array block", {20, 0}, 2, 3, 0, {}});

    for (const bool rotate : {false, true}) {
        start({textId, blockId});
        enter({"P", "0,0", "2", "90", rotate ? "Y" : "N"});
        ASSERT_EQ(document().entities().size(), 4);
        const auto& copiedText = std::get<core::Text>(document().entities()[2].entity);
        const auto& copiedBlock = std::get<core::Insert>(document().entities()[3].entity);
        EXPECT_EQ(copiedText.position, (Vec2{0, 10}));
        EXPECT_EQ(copiedBlock.insertion, (Vec2{0, 20}));
        EXPECT_EQ(copiedText.rotation, rotate ? core::kPi / 2 : 0.0);
        EXPECT_EQ(copiedBlock.rotation, rotate ? core::kPi / 2 : 0.0);
        EXPECT_EQ(copiedBlock.scaleX, 2.0);
        EXPECT_EQ(copiedBlock.scaleY, 3.0);
        enter({"U"});
    }
}

TEST_F(ArrayTest, BaseMovesAllObjectsByTheSameDisplacementWhenRotationIsOff) {
    const EntityId first = document().add(Circle{{10, 5}, 1});
    const EntityId second = document().add(Circle{{20, 10}, 1});
    start({first, second});
    enter({"P", "B", "5,0", "0,0", "2", "90", "N"});
    expectCenters({{10, 5}, {20, 10}, {5, 10}, {15, 15}});
}

TEST_F(ArrayTest, LinearDimensionTurnsAboutItsFirstExtensionOriginWithoutRegeneration) {
    core::Dimension dimension;
    dimension.definition.point13 = {10, 0};
    dimension.definition.point14 = {12, 0};
    dimension.definition.linePoint = {11, 2};
    dimension.presentation.textPoint = {11, 3};
    dimension.graphics.push_back({{}, Line{{10, 2}, {12, 2}}});
    const EntityId id = document().add(dimension);
    start({id});
    enter({"P", "0,0", "2", "90", "N"});
    ASSERT_EQ(document().entities().size(), 2);
    const auto& copy = std::get<core::Dimension>(document().entities().back().entity);
    EXPECT_EQ(copy.definition.point13, (Vec2{0, 10}));
    EXPECT_EQ(copy.definition.point14, (Vec2{2, 10}));
    EXPECT_EQ(copy.presentation.textPoint, (Vec2{1, 13}));
    ASSERT_EQ(copy.graphics.size(), 1);
    EXPECT_EQ(std::get<Line>(copy.graphics.front().entity), (Line{{0, 12}, {2, 12}}));
}

TEST_F(ArrayTest, HatchBoundaryAndPatternRotateTogether) {
    const core::Polyline boundary{{{{10, 0}}, {{12, 0}}, {{12, 3}}, {{10, 3}}}, true};
    core::Hatch hatch;
    hatch.loops.push_back({0, boundary, {}, {}});
    hatch.patternLines.push_back({0, {10, 0}, {0, 1}, {}});
    const EntityId id = document().add(hatch);
    start({id});
    enter({"P", "0,0", "2", "90", "Y"});
    ASSERT_EQ(document().entities().size(), 2);
    const auto& copy = std::get<core::Hatch>(document().entities().back().entity);
    EXPECT_EQ(copy.angle, core::kPi / 2);
    expectHatchVertex(copy, 2, {-3, 12});
    EXPECT_EQ(copy.patternLines.front().origin, (Vec2{0, 10}));
    EXPECT_EQ(copy.patternLines.front().offset, (Vec2{-1, 0}));
    enter({"U"});
    start({id});
    enter({"P", "0,0", "2", "90", "N"});
    ASSERT_EQ(document().entities().size(), 2);
    const auto& translated = std::get<core::Hatch>(document().entities().back().entity);
    EXPECT_EQ(translated.angle, 0.0);
    expectHatchVertex(translated, 2, {2, 13});
    EXPECT_EQ(translated.patternLines.front().origin, (Vec2{0, 10}));
    EXPECT_EQ(translated.patternLines.front().offset, (Vec2{0, 1}));
}

TEST_F(ArrayTest, HatchWithAClockwiseFirstArcUsesTheTraversedStartWithoutRotation) {
    core::Hatch hatch;
    hatch.loops.push_back({0,
                           {},
                           {{core::Arc{{0, 0}, 10, 0, core::kPi / 2}},
                            {Line{{10, 0}, {0, 0}}},
                            {Line{{0, 0}, {0, 10}}}},
                           {}});
    const EntityId id = document().add(hatch);
    start({id});
    enter({"P", "50,0", "2", "180", "N"});
    ASSERT_EQ(document().entities().size(), 2);
    const auto& copy = std::get<core::Hatch>(document().entities().back().entity);
    const auto& arc = std::get<core::Arc>(copy.loops.front().edges.front().curve);
    EXPECT_EQ(arc.center, (Vec2{100, -20}));
}

TEST_F(ArrayTest, HatchWithAReversedFirstLineUsesTheTraversedStartWithoutRotation) {
    core::Hatch hatch;
    hatch.loops.push_back(
        {0, {}, {{Line{{10, 0}, {0, 10}}}, {Line{{10, 0}, {0, 0}}}, {Line{{0, 0}, {0, 10}}}}, {}});
    const EntityId id = document().add(hatch);
    start({id});
    enter({"P", "50,0", "2", "180", "N"});
    ASSERT_EQ(document().entities().size(), 2);
    const auto& copy = std::get<core::Hatch>(document().entities().back().entity);
    const auto& line = std::get<Line>(copy.loops.front().edges.front().curve);
    EXPECT_EQ(line, (Line{{110, -20}, {100, -10}}));
}

TEST_F(ArrayTest, SingleCircleHatchBoundaryUsesItsWrittenStartWithoutRotation) {
    constexpr double kStart = core::kPi / 2;
    core::Hatch hatch;
    hatch.loops.push_back({0, {}, {{core::Arc{{0, 0}, 10, kStart, kStart}}}, {}});
    const EntityId id = document().add(hatch);
    start({id});
    enter({"P", "50,0", "2", "180", "N"});
    ASSERT_EQ(document().entities().size(), 2);
    const auto& copy = std::get<core::Hatch>(document().entities().back().entity);
    const auto& arc = std::get<core::Arc>(copy.loops.front().edges.front().curve);
    EXPECT_EQ(arc.center, (Vec2{100, -20}));
}

TEST_F(ArrayTest, RectangularLimitChecksTheGridBeforeAskingForDistances) {
    const EntityId id = document().add(Circle{{10, 0}, 1});
    start({id});
    enter({"R", "317", "317"});
    expectNoCopies();
    ASSERT_GE(messages().size(), 2);
    EXPECT_EQ(messages().at(messages().size() - 2), "Request rejected.");
    EXPECT_EQ(messages().back(),
              "This would create approximately 100488 objects, exceeding the limit of 100000 "
              "objects imposed by the MaxArray setting.");

    start({id});
    enter({"R", "1", "100002"});
    expectNoCopies();
    EXPECT_NE(messages().back().find("100001 objects"), std::string::npos);

    start({id});
    enter({"R", "1", "100001"});
    EXPECT_EQ(runner().promptText(), "Specify the distance between columns (|||):");
    runner().submit(CancelInput{});
    expectNoCopies();
}

TEST_F(ArrayTest, PolarLimitChecksBothEnteredAndDerivedCounts) {
    const EntityId id = document().add(Circle{{10, 0}, 1});
    start({id});
    enter({"P", "0,0", "100002"});
    expectNoCopies();
    ASSERT_FALSE(messages().empty());
    EXPECT_NE(messages().back().find("100001 objects"), std::string::npos);

    start({id});
    enter({"P", "0,0", "100001"});
    EXPECT_EQ(runner().promptText(), "Specify the angle to fill (+=ccw, -=cw) <360>:");
    runner().submit(CancelInput{});
    expectNoCopies();

    start({id});
    enter({"P", "0,0", "", "100.001", "0.001"});
    expectNoCopies();
    EXPECT_NE(messages().back().find("100001 objects"), std::string::npos);

    start({id});
    enter({"P", "0,0", "", "100", "0.001"});
    EXPECT_EQ(runner().promptText(), "Rotate arrayed objects? [Yes/No] <Y>:");
    runner().submit(CancelInput{});
    expectNoCopies();
}

}  // namespace
}  // namespace tg::cmd
