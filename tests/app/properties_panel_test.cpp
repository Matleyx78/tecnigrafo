// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "properties_panel.hpp"

#include "action_registry.hpp"
#include "command_line.hpp"
#include "input_events.hpp"
#include "main_window.hpp"
#include "property_grid.hpp"
#include "property_widgets.hpp"
#include "quick_select_dialog.hpp"
#include "tg/cmd/command_registry.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/cmd/quick_select.hpp"
#include "tg/core/entity_properties.hpp"
#include "tg/core/hatch.hpp"
#include "tg/core/math.hpp"
#include "tg/core/spline.hpp"
#include "tg/core/spline_fit.hpp"
#include "tg/edit/editor.hpp"

#include <QAbstractItemView>
#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QLineEdit>
#include <QMetaObject>
#include <QModelIndex>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QToolButton>
#include <QTreeView>
#include <QVariant>
#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace tg::app {
namespace {

using core::EntityId;

const core::Color kRed = core::Color::fromIndex(1);
const core::Color kBlue = core::Color::fromIndex(5);

/// A user's choice in a drop-down list: the setters of the controls emit
/// nothing, only activation does.
void activate(QComboBox& combo, int index) {
    ASSERT_GE(index, 0);
    combo.setCurrentIndex(index);
    ASSERT_TRUE(
        QMetaObject::invokeMethod(&combo, "activated", Qt::DirectConnection, Q_ARG(int, index)));
}

/// Chooses the item of `combo` whose data is `value`.
template <typename Value>
void choose(QComboBox& combo, Value value) {
    activate(combo, combo.findData(QVariant::fromValue(value)));
}

/// The panel on a drawing of its own, with its own editor and runner.
class PropertiesPanelTest : public testing::Test {
protected:
    PropertiesPanelTest()
        : m_document(core::Document::newDrawing()),
          m_editor(m_document),
          m_runner(m_registry, m_editor),
          m_panel(m_editor, m_runner) {}

    [[nodiscard]] PropertiesPanel& panel() { return m_panel; }

    [[nodiscard]] core::Document& document() { return m_document; }

    [[nodiscard]] edit::Editor& editor() { return m_editor; }

    [[nodiscard]] cmd::CommandRunner& runner() { return m_runner; }

    template <typename Widget>
    [[nodiscard]] Widget* child(const char* name) const {
        return m_panel.findChild<Widget*>(QString::fromLatin1(name));
    }

    EntityId add(core::Entity entity) {
        m_editor.beginTransaction("Test");
        const EntityId id = m_editor.add(std::move(entity));
        m_editor.commit();
        return id;
    }

    EntityId addLine(double x) { return add(core::Line{{x, 0.0}, {x + 10.0, 5.0}}); }

    /// Adds `entity` with the extras `extras`, as read from a file.
    EntityId addWithExtras(const core::Entity& entity, const core::EntityExtras& extras) {
        m_editor.beginTransaction("Test");
        const EntityId id = m_editor.add(entity);
        EXPECT_TRUE(m_editor.replace(id, entity, extras));
        m_editor.commit();
        return id;
    }

    [[nodiscard]] const core::EntityRecord& recordOf(EntityId id) {
        const core::EntityRecord* record = m_document.find(id);
        EXPECT_NE(record, nullptr);
        static const core::EntityRecord kNone{};
        return record != nullptr ? *record : kNone;
    }

    /// The value of the own property `name` of the entity `id`.
    [[nodiscard]] core::PropertyValue ownValue(EntityId id, const std::string& name) {
        for (const core::OwnProperty& property : core::ownProperties(m_document, recordOf(id))) {
            if (property.name == name) {
                return property.value;
            }
        }
        ADD_FAILURE() << "no property " << name;
        return {};
    }

    /// A polyline through (x, 0), (x + 40, 0) and (x + 40, 30).
    EntityId addPolyline(double x) {
        core::Polyline polyline;
        polyline.addVertex({x, 0.0});
        polyline.addVertex({x + 40.0, 0.0});
        polyline.addVertex({x + 40.0, 30.0});
        return add(polyline);
    }

    EntityId addSpline(bool withFitPoints) {
        core::Spline spline;
        spline.degree = 3;
        spline.knots = {0, 0, 0, 0, 1, 1, 1, 1};
        spline.controlPoints = {{0, 0}, {3, 4}, {7, 4}, {10, 0}};
        if (withFitPoints) {
            spline.flags |= core::kSplineFitMethod | core::kSplineKnotsChord;
            spline.fitPoints = {{0, 0}, {5, 5}, {10, 0}};
            spline.fitTolerance = 0.0;
        }
        return add(spline);
    }

    [[nodiscard]] QTreeView* grid() const { return child<QTreeView>("propertiesGrid"); }

    /// Opens the editor of the value `field` in its cell, as a click on the
    /// cell does, and returns it.
    template <typename Widget>
    [[nodiscard]] Widget* openEditor(PropertyField field) {
        QTreeView* view = grid();
        EXPECT_NE(view, nullptr);
        if (view == nullptr) {
            return nullptr;
        }
        const QModelIndex index = m_panel.grid().valueIndex(field);
        if (view->indexWidget(index) == nullptr) {
            // A click makes the cell current and opens its editor; a view
            // that is not shown only does the first.
            view->setCurrentIndex(index);
            if (view->indexWidget(index) == nullptr) {
                QAbstractItemView* base = view;
                base->edit(index);
            }
        }
        auto* editor = qobject_cast<Widget*>(view->indexWidget(index));
        EXPECT_NE(editor, nullptr);
        return editor;
    }

    /// Commits the text of `editor`, as the view does on Enter, Tab or when
    /// the focus leaves the cell.
    void commit(QWidget* editor) const { Q_EMIT grid() -> itemDelegate()->commitData(editor); }

    EntityId addCircle(double x) { return add(core::Circle{{x, 0.0}, 2.0}); }

    core::LayerId addLayer(const std::string& name, bool locked = false, bool frozen = false) {
        core::Layer layer;
        layer.name = name;
        layer.linetype = m_document.continuousLinetype();
        layer.locked = locked;
        layer.frozen = frozen;
        m_editor.beginTransaction("Test");
        const auto id = m_editor.tables().addLayer(layer);
        m_editor.commit();
        EXPECT_TRUE(id.has_value());
        return id.value_or(core::LayerId{});
    }

    void setProperties(EntityId id, const core::EntityProperties& properties) {
        m_editor.beginTransaction("Test");
        EXPECT_TRUE(m_editor.setProperties(id, properties));
        m_editor.commit();
    }

    [[nodiscard]] const core::EntityProperties& propertiesOf(EntityId id) {
        const core::EntityRecord* record = m_document.find(id);
        EXPECT_NE(record, nullptr);
        static const core::EntityProperties kNone;
        return record != nullptr ? record->properties : kNone;
    }

    /// Makes `ids` the selection, as a click would, and shows it.
    void select(const std::vector<EntityId>& ids) {
        ASSERT_TRUE(m_runner.replaceSelection(ids));
        m_panel.refresh();
    }

