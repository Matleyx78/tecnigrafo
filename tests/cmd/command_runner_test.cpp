// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/cmd/command_runner.hpp"

#include "tg/cmd/builtin_commands.hpp"
#include "tg/cmd/command_description.hpp"
#include "tg/cmd/commands/aid_commands.hpp"
#include "tg/cmd/view_host.hpp"
#include "tg/core/drawing_settings.hpp"
#include "tg/core/line.hpp"
#include "tg/core/math.hpp"
#include "tg/core/snap_points.hpp"
#include "tg/edit/document_file.hpp"
#include "tg/edit/editor.hpp"
#include "view_test_command.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace tg::cmd {
namespace {

using core::Document;
using core::Entity;
using core::Polyline;
using core::Vec2;

/// A PointInput as an Input; also keeps braces out of the gtest macros.
Input pointInput(double x, double y) {
    return PointInput{{x, y}};
}

/// What the fake commands saw, shared with the test because the runner owns
/// the command objects.
struct Journal {
    int started{0};
    std::vector<Input> inputs;
    std::vector<Vec2> pointerPositions;
};

/// A minimal command: every point becomes a vertex of a polyline added to
/// the document at once; "Close" or Enter commits, "Fail" leaves the
/// transaction open by mistake.
class FakeCommand final : public Command {
public:
    explicit FakeCommand(Journal& journal) : m_journal(journal) {}

    void start(CommandContext& context) override {
        ++m_journal.started;
        context.editor.beginTransaction("Fake");
        context.message("Fake started.");
    }

    Status handle(CommandContext& context, const Input& input) override {
        m_journal.inputs.push_back(input);
        if (const auto* point = std::get_if<PointInput>(&input)) {
            Polyline polyline;
            polyline.addVertex(point->point);
            m_added.push_back(context.editor.add(polyline));
            context.lastPoint = point->point;
            m_preview.emplace_back(polyline);
            return Status::Continue;
        }
        if (const auto* keyword = std::get_if<KeywordInput>(&input)) {
            if (keyword->keyword == "Fail") {
                return Status::Finished;
            }
        }
        context.editor.commit();
        return Status::Finished;
    }

    void pointerMoved(const Vec2& point) override { m_journal.pointerPositions.push_back(point); }

    [[nodiscard]] Prompt prompt() const override {
        return {"Specify point or [Close/Fail]:", {{"Close", "C"}, {"Fail", "F"}}};
    }

    [[nodiscard]] std::span<const Entity> preview() const override { return m_preview; }

    /// The polylines added so far.
    [[nodiscard]] std::span<const core::EntityId> highlighted() const override { return m_added; }

private:
    Journal& m_journal;
    std::vector<Entity> m_preview;
    std::vector<core::EntityId> m_added;
};

/// The description of FakeCommand under `name`.
CommandDescription fakeDescription(std::string name, std::vector<std::string> aliases) {
    return {std::move(name),
            std::move(aliases),
            "Adds a vertex for each point.",
            false,
            {{"point",
              "Specify point or [Close/Fail]:",
              ValueType::Point,
              {{"Close", "C"}, {"Fail", "F"}},
              true}}};
}

class CommandRunnerTest : public testing::Test {
protected:
    CommandRunnerTest() {
        m_registry.add(fakeDescription("FAKE", {"FK", "F2"}),
                       [this] { return std::make_unique<FakeCommand>(m_journal); });
        auto testCommand = fakeDescription("TEST", {"TST"});
        testCommand.environments = {"test"};
        m_registry.add(std::move(testCommand),
                       [this] { return std::make_unique<FakeCommand>(m_journal); });
        registerBuiltinCommands(m_registry);
        m_runner.setMessageSink(
            [this](std::string text) { m_messages.push_back(std::move(text)); });
    }

    [[nodiscard]] const Document& document() const { return m_document; }

    [[nodiscard]] Journal& journal() { return m_journal; }

    [[nodiscard]] edit::Editor& editor() { return m_editor; }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

    /// The last input the fake command received, if any.
    [[nodiscard]] std::optional<Input> lastInput() const {
        if (m_journal.inputs.empty()) {
            return std::nullopt;
        }
        return m_journal.inputs.back();
    }

private:
    Document m_document;
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    Journal m_journal;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

TEST_F(CommandRunnerTest, CommandsAndAliasesRequireTheirEnvironment) {
    EXPECT_EQ(runner().environment(), "drawing2d");
    runner().submitText("TEST");
    ASSERT_FALSE(messages().empty());
    EXPECT_EQ(messages().back(), "Command \"TEST\" is not available in this environment.");
    runner().submitText("tst");
    EXPECT_EQ(messages().back(), "Command \"TEST\" is not available in this environment.");
    EXPECT_EQ(journal().started, 0);
    EXPECT_FALSE(editor().inTransaction());
    EXPECT_EQ(runner().promptText(), "Command:");

    runner().setEnvironment("test");
    EXPECT_EQ(runner().environment(), "test");
    runner().submitText("LINE");
    EXPECT_EQ(messages().back(), "Command \"LINE\" is not available in this environment.");
    EXPECT_FALSE(editor().inTransaction());
    EXPECT_EQ(runner().promptText(), "Command:");

    runner().submitText("tst");
    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(journal().started, 1);
    runner().submitText("");
    ASSERT_FALSE(runner().isActive());

    runner().setEnvironment("drawing2d");
    runner().submitText("");
    EXPECT_EQ(messages().back(), "Command \"TEST\" is not available in this environment.");
    runner().submit(ConfirmInput{});
    EXPECT_EQ(messages().back(), "Command \"TEST\" is not available in this environment.");
    EXPECT_EQ(journal().started, 1);
    EXPECT_FALSE(editor().inTransaction());
    EXPECT_EQ(runner().promptText(), "Command:");
}

TEST_F(CommandRunnerTest, UndoAndRedoRepeatInEveryEnvironment) {
    for (const char* environment : {"test", "drawing2d"}) {
        runner().setEnvironment(environment);
        const auto initialCount = document().entityCount();
        const std::string command = runner().environment() == "test" ? "TEST" : "LINE";
        for (int index = 0; index < 2; ++index) {
            runner().submitText(command);
            runner().submitText("1,1");
            if (command == "LINE") {
                runner().submitText("2,2");
            }
            runner().submitText("");
        }
        ASSERT_EQ(document().entityCount(), initialCount + 2);

        runner().submitText("U");
        EXPECT_EQ(document().entityCount(), initialCount + 1);
        runner().submitText("REDO");
        EXPECT_EQ(document().entityCount(), initialCount + 2);

        runner().submitText("UNDO");
        EXPECT_EQ(document().entityCount(), initialCount + 1);
        runner().submitText("REDO");
        EXPECT_EQ(document().entityCount(), initialCount + 2);

        runner().submitText("U");
        runner().submitText("");
        EXPECT_EQ(document().entityCount(), initialCount);
        EXPECT_TRUE(messages().back().starts_with("Undone:"));

        runner().submitText("REDO");
        runner().submit(ConfirmInput{});
        EXPECT_EQ(document().entityCount(), initialCount + 2);
        EXPECT_TRUE(messages().back().starts_with("Redone:"));
    }
}

TEST_F(CommandRunnerTest, HighlightedIsThatOfTheRunningCommand) {
    EXPECT_TRUE(runner().highlighted().empty());
    runner().submitText("FAKE");
    EXPECT_TRUE(runner().highlighted().empty());
    runner().submitText("1,2");
    ASSERT_EQ(runner().highlighted().size(), 1U);
    EXPECT_EQ(runner().highlighted().front(), document().entities().back().id);
    runner().submitText("C");
    EXPECT_FALSE(runner().isActive());
    EXPECT_TRUE(runner().highlighted().empty());

    // Commands highlight nothing by default.
    runner().submitText("LINE");
    runner().submitText("0,0");
    EXPECT_TRUE(runner().highlighted().empty());
    runner().submit(CancelInput{});
}

TEST_F(CommandRunnerTest, ReplaceSelectionIsSilentAndClosesTheRectangle) {
    editor().beginTransaction("Create test entities");
    const auto first = editor().add(core::Line{{0, 0}, {10, 0}});
    const auto second = editor().add(core::Line{{0, 10}, {10, 10}});
    editor().commit();
    runner().click({100, 100}, PickAction::Add);
    ASSERT_TRUE(runner().selectionRectangle().has_value());
    EXPECT_TRUE(runner().replaceSelection({second, first, second}));
    EXPECT_FALSE(runner().selectionRectangle().has_value());
    const auto ids = runner().selection().ids();
    const std::vector<core::EntityId> selected{ids.begin(), ids.end()};
    EXPECT_EQ(selected, (std::vector{second, first}));
    EXPECT_TRUE(messages().empty());
    EXPECT_TRUE(runner().replaceSelection({}));
    EXPECT_TRUE(runner().selection().isEmpty());
}

TEST_F(CommandRunnerTest, ReplaceSelectionDoesNothingWhileCommandRuns) {
    runner().submitText("FAKE");
    const auto beforeMessages = messages();
    EXPECT_FALSE(runner().replaceSelection({core::EntityId{999}}));
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_EQ(messages(), beforeMessages);
    EXPECT_TRUE(runner().isActive());
    runner().submit(CancelInput{});
}

// --- Starting commands ------------------------------------------------------

TEST_F(CommandRunnerTest, IdleRunnerShowsTheCommandPrompt) {
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(runner().promptText(), "Command:");
    EXPECT_TRUE(runner().preview().empty());
}

TEST_F(CommandRunnerTest, StartsACommandByNameOrAliasInAnyCase) {
    for (const char* text : {"FAKE", "fake", "Fk", "  f2  "}) {
        runner().submitText(text);
        EXPECT_TRUE(runner().isActive()) << text;
        EXPECT_EQ(runner().promptText(), "Specify point or [Close/Fail]:");
        runner().submit(CancelInput{});
    }
    EXPECT_EQ(journal().started, 4);
}

TEST_F(CommandRunnerTest, UnknownCommandWritesAMessage) {
    runner().submitText(" Xyz ");

    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(messages(), (std::vector<std::string>{"Unknown command: Xyz."}));
}

TEST_F(CommandRunnerTest, CommandMessagesReachTheSink) {
    runner().submitText("FAKE");
    EXPECT_EQ(messages(), (std::vector<std::string>{"Fake started."}));
}

// --- Typed input while a command runs --------------------------------------

TEST_F(CommandRunnerTest, KeywordsMatchNameOrShortcutIgnoringCase) {
    for (const char* text : {"Close", "close", "C", "c"}) {
        runner().submitText("FAKE");
        runner().submitText(text);
        EXPECT_EQ(lastInput(), Input{KeywordInput{"Close"}}) << text;
        EXPECT_FALSE(runner().isActive());
    }
}

TEST_F(CommandRunnerTest, TypedCoordinatesBecomePoints) {
    runner().submitText("FAKE");

    runner().submitText("10,20");
    EXPECT_EQ(lastInput(), pointInput(10.0, 20.0));

    runner().submitText("@5,-5");  // relative to the last point, set by the command
    EXPECT_EQ(lastInput(), pointInput(15.0, 15.0));

    runner().pointerMoved({15.0, 100.0});
    runner().submitText("10");  // distance towards the pointer
    EXPECT_EQ(lastInput(), pointInput(15.0, 25.0));

    EXPECT_EQ(messages().size(), 1U);  // only "Fake started."
}

TEST_F(CommandRunnerTest, InvalidTextKeepsThePromptAndWritesAMessage) {
    runner().submitText("FAKE");
    const std::string prompt = runner().promptText();

    // Not an option nor a coordinate; then coordinates that cannot be
    // resolved: no last point yet.
    for (const char* text : {"abc", "1;2", "Closed", "@1,1", "@5<90", "5"}) {
        runner().submitText(text);
    }

    EXPECT_TRUE(journal().inputs.empty());
    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(runner().promptText(), prompt);
    EXPECT_EQ(messages().size(), 7U);
    EXPECT_EQ(messages().back(), "Invalid point or option.");
}

TEST_F(CommandRunnerTest, DistanceWithoutPointerMovementIsInvalid) {
    runner().submitText("FAKE");
    runner().submitText("0,0");
    runner().submitText("5");

    EXPECT_EQ(journal().inputs.size(), 1U);
    EXPECT_EQ(messages().back(), "Invalid point or option.");
}

TEST_F(CommandRunnerTest, EmptyTextConfirmsTheRunningCommand) {
    runner().submitText("FAKE");
    runner().submitText("1,1");
    runner().submitText("   ");

    EXPECT_EQ(lastInput(), Input{ConfirmInput{}});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(document().entityCount(), 1U);
    EXPECT_EQ(editor().undoName(), "Fake");
}

// --- Mouse and keyboard input ------------------------------------------------

TEST_F(CommandRunnerTest, InputsAndPointerReachTheCommand) {
    runner().pointerMoved({1.0, 1.0});  // idle: nobody to tell
    runner().submitText("FAKE");
    runner().pointerMoved({2.0, 3.0});
    runner().submit(PointInput{{4.0, 5.0}});

    EXPECT_EQ(journal().pointerPositions, (std::vector<Vec2>{{2.0, 3.0}}));
    EXPECT_EQ(lastInput(), pointInput(4.0, 5.0));
    EXPECT_EQ(runner().preview().size(), 1U);
}

TEST_F(CommandRunnerTest, EscRollsBackAndEndsTheCommand) {
    runner().submitText("FAKE");
    runner().submit(PointInput{{1.0, 1.0}});
    runner().submit(PointInput{{2.0, 2.0}});
    ASSERT_EQ(document().entityCount(), 2U);

    runner().submit(CancelInput{});

    EXPECT_FALSE(runner().isActive());
    EXPECT_FALSE(editor().inTransaction());
    EXPECT_TRUE(document().isEmpty());
    EXPECT_FALSE(editor().canUndo());
    EXPECT_TRUE(runner().preview().empty());
    EXPECT_EQ(messages().back(), "*Cancel*");
    // The command never sees Esc.
    EXPECT_EQ(journal().inputs.size(), 2U);
}

TEST_F(CommandRunnerTest, EditorListenerSeesTheRunnerIdleAfterEsc) {
    std::optional<bool> activeInListener;
    editor().setChangeListener([&] { activeInListener = runner().isActive(); });
    runner().submitText("FAKE");
    runner().submit(CancelInput{});

    EXPECT_EQ(activeInListener, false);
}

TEST_F(CommandRunnerTest, IdleRunnerIgnoresPointsKeywordsAndEsc) {
    runner().submit(PointInput{{1.0, 1.0}});
    runner().submit(KeywordInput{"Close"});
    runner().submit(CancelInput{});

    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(journal().started, 0);
    EXPECT_TRUE(messages().empty());
}

// --- Repeating the last command ----------------------------------------------

TEST_F(CommandRunnerTest, EnterRepeatsTheLastCommand) {
    runner().submitText("");  // nothing to repeat yet
    EXPECT_FALSE(runner().isActive());

    runner().submitText("fk");
    runner().submitText("c");
    runner().submitText("");
    EXPECT_TRUE(runner().isActive());
    runner().submitText("c");

    runner().submit(ConfirmInput{});  // space or right click
    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(journal().started, 3);
}

TEST_F(CommandRunnerTest, UnknownCommandDoesNotReplaceTheLastOne) {
    runner().submitText("FAKE");
    runner().submit(CancelInput{});
    runner().submitText("NOPE");
    runner().submitText("");

    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(journal().started, 2);
}

TEST_F(CommandRunnerTest, LastPointCarriesOverToTheNextCommand) {
    runner().submitText("FAKE");
    runner().submitText("10,10");
    runner().submitText("");

    runner().submitText("FAKE");
    runner().submitText("@1,0");
    EXPECT_EQ(lastInput(), pointInput(11.0, 10.0));
}

// --- Undo and redo -----------------------------------------------------------

TEST_F(CommandRunnerTest, UndoAndRedoCommands) {
    runner().submitText("FAKE");
    runner().submitText("1,1");
    runner().submitText("");
    ASSERT_EQ(document().entityCount(), 1U);

    runner().submitText("u");
    EXPECT_TRUE(document().isEmpty());
    EXPECT_EQ(messages().back(), "Undone: Fake.");

    runner().submitText("REDO");
    EXPECT_EQ(document().entityCount(), 1U);
    EXPECT_EQ(messages().back(), "Redone: Fake.");

    runner().submitText("Undo");
    EXPECT_TRUE(document().isEmpty());
    EXPECT_FALSE(runner().isActive());
}

TEST_F(CommandRunnerTest, UndoAndRedoWithNothingToDo) {
    runner().submitText("U");
    EXPECT_EQ(messages().back(), "Nothing to undo.");
    runner().submitText("redo");
    EXPECT_EQ(messages().back(), "Nothing to redo.");
}

TEST_F(CommandRunnerTest, EnterRepeatsUndo) {
    for (int i = 0; i < 2; ++i) {
        runner().submitText("FAKE");
        runner().submitText("1,1");
        runner().submitText("c");
    }
    ASSERT_EQ(document().entityCount(), 2U);

    runner().submitText("U");
    runner().submitText("");
    EXPECT_TRUE(document().isEmpty());
}

TEST_F(CommandRunnerTest, UndoIsNotAvailableWhileACommandRuns) {
    runner().submitText("FAKE");
    runner().submitText("1,1");
    runner().submitText("");
    runner().submitText("FAKE");

    runner().submitText("U");  // not an option of the prompt: invalid input

    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(document().entityCount(), 1U);
    EXPECT_EQ(messages().back(), "Invalid point or option.");
}

// --- Contract with commands ----------------------------------------------------

TEST_F(CommandRunnerTest, FinishingWithAnOpenTransactionIsCaught) {
#ifdef NDEBUG
    GTEST_SKIP() << "checked with assert, disabled in this build";
#endif
    runner().submitText("FAKE");
    EXPECT_DEATH(runner().submitText("F"), "without closing its transaction");
}

// --- Selection (docs/adr/0008) ------------------------------------------------

/// What the fake selecting command saw.
struct SelectionJournal {
    int started{0};
    std::vector<Input> inputs;
    int pointerMoves{0};
};

/// A command that works on existing entities: it records the selection it
/// receives and ends at once.
class FakeSelectCommand final : public Command {
public:
    explicit FakeSelectCommand(SelectionJournal& journal) : m_journal(journal) {}

