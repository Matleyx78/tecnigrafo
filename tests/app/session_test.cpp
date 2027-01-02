// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// One session per document and the contract of activation
// (docs/adr/0041, point 2; docs/tappe/0.7.5/P28).

#include "action_registry.hpp"
#include "cad_view.hpp"
#include "command_line.hpp"
#include "document_session.hpp"
#include "dynamic_input_box.hpp"
#include "input_events.hpp"
#include "layer_panel.hpp"
#include "main_window.hpp"
#include "properties_panel.hpp"
#include "property_grid.hpp"
#include "tg/cmd/view_host.hpp"
#include "tg/core/layer.hpp"
#include "tg/core/line.hpp"
#include "theme.hpp"

#include <QAbstractItemModel>
#include <QAction>
#include <QApplication>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPersistentModelIndex>
#include <QPoint>
#include <QPointF>
#include <QSettings>
#include <QStatusBar>
#include <QString>
#include <QStringList>
#include <QTableView>
#include <QTemporaryDir>
#include <QTest>
#include <QWheelEvent>
#include <gtest/gtest.h>

#include <string>
#include <variant>
#include <vector>

namespace tg::app {
namespace {

/// Coordinates typed and computed here are exact or nearly so.
constexpr double kTolerance = 1e-9;

/// A drawing with a layer "Walls" and a line from (-50, -50) to (50, 50).
core::Document wallsDrawing() {
    core::Document document = core::Document::newDrawing();
    core::Layer walls;
    walls.name = "Walls";
    walls.linetype = document.continuousLinetype();
    document.addLayer(walls);
    core::Line line;
    line.start = {-50.0, -50.0};
    line.end = {50.0, 50.0};
    document.add(line);
    return document;
}

/// A drawing far from the origin: a line from (1000, 1000) to (1100, 1100).
core::Document farDrawing() {
    core::Document document = core::Document::newDrawing();
    core::Line line;
    line.start = {1000.0, 1000.0};
    line.end = {1100.0, 1100.0};
    document.add(line);
    return document;
}

class SessionTest : public testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(m_directory.isValid());
        QCoreApplication::setOrganizationName(QStringLiteral("TecnigrafoP28Test"));
        QCoreApplication::setApplicationName(QStringLiteral("Session"));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_directory.path());
        m_window.show();
        m_window.activateWindow();
        ASSERT_TRUE(QTest::qWaitForWindowActive(&m_window));
        view()->setView({0, 0}, 1.0);
        ASSERT_NE(m_window.activeSession(), nullptr);
        m_first = m_window.activeSession();
    }

    void TearDown() override {
        // Destruction avoids the save prompt of close() for modified drawings.
        QSettings::setDefaultFormat(m_format);
        QCoreApplication::setOrganizationName(m_organization);
        QCoreApplication::setApplicationName(m_application);
        applyTheme(*qobject_cast<QApplication*>(QApplication::instance()), Theme::Light);
    }

    [[nodiscard]] MainWindow& window() { return m_window; }

    /// The session the window opened with.
    [[nodiscard]] DocumentSession& first() const { return *m_first; }

    [[nodiscard]] CadView* view() const { return m_window.view(); }

    [[nodiscard]] QLineEdit* input() const {
        return m_window.commandLine()->findChild<QLineEdit*>(QStringLiteral("input"));
    }

    [[nodiscard]] LayerPanel* layers() const {
        return m_window.findChild<LayerPanel*>(QStringLiteral("layerPanel"));
    }

    [[nodiscard]] PropertiesPanel* properties() const {
        return m_window.findChild<PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    }

    [[nodiscard]] DynamicInputBox* box() const { return view()->dynamicInputBox(); }

    [[nodiscard]] QLineEdit* field(int index) const {
        return box()->findChild<QLineEdit*>(QStringLiteral("dynamicField%1").arg(index));
    }

    /// `text` typed in the command line, then Enter.
    void enter(const std::string& text) const {
        events::type(input(), text);
        events::press(input(), Qt::Key_Return);
    }

    /// A LINE from `from` to `to`, ended with Enter.
    void line(const std::string& from, const std::string& to) const {
        enter("LINE");
        enter(from);
        enter(to);
        enter("");
    }

    /// A step of the wheel towards the drawing, with the pointer at `position`.
    void wheel(QPointF position) const {
        QWheelEvent event(position, view()->mapToGlobal(position), {}, {0, 120}, Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(view(), &event);
    }

    /// A drag with the middle button, in two steps.
    void drag() const {
        const auto send = [this](QEvent::Type type, QPointF position, Qt::MouseButton button,
                                 Qt::MouseButtons buttons) {
            QMouseEvent event(type, position, view()->mapToGlobal(position), button, buttons,
                              Qt::NoModifier);
            QCoreApplication::sendEvent(view(), &event);
        };
        send(QEvent::MouseButtonPress, {50.0, 50.0}, Qt::MiddleButton, Qt::MiddleButton);
        send(QEvent::MouseMove, {60.0, 55.0}, Qt::NoButton, Qt::MiddleButton);
        send(QEvent::MouseMove, {70.0, 65.0}, Qt::NoButton, Qt::MiddleButton);
        send(QEvent::MouseButtonRelease, {70.0, 65.0}, Qt::MiddleButton, Qt::NoButton);
    }

    /// The names of the layers the panel's table shows.
    [[nodiscard]] QStringList layerNames() const {
        const auto* table = layers()->findChild<QTableView*>(QStringLiteral("layerTable"));
        const QAbstractItemModel* model = table->model();
        QStringList names;
        for (int row = 0; row < model->rowCount(); ++row) {
            names.append(model->index(row, static_cast<int>(LayerColumn::Name)).data().toString());
        }
        return names;
    }

    [[nodiscard]] QImage picture() const { return view()->grab().toImage(); }

    /// The coordinates the status bar shows.
    [[nodiscard]] QString cursorText() const {
        for (const QLabel* label : m_window.statusBar()->findChildren<QLabel*>()) {
            if (label->text().startsWith(QStringLiteral("X:"))) {
                return label->text();
            }
        }
        return {};
    }

    /// The text the status bar shows for the point under `screen` in the
    /// view as it is now, as MainWindow writes it.
    [[nodiscard]] QString cursorTextAt(QPoint screen) const {
        constexpr int kDecimals = 4;
        const core::Vec2 world = view()->viewport().screenToWorld(
            {static_cast<double>(screen.x()), static_cast<double>(screen.y())});
        return QStringLiteral("X: %1   Y: %2")
            .arg(world.x, 0, 'f', kDecimals)
            .arg(world.y, 0, 'f', kDecimals);
    }

private:
    QTemporaryDir m_directory;
    QString m_organization{QCoreApplication::organizationName()};
    QString m_application{QCoreApplication::applicationName()};
    QSettings::Format m_format{QSettings::defaultFormat()};
    MainWindow m_window{MainWindow::InitialDrawing::Empty};
    DocumentSession* m_first{nullptr};
};