    /// Undoes the last change, which must be one of the panel.
    void undoProperties() {
        EXPECT_EQ(m_editor.undoName(), "Properties");
        ASSERT_TRUE(m_editor.undo());
        m_panel.refresh();
    }

private:
    core::Document m_document;
    edit::Editor m_editor;
    cmd::CommandRegistry m_registry;
    cmd::CommandRunner m_runner;
    PropertiesPanel m_panel;
};

TEST_F(PropertiesPanelTest, WithoutSelectionShowsAndChangesTheCurrentValues) {
    EXPECT_EQ(panel().objectName(), QStringLiteral("propertiesPanel"));
    EXPECT_EQ(panel().windowTitle(), QStringLiteral("Properties"));
    EXPECT_EQ(panel().typeLabels(), QStringList{QStringLiteral("No selection")});
    EXPECT_TRUE(panel().geometry().isEmpty());
    const core::CurrentProperties start = document().current();
    EXPECT_EQ(panel().shown().color, start.color);
    EXPECT_EQ(panel().shown().layer, start.layer);
    EXPECT_EQ(panel().shown().linetype, start.linetype);
    EXPECT_EQ(panel().shown().lineweight, start.lineweight);
    EXPECT_EQ(panel().shown().linetypeScale, start.linetypeScale);

    // The editor of the cell shows the current colour, and choosing one
    // changes it.
    auto* color = openEditor<ColorCombo>(PropertyField::Color);
    ASSERT_NE(color, nullptr);
    choose(*color, kRed);
    EXPECT_EQ(document().current().color, kRed);
    EXPECT_EQ(panel().shown().color, kRed);
    undoProperties();
    EXPECT_EQ(document().current().color, start.color);

    const core::LayerId walls = addLayer("Walls");
    panel().refresh();
    ASSERT_TRUE(panel().setLayer(walls));
    EXPECT_EQ(document().current().layer, walls);
    undoProperties();
    EXPECT_EQ(document().current().layer, start.layer);

    ASSERT_TRUE(panel().setLinetype(document().continuousLinetype()));
    EXPECT_EQ(document().current().linetype, document().continuousLinetype());
    ASSERT_TRUE(panel().setLinetypeScale(2.0));
    EXPECT_EQ(document().current().linetypeScale, 2.0);
    ASSERT_TRUE(panel().setLineweight(50));
    EXPECT_EQ(document().current().lineweight, 50);
    undoProperties();
    undoProperties();
    undoProperties();
    EXPECT_EQ(document().current(), start);

    // A frozen layer cannot become current: said, and nothing changes.
    const core::LayerId frozen = addLayer("Frozen", false, true);
    panel().refresh();
    const QSignalSpy messages(&panel(), &PropertiesPanel::messageShown);
    EXPECT_FALSE(panel().setLayer(frozen));
    EXPECT_EQ(panel().lastMessage(), QStringLiteral("Cannot set current to a frozen layer."));
    EXPECT_EQ(messages.size(), 1);
    EXPECT_EQ(document().current().layer, start.layer);
}

TEST_F(PropertiesPanelTest, TheLineBetweenNamesAndValuesCanBeDraggedAndTheWidthStays) {
    panel().resize(360, 400);
    panel().show();
    QCoreApplication::processEvents();
    QTreeView* view = grid();
    ASSERT_NE(view, nullptr);
    const int before = view->columnWidth(PropertyGridModel::kNameColumn);
    const int y = view->visualRect(panel().grid().valueIndex(PropertyField::Color)).center().y();
    QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(before, y));
    QMouseEvent move(QEvent::MouseMove, QPointF(before + 40, y),
                     view->viewport()->mapToGlobal(QPointF(before + 40, y)), Qt::NoButton,
                     Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(view->viewport(), &move);
    QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(before + 40, y));
    EXPECT_EQ(view->columnWidth(PropertyGridModel::kNameColumn), before + 40);
    // The press on the line opened no editor.
    EXPECT_EQ(view->indexWidget(panel().grid().valueIndex(PropertyField::Color)), nullptr);
    // A selection and a refresh keep it.
    select({addLine(0.0)});
    QCoreApplication::processEvents();
    EXPECT_EQ(grid()->columnWidth(PropertyGridModel::kNameColumn), before + 40);
}

TEST_F(PropertiesPanelTest, ASingleEntityShowsItsTypeValuesAndGeometry) {
    const EntityId line = addLine(0.0);
    select({line});
    EXPECT_EQ(panel().typeLabels(), QStringList{QStringLiteral("Line (1)")});
    EXPECT_EQ(panel().targets(), std::vector<EntityId>{line});
    EXPECT_EQ(panel().shown().color, core::Color::byLayer());
    EXPECT_EQ(panel().shown().layer, document().layerZero());
    EXPECT_EQ(panel().shown().linetypeScale, 1.0);
    EXPECT_EQ(openEditor<QLineEdit>(PropertyField::LinetypeScale)->text(),
              QStringLiteral("1.0000"));

    const QList<QPair<QString, QString>> expected{
        {QStringLiteral("Start X"), QStringLiteral("0.0000")},
        {QStringLiteral("Start Y"), QStringLiteral("0.0000")},
        {QStringLiteral("End X"), QStringLiteral("10.0000")},
        {QStringLiteral("End Y"), QStringLiteral("5.0000")},
        {QStringLiteral("Length"), QStringLiteral("11.1803")}};
    EXPECT_EQ(panel().geometry(), expected);
    EXPECT_FALSE(grid()->isRowHidden(PropertyGridModel::kGeometryGroup, {}));

    const EntityId circle = addCircle(20.0);
    select({circle});
    EXPECT_EQ(panel().typeLabels(), QStringList{QStringLiteral("Circle (1)")});
    const QList<QPair<QString, QString>> circleRows{
        {QStringLiteral("Center X"), QStringLiteral("20.0000")},
        {QStringLiteral("Center Y"), QStringLiteral("0.0000")},
        {QStringLiteral("Radius"), QStringLiteral("2.0000")}};
    EXPECT_EQ(panel().geometry(), circleRows);

    // Two entities: no geometry.
    select({line, circle});
    EXPECT_TRUE(panel().geometry().isEmpty());
    EXPECT_TRUE(grid()->isRowHidden(PropertyGridModel::kGeometryGroup, {}));
}