    void start(CommandContext& context) override {
        ++m_journal.started;
        context.editor.beginTransaction("Pick");
    }

    Status handle(CommandContext& context, const Input& input) override {
        m_journal.inputs.push_back(input);
        context.editor.commit();
        return Status::Finished;
    }

    void pointerMoved(const Vec2& /*point*/) override { ++m_journal.pointerMoves; }

    [[nodiscard]] Prompt prompt() const override { return {"Pick:", {}}; }

    [[nodiscard]] std::span<const Entity> preview() const override { return {}; }

    [[nodiscard]] bool needsSelection() const override { return true; }

private:
    SelectionJournal& m_journal;
};

/// The description of FakeSelectCommand.
CommandDescription pickDescription(std::string name, std::vector<std::string> aliases) {
    return {std::move(name),
            std::move(aliases),
            "Records a selection.",
            true,
            {{"pick", "Pick:", ValueType::Point, {}, false}}};
}

/// A two-point polyline from `from` to `to`.
Polyline line(const Vec2& from, const Vec2& to) {
    Polyline polyline;
    polyline.addVertex(from);
    polyline.addVertex(to);
    return polyline;
}

/// Four lines, with the default pixel size of 1 (pick box of 3 units):
///
///   b  (0,5)-(10,5)
///   d  (8,2)-(25,2)      crosses the rectangle (-5,-5)-(14,8)
///   a  (0,0)-(10,0)      c (20,0)-(30,0)
class SelectionTest : public testing::Test {
protected:
    SelectionTest()
        : m_a(m_document.add(line({0, 0}, {10, 0}))),
          m_b(m_document.add(line({0, 5}, {10, 5}))),
          m_c(m_document.add(line({20, 0}, {30, 0}))),
          m_d(m_document.add(line({8, 2}, {25, 2}))) {
        m_registry.add(fakeDescription("FAKE", {"FK"}),
                       [this] { return std::make_unique<FakeCommand>(m_journal); });
        m_registry.add(pickDescription("PICK", {"PK"}),
                       [this] { return std::make_unique<FakeSelectCommand>(m_picks); });
        m_runner.setMessageSink(
            [this](std::string text) { m_messages.push_back(std::move(text)); });
    }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] Journal& journal() { return m_journal; }

    [[nodiscard]] const SelectionJournal& picks() const { return m_picks; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

    [[nodiscard]] core::EntityId a() const { return m_a; }

    [[nodiscard]] core::EntityId b() const { return m_b; }

    [[nodiscard]] core::EntityId c() const { return m_c; }

    [[nodiscard]] core::EntityId d() const { return m_d; }

    /// The ids of the runner's selection, in order.
    [[nodiscard]] std::vector<core::EntityId> selected() const {
        const auto ids = m_runner.selection().ids();
        return {ids.begin(), ids.end()};
    }

    /// Traces a rectangle with two clicks; the action is that of the second.
    void rectangle(const Vec2& first, const Vec2& second, PickAction action = PickAction::Add) {
        m_runner.click(first, PickAction::Add);
        m_runner.click(second, action);
    }

private:
    Document m_document;
    core::EntityId m_a;
    core::EntityId m_b;
    core::EntityId m_c;
    core::EntityId m_d;
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    Journal m_journal;
    SelectionJournal m_picks;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

using Ids = std::vector<core::EntityId>;

/// A SelectionInput as an Input; also keeps braces out of the gtest macros.
Input selectionInput(Ids ids) {
    return SelectionInput{std::move(ids)};
}

TEST_F(SelectionTest, IdleRunnerIsSelecting) {
    EXPECT_TRUE(runner().isSelecting());
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
}

TEST_F(SelectionTest, ClickOnAnEntityAddsItSilently) {
    // 0.1 units per pixel: the grip squares of the selected lines (half side
    // 0.5) leave room for selection clicks; the pick box is 0.3 (docs/adr/0034).
    runner().setPixelSize(0.1);
    runner().click({5, 0.2}, PickAction::Add);  // 0.2 from a, 4.8 from b
    EXPECT_EQ(selected(), Ids{a()});
    runner().click({5, 4.8}, PickAction::Add);
    runner().click({2, 0}, PickAction::Add);  // already there: no duplicate
    EXPECT_EQ(selected(), (Ids{a(), b()}));
    EXPECT_EQ(runner().promptText(), "Command:");
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
    EXPECT_TRUE(messages().empty());
}

TEST_F(SelectionTest, ClickWithRemoveTakesAnEntityOut) {
    // 0.1 units per pixel: the grip squares of the selected lines (half side
    // 0.5) leave room for selection clicks; the pick box is 0.3 (docs/adr/0034).
    runner().setPixelSize(0.1);
    runner().click({5, 0}, PickAction::Add);
    runner().click({5, 5}, PickAction::Add);
    runner().click({5, 0.2}, PickAction::Remove);
    EXPECT_EQ(selected(), Ids{b()});
    runner().click({25, 0}, PickAction::Remove);  // c is not selected: nothing changes
    EXPECT_EQ(selected(), Ids{b()});
}

TEST_F(SelectionTest, ClickInTheVoidOpensARectangleThatFollowsThePointer) {
    runner().click({-5, -5}, PickAction::Add);
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{-5, -5}, {-5, -5}, false}));
    EXPECT_EQ(runner().promptText(), "Specify opposite corner:");
    EXPECT_TRUE(runner().selection().isEmpty());

    runner().pointerMoved({14, 8});
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{-5, -5}, {14, 8}, false}));
    runner().pointerMoved({-5, 6});  // same x: still a window
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{-5, -5}, {-5, 6}, false}));
    runner().pointerMoved({-8, 6});
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{-5, -5}, {-8, 6}, true}));
}

TEST_F(SelectionTest, WindowFromLeftToRightTakesWhatIsFullyInside) {
    rectangle({-5, -5}, {14, 8});
    EXPECT_EQ(selected(), (Ids{a(), b()}));
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
    EXPECT_EQ(runner().promptText(), "Command:");
}

TEST_F(SelectionTest, CrossingFromRightToLeftAlsoTakesWhatItTouches) {
    rectangle({14, 8}, {-5, -5});
    EXPECT_EQ(selected(), (Ids{a(), b(), d()}));
}

TEST_F(SelectionTest, TheSecondClickClosesTheRectangleEvenOnAnEntity) {
    rectangle({-5, -5}, {10, 5});  // the second corner is on b
    EXPECT_EQ(selected(), (Ids{a(), b()}));
}

TEST_F(SelectionTest, RectangleWithRemoveTakesEntitiesOut) {
    // 0.1 units per pixel: the grip squares of the selected lines (half side
    // 0.5) leave room for selection clicks; the pick box is 0.3 (docs/adr/0034).
    runner().setPixelSize(0.1);
    rectangle({-5, -5}, {40, 10});  // everything
    ASSERT_EQ(selected(), (Ids{a(), b(), c(), d()}));
    rectangle({14, 8}, {-5, -5}, PickAction::Remove);  // crossing: a, b, d
    EXPECT_EQ(selected(), Ids{c()});
}

TEST_F(SelectionTest, EscClosesTheRectangleThenClearsTheSelection) {
    // 0.1 units per pixel: the grip squares of the selected lines (half side
    // 0.5) leave room for selection clicks; the pick box is 0.3 (docs/adr/0034).
    runner().setPixelSize(0.1);
    runner().click({5, 0}, PickAction::Add);
    runner().click({-5, -5}, PickAction::Add);
    ASSERT_TRUE(runner().selectionRectangle().has_value());

    runner().submit(CancelInput{});
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
    EXPECT_EQ(selected(), Ids{a()});

    runner().submit(CancelInput{});
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_TRUE(messages().empty());
}

TEST_F(SelectionTest, EnterClosesTheRectangleAndRepeatsTheLastCommand) {
    runner().submitText("FAKE");
    runner().submitText("c");
    runner().click({-5, -5}, PickAction::Add);

    runner().submit(ConfirmInput{});

    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(journal().started, 2);
}

TEST_F(SelectionTest, PickBoxFollowsThePixelSize) {
    runner().click({25, -4}, PickAction::Add);  // 4 from c: outside 3 pixels of 1
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_TRUE(runner().selectionRectangle().has_value());
    runner().submit(CancelInput{});

    runner().setPixelSize(2.0);  // 3 pixels are now 6 units
    runner().click({25, -4}, PickAction::Add);
    EXPECT_EQ(selected(), Ids{c()});

    runner().setPixelSize(0.5);  // 1.5 units
    runner().click({5, -2}, PickAction::Add);
    EXPECT_EQ(selected(), Ids{c()});
    EXPECT_TRUE(runner().selectionRectangle().has_value());
}

TEST_F(SelectionTest, SelectionBeforeTheCommandIsHandedOverAtOnce) {
    // 0.1 units per pixel: the grip squares of the selected lines (half side
    // 0.5) leave room for selection clicks; the pick box is 0.3 (docs/adr/0034).
    runner().setPixelSize(0.1);
    runner().click({5, 5}, PickAction::Add);
    runner().click({5, 0}, PickAction::Add);

    runner().submitText("PICK");

    EXPECT_EQ(picks().started, 1);
    ASSERT_EQ(picks().inputs.size(), 1U);
    EXPECT_EQ(picks().inputs.front(), selectionInput({b(), a()}));
    EXPECT_FALSE(runner().isActive());
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_TRUE(messages().empty());  // no question asked
}

TEST_F(SelectionTest, SelectObjectsQuestionReportsEachGesture) {
    runner().submitText("pk");
    EXPECT_TRUE(runner().isActive());
    EXPECT_TRUE(runner().isSelecting());
    EXPECT_EQ(runner().promptText(), "Select objects:");
    EXPECT_EQ(picks().started, 0);  // start() waits for the selection

    runner().click({5, 0}, PickAction::Add);
    EXPECT_EQ(messages().back(), "1 found, 1 total");

    runner().click({-5, -5}, PickAction::Add);
    EXPECT_EQ(runner().promptText(), "Specify opposite corner:");
    runner().click({14, 8}, PickAction::Add);  // a again, and b
    EXPECT_EQ(messages().back(), "2 found, 2 total");
    EXPECT_EQ(runner().promptText(), "Select objects:");

    runner().click({5, 5}, PickAction::Remove);
    EXPECT_EQ(messages().back(), "1 removed, 1 total");

    rectangle({40, 10}, {-5, -5}, PickAction::Remove);  // a removed; b, c, d were not there
    EXPECT_EQ(messages().back(), "1 removed, 0 total");

    rectangle({40, 10}, {35, 8});  // nothing inside
    EXPECT_EQ(messages().back(), "0 found, 0 total");
    EXPECT_EQ(messages().size(), 5U);
}