TEST_F(SessionTest, TheWindowOpensWithOneActiveDrawingSession) {
    ASSERT_EQ(window().sessions().size(), 1U);
    EXPECT_EQ(window().sessions().front().get(), &first());
    EXPECT_EQ(first().documentType(), QString::fromLatin1(DocumentSession::kDrawingType));
    EXPECT_EQ(&window().document(), &first().document());
    EXPECT_EQ(&window().editor(), &first().editor());
    EXPECT_EQ(&window().runner(), &first().runner());
    EXPECT_EQ(view()->session(), &first());
    EXPECT_EQ(window().commandLine()->session(), &first());
    EXPECT_EQ(layers()->session(), &first());
    EXPECT_EQ(properties()->session(), &first());
}

TEST_F(SessionTest, ActivateShowsTheOtherDocumentInTheViewAndThePanels) {
    const QImage empty = picture();
    DocumentSession& second = window().openSession(wallsDrawing());
    EXPECT_EQ(window().activeSession(), &first());
    ASSERT_EQ(layerNames(), QStringList{QStringLiteral("0")});

    window().activate(second);
    EXPECT_EQ(window().activeSession(), &second);
    EXPECT_EQ(&window().document(), &second.document());
    EXPECT_EQ(view()->session(), &second);
    // Never shown before: the view fits its drawing, so its line shows.
    EXPECT_NE(picture(), empty);
    EXPECT_EQ(layerNames(), (QStringList{QStringLiteral("0"), QStringLiteral("Walls")}));
    EXPECT_EQ(&layers()->document(), &second.document());
    EXPECT_EQ(&properties()->document(), &second.document());
    EXPECT_TRUE(window().windowTitle().startsWith(QStringLiteral("Drawing1.cadx")));

    window().activate(first());
    EXPECT_EQ(picture(), empty);
    EXPECT_EQ(layerNames(), QStringList{QStringLiteral("0")});
    EXPECT_EQ(&properties()->document(), &first().document());
}

