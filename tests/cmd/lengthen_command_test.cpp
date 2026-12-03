// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/core/arc.hpp"
#include "tg/core/circle.hpp"
#include "tg/core/line.hpp"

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
}  // namespace
}  // namespace tg::cmd