TEST_F(SelectionTest, EnterEndsTheQuestionAndStartsTheCommand) {
    runner().submitText("PICK");
    runner().click({25, 0}, PickAction::Add);
    runner().click({5, 0}, PickAction::Add);

    runner().submitText("");

    EXPECT_EQ(picks().started, 1);
    ASSERT_EQ(picks().inputs.size(), 1U);
    EXPECT_EQ(picks().inputs.front(), selectionInput({c(), a()}));
    EXPECT_FALSE(runner().isActive());
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_EQ(runner().promptText(), "Command:");
}

TEST_F(SelectionTest, ConfirmInputAlsoEndsTheQuestion) {
    runner().submitText("PICK");
    runner().click({5, 0}, PickAction::Add);
    runner().click({-5, -5}, PickAction::Add);  // left open

    runner().submit(ConfirmInput{});

    EXPECT_EQ(picks().started, 1);
    EXPECT_EQ(picks().inputs, (std::vector<Input>{selectionInput({a()})}));
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
}

TEST_F(SelectionTest, EnterWithNothingSelectedEndsTheCommandWithNoEffect) {
    runner().submitText("PICK");
    runner().submitText("");

    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(picks().started, 0);
    EXPECT_TRUE(picks().inputs.empty());
    EXPECT_TRUE(messages().empty());
}

TEST_F(SelectionTest, TextIsNotAValidSelection) {
    runner().submitText("PICK");
    for (const char* text : {"abc", "5", "PICK", "U"}) {
        runner().submitText(text);
        EXPECT_EQ(messages().back(), "Invalid selection.") << text;
    }
    EXPECT_EQ(messages().size(), 4U);
    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(runner().promptText(), "Select objects:");
}

TEST_F(SelectionTest, EscInTheQuestionClosesTheRectangleThenCancels) {
    runner().submitText("PICK");
    runner().click({5, 0}, PickAction::Add);
    runner().click({-5, -5}, PickAction::Add);

    runner().submit(CancelInput{});
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(runner().promptText(), "Select objects:");

    runner().submit(CancelInput{});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(messages().back(), "*Cancel*");
    EXPECT_EQ(picks().started, 0);
    EXPECT_TRUE(runner().selection().isEmpty());
}

TEST_F(SelectionTest, TheQuestionIgnoresOtherInputsAndHidesTheCommand) {
    runner().submitText("PICK");
    runner().submit(PointInput{{5, 0}});
    runner().submit(KeywordInput{"Close"});
    runner().submit(SelectionInput{{a()}});
    runner().pointerMoved({1, 1});

    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_EQ(picks().pointerMoves, 0);
    EXPECT_TRUE(runner().preview().empty());
    EXPECT_TRUE(runner().isActive());
}

TEST_F(SelectionTest, ACommandThatDoesNotUseTheSelectionClearsIt) {
    runner().click({5, 0}, PickAction::Add);
    runner().submitText("FAKE");

    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_FALSE(runner().isSelecting());
    EXPECT_EQ(runner().promptText(), "Specify point or [Close/Fail]:");
}

TEST_F(SelectionTest, AClickBecomesAPointWhileACommandAsksForOne) {
    runner().submitText("FAKE");
    runner().click({5, 0}, PickAction::Add);  // on a: still a point
    runner().click({50, 50}, PickAction::Remove);

    EXPECT_EQ(journal().inputs, (std::vector<Input>{pointInput(5, 0), pointInput(50, 50)}));
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
}

TEST_F(SelectionTest, OnlyTheRunnerHandsSelectionsToCommands) {
    runner().submit(SelectionInput{{a()}});  // idle: ignored
    EXPECT_TRUE(runner().selection().isEmpty());

    runner().submitText("FAKE");
    runner().submit(SelectionInput{{a()}});
    EXPECT_TRUE(journal().inputs.empty());
    EXPECT_TRUE(runner().isActive());
}

TEST_F(SelectionTest, TheEndOfACommandClearsTheSelection) {
    runner().submitText("FAKE");
    runner().submitText("c");
    runner().click({5, 0}, PickAction::Add);
    runner().submitText("FAKE");
    runner().submit(CancelInput{});

    EXPECT_TRUE(runner().selection().isEmpty());
}

TEST_F(SelectionTest, UndoAndRedoClearTheSelection) {
    runner().submitText("FAKE");
    runner().submitText("40,40");
    runner().submitText("c");

    runner().click({5, 0}, PickAction::Add);
    runner().submitText("U");
    EXPECT_TRUE(runner().selection().isEmpty());

    runner().click({5, 0}, PickAction::Add);
    runner().submitText("REDO");
    EXPECT_TRUE(runner().selection().isEmpty());

    runner().click({-5, -5}, PickAction::Add);
    runner().submitText("UNDO");  // typing also abandons the rectangle
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
}

TEST_F(SelectionTest, EnterRepeatsACommandWithTheCurrentSelection) {
    runner().click({5, 0}, PickAction::Add);
    runner().submitText("PICK");
    runner().click({25, 0}, PickAction::Add);

    runner().submitText("");

    EXPECT_EQ(picks().started, 2);
    EXPECT_EQ(picks().inputs, (std::vector<Input>{selectionInput({a()}), selectionInput({c()})}));
    EXPECT_TRUE(messages().empty());
}

// --- Written selection (docs/adr/0032, point 4) -------------------------------

TEST_F(SelectionTest, ATypedPointChoosesLikeAClick) {
    runner().submitText("PICK");
    runner().submitText("5,0");
    EXPECT_EQ(selected(), (Ids{a()}));

    // In the void it opens a rectangle, closed by the next point, typed or
    // clicked: left to right, a window.
    runner().submitText("-5,-5");
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{-5, -5}, {-5, -5}, false}));
    EXPECT_EQ(runner().promptText(), "Specify opposite corner:");
    runner().submitText("14,8");
    EXPECT_EQ(selected(), (Ids{a(), b()}));
    EXPECT_EQ(messages(), (std::vector<std::string>{"1 found, 1 total", "2 found, 2 total"}));
    EXPECT_EQ(runner().promptText(), "Select objects:");
    EXPECT_EQ(picks().started, 0);
}

TEST_F(SelectionTest, ATypedPointCanBeRelativeToTheLastPoint) {
    runner().submitText("FAKE");
    runner().submit(pointInput(5, 0));  // the last point
    runner().submitText("C");

    runner().submitText("PICK");
    runner().submitText("@0,5");
    EXPECT_EQ(selected(), (Ids{b()}));
}

TEST_F(SelectionTest, WrittenWindowIgnoresTheDirection) {
    runner().submitText("PICK");
    runner().submitText("W");
    EXPECT_EQ(runner().promptText(), "Specify first corner:");
    EXPECT_EQ(runner().prompt(), (Prompt{"Specify first corner:", {}}));
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);

    runner().submitText("14,8");
    EXPECT_EQ(runner().promptText(), "Specify opposite corner:");
    runner().pointerMoved({-5, -5});  // to the left, yet still a window
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{14, 8}, {-5, -5}, false}));

    runner().submitText("-5,-5");
    EXPECT_EQ(selected(), (Ids{a(), b()}));  // d crosses it and stays out
    EXPECT_EQ(messages(), (std::vector<std::string>{"2 found, 2 total"}));
    EXPECT_EQ(runner().promptText(), "Select objects:");
}

TEST_F(SelectionTest, WrittenCrossingIgnoresTheDirection) {
    runner().submitText("PICK");
    runner().submitText("c");
    runner().submitText("-5,-5");
    runner().pointerMoved({14, 8});  // to the right, yet still a crossing
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{-5, -5}, {14, 8}, true}));

    runner().submitText("14,8");
    EXPECT_EQ(selected(), (Ids{a(), b(), d()}));
    EXPECT_EQ(messages(), (std::vector<std::string>{"3 found, 3 total"}));
}

TEST_F(SelectionTest, TheCornersOfAWrittenOptionCanBeClicked) {
    runner().submitText("PICK");
    runner().submitText("Window");
    runner().click({11, 6}, PickAction::Add);  // within the pick box of b, yet a corner
    EXPECT_TRUE(selected().empty());
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{11, 6}, {11, 6}, false}));

    runner().click({-1, -1}, PickAction::Add);  // to the left, yet a window
    EXPECT_EQ(selected(), (Ids{a(), b()}));
    EXPECT_EQ(messages().back(), "2 found, 2 total");

    runner().submitText("CROSSING");
    runner().click({5, -1}, PickAction::Add);
    runner().click({11, 1}, PickAction::Remove);  // the closing click decides the action
    EXPECT_EQ(selected(), (Ids{b()}));
    EXPECT_EQ(messages().back(), "1 removed, 1 total");
}

TEST_F(SelectionTest, AllTakesEveryEntityAsOneGesture) {
    runner().submitText("PICK");
    runner().submitText("5,0");
    runner().submitText("all");  // the most recent first, after a, chosen already
    EXPECT_EQ(selected(), (Ids{a(), d(), c(), b()}));
    EXPECT_EQ(messages().back(), "4 found, 4 total");
}

TEST_F(SelectionTest, ACornerQuestionTakesOnlyPoints) {
    runner().submitText("PICK");
    runner().submitText("W");
    for (const char* text : {"abc", "5", "ALL", "W"}) {
        runner().submitText(text);
        EXPECT_EQ(messages().back(), "Invalid point or option.") << text;
        EXPECT_EQ(runner().promptText(), "Specify first corner:");
    }
    runner().submitText("-5,-5");
    runner().submitText("C");
    EXPECT_EQ(messages().back(), "Invalid point or option.");
    EXPECT_EQ(runner().promptText(), "Specify opposite corner:");
    EXPECT_EQ(messages().size(), 5U);
}

TEST_F(SelectionTest, EscAfterAWrittenOptionClosesTheRectangleOrCancels) {
    runner().submitText("PICK");
    runner().submitText("W");
    runner().submitText("14,8");
    runner().submit(CancelInput{});
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
    EXPECT_EQ(runner().promptText(), "Select objects:");
    EXPECT_TRUE(runner().isActive());

    // The option went with its rectangle: the direction decides again.
    runner().submitText("14,8");
    runner().submitText("-5,-5");
    EXPECT_EQ(selected(), (Ids{a(), b(), d()}));

    // With no rectangle open yet, Esc cancels the command.
    runner().submitText("C");
    runner().submit(CancelInput{});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(messages().back(), "*Cancel*");
    EXPECT_EQ(picks().started, 0);
    EXPECT_EQ(runner().promptText(), "Command:");
}

TEST_F(SelectionTest, EnterAfterAWrittenOptionEndsTheQuestion) {
    runner().submitText("PICK");
    runner().submitText("5,0");
    runner().submitText("W");
    runner().submitText("");

    EXPECT_EQ(picks().inputs, (std::vector<Input>{selectionInput({a()})}));
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(runner().promptText(), "Command:");
}

// --- Locked layers (docs/adr/0023, point 4) ------------------------------------

/// A new drawing with four horizontal lines, two of them on the locked layer
/// "Locked", and the built-in commands (ERASE) next to the fake PICK:
///
///   y  (0,15)-(10,15)  locked      b  (0,10)-(10,10)
///   x  (0,5)-(10,5)    locked      a  (0,0)-(10,0)
class LockedLayerTest : public testing::Test {
protected:
    LockedLayerTest() : m_document(Document::newDrawing()) {
        core::Layer locked;
        locked.name = "Locked";
        locked.linetype = m_document.continuousLinetype();
        locked.locked = true;
        const core::LayerId lockedId = m_document.addLayer(locked);

        // A new entity takes the current properties, so the current layer
        // says where each line goes.
        const core::CurrentProperties open = m_document.current();
        core::CurrentProperties onLocked = open;
        onLocked.layer = lockedId;
        m_a = m_document.add(line({0, 0}, {10, 0}));
        m_document.setCurrent(onLocked);
        m_x = m_document.add(line({0, 5}, {10, 5}));
        m_document.setCurrent(open);
        m_b = m_document.add(line({0, 10}, {10, 10}));
        m_document.setCurrent(onLocked);
        m_y = m_document.add(line({0, 15}, {10, 15}));
        m_document.setCurrent(open);

        registerBuiltinCommands(m_registry);
        m_registry.add(pickDescription("PICK", {"PK"}),
                       [this] { return std::make_unique<FakeSelectCommand>(m_picks); });
        m_runner.setMessageSink(
            [this](std::string text) { m_messages.push_back(std::move(text)); });
    }

    [[nodiscard]] const Document& document() const { return m_document; }

    [[nodiscard]] edit::Editor& editor() { return m_editor; }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] const SelectionJournal& picks() const { return m_picks; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

    [[nodiscard]] core::EntityId a() const { return m_a; }

    [[nodiscard]] core::EntityId b() const { return m_b; }

    [[nodiscard]] core::EntityId x() const { return m_x; }

    [[nodiscard]] core::EntityId y() const { return m_y; }

    /// The ids of the runner's selection, in order.
    [[nodiscard]] Ids selected() const {
        const auto ids = m_runner.selection().ids();
        return {ids.begin(), ids.end()};
    }

    /// Traces a rectangle with two clicks; the action is that of the second.
    void rectangle(const Vec2& first, const Vec2& second, PickAction action = PickAction::Add) {
        m_runner.click(first, PickAction::Add);
        m_runner.click(second, action);
    }

private:
    Document m_document;
    core::EntityId m_a;
    core::EntityId m_b;
    core::EntityId m_x;
    core::EntityId m_y;
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    SelectionJournal m_picks;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

TEST_F(LockedLayerTest, AClickOnALockedEntitySelectsNothingAndSaysNothing) {
    runner().click({5, 5}, PickAction::Add);  // x, which the click found and the runner dropped
    EXPECT_TRUE(selected().empty());
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);  // the click found an entity
    EXPECT_TRUE(messages().empty());

    runner().click({5, 0}, PickAction::Add);  // a, on the open layer
    EXPECT_EQ(selected(), Ids{a()});
    EXPECT_TRUE(messages().empty());
}