TEST_F(PropertiesPanelTest, AMixedSelectionShowsVaries) {
    const EntityId line = addLine(0.0);
    const EntityId circle = addCircle(20.0);
    core::EntityProperties red = propertiesOf(line);
    red.color = kRed;
    red.linetypeScale = 2.0;
    setProperties(line, red);
    core::EntityProperties blue = propertiesOf(circle);
    blue.color = kBlue;
    setProperties(circle, blue);

    select({line, circle});
    EXPECT_EQ(panel().typeLabels(),
              (QStringList{QStringLiteral("All (2)"), QStringLiteral("Line (1)"),
                           QStringLiteral("Circle (1)")}));
    EXPECT_FALSE(panel().shown().color.has_value());
    EXPECT_FALSE(panel().shown().linetypeScale.has_value());
    // The shared ones are shown.
    EXPECT_EQ(panel().shown().layer, document().layerZero());
    EXPECT_EQ(panel().shown().lineweight, core::lineweight::kByLayer);
    // The P21 controls show their "Varies" item; the scale shows *VARIES*,
    // in its cell and in its editor.
    EXPECT_FALSE(openEditor<ColorCombo>(PropertyField::Color)->currentData().isValid());
    EXPECT_TRUE(openEditor<LayerCombo>(PropertyField::Layer)->currentData().isValid());
    EXPECT_EQ(panel().grid().valueIndex(PropertyField::Color).data().toString(),
              QStringLiteral("*VARIES*"));
    EXPECT_EQ(openEditor<QLineEdit>(PropertyField::LinetypeScale)->text(),
              QStringLiteral("*VARIES*"));

    // One colour for both: no longer varies.
    ASSERT_TRUE(panel().setColor(kRed));
    EXPECT_EQ(propertiesOf(line).color, kRed);
    EXPECT_EQ(propertiesOf(circle).color, kRed);
    EXPECT_EQ(panel().shown().color, kRed);
    undoProperties();
    EXPECT_EQ(propertiesOf(circle).color, kBlue);
    EXPECT_FALSE(panel().shown().color.has_value());
}

TEST_F(PropertiesPanelTest, EveryPropertyChangesAndUndoes) {
    const EntityId first = addLine(0.0);
    const EntityId second = addCircle(20.0);
    const core::LayerId walls = addLayer("Walls");
    select({first, second});
    const core::EntityProperties before = propertiesOf(first);

    // Through the editors of the cells of General.
    choose(*openEditor<ColorCombo>(PropertyField::Color), kBlue);
    EXPECT_EQ(propertiesOf(first).color, kBlue);
    EXPECT_EQ(propertiesOf(second).color, kBlue);
    undoProperties();
    EXPECT_EQ(propertiesOf(second).color, before.color);

    choose(*openEditor<LayerCombo>(PropertyField::Layer), walls);
    EXPECT_EQ(propertiesOf(first).layer, walls);
    EXPECT_EQ(propertiesOf(second).layer, walls);
    undoProperties();
    EXPECT_EQ(propertiesOf(first).layer, before.layer);

    choose(*openEditor<LinetypeCombo>(PropertyField::Linetype), document().continuousLinetype());
    EXPECT_EQ(propertiesOf(first).linetype, document().continuousLinetype());
    undoProperties();
    EXPECT_EQ(propertiesOf(first).linetype, before.linetype);

    choose(*openEditor<LineweightCombo>(PropertyField::Lineweight), 50);
    EXPECT_EQ(propertiesOf(second).lineweight, 50);
    undoProperties();
    EXPECT_EQ(propertiesOf(second).lineweight, before.lineweight);

    auto* scale = openEditor<QLineEdit>(PropertyField::LinetypeScale);
    ASSERT_NE(scale, nullptr);
    scale->setText(QStringLiteral("2.5"));
    scale->setModified(true);
    commit(scale);
    EXPECT_EQ(propertiesOf(first).linetypeScale, 2.5);
    EXPECT_EQ(propertiesOf(second).linetypeScale, 2.5);
    undoProperties();
    EXPECT_EQ(propertiesOf(first).linetypeScale, 1.0);

    // Refused: said, and nothing changes.
    EXPECT_FALSE(panel().setLinetypeScale(0.0));
    EXPECT_EQ(panel().lastMessage(), QStringLiteral("Requires a positive number."));
    scale->setText(QStringLiteral("abc"));
    scale->setModified(true);
    commit(scale);
    EXPECT_EQ(scale->text(), QStringLiteral("1.0000"));
    EXPECT_EQ(propertiesOf(first), before);

    // A value the entities already have changes nothing: no undo step.
    const std::string undoName = editor().undoName();
    EXPECT_FALSE(panel().setColor(before.color));
    EXPECT_EQ(editor().undoName(), undoName);
}

TEST_F(PropertiesPanelTest, TheFilterByTypeLimitsWhatIsShownAndChanged) {
    const EntityId line = addLine(0.0);
    const EntityId smallCircle = addCircle(20.0);
    const EntityId largeCircle = addCircle(40.0);
    select({line, smallCircle, largeCircle});
    EXPECT_EQ(panel().typeLabels(),
              (QStringList{QStringLiteral("All (3)"), QStringLiteral("Line (1)"),
                           QStringLiteral("Circle (2)")}));
    EXPECT_EQ(panel().targets().size(), 3U);

    auto* types = child<QComboBox>("propertiesType");
    activate(*types, 2);
    EXPECT_EQ(panel().typeFilter(), "CIRCLE");
    EXPECT_EQ(panel().targets(), (std::vector<EntityId>{smallCircle, largeCircle}));
    ASSERT_TRUE(panel().setColor(kRed));
    EXPECT_EQ(propertiesOf(smallCircle).color, kRed);
    EXPECT_EQ(propertiesOf(largeCircle).color, kRed);
    EXPECT_EQ(propertiesOf(line).color, core::Color::byLayer());
    EXPECT_EQ(types->currentIndex(), 2);

    // A single line: its geometry.
    ASSERT_TRUE(panel().setTypeFilter("LINE"));
    EXPECT_EQ(panel().targets(), std::vector<EntityId>{line});
    EXPECT_EQ(panel().geometry().size(), 5);
    EXPECT_EQ(panel().shown().color, core::Color::byLayer());

    // No arc is selected; All again.
    EXPECT_FALSE(panel().setTypeFilter("ARC"));
    activate(*types, 0);
    EXPECT_TRUE(panel().typeFilter().empty());
    EXPECT_FALSE(panel().shown().color.has_value());

    // A new selection without that type forgets the filter.
    ASSERT_TRUE(panel().setTypeFilter("LINE"));
    select({smallCircle});
    EXPECT_TRUE(panel().typeFilter().empty());
}

TEST_F(PropertiesPanelTest, EntitiesOfLockedLayersAreNeverShownNorChanged) {
    const core::LayerId locked = addLayer("Locked", true);
    const EntityId unlocked = addLine(0.0);
    const EntityId held = addLine(20.0);
    core::EntityProperties onLocked = propertiesOf(held);
    onLocked.layer = locked;
    setProperties(held, onLocked);

    select({unlocked, held});
    EXPECT_EQ(panel().selection(), std::vector<EntityId>{unlocked});
    ASSERT_TRUE(panel().setColor(kRed));
    EXPECT_EQ(propertiesOf(unlocked).color, kRed);
    EXPECT_EQ(propertiesOf(held).color, core::Color::byLayer());
}