TEST_F(SessionTest, TheViewOfASessionComesBackWithIt) {
    DocumentSession& second = window().openSession(wallsDrawing());
    window().activate(second);
    view()->setView({7.0, 3.0}, 0.25);
    window().activate(first());
    EXPECT_EQ(view()->viewport().center(), (core::Vec2{0.0, 0.0}));
    EXPECT_DOUBLE_EQ(view()->viewport().scale(), 1.0);
    window().activate(second);
    EXPECT_EQ(view()->viewport().center(), (core::Vec2{7.0, 3.0}));
    EXPECT_DOUBLE_EQ(view()->viewport().scale(), 4.0);
}

TEST_F(SessionTest, ThePreviousViewsOfASessionComeBackWithIt) {
    view()->setView({1.0, 0.0}, 2.0);
    DocumentSession& second = window().openSession(wallsDrawing());
    window().activate(second);
    // Fitted to its drawing, which is not a change to take back.
    EXPECT_FALSE(view()->restorePreviousView());
    const core::Vec2 fitted = view()->viewport().center();
    view()->setView({7.0, 3.0}, 0.25);

    window().activate(first());
    EXPECT_EQ(view()->view().center, (core::Vec2{1.0, 0.0}));
    EXPECT_EQ(view()->view().unitsPerPixel, 2.0);
    EXPECT_TRUE(view()->restorePreviousView());
    EXPECT_EQ(view()->view().center, (core::Vec2{0.0, 0.0}));
    EXPECT_EQ(first().runner().pixelSize(), 1.0);

    window().activate(second);
    EXPECT_EQ(view()->view().center, (core::Vec2{7.0, 3.0}));
    EXPECT_TRUE(view()->restorePreviousView());
    EXPECT_EQ(view()->view().center, fitted);
    EXPECT_FALSE(view()->restorePreviousView());
}

TEST_F(SessionTest, TenPreviousViewsThenNone) {
    for (int change = 1; change <= 11; ++change) {
        view()->setView({static_cast<double>(change), 0.0}, 1.0);
    }
    for (int back = 10; back >= 1; --back) {
        EXPECT_TRUE(view()->restorePreviousView());
        EXPECT_EQ(view()->view().center, (core::Vec2{static_cast<double>(back), 0.0}));
    }
    EXPECT_FALSE(view()->restorePreviousView());
    EXPECT_EQ(view()->view().center, (core::Vec2{1.0, 0.0}));
}

TEST_F(SessionTest, AMouseGestureIsOnePreviousView) {
    view()->setView({5.0, 5.0}, 1.0);
    const auto expectBackAt = [this](const core::Vec2& center, double unitsPerPixel) {
        EXPECT_TRUE(view()->restorePreviousView());
        EXPECT_NEAR(core::distance(view()->view().center, center), 0.0, kTolerance);
        EXPECT_NEAR(view()->view().unitsPerPixel, unitsPerPixel, kTolerance);
    };
    // Three steps of the wheel, then two drags of two steps each.
    for (int step = 0; step < 3; ++step) {
        wheel({30.0, 40.0});
    }
    const cmd::ViewArea zoomed = view()->view();
    drag();
    const cmd::ViewArea dragged = view()->view();
    EXPECT_NE(dragged.center, zoomed.center);
    drag();
    expectBackAt(dragged.center, dragged.unitsPerPixel);
    expectBackAt(zoomed.center, zoomed.unitsPerPixel);
    expectBackAt({5.0, 5.0}, 1.0);

    // A middle click without moving changes nothing, and Zoom Extents of an
    // empty drawing neither.
    events::click(view(), Qt::MiddleButton, {50, 50});
    view()->zoomExtents();
    expectBackAt({0.0, 0.0}, 1.0);

    // Zoom Extents of a drawing is a change, and the wheel after it another.
    line("0,0", "10,10");
    view()->zoomExtents();
    const cmd::ViewArea extents = view()->view();
    wheel({30.0, 40.0});
    expectBackAt(extents.center, extents.unitsPerPixel);
    expectBackAt({0.0, 0.0}, 1.0);
}