TEST_F(LockedLayerTest, WindowAndCrossingKeepOnlyTheEntitiesOfOpenLayers) {
    rectangle({-5, -5}, {15, 20});  // window: all four lines are inside
    EXPECT_EQ(selected(), (Ids{a(), b()}));
    EXPECT_TRUE(messages().empty());

    runner().submit(CancelInput{});  // with no rectangle open, Esc clears the selection
    EXPECT_TRUE(selected().empty());

    rectangle({15, 12}, {-5, 3});  // crossing: touches x and b
    EXPECT_EQ(selected(), Ids{b()});
    EXPECT_TRUE(messages().empty());
}

TEST_F(LockedLayerTest, TheQuestionSaysHowManyEntitiesWereOnLockedLayers) {
    runner().submitText("PICK");

    runner().click({5, 5}, PickAction::Add);  // x alone: singular
    EXPECT_EQ(messages(),
              (std::vector<std::string>{"0 found, 0 total", "1 was on a locked layer."}));

    runner().click({5, 0}, PickAction::Add);  // a alone: no sentence about locked layers
    ASSERT_EQ(messages().size(), 3U);
    EXPECT_EQ(messages().back(), "1 found, 1 total");

    rectangle({-5, -5}, {15, 20});  // a again and b; x and y are dropped: plural
    ASSERT_EQ(messages().size(), 5U);
    EXPECT_EQ(messages()[3], "2 found, 2 total");
    EXPECT_EQ(messages()[4], "2 were on a locked layer.");
    EXPECT_EQ(selected(), (Ids{a(), b()}));
}

TEST_F(LockedLayerTest, TakingEntitiesOutSaysNothingAboutLockedLayers) {
    runner().submitText("PICK");
    runner().click({5, 0}, PickAction::Add);
    rectangle({-5, -5}, {15, 20}, PickAction::Remove);  // takes a out; x and y were never in

    ASSERT_EQ(messages().size(), 2U);
    EXPECT_EQ(messages().back(), "1 removed, 0 total");
    EXPECT_TRUE(selected().empty());
}

TEST_F(LockedLayerTest, EraseDoesNotRemoveTheEntitiesOfLockedLayers) {
    runner().submitText("ERASE");
    rectangle({-5, -5}, {15, 20});
    EXPECT_EQ(selected(), (Ids{a(), b()}));

    runner().submitText("");

    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(document().find(a()), nullptr);
    EXPECT_EQ(document().find(b()), nullptr);
    EXPECT_NE(document().find(x()), nullptr);
    EXPECT_NE(document().find(y()), nullptr);
    EXPECT_EQ(editor().undoName(), "Erase");
}

TEST_F(LockedLayerTest, ASelectionMadeBeforeTheCommandHasNoLockedEntities) {
    rectangle({-5, -5}, {15, 20});
    runner().submitText("ERASE");  // starts at once with the selection

    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(document().entityCount(), 2U);
    EXPECT_NE(document().find(x()), nullptr);
    EXPECT_NE(document().find(y()), nullptr);
    EXPECT_TRUE(messages().empty());
}

TEST_F(LockedLayerTest, EraseWithOnlyLockedEntitiesFoundEndsWithNoEffect) {
    runner().submitText("ERASE");
    runner().click({5, 5}, PickAction::Add);
    runner().click({5, 15}, PickAction::Add);
    runner().submitText("");

    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(document().entityCount(), 4U);
    EXPECT_TRUE(editor().undoNames().empty());
    EXPECT_EQ(messages(),
              (std::vector<std::string>{"0 found, 0 total", "1 was on a locked layer.",
                                        "0 found, 0 total", "1 was on a locked layer."}));
}

TEST_F(LockedLayerTest, EraseWithAWrittenPointAndWindow) {
    runner().submitText("ERASE");
    runner().submitText("5,0");  // a
    runner().submitText("5,5");  // x, on the locked layer
    runner().submitText("w");
    runner().submitText("11,11");
    runner().submitText("-1,9");  // b alone lies inside
    runner().submitText("");

    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(document().find(a()), nullptr);
    EXPECT_EQ(document().find(b()), nullptr);
    EXPECT_NE(document().find(x()), nullptr);
    EXPECT_NE(document().find(y()), nullptr);
    EXPECT_EQ(editor().undoName(), "Erase");
    EXPECT_EQ(messages(),
              (std::vector<std::string>{"1 found, 1 total", "0 found, 1 total",
                                        "1 was on a locked layer.", "1 found, 2 total"}));
}

TEST_F(LockedLayerTest, EraseWithAWrittenCrossingAndAll) {
    runner().submitText("ERASE");
    runner().submitText("C");
    runner().submitText("5,-1");
    runner().submitText("11,6");  // touches a and x
    runner().submitText("nonsense");
    runner().submitText("ALL");  // a again and b; x and y are dropped
    runner().submitText("");

    EXPECT_EQ(document().entityCount(), 2U);
    EXPECT_NE(document().find(x()), nullptr);
    EXPECT_NE(document().find(y()), nullptr);
    EXPECT_EQ(messages(), (std::vector<std::string>{"1 found, 1 total", "1 was on a locked layer.",
                                                    "Invalid selection.", "2 found, 2 total",
                                                    "2 were on a locked layer."}));
}

// --- Snap and ortho (docs/adr/0008) --------------------------------------------

/// What the fake point command saw.
struct PointJournal {
    std::vector<Vec2> points;
    std::vector<Vec2> pointerPositions;
};

/// A command that asks for points and leaves the document alone, so that it
/// adds no snap points of its own: every point becomes the last point and
/// the base point, Enter ends it. The preview is a single vertex where the
/// pointer is.
class FakePointCommand final : public Command {
public:
    explicit FakePointCommand(PointJournal& journal) : m_journal(journal) {}

    void start(CommandContext& /*context*/) override {}

    Status handle(CommandContext& context, const Input& input) override {
        if (const auto* point = std::get_if<PointInput>(&input)) {
            m_journal.points.push_back(point->point);
            context.lastPoint = point->point;
            m_basePoint = point->point;
            return Status::Continue;
        }
        return Status::Finished;
    }

    [[nodiscard]] std::optional<Vec2> basePoint() const override { return m_basePoint; }

    void pointerMoved(const Vec2& point) override {
        m_journal.pointerPositions.push_back(point);
        Polyline polyline;
        polyline.addVertex(point);
        m_preview.assign(1, polyline);
    }

    [[nodiscard]] Prompt prompt() const override { return {"Specify point:", {}}; }

    [[nodiscard]] std::span<const Entity> preview() const override { return m_preview; }

private:
    PointJournal& m_journal;
    std::vector<Entity> m_preview;
    std::optional<Vec2> m_basePoint;
};

/// A line and a half circle, with the default pixel size of 1 (snap
/// aperture of 10 units, pick box of 3):
///
///   line  (0,0)-(100,0)       endpoints (0,0), (100,0); midpoint (50,0)
///   arc   (200,0)-(300,0)     bulge 1: centre (250,0), radius 50,
///                             midpoint (250,-50), below the x axis
class DrawingAidsTest : public testing::Test {
protected:
    DrawingAidsTest() {
        m_document.add(line({0, 0}, {100, 0}));
        m_document.add(Polyline{{{{200, 0}, 1.0}, {{300, 0}, 0.0}}});
        m_registry.add({"POINT",
                        {"PT"},
                        "Records points.",
                        false,
                        {{"point", "Specify point:", ValueType::Point, {}, true}}},
                       [this] { return std::make_unique<FakePointCommand>(m_journal); });
        m_registry.add(pickDescription("PICK", {}),
                       [this] { return std::make_unique<FakeSelectCommand>(m_picks); });
        m_registry.add(PolarangCommand::description(),
                       [] { return std::make_unique<PolarangCommand>(); });
        m_runner.setMessageSink(
            [this](std::string text) { m_messages.push_back(std::move(text)); });
    }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] const PointJournal& journal() const { return m_journal; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

    /// The points the command received, as given by the runner.
    [[nodiscard]] const std::vector<Vec2>& points() const { return m_journal.points; }

    /// The last pointer position the command received.
    [[nodiscard]] std::optional<Vec2> commandPointer() const {
        if (m_journal.pointerPositions.empty()) {
            return std::nullopt;
        }
        return m_journal.pointerPositions.back();
    }

    /// The single vertex of the runner's preview.
    [[nodiscard]] std::optional<Vec2> previewPoint() const {
        const std::span<const Entity> preview = m_runner.preview();
        if (preview.size() != 1) {
            return std::nullopt;
        }
        const auto& polyline = std::get<Polyline>(preview.front());
        if (polyline.vertexCount() != 1) {
            return std::nullopt;
        }
        return polyline.vertices().front().position;
    }

    void setAids(bool objectSnap, bool ortho) {
        DrawingAids aids = m_runner.drawingAids();
        aids.objectSnap = objectSnap;
        aids.ortho = ortho;
        m_runner.setDrawingAids(aids);
    }

    /// Object snap on or off, polar tracking on, ortho off.
    void setPolar(bool objectSnap) {
        DrawingAids aids = m_runner.drawingAids();
        aids.objectSnap = objectSnap;
        aids.ortho = false;
        aids.polar = true;
        m_runner.setDrawingAids(aids);
    }

private:
    Document m_document;
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    PointJournal m_journal;
    SelectionJournal m_picks;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

using Points = std::vector<Vec2>;

TEST_F(DrawingAidsTest, StartsWithSnapOnAndOrthoOff) {
    EXPECT_EQ(runner().drawingAids(), DrawingAids{});

    DrawingAids aids;
    aids.ortho = true;
    aids.snapModes.midpoint = false;
    runner().setDrawingAids(aids);
    EXPECT_EQ(runner().drawingAids(), aids);
}

TEST_F(DrawingAidsTest, AClickNearAnEndpointSnapsToIt) {
    runner().submitText("POINT");
    runner().click({3, 4}, PickAction::Add);       // 5 from (0,0)
    runner().click({97, -4}, PickAction::Remove);  // the action does not matter
    EXPECT_EQ(points(), (Points{{0, 0}, {100, 0}}));
}

TEST_F(DrawingAidsTest, AClickIsLeftAsItIsWithObjectSnapOff) {
    setAids(false, false);
    runner().submitText("POINT");
    runner().click({3, 4}, PickAction::Add);
    EXPECT_EQ(points(), (Points{{3, 4}}));
}

TEST_F(DrawingAidsTest, AClickOutsideTheApertureIsLeftAsItIs) {
    runner().submitText("POINT");
    runner().click({15, 4}, PickAction::Add);  // on the line, but 15.5 from (0,0)
    EXPECT_EQ(points(), (Points{{15, 4}}));
}

TEST_F(DrawingAidsTest, EachSnapModeCanBeTurnedOff) {
    runner().submitText("POINT");
    runner().click({52, 3}, PickAction::Add);
    EXPECT_EQ(points().back(), (Vec2{50, 0}));  // midpoint

    DrawingAids aids;
    aids.snapModes.midpoint = false;
    runner().setDrawingAids(aids);
    runner().click({52, 3}, PickAction::Add);
    EXPECT_EQ(points().back(), (Vec2{52, 3}));

    aids.snapModes = {false, true, true};  // endpoint off
    runner().setDrawingAids(aids);
    runner().click({3, 4}, PickAction::Add);
    EXPECT_EQ(points().back(), (Vec2{3, 4}));

    aids.snapModes = {true, true, false};  // center off
    runner().setDrawingAids(aids);
    runner().click({286, -32}, PickAction::Add);  // on the arc, far from its points
    EXPECT_EQ(points().back(), (Vec2{286, -32}));

    aids.snapModes = {false, false, false};  // object snap on, every mode off
    runner().setDrawingAids(aids);
    runner().click({3, 4}, PickAction::Add);
    EXPECT_EQ(points().back(), (Vec2{3, 4}));
}

TEST_F(DrawingAidsTest, TheCentreSnapsOnlyPassingOverTheArc) {
    runner().submitText("POINT");
    runner().click({286, -32}, PickAction::Add);  // about 1 from the arc
    EXPECT_EQ(points().back(), (Vec2{250, 0}));

    runner().click({251, -2}, PickAction::Add);  // near the centre, 48 from the arc
    EXPECT_EQ(points().back(), (Vec2{251, -2}));

    runner().click({252, -48}, PickAction::Add);  // the midpoint is nearer
    EXPECT_EQ(points().back(), (Vec2{250, -50}));
}

TEST_F(DrawingAidsTest, OrthoWithoutALastPointLeavesTheClick) {
    setAids(false, true);
    runner().submitText("POINT");
    runner().click({30, 40}, PickAction::Add);
    EXPECT_EQ(points(), (Points{{30, 40}}));
}

TEST_F(DrawingAidsTest, OrthoKeepsClicksOnTheAxesOfTheLastPoint) {
    setAids(false, true);
    runner().submitText("POINT");
    runner().click({30, 40}, PickAction::Add);
    runner().click({70, 52}, PickAction::Add);  // nearer to the horizontal
    runner().click({75, 90}, PickAction::Add);  // nearer to the vertical
    runner().click({35, 55}, PickAction::Add);  // at 45 degrees: horizontal
    EXPECT_EQ(points(), (Points{{30, 40}, {70, 40}, {70, 90}, {35, 90}}));
}

// Issue #64: ortho belongs to the running command, as in AutoCAD.
TEST_F(DrawingAidsTest, OrthoDoesNotAlignTheFirstClickOfANewCommand) {
    setAids(false, true);
    runner().submitText("POINT");
    runner().click({30, 40}, PickAction::Add);
    runner().click({70, 52}, PickAction::Add);
    runner().submitText("");

    runner().submitText("POINT");
    runner().click({100, 90}, PickAction::Add);  // off both axes of (70,40)
    runner().click({130, 95}, PickAction::Add);  // ortho from (100,90) again
    EXPECT_EQ(points(), (Points{{30, 40}, {70, 40}, {100, 90}, {130, 90}}));
}

TEST_F(DrawingAidsTest, OrthoDoesNotAlignThePreviewOfTheFirstPoint) {
    setAids(false, true);
    runner().submitText("POINT");
    runner().submit(PointInput{{10, 10}});
    runner().submitText("");

    runner().submitText("POINT");
    runner().pointerMoved({40, 25});
    EXPECT_EQ(previewPoint(), (Vec2{40, 25}));
    setAids(false, false);
    setAids(false, true);  // turned on again while asking for the first point
    EXPECT_EQ(previewPoint(), (Vec2{40, 25}));

    runner().submit(PointInput{{40, 25}});
    runner().pointerMoved({70, 30});
    EXPECT_EQ(previewPoint(), (Vec2{70, 25}));
}

TEST_F(DrawingAidsTest, TypedPointsOfANewCommandStillStartFromTheLastPoint) {
    setAids(false, true);
    runner().submitText("POINT");
    runner().submit(PointInput{{30, 40}});
    runner().submitText("");

    runner().submitText("POINT");
    runner().submitText("@20,0");
    runner().submitText("");
    ASSERT_EQ(points().back(), (Vec2{50, 40}));

    // A distance typed alone is measured from the last point, so ortho takes
    // its direction from there, even for the first point of a command.
    runner().submitText("POINT");
    runner().pointerMoved({90, 52});  // from (50,40): nearer to the horizontal
    runner().submitText("10");
    runner().submitText("");
    ASSERT_EQ(points().back(), (Vec2{60, 40}));

    runner().submitText("POINT");
    runner().submitText("@50<90");
    EXPECT_NEAR(points().back().x, 60.0, 1e-9);
    EXPECT_NEAR(points().back().y, 90.0, 1e-9);
    EXPECT_EQ(messages(), std::vector<std::string>{});
}

TEST_F(DrawingAidsTest, SnapWinsOverOrtho) {
    setAids(true, true);
    runner().submitText("POINT");
    runner().submit(PointInput{{60, 60}});

    runner().click({97, 4}, PickAction::Add);  // 5 from (100,0)
    EXPECT_EQ(points().back(), (Vec2{100, 0}));

    runner().click({140, 30}, PickAction::Add);  // no snap: ortho from (100,0)
    EXPECT_EQ(points().back(), (Vec2{140, 0}));
}

TEST_F(DrawingAidsTest, ThePreviewFollowsSnapAndOrtho) {
    runner().submitText("POINT");
    runner().pointerMoved({3, 4});
    EXPECT_EQ(commandPointer(), (Vec2{0, 0}));
    EXPECT_EQ(previewPoint(), (Vec2{0, 0}));

    runner().pointerMoved({20, 30});  // nothing near
    EXPECT_EQ(previewPoint(), (Vec2{20, 30}));

    runner().submit(PointInput{{10, 10}});
    setAids(true, true);
    runner().pointerMoved({40, 25});
    EXPECT_EQ(previewPoint(), (Vec2{40, 10}));
}

TEST_F(DrawingAidsTest, NewSettingsReachThePreviewAtOnce) {
    runner().submitText("POINT");
    runner().pointerMoved({3, 4});
    ASSERT_EQ(previewPoint(), (Vec2{0, 0}));

    setAids(false, false);
    EXPECT_EQ(previewPoint(), (Vec2{3, 4}));

    runner().submit(PointInput{{60, 60}});
    setAids(false, true);  // 57 across, 56 down: horizontal
    EXPECT_EQ(previewPoint(), (Vec2{3, 60}));

    const std::size_t moves = journal().pointerPositions.size();
    setAids(false, true);  // nothing changed: the command is not told
    EXPECT_EQ(journal().pointerPositions.size(), moves);
}

TEST_F(DrawingAidsTest, ANewPixelSizeReachesThePreviewAtOnce) {
    runner().submitText("POINT");
    runner().pointerMoved({15, 4});  // 15.5 from (0,0): outside 10 pixels of 1
    ASSERT_EQ(previewPoint(), (Vec2{15, 4}));
    EXPECT_EQ(runner().activeSnap(), std::nullopt);

    runner().setPixelSize(2.0);  // the aperture is now 20 units
    EXPECT_EQ(previewPoint(), (Vec2{0, 0}));
    EXPECT_EQ(runner().activeSnap(), (core::SnapPoint{{0, 0}, core::SnapKind::Endpoint}));

    runner().click({15, 4}, PickAction::Add);
    EXPECT_EQ(points().back(), (Vec2{0, 0}));
}

TEST_F(DrawingAidsTest, ActiveSnapOnlyWhileACommandAsksForAPoint) {
    runner().pointerMoved({3, 4});
    EXPECT_EQ(runner().activeSnap(), std::nullopt);  // idle

    runner().submitText("PICK");
    ASSERT_EQ(runner().promptText(), "Select objects:");
    runner().pointerMoved({3, 4});
    EXPECT_EQ(runner().activeSnap(), std::nullopt);  // selecting
    runner().submit(CancelInput{});

    runner().submitText("POINT");
    // The pointer has not moved since: the snap is where it already is.
    EXPECT_EQ(runner().activeSnap(), (core::SnapPoint{{0, 0}, core::SnapKind::Endpoint}));
    runner().pointerMoved({48, -2});
    EXPECT_EQ(runner().activeSnap(), (core::SnapPoint{{50, 0}, core::SnapKind::Midpoint}));
    runner().pointerMoved({286, -32});
    EXPECT_EQ(runner().activeSnap(), (core::SnapPoint{{250, 0}, core::SnapKind::Center}));
    runner().pointerMoved({20, 30});
    EXPECT_EQ(runner().activeSnap(), std::nullopt);  // nothing near

    runner().pointerMoved({3, 4});
    setAids(false, false);
    EXPECT_EQ(runner().activeSnap(), std::nullopt);  // object snap off
    setAids(true, false);

    runner().submitText("");  // the command ends
    EXPECT_EQ(runner().activeSnap(), std::nullopt);
}

TEST_F(DrawingAidsTest, ActiveSnapNeedsAPointerPosition) {
    runner().submitText("POINT");
    EXPECT_EQ(runner().activeSnap(), std::nullopt);
}

TEST_F(DrawingAidsTest, SelectionClicksAreNeverCorrected) {
    setAids(true, true);
    runner().click({3, 4}, PickAction::Add);  // 4 from the line: void
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{3, 4}, {3, 4}, false}));
    runner().pointerMoved({97, 4});
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{3, 4}, {97, 4}, false}));
    runner().submit(CancelInput{});

    runner().submitText("PICK");
    runner().click({3, 4}, PickAction::Add);
    EXPECT_EQ(runner().selectionRectangle(), (SelectionRectangle{{3, 4}, {3, 4}, false}));
}