TEST_F(PropertiesPanelTest, NothingChangesWhileEditingIsDisabled) {
    const EntityId line = addLine(0.0);
    select({line});
    const QModelIndex color = panel().grid().valueIndex(PropertyField::Color);
    ASSERT_NE(openEditor<ColorCombo>(PropertyField::Color), nullptr);
    panel().setEditingEnabled(false);
    // The open editor closes, and no other opens.
    EXPECT_EQ(grid()->indexWidget(color), nullptr);
    EXPECT_FALSE(panel().grid().flags(color).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(panel().setColor(kRed));
    EXPECT_EQ(propertiesOf(line).color, core::Color::byLayer());
    panel().setEditingEnabled(true);
    EXPECT_TRUE(panel().setColor(kRed));
}

TEST_F(PropertiesPanelTest, ATypedScaleIsAppliedByEnterAndTabAndDroppedByEsc) {
    const EntityId line = addLine(0.0);
    select({line});
    // Real keys on a shown panel, with the cell's editor holding the focus.
    panel().show();
    panel().activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&panel()));
    const QModelIndex cell = panel().grid().valueIndex(PropertyField::LinetypeScale);
    const auto type = [this](const QString& text) {
        auto* scale = openEditor<QLineEdit>(PropertyField::LinetypeScale);
        if (scale != nullptr) {
            scale->setFocus();
            scale->selectAll();
            QTest::keyClicks(scale, text);
        }
        return scale;
    };

    // Esc closes the editor and drops what was typed: no change, no undo step.
    QLineEdit* scale = type(QStringLiteral("2.5"));
    ASSERT_NE(scale, nullptr);
    EXPECT_TRUE(scale->hasFocus());
    EXPECT_EQ(scale->text(), QStringLiteral("2.5"));
    QTest::keyClick(scale, Qt::Key_Escape);
    QCoreApplication::processEvents();
    EXPECT_EQ(grid()->indexWidget(cell), nullptr);
    EXPECT_EQ(propertiesOf(line).linetypeScale, 1.0);
    EXPECT_EQ(editor().undoName(), "Test");
    EXPECT_EQ(cell.data().toString(), QStringLiteral("1.0000"));

    // Enter applies it, in one transaction.
    scale = type(QStringLiteral("2.5"));
    ASSERT_NE(scale, nullptr);
    QTest::keyClick(scale, Qt::Key_Return);
    QCoreApplication::processEvents();
    EXPECT_EQ(propertiesOf(line).linetypeScale, 2.5);
    undoProperties();
    EXPECT_EQ(propertiesOf(line).linetypeScale, 1.0);

    // So does Tab.
    scale = type(QStringLiteral("3"));
    ASSERT_NE(scale, nullptr);
    QTest::keyClick(scale, Qt::Key_Tab);
    QCoreApplication::processEvents();
    EXPECT_EQ(propertiesOf(line).linetypeScale, 3.0);
    undoProperties();
    EXPECT_EQ(propertiesOf(line).linetypeScale, 1.0);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

TEST_F(PropertiesPanelTest, AColourChosenInItsCellIsOneUndoableTransaction) {
    const EntityId line = addLine(0.0);
    select({line});
    const QModelIndex cell = panel().grid().valueIndex(PropertyField::Color);
    EXPECT_EQ(cell.data().toString(), QStringLiteral("ByLayer"));

    auto* color = openEditor<ColorCombo>(PropertyField::Color);
    ASSERT_NE(color, nullptr);
    choose(*color, kRed);
    EXPECT_EQ(propertiesOf(line).color, kRed);
    EXPECT_EQ(cell.data().toString(), QStringLiteral("Red"));
    // The editor stays open on the new value.
    EXPECT_EQ(grid()->indexWidget(cell), color);
    EXPECT_EQ(color->currentIndex(), color->findData(QVariant::fromValue(kRed)));

    undoProperties();
    EXPECT_EQ(propertiesOf(line).color, core::Color::byLayer());
    EXPECT_EQ(cell.data().toString(), QStringLiteral("ByLayer"));
    EXPECT_EQ(editor().undoName(), "Test");
}

TEST_F(PropertiesPanelTest, TheHeadHasTheFilterAndTheGridItsGroups) {
    auto* filter = child<QToolButton>("propertiesFilter");
    auto* quickSelect = child<QToolButton>("propertiesQuickSelect");
    ASSERT_NE(filter, nullptr);
    ASSERT_NE(quickSelect, nullptr);
    // Without an action, no quick selection; with one type, nothing to filter.
    EXPECT_TRUE(quickSelect->isHidden());
    EXPECT_FALSE(filter->isEnabled());
    EXPECT_FALSE(filter->icon().isNull());

    const EntityId line = addLine(0.0);
    const EntityId circle = addCircle(20.0);
    select({line});
    EXPECT_FALSE(filter->isEnabled());
    select({line, circle});
    EXPECT_TRUE(filter->isEnabled());

    QAction action(QStringLiteral("Quick Select"));
    panel().setQuickSelectAction(&action);
    EXPECT_FALSE(quickSelect->isHidden());
    EXPECT_EQ(quickSelect->defaultAction(), &action);

    // A click on a group closes it, another opens it; a refresh keeps it.
    select({line});
    const QModelIndex general = panel().grid().groupIndex(PropertyGridModel::kGeneralGroup);
    const QModelIndex geometry = panel().grid().groupIndex(PropertyGridModel::kGeometryGroup);
    EXPECT_TRUE(grid()->isExpanded(general));
    EXPECT_TRUE(grid()->isExpanded(geometry));
    ASSERT_TRUE(QMetaObject::invokeMethod(grid(), "clicked", Qt::DirectConnection,
                                          Q_ARG(QModelIndex, geometry)));
    EXPECT_FALSE(grid()->isExpanded(geometry));
    EXPECT_TRUE(grid()->isExpanded(general));
    select({circle});
    EXPECT_FALSE(grid()->isExpanded(geometry));
    ASSERT_TRUE(QMetaObject::invokeMethod(grid(), "clicked", Qt::DirectConnection,
                                          Q_ARG(QModelIndex, geometry)));
    EXPECT_TRUE(grid()->isExpanded(geometry));
    // A click on a row of a group does not close it.
    ASSERT_TRUE(QMetaObject::invokeMethod(
        grid(), "clicked", Qt::DirectConnection,
        Q_ARG(QModelIndex, panel().grid().valueIndex(PropertyField::Layer))));
    EXPECT_TRUE(grid()->isExpanded(general));
    panel().setQuickSelectAction(nullptr);
    EXPECT_TRUE(quickSelect->isHidden());
}

TEST_F(PropertiesPanelTest, APolylineShowsItsVerticesOneByOne) {
    const EntityId plate = addPolyline(0.0);
    select({plate});
    EXPECT_EQ(panel().typeLabels(), QStringList{QStringLiteral("Polyline (1)")});
    const QList<QPair<QString, QString>> first{
        {QStringLiteral("Vertices"), QStringLiteral("3")},
        {QStringLiteral("Current Vertex"), QStringLiteral("1")},
        {QStringLiteral("Vertex X"), QStringLiteral("0.0000")},
        {QStringLiteral("Vertex Y"), QStringLiteral("0.0000")},
        {QStringLiteral("Closed"), QStringLiteral("No")},
        {QStringLiteral("Length"), QStringLiteral("70.0000")}};
    EXPECT_EQ(panel().geometry(), first);

    // The arrows of the cell ask the grid for another vertex.
    auto* delegate = qobject_cast<PropertyGridDelegate*>(grid()->itemDelegate());
    ASSERT_NE(delegate, nullptr);
    Q_EMIT delegate->nextVertexRequested();
    Q_EMIT delegate->nextVertexRequested();
    EXPECT_EQ(panel().geometry().at(1).second, QStringLiteral("3"));
    EXPECT_EQ(panel().geometry().at(3).second, QStringLiteral("30.0000"));
    // Past the last vertex nothing changes.
    Q_EMIT delegate->nextVertexRequested();
    EXPECT_EQ(panel().geometry().at(1).second, QStringLiteral("3"));

    // A change of its properties keeps the vertex shown.
    ASSERT_TRUE(panel().setColor(kRed));
    EXPECT_EQ(panel().geometry().at(1).second, QStringLiteral("3"));
    Q_EMIT delegate->previousVertexRequested();
    EXPECT_EQ(panel().geometry().at(2).second, QStringLiteral("40.0000"));
    EXPECT_EQ(panel().geometry().at(3).second, QStringLiteral("0.0000"));
}