TEST_F(SessionTest, TheFirstFitOfADrawingIsNotAPreviousView) {
    // Its session is active before the view is shown, which fits the drawing.
    MainWindow sample(MainWindow::InitialDrawing::Sample);
    const core::Vec2 before = sample.view()->viewport().center();
    sample.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&sample));
    const core::Vec2 fitted = sample.view()->viewport().center();
    ASSERT_NE(fitted, before);
    EXPECT_FALSE(sample.view()->restorePreviousView());
    EXPECT_EQ(sample.view()->viewport().center(), fitted);

    // The fitted view is the oldest to go back to.
    sample.view()->setView({1.0, 2.0}, 3.0);
    EXPECT_TRUE(sample.view()->restorePreviousView());
    EXPECT_EQ(sample.view()->viewport().center(), fitted);
    EXPECT_FALSE(sample.view()->restorePreviousView());
}

TEST_F(SessionTest, ADistanceTypedAfterAChangeOfTheViewFollowsTheMouseThatStayed) {
    window().setPolar(false);
    const QPoint pointer(20, 30);
    const auto underTheMouse = [this, pointer] {
        return view()->viewport().screenToWorld(
            {static_cast<double>(pointer.x()), static_cast<double>(pointer.y())});
    };
    // A LINE from 0,0 with a typed distance of 10 goes towards `mouse`.
    const auto expectLineTowards = [this](const core::Vec2& mouse) {
        line("0,0", "10");
        const auto made = std::get<core::Line>(first().document().entities().back().entity);
        EXPECT_NEAR(core::distance(made.end, mouse * (10.0 / mouse.length())), 0.0, kTolerance);
    };
    events::move(view(), pointer);
    const core::Vec2 before = underTheMouse();
    expectLineTowards(before);

    // The mouse does not move: what is under it does, and the status bar
    // shows the same point.
    view()->setView({2000.0, -500.0}, 2.0);
    const core::Vec2 after = underTheMouse();
    ASSERT_GT(core::distance(after, before), 1000.0);
    EXPECT_EQ(cursorText(), cursorTextAt(pointer));
    expectLineTowards(after);

    ASSERT_TRUE(view()->restorePreviousView());
    EXPECT_EQ(cursorText(), cursorTextAt(pointer));
    expectLineTowards(before);

    // Zoom Extents changes the view too.
    line("0,0", "3000,2000");
    view()->zoomExtents();
    const core::Vec2 fitted = underTheMouse();
    ASSERT_GT(core::distance(fitted, before), 1000.0);
    EXPECT_EQ(cursorText(), cursorTextAt(pointer));
    expectLineTowards(fitted);
}

TEST_F(SessionTest, TheViewIsNotAChangeOfTheDrawing) {
    cmd::ViewHost& host = *view();
    host.setView({7.0, 3.0}, 0.25);
    const cmd::ViewArea area = host.view();
    EXPECT_EQ(area.widthPixels, static_cast<double>(view()->width()));
    EXPECT_EQ(area.heightPixels, static_cast<double>(view()->height()));
    EXPECT_FALSE(first().editor().canUndo());
    EXPECT_FALSE(first().editor().isModified());
}

TEST_F(SessionTest, TheStatusBarShowsTheCoordinatesOfADrawingShownForTheFirstTime) {
    const QPoint pointer(20, 30);
    events::move(view(), pointer);
    const QString before = cursorText();
    ASSERT_EQ(before, cursorTextAt(pointer));
    DocumentSession& far = window().openSession(farDrawing());
    // The pointer does not move: the drawing under it changes.
    window().activate(far);
    EXPECT_EQ(cursorText(), cursorTextAt(pointer));
    EXPECT_NE(cursorText(), before);
    window().activate(first());
    EXPECT_EQ(cursorText(), before);
}