TEST_F(DrawingAidsTest, DistanceTypedAloneFollowsTheOrtho) {
    setAids(false, true);
    runner().submitText("POINT");
    runner().submit(PointInput{{10, 10}});
    runner().pointerMoved({40, 20});  // nearer to the horizontal

    runner().submitText("50");
    EXPECT_EQ(points().back(), (Vec2{60, 10}));

    runner().pointerMoved({50, 90});  // from (60,10): nearer to the vertical
    runner().submitText("30");
    EXPECT_EQ(points().back(), (Vec2{60, 40}));
}

TEST_F(DrawingAidsTest, DistanceTypedAloneFollowsTheSnap) {
    runner().submitText("POINT");
    runner().submit(PointInput{{100, 50}});
    runner().pointerMoved({97, 4});  // snaps to (100,0): straight down

    runner().submitText("20");
    EXPECT_EQ(points().back(), (Vec2{100, 30}));
}

TEST_F(DrawingAidsTest, TypedCoordinatesAreNotCorrected) {
    setAids(true, true);
    runner().submitText("POINT");
    runner().submit(PointInput{{60, 60}});
    runner().pointerMoved({97, 4});

    runner().submitText("3,4");  // 5 from (0,0)
    runner().submitText("@40,12");
    runner().submitText("@2<0");
    runner().submitText("98,1");

    EXPECT_EQ(points(), (Points{{60, 60}, {3, 4}, {43, 16}, {45, 16}, {98, 1}}));
    EXPECT_EQ(messages(), std::vector<std::string>{});
}

TEST_F(DrawingAidsTest, SubmittedPointsAreNotCorrected) {
    setAids(true, true);
    runner().submitText("POINT");
    runner().submit(PointInput{{3, 4}});
    runner().submit(PointInput{{97, 50}});
    EXPECT_EQ(points(), (Points{{3, 4}, {97, 50}}));
}

// --- Polar tracking (docs/adr/0033, points 8 and 9) -------------------------

TEST_F(DrawingAidsTest, PolarWithoutABasePointLeavesTheClick) {
    setPolar(false);
    runner().submitText("POINT");
    runner().click({30, 1}, PickAction::Add);   // the first point: no base point
    runner().click({80, 4}, PickAction::Add);   // 3 off the ray at 0 degrees
    runner().click({83, 60}, PickAction::Add);  // 3 off the ray at 90 degrees
    EXPECT_EQ(points(), (Points{{30, 1}, {80, 1}, {80, 60}}));
}

TEST_F(DrawingAidsTest, PolarEngagesWithinTheSnapAperture) {
    setPolar(false);
    runner().submitText("POINT");
    runner().submit(PointInput{{30, 1}});
    runner().click({80, 13}, PickAction::Add);  // 12 off the ray: too far
    EXPECT_EQ(points().back(), (Vec2{80, 13}));

    runner().setPixelSize(2.0);                  // 10 pixels are now 20 units
    runner().click({120, 25}, PickAction::Add);  // 12 off the ray from (80,13)
    EXPECT_EQ(points().back(), (Vec2{120, 13}));
}

TEST_F(DrawingAidsTest, SnapWinsOverPolar) {
    setPolar(true);
    runner().submitText("POINT");
    runner().submit(PointInput{{100, 50}});

    // 3 off the ray at 270 degrees, but 3 from the endpoint (100,0).
    runner().click({97, 4}, PickAction::Add);
    EXPECT_EQ(points().back(), (Vec2{100, 0}));

    runner().click({140, 6}, PickAction::Add);  // no snap: polar from (100,0)
    EXPECT_EQ(points().back(), (Vec2{140, 0}));
}

TEST_F(DrawingAidsTest, ThePreviewFollowsPolar) {
    setPolar(false);
    runner().submitText("POINT");
    runner().submit(PointInput{{10, 10}});
    runner().pointerMoved({50, 17});
    EXPECT_EQ(previewPoint(), (Vec2{50, 10}));
    EXPECT_EQ(commandPointer(), (Vec2{50, 10}));
}

TEST_F(DrawingAidsTest, OrthoAppliesIfBothAreOn) {
    DrawingAids aids;
    aids.objectSnap = false;
    aids.ortho = true;
    aids.polar = true;
    runner().setDrawingAids(aids);
    EXPECT_EQ(runner().drawingAids(), aids);  // the runner leaves both on

    runner().submitText("POINT");
    runner().submit(PointInput{{0, 0}});
    runner().click({60, 40}, PickAction::Add);  // far from every polar ray
    EXPECT_EQ(points().back(), (Vec2{60, 0}));
}

TEST_F(DrawingAidsTest, DistanceTypedAloneFollowsThePolarRay) {
    setPolar(false);
    runner().submitText("POINT");
    runner().submit(PointInput{{10, 10}});
    runner().pointerMoved({20, 11});  // 1 off the ray at 0 degrees
    runner().submitText("50");
    EXPECT_EQ(points().back(), (Vec2{60, 10}));

    runner().pointerMoved({61, 30});  // from (60,10): 1 off the ray at 90
    runner().submitText("20");
    EXPECT_EQ(points().back(), (Vec2{60, 30}));

    // Away from every ray the distance follows the pointer itself.
    runner().pointerMoved({90, 70});  // from (60,30): 30, 40
    runner().submitText("10");
    EXPECT_EQ(points().back(), (Vec2{66, 38}));
}

TEST_F(DrawingAidsTest, PolarangAsksForTheIncrementAndRefusesOtherValues) {
    runner().submitText("POLARANG");
    EXPECT_EQ(runner().prompt().text, "Enter new value for POLARANG <90>:");
    for (const char* refused : {"190", "0", "-10", "180.0001", "abc", "45<0", "1,2"}) {
        runner().submitText(refused);
        ASSERT_FALSE(messages().empty());
        EXPECT_EQ(messages().back(), "Value must be between 0 and 180.") << refused;
        EXPECT_EQ(runner().prompt().text, "Enter new value for POLARANG <90>:") << refused;
    }
    runner().submitText("22.5");
    EXPECT_FALSE(runner().isActive());

    runner().submitText("POLARANG");
    EXPECT_EQ(runner().prompt().text, "Enter new value for POLARANG <22.5>:");
    runner().submitText("");  // Enter keeps the value
    runner().submitText("POLARANG");
    EXPECT_EQ(runner().prompt().text, "Enter new value for POLARANG <22.5>:");
    runner().submitText("180");  // the upper bound is allowed
    runner().submitText("POLARANG");
    EXPECT_EQ(runner().prompt().text, "Enter new value for POLARANG <180>:");
}

TEST_F(DrawingAidsTest, ChangingPolarangChangesTheRays) {
    setPolar(false);
    runner().submitText("POINT");
    runner().submit(PointInput{{0, 0}});
    runner().click({50, 53}, PickAction::Add);  // near 45 degrees: no ray at 90
    EXPECT_EQ(points().back(), (Vec2{50, 53}));
    runner().submitText("");

    runner().submitText("POLARANG");
    runner().submitText("45");
    runner().submitText("POINT");
    runner().submit(PointInput{{0, 0}});
    runner().click({50, 53}, PickAction::Add);  // 2.1 off the ray at 45 degrees
    ASSERT_EQ(points().size(), 4U);
    EXPECT_NEAR(points().back().x, 51.5, 1e-9);
    EXPECT_NEAR(points().back().y, 51.5, 1e-9);
}

// FakeCommand sets the last point but declares no base point.
TEST_F(CommandRunnerTest, OrthoNeedsABasePointOfTheCommand) {
    DrawingAids aids;
    aids.objectSnap = false;
    aids.ortho = true;
    runner().setDrawingAids(aids);
    runner().submitText("FAKE");
    runner().click({30, 40}, PickAction::Add);
    runner().click({70, 52}, PickAction::Add);
    EXPECT_EQ(journal().inputs, (std::vector<Input>{pointInput(30, 40), pointInput(70, 52)}));
}

// --- Value and text prompts (docs/adr/0014 and docs/adr/0015) --------------------

struct PromptJournal {
    PromptKind kind{PromptKind::Point};
    std::vector<Input> inputs;
    std::vector<Vec2> pointerPositions;
    std::vector<CommandDefaults> defaults;
    int cancellations{0};
    bool keepOnCancel{false};
    bool needsSelection{false};
};