TEST_F(PropertiesPanelTest, ThePropertyBarChangesTheSelectionOrTheCurrentValues) {
    const PropertyControls controls(panel());
    auto* color = controls.findChild<ColorCombo*>(QStringLiteral("propertyColorCombo"));
    auto* linetype = controls.findChild<LinetypeCombo*>(QStringLiteral("propertyLinetypeCombo"));
    auto* lineweight =
        controls.findChild<LineweightCombo*>(QStringLiteral("propertyLineweightCombo"));
    ASSERT_NE(color, nullptr);
    ASSERT_NE(linetype, nullptr);
    ASSERT_NE(lineweight, nullptr);

    // Without a selection: the current values.
    choose(*color, kRed);
    EXPECT_EQ(document().current().color, kRed);
    choose(*linetype, document().continuousLinetype());
    EXPECT_EQ(document().current().linetype, document().continuousLinetype());
    choose(*lineweight, 30);
    EXPECT_EQ(document().current().lineweight, 30);
    undoProperties();
    undoProperties();
    undoProperties();
    EXPECT_EQ(document().current().color, core::Color::byLayer());

    // With a selection: the entities, and the current values stay.
    const EntityId line = addLine(0.0);
    const EntityId circle = addCircle(20.0);
    core::EntityProperties blue = propertiesOf(circle);
    blue.color = kBlue;
    setProperties(circle, blue);
    select({line, circle});
    EXPECT_FALSE(color->currentData().isValid()) << "a mixed colour shows Varies";
    choose(*color, kRed);
    EXPECT_EQ(propertiesOf(line).color, kRed);
    EXPECT_EQ(propertiesOf(circle).color, kRed);
    EXPECT_EQ(document().current().color, core::Color::byLayer());
    choose(*lineweight, 50);
    EXPECT_EQ(propertiesOf(circle).lineweight, 50);
    undoProperties();
    undoProperties();
    EXPECT_EQ(propertiesOf(circle).color, kBlue);

    panel().setEditingEnabled(false);
    EXPECT_FALSE(controls.isEnabled());
}

TEST_F(PropertiesPanelTest, QuickSelectReplacesTheSelectionAndSaysHowMany) {
    const core::LayerId walls = addLayer("Walls");
    const EntityId line = addLine(0.0);
    const EntityId circle = addCircle(20.0);
    core::EntityProperties onWalls = propertiesOf(circle);
    onWalls.layer = walls;
    setProperties(circle, onWalls);
    setProperties(line, onWalls);
    addCircle(40.0);

    const QSignalSpy messages(&panel(), &PropertiesPanel::messageShown);
    cmd::QuickSelectCriteria criteria;
    criteria.property = cmd::QuickSelectCriteria::Property::Layer;
    criteria.value = "walls";
    ASSERT_TRUE(panel().applyQuickSelect(criteria, {}));
    EXPECT_EQ(panel().selection(), (std::vector<EntityId>{line, circle}));
    ASSERT_EQ(messages.size(), 1);
    EXPECT_EQ(messages.at(0).at(0).toString(), QStringLiteral("2 item(s) selected."));
    EXPECT_EQ(panel().shown().layer, walls);

    // Within the selection.
    criteria.type = "CIRCLE";
    ASSERT_TRUE(panel().applyQuickSelect(criteria, panel().selection()));
    EXPECT_EQ(panel().selection(), std::vector<EntityId>{circle});
    EXPECT_EQ(panel().lastMessage(), QStringLiteral("1 item(s) selected."));
}

/// The panel in the window: the commands, the actions and the controls of
/// the interface.
class PropertiesWindowTest : public testing::Test {
protected:
    PropertiesWindowTest() : m_window(MainWindow::InitialDrawing::Empty) {
        m_window.setScriptMode();
        m_panel = m_window.findChild<PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    }

    [[nodiscard]] PropertiesPanel* panel() const { return m_panel; }

    [[nodiscard]] MainWindow& window() { return m_window; }

    [[nodiscard]] QLineEdit* input() const {
        return m_window.commandLine()->findChild<QLineEdit*>(QStringLiteral("input"));
    }

    void enter(const std::string& text) {
        events::type(input(), text);
        events::press(input(), Qt::Key_Return);
    }

    [[nodiscard]] QString history() const {
        return m_window.findChild<QPlainTextEdit*>(QStringLiteral("history"))->toPlainText();
    }

    [[nodiscard]] QuickSelectDialog* dialog() const {
        return m_window.findChild<QuickSelectDialog*>(QStringLiteral("quickSelectDialog"));
    }