TEST_F(SessionTest, UndoActsOnTheActiveSessionOnly) {
    line("0,0", "10,0");
    DocumentSession& second = window().openSession();
    window().activate(second);
    line("0,0", "0,10");
    line("0,0", "5,5");
    ASSERT_EQ(first().document().entityCount(), 1U);
    ASSERT_EQ(second.document().entityCount(), 2U);

    enter("U");
    EXPECT_EQ(second.document().entityCount(), 1U);
    EXPECT_EQ(first().document().entityCount(), 1U);
    EXPECT_TRUE(first().editor().canUndo());

    // The Edit menu's Undo follows the active session too.
    QAction* undo = window().actionRegistry().action(QStringLiteral("edit.undo"));
    window().activate(first());
    ASSERT_TRUE(undo->isEnabled());
    undo->trigger();
    EXPECT_TRUE(first().document().isEmpty());
    EXPECT_EQ(second.document().entityCount(), 1U);
    EXPECT_FALSE(undo->isEnabled());
    window().activate(second);
    EXPECT_TRUE(undo->isEnabled());
}

TEST_F(SessionTest, ACommandLeftHalfwayResumesWhenItsSessionIsActiveAgain) {
    enter("LINE");
    enter("0,0");
    ASSERT_TRUE(first().runner().isActive());
    DocumentSession& second = window().openSession();
    window().activate(second);
    EXPECT_FALSE(window().runner().isActive());
    // The other session works meanwhile.
    line("1,1", "2,2");
    EXPECT_EQ(second.document().entityCount(), 1U);
    EXPECT_TRUE(first().document().isEmpty());

    window().activate(first());
    ASSERT_TRUE(window().runner().isActive());
    enter("10,0");
    enter("");
    EXPECT_FALSE(window().runner().isActive());
    ASSERT_EQ(first().document().entityCount(), 1U);
    const auto made = std::get<core::Line>(first().document().entities().front().entity);
    EXPECT_EQ(made.start, (core::Vec2{0.0, 0.0}));
    EXPECT_EQ(made.end, (core::Vec2{10.0, 0.0}));
    EXPECT_EQ(second.document().entityCount(), 1U);
}

TEST_F(SessionTest, TextTypedAndNotSentStaysInItsSession) {
    enter("LINE");
    enter("0,0");
    events::type(input(), "10,20");
    DocumentSession& second = window().openSession();
    window().activate(second);
    EXPECT_TRUE(input()->text().isEmpty());
    // Enter in the other session hands nothing to the LINE of the first.
    events::press(input(), Qt::Key_Return);
    EXPECT_TRUE(first().document().isEmpty());
    EXPECT_TRUE(first().runner().isActive());
    EXPECT_TRUE(second.document().isEmpty());

    window().activate(first());
    EXPECT_EQ(input()->text(), QStringLiteral("10,20"));
    events::press(input(), Qt::Key_Return);
    ASSERT_EQ(first().document().entityCount(), 1U);
    const auto made = std::get<core::Line>(first().document().entities().front().entity);
    EXPECT_EQ(made.end, (core::Vec2{10.0, 20.0}));
    EXPECT_TRUE(second.document().isEmpty());
}

TEST_F(SessionTest, ValuesTypedInTheDynamicInputComeBackInTheirFields) {
    ASSERT_TRUE(window().actionRegistry().action(QStringLiteral("aids.dynmode"))->isChecked());
    enter("LINE");
    enter("0,0");
    ASSERT_TRUE(box()->isVisible());
    ASSERT_EQ(field(0)->accessibleName(), QStringLiteral("Length"));
    events::type(view(), "5");
    events::press(view(), Qt::Key_Tab);
    events::type(view(), "9");
    ASSERT_EQ(field(0)->text(), QStringLiteral("5"));
    ASSERT_EQ(field(1)->text(), QStringLiteral("9"));

    DocumentSession& second = window().openSession();
    window().activate(second);
    EXPECT_FALSE(box()->isVisible());
    // Enter in the other session hands nothing to the LINE of the first.
    events::press(view(), Qt::Key_Return);
    EXPECT_TRUE(first().document().isEmpty());
    EXPECT_TRUE(first().runner().isActive());

    window().activate(first());
    ASSERT_TRUE(box()->isVisible());
    EXPECT_EQ(field(0)->text(), QStringLiteral("5"));
    EXPECT_EQ(field(1)->text(), QStringLiteral("9"));
    // The angle is still the active field: a digit goes on there.
    events::type(view(), "0");
    EXPECT_EQ(field(1)->text(), QStringLiteral("90"));
    events::press(view(), Qt::Key_Return);
    ASSERT_EQ(first().document().entityCount(), 1U);
    const auto made = std::get<core::Line>(first().document().entities().front().entity);
    EXPECT_NEAR(made.end.x, 0.0, kTolerance);
    EXPECT_NEAR(made.end.y, 5.0, kTolerance);
    EXPECT_TRUE(second.document().isEmpty());
}