/// A fixed base different from lastPoint detects accidental ortho alignment
/// to a previous point. Only the preserving command adds entities, so they
/// cannot interfere with the snap tests.
class FakePromptCommand final : public Command {
public:
    explicit FakePromptCommand(PromptJournal& journal) : m_journal(journal) {}

    void start(CommandContext& context) override {
        context.editor.beginTransaction("Prompt");
        context.lastPoint = Vec2{100, 200};
        m_journal.defaults.push_back(context.defaults);
    }

    Status handle(CommandContext& context, const Input& input) override {
        m_journal.inputs.push_back(input);
        if (std::holds_alternative<ConfirmInput>(input)) {
            context.editor.commit();
            return Status::Finished;
        }
        if (const auto* keyword = std::get_if<KeywordInput>(&input);
            keyword != nullptr && keyword->keyword == "Remember") {
            context.defaults = {7.5, -core::kPi / 2.0, 12.0};
        }
        if (const auto* point = std::get_if<PointInput>(&input);
            point != nullptr && m_journal.keepOnCancel) {
            context.editor.add(line({10, 20}, point->point));
        }
        return Status::Continue;
    }

    void cancel(CommandContext& context) override {
        ++m_journal.cancellations;
        if (m_journal.keepOnCancel) {
            context.editor.commit();
        } else {
            Command::cancel(context);
        }
    }

    void pointerMoved(const Vec2& point) override { m_journal.pointerPositions.push_back(point); }

    [[nodiscard]] Prompt prompt() const override {
        return {
            "Test prompt [Other/Remember]:", {{"Other", "O"}, {"Remember", "R"}}, m_journal.kind};
    }

    [[nodiscard]] std::span<const Entity> preview() const override { return {}; }

    [[nodiscard]] std::optional<Vec2> basePoint() const override { return Vec2{10, 20}; }

    [[nodiscard]] bool needsSelection() const override { return m_journal.needsSelection; }

private:
    PromptJournal& m_journal;
};

/// The description of FakePromptCommand: its prompt changes kind, so only
/// the options describe its value.
CommandDescription promptDescription() {
    return {"PROMPT",
            {},
            "Asks one question of any kind.",
            false,
            {{"value",
              "Test prompt [Other/Remember]:",
              ValueType::Keyword,
              {{"Other", "O"}, {"Remember", "R"}},
              true}}};
}

class PromptRunnerTest : public testing::Test {
protected:
    PromptRunnerTest() {
        m_document.add(line({0, 0}, {100, 0}));
        m_registry.add(promptDescription(),
                       [this] { return std::make_unique<FakePromptCommand>(m_journal); });
        m_runner.setMessageSink(
            [this](std::string text) { m_messages.push_back(std::move(text)); });
    }

    void start(PromptKind kind) {
        m_journal.kind = kind;
        m_runner.submitText("PROMPT");
    }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] PromptJournal& journal() { return m_journal; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

    [[nodiscard]] edit::Editor& editor() { return m_editor; }

    [[nodiscard]] const Document& document() const { return m_document; }

private:
    Document m_document;
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    PromptJournal m_journal;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

class NumericPromptTest : public PromptRunnerTest,
                          public testing::WithParamInterface<PromptKind> {};

/// The message for text that a Distance, Angle or Number prompt rejects.
std::string invalidMessage(PromptKind kind) {
    if (kind == PromptKind::Distance) {
        return "Requires a distance, a point or an option.";
    }
    if (kind == PromptKind::Angle) {
        return "Requires an angle, a point or an option.";
    }
    return "Requires a number.";
}

TEST_P(NumericPromptTest, BareNumbersAreValuesWithoutAPointerDirection) {
    start(GetParam());
    const bool angle = GetParam() == PromptKind::Angle;
    for (const char* text : {"50", " -2.5 ", "+3E1", ".5", "0", "-0"}) {
        runner().submitText(text);
    }
    ASSERT_EQ(journal().inputs.size(), 6U);
    const std::vector<double> expected{50, angle ? 357.5 : -2.5, 30, 0.5, 0, 0};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto* value = std::get_if<ValueInput>(&journal().inputs[i]);
        ASSERT_NE(value, nullptr);
        EXPECT_DOUBLE_EQ(value->value, angle ? core::degreesToRadians(expected[i]) : expected[i]);
    }
    EXPECT_TRUE(messages().empty());
    EXPECT_FALSE(runner().acceptsText());
}

TEST_P(NumericPromptTest, CoordinatesRemainExactPoints) {
    start(GetParam());
    DrawingAids aids;
    aids.ortho = true;
    runner().setDrawingAids(aids);
    runner().submitText("3,4");
    runner().submitText("@5,-2");
    runner().submitText("5<0");
    runner().submitText("@5<0");
    runner().submit(PointInput{{3, 4}});
    EXPECT_EQ(journal().inputs,
              (std::vector<Input>{pointInput(3, 4), pointInput(105, 198), pointInput(5, 0),
                                  pointInput(105, 200), pointInput(3, 4)}));
}

TEST_P(NumericPromptTest, ClickAndPointerUseSnapBeforeOrtho) {
    start(GetParam());
    DrawingAids aids;
    aids.ortho = true;
    runner().setDrawingAids(aids);
    runner().pointerMoved({3, 4});
    runner().click({3, 4}, PickAction::Add);
    EXPECT_EQ(journal().inputs.back(), pointInput(0, 0));
    ASSERT_FALSE(journal().pointerPositions.empty());
    EXPECT_EQ(journal().pointerPositions.back(), (Vec2{0, 0}));
    EXPECT_EQ(runner().activeSnap(), (core::SnapPoint{{0, 0}, core::SnapKind::Endpoint}));

    // With no snap the base is (10,20), not the last point (100,200).
    runner().pointerMoved({60, 35});
    runner().click({60, 35}, PickAction::Remove);
    EXPECT_EQ(journal().inputs.back(), pointInput(60, 20));
    EXPECT_EQ(journal().pointerPositions.back(), (Vec2{60, 20}));
    EXPECT_EQ(runner().activeSnap(), std::nullopt);

    aids.ortho = false;
    runner().setDrawingAids(aids);
    EXPECT_EQ(journal().pointerPositions.back(), (Vec2{60, 35}));
    runner().click({60, 35}, PickAction::Add);
    EXPECT_EQ(journal().inputs.back(), pointInput(60, 35));
}

TEST_P(NumericPromptTest, KeywordsStillMatchNamesAndShortcuts) {
    start(GetParam());
    for (const char* text : {"Other", "other", " O ", "o"}) {
        runner().submitText(text);
        EXPECT_EQ(journal().inputs.back(), Input{KeywordInput{"Other"}});
    }
    EXPECT_TRUE(messages().empty());
}

TEST_P(NumericPromptTest, InvalidInputReportsThePromptKindAndKeepsTheQuestion) {
    start(GetParam());
    for (const char* text : {"abc", "1;2", "1 2", "nan", "inf", "0x10", "1e400", "@5"}) {
        runner().submitText(text);
        EXPECT_EQ(messages().back(), invalidMessage(GetParam())) << text;
        EXPECT_EQ(runner().promptText(), "Test prompt [Other/Remember]:");
        EXPECT_TRUE(runner().isActive());
    }
    EXPECT_TRUE(journal().inputs.empty());
}

TEST_P(NumericPromptTest, EnterIsAConfirmationAndEscCallsCancel) {
    start(GetParam());
    runner().submitText("  ");
    EXPECT_EQ(journal().inputs, (std::vector<Input>{ConfirmInput{}}));
    EXPECT_FALSE(runner().isActive());

    start(GetParam());
    runner().submit(CancelInput{});
    EXPECT_EQ(journal().cancellations, 1);
    EXPECT_EQ(journal().inputs.size(), 1U);  // Esc never reaches handle().
    EXPECT_FALSE(runner().isActive());
    EXPECT_FALSE(editor().inTransaction());
    EXPECT_EQ(messages().back(), "*Cancel*");
}

// A Number prompt reads bare numbers as they are, without the conversion
// of angles (docs/adr/0032, point 2).
INSTANTIATE_TEST_SUITE_P(ValuePrompts, NumericPromptTest,
                         testing::Values(PromptKind::Distance, PromptKind::Angle,
                                         PromptKind::Number));

TEST_F(PromptRunnerTest, ANumberPromptPassesAnyNumberAndClicks) {
    start(PromptKind::Number);
    runner().submitText("2");
    runner().submitText("-1");  // the command decides whether it fits
    runner().submitText("abc");
    runner().click({60, 35}, PickAction::Add);
    EXPECT_EQ(journal().inputs,
              (std::vector<Input>{ValueInput{2}, ValueInput{-1}, pointInput(60, 35)}));
    EXPECT_EQ(messages(), (std::vector<std::string>{"Requires a number."}));
    EXPECT_EQ(runner().promptText(), "Test prompt [Other/Remember]:");
}

TEST_F(PromptRunnerTest, LargeFiniteAnglesDoNotOverflowDuringConversion) {
    start(PromptKind::Angle);
    runner().submitText("1e308");
    ASSERT_EQ(journal().inputs.size(), 1U);
    const auto* value = std::get_if<ValueInput>(&journal().inputs.front());
    ASSERT_NE(value, nullptr);
    EXPECT_TRUE(std::isfinite(value->value));
    EXPECT_DOUBLE_EQ(value->value, core::degreesToRadians(std::fmod(1e308, 360.0)));
}

TEST_F(PromptRunnerTest, TextPreservesSpacesAndUtf8WithoutParsing) {
    start(PromptKind::Text);
    for (const char* text : {"  Hello world  ", " \t ", "10,20", "@5<90", "Other", "o", "50", "U",
                             "Caffè, Ø e 日本語 %%c"}) {
        runner().submitText(text);
        EXPECT_EQ(journal().inputs.back(), Input{TextInput{text}});
        EXPECT_TRUE(runner().acceptsText());
    }
    EXPECT_TRUE(messages().empty());
}

TEST_F(PromptRunnerTest, OnlyAnEmptyTextLineConfirms) {
    start(PromptKind::Text);
    runner().submitText(" ");
    ASSERT_EQ(journal().inputs, (std::vector<Input>{TextInput{" "}}));
    runner().submitText("");
    EXPECT_EQ(journal().inputs.back(), Input{ConfirmInput{}});
    EXPECT_FALSE(runner().isActive());
    EXPECT_FALSE(runner().acceptsText());
}

TEST_F(PromptRunnerTest, NameTrimsSpacesAndDoesNotAcceptText) {
    runner().setDescriptionCheck([](const std::string& /*report*/) {});
    start(PromptKind::Name);
    EXPECT_FALSE(runner().acceptsText());
    runner().submitText("  ATTRIBUTE_TAG  ");
    EXPECT_EQ(journal().inputs, (std::vector<Input>{TextInput{"ATTRIBUTE_TAG"}}));
}

TEST_F(PromptRunnerTest, TextDoesNotAcceptMousePointsOrShowSnap) {
    start(PromptKind::Text);
    runner().pointerMoved({3, 4});
    runner().click({3, 4}, PickAction::Add);
    runner().setPixelSize(2.0);
    DrawingAids aids;
    aids.ortho = true;
    runner().setDrawingAids(aids);
    EXPECT_TRUE(journal().inputs.empty());
    EXPECT_TRUE(journal().pointerPositions.empty());
    EXPECT_EQ(runner().activeSnap(), std::nullopt);
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
}

TEST_F(PromptRunnerTest, AcceptsTextTracksTheCurrentPromptAndCommandLifetime) {
    EXPECT_FALSE(runner().acceptsText());
    start(PromptKind::Distance);
    EXPECT_FALSE(runner().acceptsText());
    journal().kind = PromptKind::Text;
    EXPECT_TRUE(runner().acceptsText());
    runner().submit(CancelInput{});
    EXPECT_FALSE(runner().acceptsText());
    EXPECT_EQ(journal().cancellations, 1);
    EXPECT_TRUE(journal().inputs.empty());
    EXPECT_EQ(messages().back(), "*Cancel*");
}

TEST_F(PromptRunnerTest, SelectionDoesNotExposeTheTextPromptOrCallCancelBeforeStart) {
    journal().needsSelection = true;
    start(PromptKind::Text);
    EXPECT_FALSE(runner().acceptsText());
    EXPECT_EQ(runner().promptText(), "Select objects:");
    runner().click({200, 300}, PickAction::Add);
    runner().submit(CancelInput{});  // close only the rectangle
    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(journal().cancellations, 0);
    runner().submit(CancelInput{});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(journal().cancellations, 0);
    EXPECT_TRUE(journal().defaults.empty());  // not started
}

TEST_F(PromptRunnerTest, DefaultsStartFreshAndSurviveCommandsAndCancellation) {
    start(PromptKind::Distance);
    ASSERT_EQ(journal().defaults.size(), 1U);
    EXPECT_DOUBLE_EQ(journal().defaults.front().textHeight, 2.5);
    EXPECT_DOUBLE_EQ(journal().defaults.front().textRotation, 0.0);
    EXPECT_EQ(journal().defaults.front().circleRadius, std::nullopt);
    runner().submitText("Remember");
    runner().submitText("");

    start(PromptKind::Angle);
    runner().submit(CancelInput{});
    start(PromptKind::Text);
    ASSERT_EQ(journal().defaults.size(), 3U);
    for (std::size_t i = 1; i < journal().defaults.size(); ++i) {
        EXPECT_DOUBLE_EQ(journal().defaults[i].textHeight, 7.5);
        EXPECT_DOUBLE_EQ(journal().defaults[i].textRotation, -core::kPi / 2.0);
        EXPECT_EQ(journal().defaults[i].circleRadius, 12.0);
    }

    // A separate runner is a new session, even with the same editor.
    CommandRegistry registry;
    registry.add(promptDescription(),
                 [this] { return std::make_unique<FakePromptCommand>(journal()); });
    runner().submit(CancelInput{});
    CommandRunner fresh{registry, editor()};
    fresh.submitText("PROMPT");
    EXPECT_DOUBLE_EQ(journal().defaults.back().textHeight, 2.5);
    EXPECT_DOUBLE_EQ(journal().defaults.back().textRotation, 0.0);
    EXPECT_EQ(journal().defaults.back().circleRadius, std::nullopt);
    fresh.submit(CancelInput{});
}