    /// Closes the open window of QSELECT with OK or Cancel and disposes of it.
    void closeDialog(bool accept) {
        QuickSelectDialog* open = dialog();
        ASSERT_NE(open, nullptr);
        if (accept) {
            open->accept();
        } else {
            open->reject();
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        EXPECT_EQ(dialog(), nullptr);
    }

private:
    MainWindow m_window;
    PropertiesPanel* m_panel{nullptr};
};

// A window costs much more than the panel alone, so one test checks several
// things in a row.
TEST_F(PropertiesWindowTest, TheCommandsAndActionsOpenWhatTheyMust) {
    ASSERT_NE(panel(), nullptr);
    for (const char* id : {"properties.panel", "edit.quick-select"}) {
        EXPECT_NE(window().actionRegistry().action(QString::fromLatin1(id)), nullptr) << id;
    }
    EXPECT_NE(window().findChild<PropertyControls*>(QStringLiteral("propertyControls")), nullptr);

    // PROPERTIES and its aliases show the panel.
    for (const char* name : {"PROPERTIES", "PR", "CH", "MO", "PROPS"}) {
        SCOPED_TRACE(name);
        panel()->hide();
        enter(name);
        EXPECT_FALSE(panel()->isHidden());
        EXPECT_FALSE(window().runner().isActive());
    }
    panel()->hide();
    window().actionRegistry().action(QStringLiteral("properties.panel"))->trigger();
    EXPECT_FALSE(panel()->isHidden());

    // Two lines and a circle.
    enter("LINE");
    enter("0,0");
    enter("10,0");
    enter("");
    enter("LINE");
    enter("0,10");
    enter("10,10");
    enter("");
    enter("CIRCLE");
    enter("50,0");
    enter("5");
    ASSERT_EQ(window().document().entityCount(), 3U);

    // QSELECT opens its window; OK selects the lines.
    enter("QSELECT");
    ASSERT_NE(dialog(), nullptr);
    EXPECT_FALSE(window().runner().isActive());
    auto* type = dialog()->findChild<QComboBox*>(QStringLiteral("quickSelectType"));
    auto* property = dialog()->findChild<QComboBox*>(QStringLiteral("quickSelectProperty"));
    activate(*type, type->findData(QStringLiteral("LINE")));
    activate(*property,
             property->findData(static_cast<int>(cmd::QuickSelectCriteria::Property::None)));
    closeDialog(true);
    EXPECT_EQ(window().selection().size(), 2U);
    EXPECT_TRUE(history().contains(QStringLiteral("2 item(s) selected.")));
    EXPECT_EQ(panel()->typeLabels(), QStringList{QStringLiteral("Line (2)")});

    // The panel changes them; U undoes it.
    ASSERT_TRUE(panel()->setColor(kRed));
    for (const core::EntityRecord& record : window().document().entities()) {
        const bool isLine = std::holds_alternative<core::Line>(record.entity);
        EXPECT_EQ(record.properties.color == kRed, isLine);
    }
    EXPECT_EQ(window().editor().undoName(), "Properties");
    enter("U");
    for (const core::EntityRecord& record : window().document().entities()) {
        EXPECT_EQ(record.properties.color, core::Color::byLayer());
    }

    // The action opens the window on the selection; Cancel keeps it.
    enter("QSELECT");
    closeDialog(true);
    ASSERT_EQ(window().selection().size(), 3U);
    window().actionRegistry().action(QStringLiteral("edit.quick-select"))->trigger();
    ASSERT_NE(dialog(), nullptr);
    EXPECT_TRUE(dialog()->searchesSelection());
    closeDialog(false);
    EXPECT_EQ(window().selection().size(), 3U);

    // A typed QSELECT clears the selection when it starts (ADR 0008): the
    // window still searches the one before, and Cancel gives it back.
    enter("QSELECT");
    ASSERT_NE(dialog(), nullptr);
    EXPECT_TRUE(dialog()->searchesSelection());
    EXPECT_EQ(dialog()->within().size(), 3U);
    closeDialog(false);
    EXPECT_EQ(window().selection().size(), 3U);

    // The bar of the properties: with a selection the entities, without it
    // the current values.
    auto* controls = window().findChild<PropertyControls*>(QStringLiteral("propertyControls"));
    auto* color = controls->findChild<ColorCombo*>(QStringLiteral("propertyColorCombo"));
    choose(*color, kBlue);
    for (const core::EntityRecord& record : window().document().entities()) {
        EXPECT_EQ(record.properties.color, kBlue);
    }
    EXPECT_EQ(window().document().current().color, core::Color::byLayer());
    events::press(input(), Qt::Key_Escape);
    EXPECT_TRUE(window().selection().isEmpty());
    EXPECT_EQ(panel()->typeLabels(), QStringList{QStringLiteral("No selection")});
    choose(*color, kRed);
    EXPECT_EQ(window().document().current().color, kRed);

    // While a command runs the panel and the bar wait.
    enter("LINE");
    EXPECT_FALSE(panel()->editingEnabled());
    EXPECT_FALSE(controls->isEnabled());
    EXPECT_FALSE(
        window().actionRegistry().action(QStringLiteral("edit.quick-select"))->isEnabled());
    events::press(input(), Qt::Key_Escape);
    EXPECT_TRUE(panel()->editingEnabled());
    EXPECT_TRUE(controls->isEnabled());
}

// --- The own properties of the types of the 0.8 (docs/tappe/0.8.1/PT25) ----

/// The hatch CC of autocad-hatchedit: ANSI31 on a 60 x 40 rectangle, its
/// pattern at the origin 245,5 kept also in the XDATA ACAD.
core::Hatch hatchCc() {
    core::Hatch hatch;
    hatch.pattern = "ANSI31";
    core::HatchLoop outer;
    outer.flags = 7;
    outer.polyline = core::Polyline{{{{300, 40}}, {{240, 40}}, {{240, 0}}, {{300, 0}}}, true};
    hatch.loops = {outer};
    hatch.seeds = {{245, 5}};
    constexpr double kOffset = 2.245064030267288;
    hatch.patternLines = {
        core::PatternLine{core::degreesToRadians(45), {245, 5}, {-kOffset, kOffset}, {}}};
    return hatch;
}

core::EntityExtras hatchCcExtras() {
    core::EntityExtras extras;
    extras.extended = {{1001, "ACAD"}, {1010, "245.0"}, {1020, "5.0"}, {1030, "0.0"}};
    return extras;
}

/// An insert of B1 with the attributes UNO and DUE.
core::Insert insertOfB1() {
    core::Insert insert;
    insert.block = "B1";
    insert.insertion = {10, 10};
    for (const auto& [id, tag, value] :
         {std::tuple{401U, "UNO", "1"}, std::tuple{402U, "DUE", "2"}}) {
        core::Attribute attribute;
        attribute.id = EntityId{id};
        attribute.tag = tag;
        attribute.text.value = value;
        insert.attributes.push_back(attribute);
    }
    return insert;
}

// Every alternative of core::Entity has its own name in the panel and in
// QSELECT, so that a new type is not called "Text" (#913).
TEST(EntityTypeLabels, EveryTypeHasItsOwnName) {
    QStringList labels;
    for (const std::string_view type : entityTypeNames()) {
        const QString label = entityTypeLabel(type);
        EXPECT_FALSE(label.isEmpty()) << type;
        EXPECT_FALSE(labels.contains(label)) << type;
        labels.append(label);
    }
    EXPECT_EQ(labels,
              (QStringList{QStringLiteral("Polyline"), QStringLiteral("Line"),
                           QStringLiteral("Circle"), QStringLiteral("Arc"), QStringLiteral("Text"),
                           QStringLiteral("Solid"), QStringLiteral("Ellipse"),
                           QStringLiteral("MText"), QStringLiteral("Attribute Definition"),
                           QStringLiteral("Block Reference"), QStringLiteral("Dimension"),
                           QStringLiteral("Hatch"), QStringLiteral("Spline")}));
}

TEST_F(PropertiesPanelTest, AHatchShowsItsTypeAndItsScaleChangesAndUndoes) {
    const EntityId hatch = add(hatchCc());
    const core::Entity before = recordOf(hatch).entity;
    const EntityId line = addLine(0.0);
    select({hatch, line});
    EXPECT_EQ(panel().typeLabels(),
              (QStringList{QStringLiteral("All (2)"), QStringLiteral("Line (1)"),
                           QStringLiteral("Hatch (1)")}));
    ASSERT_TRUE(panel().setTypeFilter("HATCH"));
    EXPECT_EQ(panel().targets(), std::vector<EntityId>{hatch});
    EXPECT_EQ(panel().grid().groupIndex(PropertyGridModel::kGeometryGroup).data().toString(),
              QStringLiteral("Pattern"));
    const int scaleRow =
        panel().grid().rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Scale"));
    ASSERT_GE(scaleRow, 0);
    // The area is shown and cannot be changed.
    const int areaRow =
        panel().grid().rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Area"));
    ASSERT_GE(areaRow, 0);
    EXPECT_FALSE(panel().grid().flags(
                     panel().grid().rowValueIndex(PropertyGridModel::kGeometryGroup, areaRow)) &
                 Qt::ItemIsEditable);

    // Typed in the cell, as Enter commits it.
    QTreeView* view = grid();
    ASSERT_NE(view, nullptr);
    const QModelIndex scale =
        panel().grid().rowValueIndex(PropertyGridModel::kGeometryGroup, scaleRow);
    view->setCurrentIndex(scale);
    if (view->indexWidget(scale) == nullptr) {
        QAbstractItemView* base = view;
        base->edit(scale);
    }
    auto* typed = qobject_cast<QLineEdit*>(view->indexWidget(scale));
    ASSERT_NE(typed, nullptr);
    EXPECT_EQ(typed->text(), QStringLiteral("1.0000"));
    typed->setText(QStringLiteral("2"));
    typed->setModified(true);
    commit(typed);
    EXPECT_EQ(std::get<core::Hatch>(recordOf(hatch).entity).scale, 2.0);
    EXPECT_EQ(panel()
                  .grid()
                  .rows(PropertyGridModel::kGeometryGroup)
                  .at(static_cast<std::size_t>(scaleRow))
                  .value,
              QStringLiteral("2.0000"));

    undoProperties();
    EXPECT_EQ(recordOf(hatch).entity, before);
}

TEST_F(PropertiesPanelTest, ARefusedValueIsWrittenAndTheValueStays) {
    const EntityId hatch = add(hatchCc());
    const core::Entity before = recordOf(hatch).entity;
    select({hatch});
    const QSignalSpy messages(&panel(), &PropertiesPanel::messageShown);
    EXPECT_FALSE(panel().setOwnProperty("scale", 0.0));
    ASSERT_EQ(messages.size(), 1);
    EXPECT_EQ(messages.at(0).at(0).toString(), QStringLiteral("Invalid value."));
    EXPECT_EQ(panel().lastMessage(), QStringLiteral("Invalid value."));
    EXPECT_EQ(recordOf(hatch).entity, before);
    EXPECT_FALSE(editor().canUndo() && editor().undoName() == "Properties");

    // Text where a number is needed, from the grid.
    const int scaleRow =
        panel().grid().rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Scale"));
    EXPECT_FALSE(
        panel().enterOwnValue(PropertyGridModel::kGeometryGroup, scaleRow, QStringLiteral("big")));
    EXPECT_EQ(messages.size(), 2);
    EXPECT_EQ(recordOf(hatch).entity, before);
}

TEST_F(PropertiesPanelTest, TheOriginOfAHatchMovesFamiliesAndXdataAndUndoesThemTogether) {
    const EntityId hatch = addWithExtras(hatchCc(), hatchCcExtras());
    const core::EntityRecord before = recordOf(hatch);
    select({hatch});
    const int originX =
        panel().grid().rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Origin X"));
    ASSERT_GE(originX, 0);
    EXPECT_EQ(panel()
                  .grid()
                  .rows(PropertyGridModel::kGeometryGroup)
                  .at(static_cast<std::size_t>(originX))
                  .value,
              QStringLiteral("245.0000"));
    ASSERT_TRUE(
        panel().enterOwnValue(PropertyGridModel::kGeometryGroup, originX, QStringLiteral("0")));
    EXPECT_EQ(ownValue(hatch, "origin"), (core::PropertyValue{core::Vec2{0, 5}}));
    EXPECT_EQ(std::get<core::Hatch>(recordOf(hatch).entity).patternLines.at(0).origin,
              (core::Vec2{0, 5}));
    EXPECT_EQ(core::patternOrigin(recordOf(hatch).extras), (core::Vec2{0, 5}));

    undoProperties();
    EXPECT_EQ(recordOf(hatch).entity, before.entity);
    EXPECT_EQ(recordOf(hatch).extras, before.extras);
}

TEST_F(PropertiesPanelTest, AnAttributeOfAnInsertChangesAndUndoes) {
    core::BlockDefinition definition{"B1"};
    definition.entities.push_back({EntityId{0}, core::Line{{0, 0}, {10, 0}}});
    document().replaceBlock("B1", definition);
    const EntityId insert = add(insertOfB1());
    const core::Entity before = recordOf(insert).entity;
    select({insert});
    EXPECT_EQ(panel().typeLabels(), QStringList{QStringLiteral("Block Reference (1)")});
    const std::vector<OwnPropertyRow>& attributes =
        panel().grid().rows(PropertyGridModel::kAttributesGroup);
    ASSERT_EQ(attributes.size(), 2U);
    EXPECT_EQ(attributes.at(0).name, QStringLiteral("UNO"));
    EXPECT_EQ(attributes.at(1).value, QStringLiteral("2"));
    EXPECT_FALSE(grid()->isRowHidden(PropertyGridModel::kAttributesGroup, {}));

    ASSERT_TRUE(panel().enterOwnValue(PropertyGridModel::kAttributesGroup, 1,
                                      QStringLiteral("nuovo \"due\"")));
    const auto& changed = std::get<core::Insert>(recordOf(insert).entity);
    EXPECT_EQ(changed.attributes.at(1).text.value, "nuovo \"due\"");
    EXPECT_EQ(changed.attributes.at(0).text.value, "1");
    EXPECT_EQ(panel().grid().rows(PropertyGridModel::kAttributesGroup).at(1).value,
              QStringLiteral("nuovo \"due\""));

    undoProperties();
    EXPECT_EQ(recordOf(insert).entity, before);

    // Another entity has no attributes.
    select({addLine(0.0)});
    EXPECT_TRUE(grid()->isRowHidden(PropertyGridModel::kAttributesGroup, {}));
}

TEST_F(PropertiesPanelTest, TheScaleZOfAnInsertChangesOnlyTheExtrasAndUndoes) {
    core::BlockDefinition definition{"B1"};
    definition.entities.push_back({EntityId{0}, core::Line{{0, 0}, {10, 0}}});
    document().replaceBlock("B1", definition);
    core::EntityExtras extras;
    extras.specific = {{100, "AcDbBlockReference"}, {43, "3"}};
    const EntityId insert = addWithExtras(insertOfB1(), extras);
    const core::Entity before = recordOf(insert).entity;
    select({insert});
    const int scaleZ =
        panel().grid().rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Scale Z"));
    ASSERT_GE(scaleZ, 0);
    ASSERT_TRUE(
        panel().enterOwnValue(PropertyGridModel::kGeometryGroup, scaleZ, QStringLiteral("2")));
    EXPECT_EQ(ownValue(insert, "scale-z"), (core::PropertyValue{2.0}));
    EXPECT_EQ(recordOf(insert).entity, before);

    undoProperties();
    EXPECT_EQ(ownValue(insert, "scale-z"), (core::PropertyValue{3.0}));
    EXPECT_EQ(recordOf(insert).extras, extras);
}

TEST_F(PropertiesPanelTest, ASolidBrowsesAndMovesItsCurrentVertex) {
    core::Solid solid;
    solid.vertices = {core::Vec2{0, 0}, core::Vec2{10, 0}, core::Vec2{0, 10}, core::Vec2{10, 10}};
    const EntityId id = add(solid);
    const core::Entity before = recordOf(id).entity;
    select({id});
    EXPECT_EQ(panel().typeLabels(), QStringList{QStringLiteral("Solid (1)")});
    const PropertyGridModel& model = panel().grid();
    EXPECT_EQ(model.vertexCount(), 4);
    const QList<QPair<QString, QString>> first{
        {QStringLiteral("Current Vertex"), QStringLiteral("1")},
        {QStringLiteral("Vertex X"), QStringLiteral("0.0000")},
        {QStringLiteral("Vertex Y"), QStringLiteral("0.0000")}};
    EXPECT_EQ(panel().geometry(), first);
    const QModelIndex current = model.rowValueIndex(PropertyGridModel::kGeometryGroup, 0);
    EXPECT_FALSE(current.data(PropertyGridModel::kPreviousVertexRole).toBool());
    EXPECT_TRUE(current.data(PropertyGridModel::kNextVertexRole).toBool());

    std::optional<std::pair<EntityId, int>> browsed;
    QObject::connect(
        &panel(), &PropertiesPanel::currentVertexChanged, &panel(),
        [&browsed](EntityId entity, int vertex) { browsed = std::pair{entity, vertex}; });
    auto* delegate = panel().findChild<PropertyGridDelegate*>();
    ASSERT_NE(delegate, nullptr);
    ASSERT_TRUE(QMetaObject::invokeMethod(delegate, "nextVertexRequested", Qt::DirectConnection));
    EXPECT_EQ(browsed, (std::pair{id, 1}));

    const int vertexX =
        model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Vertex X"));
    ASSERT_TRUE(
        panel().enterOwnValue(PropertyGridModel::kGeometryGroup, vertexX, QStringLiteral("20")));
    EXPECT_EQ(std::get<core::Solid>(recordOf(id).entity).vertices.at(1), (core::Vec2{20, 0}));
    // The vertex shown stays the second.
    EXPECT_EQ(model.currentVertex(), 1);
    EXPECT_EQ(panel().geometry().at(1).second, QStringLiteral("20.0000"));

    undoProperties();
    EXPECT_EQ(recordOf(id).entity, before);
}

TEST_F(PropertiesPanelTest, ASplineBrowsesAndChangesControlVertices) {
    const EntityId id = addSpline(false);
    select({id});
    PropertyGridModel& model = panel().grid();
    EXPECT_EQ(panel().typeLabels(), QStringList{QStringLiteral("Spline (1)")});
    EXPECT_EQ(model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Method")), 0);
    EXPECT_EQ(
        model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Current fit point")), -1);
    EXPECT_EQ(model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Fit point X")), -1);
    EXPECT_EQ(model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Fit point Y")), -1);
    EXPECT_EQ(
        model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Knot parameterization")),
        -1);
    EXPECT_EQ(model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Fit tolerance")),
              -1);
    const int current =
        model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Current Vertex"));
    ASSERT_GE(current, 0);
    model.activateBrowser(current);
    EXPECT_FALSE(model.rowValueIndex(PropertyGridModel::kGeometryGroup, current)
                     .data(PropertyGridModel::kPreviousVertexRole)
                     .toBool());
    ASSERT_TRUE(model.nextVertex());
    const int vertexX =
        model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Vertex X"));
    const int weight = model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Weight"));
    ASSERT_TRUE(
        panel().enterOwnValue(PropertyGridModel::kGeometryGroup, vertexX, QStringLiteral("4")));
    ASSERT_TRUE(
        panel().enterOwnValue(PropertyGridModel::kGeometryGroup, weight, QStringLiteral("1.5")));
    const auto& spline = std::get<core::Spline>(recordOf(id).entity);
    EXPECT_DOUBLE_EQ(spline.controlPoints.at(1).x, 4.0);
    ASSERT_EQ(spline.weights.size(), spline.controlPoints.size());
    EXPECT_DOUBLE_EQ(spline.weights.at(1), 1.5);
    const int closed = model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Closed"));
    ASSERT_TRUE(
        panel().enterOwnValue(PropertyGridModel::kGeometryGroup, closed, QStringLiteral("Yes")));
    EXPECT_TRUE(std::get<core::Spline>(recordOf(id).entity).flags & core::kSplineClosed);
}

TEST_F(PropertiesPanelTest, AFitSplineBrowsesItsFitPoints) {
    const EntityId id = addSpline(true);
    select({id});
    PropertyGridModel& model = panel().grid();
    EXPECT_GE(
        model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Knot parameterization")),
        0);
    EXPECT_GE(model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Fit tolerance")),
              0);
    EXPECT_GE(model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Fit point X")), 0);
    EXPECT_GE(model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Fit point Y")), 0);
    const int current =
        model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Current fit point"));
    ASSERT_GE(current, 0);
    model.activateBrowser(current);
    EXPECT_FALSE(model.previousVertex());
    EXPECT_TRUE(model.nextVertex());
    EXPECT_EQ(model.currentVertex(), -2);
    const int closed = model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Closed"));
    ASSERT_TRUE(
        panel().enterOwnValue(PropertyGridModel::kGeometryGroup, closed, QStringLiteral("Yes")));
    // The fit-point marker does not depend on the recomputed control-point count.
    EXPECT_EQ(model.currentVertex(), -2);
    EXPECT_TRUE(model.nextVertex());
    EXPECT_FALSE(model.nextVertex());
    EXPECT_FALSE(model.rowValueIndex(PropertyGridModel::kGeometryGroup, current)
                     .data(PropertyGridModel::kNextVertexRole)
                     .toBool());
}

// A closed spline read from a DXF repeats its first fit point: the junction
// is browsed once, and no fit point is without its coordinates.
TEST_F(PropertiesPanelTest, AClosedFitSplineBrowsesItsJunctionOnce) {
    core::FitInput fit;
    fit.points = {{0, 0}, {10, 0}, {10, 10}};
    fit.closed = true;
    fit.startTangent = core::Vec2{0.0, -1.0};
    const auto drawn = core::fittedSpline(fit);
    ASSERT_TRUE(drawn.has_value());
    core::Spline spline = drawn.value_or(core::Spline{});
    spline.fitPoints.push_back(fit.points.front());
    select({add(spline)});
    PropertyGridModel& model = panel().grid();
    const int current =
        model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Current fit point"));
    ASSERT_GE(current, 0);
    model.activateBrowser(current);
    EXPECT_TRUE(model.nextVertex());
    EXPECT_TRUE(model.nextVertex());
    EXPECT_EQ(model.currentVertex(), -3);
    EXPECT_GE(model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Fit point X")), 0);
    EXPECT_FALSE(model.nextVertex());
}

TEST_F(PropertiesPanelTest, ARefusedSplineIsReadOnly) {
    core::Spline spline;
    spline.degree = 1;
    spline.knots = {0, 0, 1, 1};
    spline.controlPoints = {{2, 3}, {2, 3}};
    const EntityId id = add(spline);
    select({id});
    const PropertyGridModel& model = panel().grid();
    EXPECT_EQ(model.rowNamed(PropertyGridModel::kGeometryGroup, QStringLiteral("Length")), -1);
    for (const OwnPropertyRow& row : model.rows(PropertyGridModel::kGeometryGroup)) {
        EXPECT_FALSE(row.editable());
    }
}

}  // namespace
}  // namespace tg::app