TEST_F(SessionTest, ClosingAnInactiveSessionLeavesNothingPointingAtIt) {
    DocumentSession* const second = &window().openSession(wallsDrawing());
    window().activate(*second);
    view()->setView({1.0, 1.0}, 0.5);
    enter("LINE");
    enter("0,0");
    events::type(input(), "3,3");
    window().activate(first());
    window().closeSession(*second);
    ASSERT_EQ(window().sessions().size(), 1U);
    EXPECT_EQ(window().activeSession(), &first());

    // Everything that followed the closed session works on the active one.
    line("0,0", "10,0");
    enter("U");
    line("0,0", "0,10");
    EXPECT_EQ(first().document().entityCount(), 1U);
    EXPECT_EQ(layerNames(), QStringList{QStringLiteral("0")});
    properties()->refresh();
    layers()->refresh();
    EXPECT_FALSE(picture().isNull());
    EXPECT_TRUE(input()->text().isEmpty());
}

TEST_F(SessionTest, ThePanelsLetAClosedSessionGoAtOnce) {
    DocumentSession& second = window().openSession(wallsDrawing());
    window().activate(second);
    const core::EntityId id = second.document().entities().front().id;
    ASSERT_TRUE(second.runner().replaceSelection(std::vector<core::EntityId>{id}));
    properties()->refresh();
    // Indexes kept across the change, as a view or a delegate may keep them.
    const QPersistentModelIndex layerCell(properties()->grid().valueIndex(PropertyField::Layer));
    ASSERT_EQ(layerCell.data().toString(), QStringLiteral("0"));
    const auto* table = layers()->findChild<QTableView*>(QStringLiteral("layerTable"));
    const QPersistentModelIndex layerRow(
        table->model()->index(1, static_cast<int>(LayerColumn::Name)));
    ASSERT_EQ(layerRow.data().toString(), QStringLiteral("Walls"));

    // No event is processed between the two: nothing deferred may still
    // read the closed document (the sanitizers of the CI check it).
    window().activate(first());
    window().closeSession(second);
    EXPECT_FALSE(layerCell.isValid());
    EXPECT_FALSE(layerCell.data().isValid());
    EXPECT_FALSE(layerRow.isValid());
    EXPECT_FALSE(layerRow.data().isValid());
    EXPECT_EQ(properties()->grid().valueIndex(PropertyField::Layer).data().toString(),
              QStringLiteral("0"));
}

TEST_F(SessionTest, ClosingTheActiveSessionActivatesAnother) {
    DocumentSession& second = window().openSession(wallsDrawing());
    window().activate(second);
    window().closeSession(second);
    EXPECT_EQ(window().activeSession(), &first());
    EXPECT_EQ(view()->session(), &first());
    EXPECT_EQ(layerNames(), QStringList{QStringLiteral("0")});

    window().closeSession(first());
    EXPECT_EQ(window().activeSession(), nullptr);
    EXPECT_TRUE(window().sessions().empty());
    EXPECT_EQ(view()->session(), nullptr);
    EXPECT_EQ(layers()->session(), nullptr);
    EXPECT_EQ(properties()->session(), nullptr);
    EXPECT_FALSE(input()->isEnabled());
    EXPECT_TRUE(layerNames().isEmpty());
    // Without a session the view paints and takes no input.
    EXPECT_FALSE(picture().isNull());
    events::click(view(), Qt::LeftButton, QPoint(10, 10));
    EXPECT_FALSE(window().actionRegistry().action(QStringLiteral("edit.undo"))->isEnabled());

    window().activate(window().openSession());
    line("0,0", "1,0");
    ASSERT_NE(window().activeSession(), nullptr);
    EXPECT_EQ(window().document().entityCount(), 1U);
}

}  // namespace
}  // namespace tg::app