TEST_F(PromptRunnerTest, EscCanKeepCompletedEntitiesAsOneUndoStep) {
    journal().keepOnCancel = true;
    start(PromptKind::Point);
    runner().submit(PointInput{{30, 40}});
    runner().submit(PointInput{{50, 60}});
    ASSERT_EQ(document().entityCount(), 3U);  // two new entities and the snap fixture
    const core::EntityId first = document().entities()[1].id;
    const core::EntityId second = document().entities()[2].id;
    std::optional<bool> activeInListener;
    editor().setChangeListener([&] { activeInListener = runner().isActive(); });
    runner().submit(CancelInput{});

    EXPECT_EQ(activeInListener, false);
    EXPECT_EQ(journal().cancellations, 1);
    EXPECT_EQ(journal().inputs.size(), 2U);
    EXPECT_FALSE(runner().isActive());
    EXPECT_FALSE(editor().inTransaction());
    EXPECT_EQ(document().entityCount(), 3U);
    EXPECT_EQ(editor().undoName(), "Prompt");
    EXPECT_EQ(messages().back(), "*Cancel*");
    runner().submitText("U");
    EXPECT_EQ(document().entityCount(), 1U);
    runner().submitText("REDO");
    EXPECT_EQ(document().entityCount(), 3U);
    EXPECT_NE(document().find(first), nullptr);
    EXPECT_NE(document().find(second), nullptr);
}

// --- Object and Selection prompts (docs/adr/0032, points 1 and 3) ------------

/// A new drawing for the Object and Selection prompts of PROMPT, with the
/// default pixel size of 1 (pick box of 3 units):
///
///   z  (0,15)-(10,15)  layer "Off", turned off
///   x  (0,10)-(10,10)  layer "Locked", locked
///   b  (0,5)-(10,5)
///   a  (0,0)-(10,0)
class EntityPromptTest : public testing::Test {
protected:
    EntityPromptTest() : m_document(Document::newDrawing()) {
        m_a = m_document.add(line({0, 0}, {10, 0}));
        m_b = m_document.add(line({0, 5}, {10, 5}));
        m_x = addOnNewLayer("Locked", true, true, line({0, 10}, {10, 10}));
        m_z = addOnNewLayer("Off", false, false, line({0, 15}, {10, 15}));
        m_registry.add(promptDescription(),
                       [this] { return std::make_unique<FakePromptCommand>(m_journal); });
        m_runner.setMessageSink(
            [this](std::string text) { m_messages.push_back(std::move(text)); });
    }

    void start(PromptKind kind) {
        m_journal.kind = kind;
        m_runner.submitText("PROMPT");
    }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] const PromptJournal& journal() const { return m_journal; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

    [[nodiscard]] core::EntityId a() const { return m_a; }

    [[nodiscard]] core::EntityId b() const { return m_b; }

    [[nodiscard]] core::EntityId x() const { return m_x; }

    [[nodiscard]] core::EntityId z() const { return m_z; }

    /// The ids of the runner's selection, in order.
    [[nodiscard]] Ids selected() const {
        const auto ids = m_runner.selection().ids();
        return {ids.begin(), ids.end()};
    }

private:
    /// Adds `polyline` on a new layer, keeping the current layer.
    core::EntityId addOnNewLayer(std::string name, bool on, bool locked, const Polyline& polyline) {
        core::Layer layer;
        layer.name = std::move(name);
        layer.linetype = m_document.continuousLinetype();
        layer.on = on;
        layer.locked = locked;
        const core::CurrentProperties previous = m_document.current();
        core::CurrentProperties onLayer = previous;
        onLayer.layer = m_document.addLayer(layer);
        m_document.setCurrent(onLayer);
        const core::EntityId id = m_document.add(polyline);
        m_document.setCurrent(previous);
        return id;
    }

    Document m_document;
    core::EntityId m_a;
    core::EntityId m_b;
    core::EntityId m_x;
    core::EntityId m_z;
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    PromptJournal m_journal;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

/// An ObjectInput as an Input; also keeps braces out of the gtest macros.
Input objectInput(core::EntityId id, double x, double y, bool shift = false) {
    return ObjectInput{id, {x, y}, shift};
}

TEST_F(EntityPromptTest, AClickPicksAnEntityWithThePointOfTheClick) {
    start(PromptKind::Object);
    EXPECT_FALSE(runner().isSelecting());
    runner().click({5, 1}, PickAction::Add);
    runner().click({5, 6}, PickAction::Remove);  // Shift held

    EXPECT_EQ(journal().inputs,
              (std::vector<Input>{objectInput(a(), 5, 1), objectInput(b(), 5, 6, true)}));
    EXPECT_TRUE(messages().empty());
    EXPECT_TRUE(runner().isActive());
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_EQ(runner().promptText(), "Test prompt [Other/Remember]:");
}

TEST_F(EntityPromptTest, AClickOnNothingOrOnAnOffLayerLeavesTheQuestion) {
    start(PromptKind::Object);
    runner().click({50, 50}, PickAction::Add);
    runner().click({5, 15}, PickAction::Add);  // z, on a layer that is off

    EXPECT_TRUE(journal().inputs.empty());
    EXPECT_TRUE(messages().empty());
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
    EXPECT_EQ(runner().promptText(), "Test prompt [Other/Remember]:");
    EXPECT_NE(z(), x());
}

TEST_F(EntityPromptTest, AnEntityOnALockedLayerIsNotPicked) {
    start(PromptKind::Object);
    runner().click({5, 10}, PickAction::Add);
    runner().submitText("5,10");

    EXPECT_TRUE(journal().inputs.empty());
    EXPECT_EQ(messages(),
              (std::vector<std::string>{"1 was on a locked layer.", "1 was on a locked layer."}));
    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(runner().promptText(), "Test prompt [Other/Remember]:");
}

TEST_F(EntityPromptTest, ATypedOrSubmittedPointPicksLikeAClick) {
    start(PromptKind::Object);
    runner().submitText("5,0");
    runner().submitText("@-95,-195");  // from the last point (100,200): b
    runner().submit(pointInput(5, 0));
    runner().submitText("50,50");  // nothing there

    EXPECT_EQ(journal().inputs, (std::vector<Input>{objectInput(a(), 5, 0), objectInput(b(), 5, 5),
                                                    objectInput(a(), 5, 0)}));
    EXPECT_TRUE(messages().empty());
}

TEST_F(EntityPromptTest, AnObjectPromptTakesOptionsEnterAndEsc) {
    start(PromptKind::Object);
    runner().submitText("abc");
    runner().submitText("5");  // a distance alone is no position
    EXPECT_EQ(messages(),
              (std::vector<std::string>{"Invalid point or option.", "Invalid point or option."}));
    runner().submitText("o");
    EXPECT_EQ(journal().inputs, (std::vector<Input>{KeywordInput{"Other"}}));

    // Only the runner picks objects and selections.
    runner().submit(objectInput(a(), 5, 0));
    runner().submit(selectionInput({a()}));
    EXPECT_EQ(journal().inputs.size(), 1U);

    runner().submitText("");
    EXPECT_EQ(journal().inputs.back(), Input{ConfirmInput{}});
    EXPECT_FALSE(runner().isActive());

    start(PromptKind::Object);
    runner().submit(CancelInput{});
    EXPECT_EQ(journal().cancellations, 1);
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(messages().back(), "*Cancel*");
}

TEST_F(EntityPromptTest, DrawingAidsDoNotMoveTheObjectPoint) {
    start(PromptKind::Object);
    DrawingAids aids;  // object snap on
    aids.ortho = true;
    runner().setDrawingAids(aids);

    // Within the aperture of a's endpoint (10,0), and off the axes of the
    // base point (10,20).
    runner().pointerMoved({9, 1});
    EXPECT_EQ(runner().activeSnap(), std::nullopt);
    ASSERT_FALSE(journal().pointerPositions.empty());
    EXPECT_EQ(journal().pointerPositions.back(), (Vec2{9, 1}));

    runner().click({9, 1}, PickAction::Add);
    EXPECT_EQ(journal().inputs, (std::vector<Input>{objectInput(a(), 9, 1)}));
}

TEST_F(EntityPromptTest, ASelectionPromptBuildsASelectionUnderItsOwnText) {
    start(PromptKind::Selection);
    EXPECT_TRUE(runner().isSelecting());

    runner().click({5, 0}, PickAction::Add);
    EXPECT_EQ(runner().promptText(), "Test prompt [Other/Remember]:");
    EXPECT_EQ(runner().prompt().keywords.size(), 2U);

    runner().click({-4, -4}, PickAction::Add);  // the void: a rectangle
    EXPECT_EQ(runner().promptText(), "Specify opposite corner:");
    EXPECT_TRUE(runner().prompt().keywords.empty());
    runner().click({11, 11}, PickAction::Add);  // a again and b; x is dropped
    runner().click({5, 0}, PickAction::Remove);

    EXPECT_EQ(selected(), (Ids{b()}));
    EXPECT_EQ(messages(),
              (std::vector<std::string>{"1 found, 1 total", "2 found, 2 total",
                                        "1 was on a locked layer.", "1 removed, 1 total"}));
    EXPECT_TRUE(journal().inputs.empty());

    runner().submitText("");
    EXPECT_EQ(journal().inputs, (std::vector<Input>{selectionInput({b()})}));
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_TRUE(runner().isActive());  // the fake asks again, with nothing chosen
}

TEST_F(EntityPromptTest, EnterWithNothingChosenHandsOverAnEmptySelection) {
    start(PromptKind::Selection);
    runner().submitText("");
    runner().submit(ConfirmInput{});

    EXPECT_EQ(journal().inputs, (std::vector<Input>{selectionInput({}), selectionInput({})}));
    EXPECT_TRUE(messages().empty());
    EXPECT_TRUE(runner().isActive());
}

TEST_F(EntityPromptTest, ASelectionPromptTakesTheWrittenSelection) {
    start(PromptKind::Selection);
    runner().submitText("5,0");
    runner().submitText("W");
    EXPECT_EQ(runner().promptText(), "Specify first corner:");
    runner().submitText("-1,4");
    runner().submitText("11,6");
    runner().submitText("ALL");  // z is on a layer that is off: not even counted
    runner().submitText("abc");

    EXPECT_EQ(messages(),
              (std::vector<std::string>{"1 found, 1 total", "1 found, 2 total", "2 found, 2 total",
                                        "1 was on a locked layer.", "Invalid selection."}));
    runner().submitText("");
    EXPECT_EQ(journal().inputs, (std::vector<Input>{selectionInput({a(), b()})}));
}

TEST_F(EntityPromptTest, TheOptionsOfASelectionPromptDropTheSelection) {
    start(PromptKind::Selection);
    runner().click({5, 0}, PickAction::Add);
    runner().submitText("o");
    EXPECT_EQ(journal().inputs, (std::vector<Input>{KeywordInput{"Other"}}));
    EXPECT_TRUE(runner().selection().isEmpty());

    runner().click({5, 0}, PickAction::Add);
    runner().submit(KeywordInput{"Remember"});
    EXPECT_EQ(journal().inputs.back(), Input{KeywordInput{"Remember"}});
    EXPECT_TRUE(runner().selection().isEmpty());

    // While a corner is asked for, the question is the runner's.
    runner().submitText("W");
    runner().submitText("o");
    EXPECT_EQ(messages().back(), "Invalid point or option.");
    EXPECT_EQ(journal().inputs.size(), 2U);
}

TEST_F(EntityPromptTest, EscAtASelectionPromptClosesTheRectangleThenCancels) {
    start(PromptKind::Selection);
    runner().click({-4, -4}, PickAction::Add);
    runner().submit(CancelInput{});
    EXPECT_EQ(runner().selectionRectangle(), std::nullopt);
    EXPECT_TRUE(runner().isActive());
    EXPECT_EQ(journal().cancellations, 0);

    runner().submit(CancelInput{});
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(journal().cancellations, 1);
    EXPECT_EQ(messages().back(), "*Cancel*");
    EXPECT_TRUE(journal().inputs.empty());
}

TEST_F(EntityPromptTest, ASelectionPromptIgnoresPointsValuesAndDrawingAids) {
    start(PromptKind::Selection);
    runner().submit(pointInput(5, 0));
    runner().submit(ValueInput{2});
    runner().submit(selectionInput({a()}));
    runner().submit(objectInput(a(), 5, 0));
    runner().pointerMoved({9, 1});

    EXPECT_TRUE(journal().inputs.empty());
    EXPECT_TRUE(journal().pointerPositions.empty());
    EXPECT_TRUE(runner().selection().isEmpty());
    EXPECT_EQ(runner().activeSnap(), std::nullopt);
    EXPECT_FALSE(runner().acceptsText());
}

// The description check knows the new kinds (docs/adr/0032, point 5): Real
// describes a Number prompt.
TEST(PromptKindDescriptions, NewKindsMatchTheirValueTypes) {
    const auto compatible = [](PromptKind kind, ValueType value) {
        return matches(PromptDescription{"q", "Q:", value, {}, false}, Prompt{"Q:", {}, kind});
    };
    const std::vector<ValueType> all{ValueType::Point,   ValueType::Distance,  ValueType::Angle,
                                     ValueType::Integer, ValueType::Real,      ValueType::Text,
                                     ValueType::Name,    ValueType::Color,     ValueType::Keyword,
                                     ValueType::Object,  ValueType::Selection, ValueType::FileOpen,
                                     ValueType::FileSave};
    for (const ValueType value : all) {
        const auto index = static_cast<int>(value);
        EXPECT_EQ(compatible(PromptKind::Object, value),
                  value == ValueType::Object || value == ValueType::Keyword)
            << index;
        EXPECT_EQ(compatible(PromptKind::Number, value),
                  value == ValueType::Real || value == ValueType::Keyword)
            << index;
        EXPECT_EQ(compatible(PromptKind::Selection, value),
                  value == ValueType::Selection || value == ValueType::Keyword)
            << index;
        EXPECT_EQ(compatible(PromptKind::Text, value),
                  value != ValueType::Point && value != ValueType::Distance &&
                      value != ValueType::Angle && value != ValueType::Object &&
                      value != ValueType::Selection)
            << index;
        EXPECT_EQ(compatible(PromptKind::Name, value), value == ValueType::Name) << index;
    }
}

TEST(PromptKindDescriptions, TheRunnerChecksTheNewKindsAgainstTheirValueType) {
    PromptJournal journal;
    Document document;
    edit::Editor editor{document};
    CommandRegistry registry;
    CommandDescription described = promptDescription();
    described.prompts.front().value = ValueType::Object;
    registry.add(std::move(described),
                 [&journal] { return std::make_unique<FakePromptCommand>(journal); });
    CommandRunner runner{registry, editor};
    std::vector<std::string> reports;
    runner.setDescriptionCheck(
        [&reports](const std::string& report) { reports.push_back(report); });

    journal.kind = PromptKind::Object;
    runner.submitText("PROMPT");
    EXPECT_TRUE(reports.empty());
    runner.submit(CancelInput{});

    journal.kind = PromptKind::Selection;
    runner.submitText("PROMPT");
    ASSERT_EQ(reports.size(), 1U);
    EXPECT_EQ(reports.back(), "PROMPT: undescribed prompt \"Test prompt [Other/Remember]:\"");
    runner.submit(CancelInput{});
}

// --- Description check (docs/adr/0026, point 3) ------------------------------

/// FAKE registered with a description that knows only the start of
/// FakeCommand's question, and a FAKE2 that says the right text with other
/// options.
class DescriptionCheckTest : public testing::Test {
protected:
    DescriptionCheckTest() {
        CommandDescription wrongText = fakeDescription("FAKE", {});
        wrongText.prompts.front().text = "Specify a point or [Close/Fail]:";
        m_registry.add(std::move(wrongText),
                       [this] { return std::make_unique<FakeCommand>(m_journal); });
        CommandDescription wrongKeywords = fakeDescription("FAKE2", {});
        wrongKeywords.prompts.front().keywords = {{"Fail", "F"}, {"Close", "C"}};
        m_registry.add(std::move(wrongKeywords),
                       [this] { return std::make_unique<FakeCommand>(m_journal); });
        m_runner.setDescriptionCheck(
            [this](const std::string& message) { m_reports.push_back(message); });
    }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] const std::vector<std::string>& reports() const { return m_reports; }

private:
    Document m_document;
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    Journal m_journal;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_reports;
};

TEST_F(DescriptionCheckTest, AnUndescribedPromptCallsTheCheckAtStartAndAfterEachInput) {
    runner().submitText("FAKE");
    ASSERT_EQ(reports().size(), 1U);
    EXPECT_EQ(reports().back(), "FAKE: undescribed prompt \"Specify point or [Close/Fail]:\"");

    runner().submit(pointInput(1, 2));
    EXPECT_EQ(reports().size(), 2U);
    runner().submitText("C");  // the command ends: no prompt to check
    EXPECT_FALSE(runner().isActive());
    EXPECT_EQ(reports().size(), 2U);
}

TEST_F(DescriptionCheckTest, KeywordsInAnotherOrderAreUndescribed) {
    runner().submitText("fake2");
    ASSERT_EQ(reports().size(), 1U);
    EXPECT_EQ(reports().back(), "FAKE2: undescribed prompt \"Specify point or [Close/Fail]:\"");
    runner().submit(CancelInput{});
}

TEST_F(DescriptionCheckTest, TheRunnerPromptsAreNotChecked) {
    runner().submitText("");  // Enter with no command
    runner().submit(CancelInput{});
    EXPECT_EQ(runner().promptText(), "Command:");
    EXPECT_TRUE(reports().empty());
}

TEST_F(DescriptionCheckTest, AnEmptyCheckTurnsTheCheckOff) {
    runner().setDescriptionCheck({});
    runner().submitText("FAKE");
    runner().submit(pointInput(1, 2));
    runner().submit(CancelInput{});
    EXPECT_TRUE(reports().empty());
}

TEST_F(CommandRunnerTest, DescribedPromptsPassTheDefaultCheck) {
    // The default check aborts: reaching the end is the test.
    runner().submitText("FAKE");
    runner().submit(pointInput(1, 2));
    runner().submitText("C");
    EXPECT_FALSE(runner().isActive());
}

TEST(DescriptionCheckDeathTest, TheDefaultCheckAborts) {
    Journal journal;
    Document document;
    edit::Editor editor{document};
    CommandRegistry registry;
    registry.add({"FAKE", {}, "Asks nothing it describes.", false, {}},
                 [&journal] { return std::make_unique<FakeCommand>(journal); });
    CommandRunner runner{registry, editor};
    EXPECT_DEATH(runner.submitText("FAKE"), "FAKE: undescribed prompt");
}

// --- The view for the commands (docs/tappe/0.8.6/PT4-vista-comandi.md) ---------

/// Remembers the last view set.
class FakeViewHost final : public ViewHost {
public:
    [[nodiscard]] ViewArea view() const override { return m_view; }

    void setView(const Vec2& center, double unitsPerPixel) override {
        m_view.center = center;
        m_view.unitsPerPixel = unitsPerPixel;
    }

    bool restorePreviousView() override { return false; }

    void redraw() override {}

private:
    ViewArea m_view;
};

TEST(ViewHostTest, CommandsSeeTheViewAlsoAfterANewDocumentFile) {
    Document document;
    edit::Editor editor{document};
    CommandRegistry registry;
    registerViewTestCommand(registry);
    CommandRunner runner{registry, editor};
    std::vector<std::string> messages;
    runner.setMessageSink([&messages](std::string text) { messages.push_back(std::move(text)); });

    // A runner alone has no view.
    runner.submitText("TESTVIEW");
    runner.submitText("1,2");
    EXPECT_EQ(messages, std::vector<std::string>{"No view."});

    FakeViewHost view;
    runner.setViewHost(&view);
    runner.submitText("TESTVIEW");
    runner.submitText("1,2");
    EXPECT_EQ(view.view().center, (Vec2{1.0, 2.0}));

    edit::DocumentFile file;
    runner.setDocumentFile(&file);
    runner.submitText("TESTVIEW");
    runner.submitText("3,4");
    EXPECT_EQ(view.view().center, (Vec2{3.0, 4.0}));
    EXPECT_EQ(messages.size(), 1U);
}

TEST(PreviousViewsTest, KeepsTheLastTen) {
    PreviousViews views;
    EXPECT_FALSE(views.takeLast().has_value());
    for (int index = 0; index < 11; ++index) {
        views.keep({{static_cast<double>(index), 0.0}, 1.0});
    }
    for (int index = 10; index >= 1; --index) {
        const std::optional<ViewArea> view = views.takeLast();
        if (!view) {
            ADD_FAILURE() << "no view left at " << index;
            return;
        }
        EXPECT_EQ(view->center.x, static_cast<double>(index));
    }
    EXPECT_FALSE(views.takeLast().has_value());
}

// --- Snap to the grid (docs/adr/0055, point 4) ---------------------------------

/// The built-in commands on a drawing with the line (0,5)-(10,5), the snap
/// to the grid on with the spacing 10 and object snap off, unless a test
/// changes them (docs/tappe/0.8.1/PT28-griglia-cmd.md, point 2).
class GridSnapTest : public testing::Test {
protected:
    GridSnapTest() {
        registerBuiltinCommands(m_registry);
        m_editor.beginTransaction("Line");
        m_editor.add(core::Line{{0, 5}, {10, 5}});
        m_editor.commit();
        core::GridSettings grid = m_document.grid();
        grid.snapOn = true;
        m_editor.tables().setGrid(grid);
        setModes(core::SnapModes{false, false, false, false, false});
        m_runner.setMessageSink(
            [this](std::string text) { m_messages.push_back(std::move(text)); });
    }

    [[nodiscard]] CommandRunner& runner() { return m_runner; }

    [[nodiscard]] const std::vector<std::string>& messages() const { return m_messages; }

    void setGrid(Vec2 unit, Vec2 base) {
        core::GridSettings grid = m_document.grid();
        grid.snapUnit = unit;
        grid.snapBase = base;
        m_editor.tables().setGrid(grid);
    }

    void setModes(const core::SnapModes& modes) {
        DrawingAids aids = m_runner.drawingAids();
        aids.snapModes = modes;
        m_runner.setDrawingAids(aids);
    }

    void setAids(bool ortho, bool polar, bool tracking) {
        DrawingAids aids = m_runner.drawingAids();
        aids.ortho = ortho;
        aids.polar = polar;
        aids.tracking = tracking;
        m_runner.setDrawingAids(aids);
    }

    /// The end of the preview of LINE, if it shows one.
    [[nodiscard]] std::optional<Vec2> previewEnd() const {
        const std::span<const Entity> preview = m_runner.preview();
        if (preview.size() != 1) {
            return std::nullopt;
        }
        return std::get<core::Line>(preview.front()).end;
    }

    /// The segments the LINE commands drew, after the line of the fixture.
    [[nodiscard]] std::vector<core::Line> drawn() const {
        std::vector<core::Line> lines;
        for (const core::EntityRecord& record : m_document.entities()) {
            lines.push_back(std::get<core::Line>(record.entity));
        }
        lines.erase(lines.begin());
        return lines;
    }

private:
    Document m_document{Document::newDrawing()};
    edit::Editor m_editor{m_document};
    CommandRegistry m_registry;
    CommandRunner m_runner{m_registry, m_editor};
    std::vector<std::string> m_messages;
};

TEST_F(GridSnapTest, ClickAndPreviewGoToTheNodeAndATypedPointStays) {
    setGrid({2.5, 5}, {3, 4});
    runner().submitText("LINE");
    runner().pointerMoved({-1.2, 0.3});
    runner().click({-1.2, 0.3}, PickAction::Add);  // a negative node
    runner().pointerMoved({4.25, 6.5});            // half way: away from the base
    EXPECT_EQ(previewEnd(), (Vec2{5.5, 9}));
    EXPECT_EQ(runner().clickPoint({4.25, 6.5}), (Vec2{5.5, 9}));
    runner().click({4.25, 6.5}, PickAction::Add);
    runner().submitText("-1.2,0.3");
    runner().submitText("");
    const std::vector<core::Line> lines = drawn();
    ASSERT_EQ(lines.size(), 2U);
    EXPECT_EQ(lines[0].start, (Vec2{-2, -1}));
    EXPECT_EQ(lines[0].end, (Vec2{5.5, 9}));
    EXPECT_EQ(lines[1].end, (Vec2{-1.2, 0.3}));
}

TEST_F(GridSnapTest, WithTheSnapOffThePointsStay) {
    runner().submitText("SNAPMODE");
    runner().submitText("0");
    runner().submitText("LINE");
    runner().click({-1.2, 0.3}, PickAction::Add);
    runner().pointerMoved({4.25, 6.5});
    EXPECT_EQ(previewEnd(), (Vec2{4.25, 6.5}));
}

TEST_F(GridSnapTest, AnObjectSnapFoundWinsOverTheGrid) {
    setModes(core::SnapModes{});
    runner().submitText("LINE");
    runner().click({10.2, 5.1}, PickAction::Add);  // the endpoint, not the node (10,10)
    runner().pointerMoved({29, 19});               // no snap: the node
    EXPECT_EQ(previewEnd(), (Vec2{30, 20}));
    EXPECT_EQ(drawn().size(), 0U);
    runner().click({29, 19}, PickAction::Add);
    ASSERT_EQ(drawn().size(), 1U);
    EXPECT_EQ(drawn()[0].start, (Vec2{10, 5}));
    EXPECT_EQ(drawn()[0].end, (Vec2{30, 20}));
}

TEST_F(GridSnapTest, OrthoTakesTheNodeAlongItsDirectionAndTheBaseAcross) {
    setAids(true, false, false);
    runner().submitText("LINE");
    runner().submitText("1,2");
    runner().pointerMoved({19, 4});  // node (20,0)
    EXPECT_EQ(previewEnd(), (Vec2{20, 2}));
    runner().click({19, 4}, PickAction::Add);
    ASSERT_EQ(drawn().size(), 1U);
    EXPECT_EQ(drawn()[0].end, (Vec2{20, 2}));
}

TEST_F(GridSnapTest, PolarProjectsTheNode) {
    setAids(false, true, false);
    runner().submitText("LINE");
    runner().submitText("1,2");
    // Node (20,10), 8 from the ray at 0 degrees, within the aperture of 10;
    // the pointer itself would give (19,2).
    runner().pointerMoved({19, 9});
    EXPECT_EQ(previewEnd(), (Vec2{20, 2}));
    const std::optional<CommandRunner::PolarTracking> polar = runner().activePolar();
    const std::optional<Vec2> polarPoint =
        polar ? std::optional<Vec2>{polar->point} : std::optional<Vec2>{};
    EXPECT_EQ(polarPoint, (std::optional<Vec2>{Vec2{20, 2}}));
    runner().click({19, 9}, PickAction::Add);
    ASSERT_EQ(drawn().size(), 1U);
    EXPECT_EQ(drawn()[0].end, (Vec2{20, 2}));
}

TEST_F(GridSnapTest, OnePointForClickPreviewAndTracking) {
    // Aperture 1; the point (10,5) acquired gives the guides y=5 and x=10.
    runner().setPixelSize(0.1);
    setAids(false, false, true);
    setModes(core::SnapModes{true, false, false, false, false});
    runner().submitText("LINE");
    runner().submitText("20,20");
    runner().pointerHeld({10, 5});
    ASSERT_EQ(runner().tracking().acquired, (std::vector<Vec2>{{10, 5}}));
    setModes(core::SnapModes{false, false, false, false, false});
    // The pointer is 0.1 from the guide y=5, its node (0,0) is 5 from it:
    // no guide catches, and the guides stay where they are.
    runner().pointerMoved({4.9, 4.9});
    EXPECT_EQ(runner().tracking().guide, CommandRunner::TrackingState::Guide::None);
    EXPECT_FALSE(runner().tracking().guidePoint);
    EXPECT_EQ(previewEnd(), (Vec2{0, 0}));
    EXPECT_EQ(runner().clickPoint({4.9, 4.9}), (Vec2{0, 0}));
    // A node on the guide: the guide gives it.
    runner().pointerMoved({19.6, 5.2});  // node (20,10): 5 from y=5
    EXPECT_EQ(runner().tracking().guide, CommandRunner::TrackingState::Guide::None);
    runner().pointerMoved({10.4, 1});  // node (10,0), on x=10
    EXPECT_EQ(runner().tracking().guide, CommandRunner::TrackingState::Guide::Vertical);
    EXPECT_EQ(previewEnd(), (Vec2{10, 0}));
    runner().click({4.9, 4.9}, PickAction::Add);
    ASSERT_EQ(drawn().size(), 1U);
    EXPECT_EQ(drawn()[0].end, (Vec2{0, 0}));
}

}  // namespace
}  // namespace tg::cmd
