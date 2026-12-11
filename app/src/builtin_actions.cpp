// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "builtin_actions.hpp"

#include "action_registry.hpp"

#include <QAction>
#include <QCoreApplication>
#include <QKeySequence>
#include <QList>
#include <QString>
#include <QStringList>

#include <utility>

namespace tg::app {

namespace {

/// Gives the texts of the actions their own translation context.
class BuiltinActions {
    Q_DECLARE_TR_FUNCTIONS(BuiltinActions)

public:
    static void add(ActionRegistry& registry);
};

ActionSpec makeSpec(const QString& id, const QString& text, const QString& menu,
                    const QString& description) {
    ActionSpec spec;
    spec.id = id;
    spec.text = text;
    spec.menu = menu;
    spec.description = description;
    if (id.startsWith(QStringLiteral("draw."))) {
        spec.ribbon = QStringLiteral("home/draw");
    } else if (id.startsWith(QStringLiteral("edit."))) {
        spec.ribbon = QStringLiteral("home/modify");
    } else if (id.startsWith(QStringLiteral("view."))) {
        spec.ribbon = QStringLiteral("view/navigate");
    } else if (id.startsWith(QStringLiteral("aids."))) {
        spec.ribbon = QStringLiteral("view/aids");
    } else if (id.startsWith(QStringLiteral("layer."))) {
        spec.ribbon = QStringLiteral("home/layers");
    }
    return spec;
}

/// `spec` with its icon: the name of a file of resources/icons without the
/// ".svg" (docs/ICONE.md).
ActionSpec withIcon(ActionSpec spec, const QString& icon) {
    spec.icon = icon;
    return spec;
}

/// `spec` in no group of the ribbon, only in its menu (and wherever else
/// the spec puts it).
ActionSpec outOfRibbon(ActionSpec spec) {
    spec.ribbon.clear();
    return spec;
}

/// `spec` in the quick access bar (docs/adr/0039, point 1, area 1).
ActionSpec quickAccess(ActionSpec spec) {
    spec.quickAccess = true;
    return spec;
}

/// `spec` usable without a document, on the Start page (ActionSpec::
/// requiresDocument, docs/tappe/0.7.5/P29).
ActionSpec anyDocument(ActionSpec spec) {
    spec.requiresDocument = false;
    return spec;
}

/// `spec` offered in every environment, and on the Start page (decision B7
/// of docs/DECISIONI.md; docs/tappe/0.7.5/P30): the actions of the program,
/// not of a kind of document.
ActionSpec global(ActionSpec spec) {
    spec.environments.clear();
    return spec;
}

/// A separator of `menu`, in `environments`.
void addSeparator(ActionRegistry& registry, const QString& id, const QString& menu,
                  const QStringList& environments = {QStringLiteral("drawing2d")}) {
    ActionSpec spec;
    spec.id = id;
    spec.menu = menu;
    spec.environments = environments;
    registry.add(std::move(spec));
}

/// Adds `spec` with all of `keys`: the first is the spec's default, the
/// others are the platform's alternatives (Qt's standard key bindings).
QAction* addWithKeys(ActionRegistry& registry, ActionSpec spec, const QList<QKeySequence>& keys) {
    spec.shortcut = keys.value(0);
    QAction* action = registry.add(std::move(spec));
    action->setShortcuts(keys);
    return action;
}

/// The platform's keys of `key`, plus `extra` when the platform lacks it.
QList<QKeySequence> keysWith(QKeySequence::StandardKey key, const QKeySequence& extra) {
    QList<QKeySequence> keys = QKeySequence::keyBindings(key);
    if (!extra.isEmpty() && !keys.contains(extra)) {
        keys.append(extra);
    }
    return keys;
}

/// An action that runs `command` as if typed in the command line.
ActionSpec commandSpec(const QString& id, const QString& text, const QString& menu,
                       const QString& description, const QString& command) {
    ActionSpec spec = makeSpec(id, text, menu, description);
    spec.command = command;
    return spec;
}

/// A variant of the action `of` (docs/tappe/0.7.5/P19): `command`, then
/// `responses`, with its own icon; it is in the menu of `of` only.
ActionSpec variantSpec(const QString& of, const QString& id, const QString& text,
                       const QString& description, const QString& command,
                       const QStringList& responses, const QString& icon) {
    ActionSpec spec;
    spec.id = id;
    spec.text = text;
    spec.description = description;
    spec.command = command;
    spec.variantOf = of;
    spec.responses = responses;
    spec.icon = icon;
    return spec;
}

/// A switch of the drawing aids (docs/adr/0008).
ActionSpec switchSpec(const QString& id, const QString& text, const QString& menu,
                      const QString& description) {
    ActionSpec spec = makeSpec(id, text, menu, description);
    spec.checkable = true;
    return spec;
}

void BuiltinActions::add(ActionRegistry& registry) {
    const QString file = tr("&File");
    // Some Qt platforms (including offscreen) have no SaveAs binding: keep
    // the platform keys and always offer the CAD shortcut (docs/tappe/0.5).
    addWithKeys(registry,
                global(anyDocument(quickAccess(
                    withIcon(commandSpec(QStringLiteral("file.new"), tr("&New"), file,
                                         tr("Starts a new drawing."), QStringLiteral("NEW")),
                             QStringLiteral("file-new"))))),
                keysWith(QKeySequence::New, {}));
    addWithKeys(registry,
                global(anyDocument(quickAccess(
                    withIcon(commandSpec(QStringLiteral("file.open"), tr("&Open…"), file,
                                         tr("Opens a drawing."), QStringLiteral("OPEN")),
                             QStringLiteral("file-open"))))),
                keysWith(QKeySequence::Open, {}));
    // Save and Save As go through the type of the document (docs/tappe/
    // 0.7.5/P30b): they work in every environment, with a document.
    addWithKeys(
        registry,
        global(quickAccess(withIcon(commandSpec(QStringLiteral("file.save"), tr("&Save"), file,
                                                tr("Saves the drawing."), QStringLiteral("QSAVE")),
                                    QStringLiteral("file-save")))),
        keysWith(QKeySequence::Save, {}));
    addWithKeys(registry,
                global(withIcon(
                    commandSpec(QStringLiteral("file.saveas"), tr("Save &As…"), file,
                                tr("Saves the drawing with a new name."), QStringLiteral("SAVEAS")),
                    QStringLiteral("file-saveas"))),
                keysWith(QKeySequence::SaveAs, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S)));
    // The Recent Files submenu: MainWindow gives this action its menu and
    // fills it with the run-time actions file.recent.1...
    registry.add(global(anyDocument(makeSpec(QStringLiteral("file.recent"), tr("Recent Files"),
                                             file, tr("Opens a drawing used recently.")))));
    addSeparator(registry, QStringLiteral("file.separator-quit"), file, {});
    ActionSpec quit = global(anyDocument(
        makeSpec(QStringLiteral("file.quit"), tr("&Quit"), file, tr("Closes Tecnigrafo."))));
    quit.shortcut = QKeySequence(QKeySequence::Quit);
    registry.add(std::move(quit));

    const QString edit = tr("&Edit");
    // No command: undo and redo send the runner UNDO and REDO without the
    // echo of a typed command, so that Ctrl+Z writes only "Undone: ..." in
    // the history, as before the registry. MainWindow connects them.
    // Undo and redo are in the quick access bar, not in a group of the
    // ribbon (docs/adr/0039, point 1, areas 1 and 3).
    addWithKeys(
        registry,
        global(quickAccess(withIcon(outOfRibbon(makeSpec(QStringLiteral("edit.undo"), tr("&Undo"),
                                                         edit, tr("Undoes the last change."))),
                                    QStringLiteral("edit-undo")))),
        keysWith(QKeySequence::Undo, {}));
    // Ctrl+Y as well, which AutoCAD users expect everywhere (CommandLine
    // recognises the same keys).
    addWithKeys(registry,
                global(quickAccess(
                    withIcon(outOfRibbon(makeSpec(QStringLiteral("edit.redo"), tr("&Redo"), edit,
                                                  tr("Redoes the last change undone."))),
                             QStringLiteral("edit-redo")))),
                keysWith(QKeySequence::Redo, QKeySequence(Qt::CTRL | Qt::Key_Y)));
    addSeparator(registry, QStringLiteral("edit.separator-erase"), edit);
    ActionSpec erase = commandSpec(QStringLiteral("edit.erase"), tr("&Erase"), edit,
                                   tr("Removes the selected objects."), QStringLiteral("ERASE"));
    erase.icon = QStringLiteral("edit-erase");
    erase.shortcut = QKeySequence(QKeySequence::Delete);
    registry.add(std::move(erase));

    ActionSpec extents = makeSpec(QStringLiteral("view.zoom-extents"), tr("Zoom &Extents"),
                                  tr("&View"), tr("Shows the whole drawing."));
    extents.icon = QStringLiteral("view-zoom-extents");
    extents.shortcut = QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_E);
    registry.add(std::move(extents));

    // Function keys are AutoCAD's keys. On laptops and on macOS they may need
    // Fn: the same switches are in the status bar (docs/tappe/0.3).
    const QString tools = tr("&Tools");
    ActionSpec grid = switchSpec(QStringLiteral("aids.grid"), tr("&Grid"), tools,
                                 tr("Turns the drawing grid on or off."));
    grid.icon = QStringLiteral("aids-grid");
    grid.shortcut = QKeySequence(Qt::Key_F7);
    registry.add(std::move(grid));
    ActionSpec snapGrid = switchSpec(QStringLiteral("aids.snapgrid"), tr("Snap to &Grid"), tools,
                                     tr("Turns snap to the drawing grid on or off."));
    snapGrid.icon = QStringLiteral("aids-snapgrid");
    snapGrid.shortcut = QKeySequence(Qt::Key_F9);
    registry.add(std::move(snapGrid));
    ActionSpec osnap = switchSpec(QStringLiteral("aids.osnap"), tr("Object &Snap"), tools,
                                  tr("Turns object snap on or off."));
    osnap.icon = QStringLiteral("aids-osnap");
    osnap.shortcut = QKeySequence(Qt::Key_F3);
    registry.add(std::move(osnap));
    ActionSpec ortho =
        switchSpec(QStringLiteral("aids.ortho"), tr("&Ortho"), tools, tr("Turns ortho on or off."));
    ortho.icon = QStringLiteral("aids-ortho");
    ortho.shortcut = QKeySequence(Qt::Key_F8);
    registry.add(std::move(ortho));
    ActionSpec polar = switchSpec(QStringLiteral("aids.polar"), tr("&Polar Tracking"), tools,
                                  tr("Turns polar tracking on or off."));
    polar.icon = QStringLiteral("aids-polar");
    polar.shortcut = QKeySequence(Qt::Key_F10);
    registry.add(std::move(polar));
    ActionSpec tracking = switchSpec(QStringLiteral("aids.otrack"), tr("Object Snap &Tracking"),
                                     tools, tr("Turns object snap tracking on or off."));
    tracking.icon = QStringLiteral("aids-otrack");
    tracking.shortcut = QKeySequence(Qt::Key_F11);
    registry.add(std::move(tracking));
    registry.add(withIcon(switchSpec(QStringLiteral("aids.lwdisplay"), tr("Line&weight Display"),
                                     tools, tr("Shows lineweights in the drawing.")),
                          QStringLiteral("aids-lwdisplay")));
    ActionSpec dynamic = switchSpec(QStringLiteral("aids.dynmode"), tr("Dynamic &Input"), tools,
                                    tr("Turns dynamic input on or off."));
    dynamic.icon = QStringLiteral("aids-dynmode");
    dynamic.shortcut = QKeySequence(Qt::Key_F12);
    registry.add(std::move(dynamic));
    registry.add(
        global(anyDocument(withIcon(makeSpec(QStringLiteral("tools.settings"), tr("&Settings…"),
                                             tools, tr("Chooses the interface and theme.")),
                                    QStringLiteral("tools-settings")))));
    registry.add(
        global(anyDocument(withIcon(makeSpec(QStringLiteral("tools.shortcuts"), tr("&Shortcuts…"),
                                             tools, tr("Customizes keyboard shortcuts.")),
                                    QStringLiteral("tools-settings")))));
    registry.add(
        global(anyDocument(withIcon(switchSpec(QStringLiteral("ui.theme"), tr("&Dark Theme"), tools,
                                               tr("Switches between light and dark themes.")),
                                    QStringLiteral("ui-theme")))));
    // The switch is between the ribbon and the classic menus: its icon is
    // the ribbon's (docs/ICONE.md).
    registry.add(global(
        anyDocument(withIcon(switchSpec(QStringLiteral("ui.interface"), tr("&Classic Interface"),
                                        tools, tr("Switches between ribbon and classic menus.")),
                             QStringLiteral("ui-ribbon")))));
    ActionSpec assistant = global(
        anyDocument(withIcon(switchSpec(QStringLiteral("assistant.channel"), tr("AI &Assistant"),
                                        tools, tr("Turns the assistant channel on or off.")),
                             QStringLiteral("assistant-channel"))));
    assistant.ribbon = QStringLiteral("view/assistant");
    registry.add(std::move(assistant));
    ActionSpec assistantPanel = global(
        anyDocument(withIcon(makeSpec(QStringLiteral("assistant.panel"), tr("Assistant &Panel"),
                                      tools, tr("Shows the assistant panel.")),
                             QStringLiteral("assistant-panel"))));
    assistantPanel.ribbon = QStringLiteral("view/assistant");
    registry.add(std::move(assistantPanel));
    // The layers panel (0.6-P22). No command: the actions work on the panel,
    // and LAYER (app_commands.cpp) only shows it.
    const QString layers = tools + QLatin1Char('/') + tr("&Layers");
    registry.add(withIcon(makeSpec(QStringLiteral("layer.panel"), tr("Layers &Panel"), layers,
                                   tr("Shows the layers panel.")),
                          QStringLiteral("layer-panel")));
    registry.add(withIcon(
        makeSpec(QStringLiteral("layer.new"), tr("&New Layer"), layers, tr("Adds a layer.")),
        QStringLiteral("layer-new")));
    registry.add(withIcon(makeSpec(QStringLiteral("layer.delete"), tr("&Delete Layer"), layers,
                                   tr("Deletes the selected layer.")),
                          QStringLiteral("layer-delete")));
    registry.add(withIcon(makeSpec(QStringLiteral("layer.current"), tr("Make &Current"), layers,
                                   tr("Makes the selected layer the current one.")),
                          QStringLiteral("layer-current")));
    // The properties panel and the quick selection (0.6-P24). No command:
    // the actions work on the panel, which keeps the selection; PROPERTIES
    // and QSELECT (app_commands.cpp) open the same.
    ActionSpec properties =
        withIcon(makeSpec(QStringLiteral("properties.panel"), tr("&Properties Panel"), tools,
                          tr("Shows the properties panel.")),
                 QStringLiteral("properties-panel"));
    properties.ribbon = QStringLiteral("home/properties");
    registry.add(std::move(properties));
    ActionSpec quickSelect =
        withIcon(makeSpec(QStringLiteral("edit.quick-select"), tr("&Quick Select…"), tools,
                          tr("Selects objects by type and property.")),
                 QStringLiteral("quick-select"));
    quickSelect.ribbon = QStringLiteral("home/utilities");
    registry.add(std::move(quickSelect));
    const QString modes = tools + QLatin1Char('/') + tr("Object Snap &Modes");
    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.endpoint"), tr("&Endpoint"), modes,
                                     tr("Snaps to the endpoints of lines, arcs and polylines.")),
                          QStringLiteral("aids-snap-endpoint")));
    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.midpoint"), tr("&Midpoint"), modes,
                                     tr("Snaps to the midpoints of lines, arcs and polylines.")),
                          QStringLiteral("aids-snap-midpoint")));
    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.center"), tr("&Center"), modes,
                                     tr("Snaps to the centers of circles and arcs.")),
                          QStringLiteral("aids-snap-center")));
    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.insertion"), tr("&Insertion"), modes,
                                     tr("Snaps to the insertion points of texts.")),
                          QStringLiteral("aids-snap-insertion")));

    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.intersection"), tr("&Intersection"),
                                     modes, tr("Snaps to intersections of curves.")),
                          QStringLiteral("aids-snap-intersection")));
    registry.add(
        withIcon(switchSpec(QStringLiteral("aids.snap.perpendicular"), tr("&Perpendicular"), modes,
                            tr("Snaps perpendicular from the base point to curves.")),
                 QStringLiteral("aids-snap-perpendicular")));
    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.tangent"), tr("&Tangent"), modes,
                                     tr("Snaps tangent from the base point to curves.")),
                          QStringLiteral("aids-snap-tangent")));
    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.quadrant"), tr("&Quadrant"), modes,
                                     tr("Snaps to quadrants of circles and arcs.")),
                          QStringLiteral("aids-snap-quadrant")));
    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.nearest"), tr("&Nearest"), modes,
                                     tr("Snaps to the nearest point of a curve.")),
                          QStringLiteral("aids-snap-nearest")));
    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.extension"), tr("&Extension"), modes,
                                     tr("Tracks extensions from acquired endpoints.")),
                          QStringLiteral("aids-snap-extension")));
    registry.add(withIcon(switchSpec(QStringLiteral("aids.snap.parallel"), tr("&Parallel"), modes,
                                     tr("Tracks parallel to acquired lines.")),
                          QStringLiteral("aids-snap-parallel")));

    const QString draw = tr("&Draw");
    registry.add(withIcon(commandSpec(QStringLiteral("draw.line"), tr("&Line"), draw,
                                      tr("Draws straight line segments."), QStringLiteral("LINE")),
                          QStringLiteral("draw-line")));
    registry.add(
        withIcon(commandSpec(QStringLiteral("draw.pline"), tr("&Polyline"), draw,
                             tr("Draws a polyline of lines and arcs."), QStringLiteral("PLINE")),
                 QStringLiteral("draw-pline")));
    // CIRCLE and ARC run their variants, named as in AutoCAD; each action
    // shows the icon of the variant it runs, the first until another is
    // used (docs/tappe/0.7.5/P19).
    const QString circle = QStringLiteral("draw.circle");
    registry.add(withIcon(
        commandSpec(circle, tr("&Circle"), draw, tr("Draws a circle."), QStringLiteral("CIRCLE")),
        QStringLiteral("draw-circle-cr")));
    registry.add(variantSpec(circle, QStringLiteral("draw.circle.center-radius"),
                             tr("Center, &Radius"),
                             tr("Draws a circle from its center and its radius."),
                             QStringLiteral("CIRCLE"), {}, QStringLiteral("draw-circle-cr")));
    registry.add(variantSpec(
        circle, QStringLiteral("draw.circle.center-diameter"), tr("Center, &Diameter"),
        tr("Draws a circle from its center and its diameter."), QStringLiteral("CIRCLE"),
        {QString(kWaitForUser), QStringLiteral("D")}, QStringLiteral("draw-circle-cd")));
    registry.add(variantSpec(circle, QStringLiteral("draw.circle.2-point"), tr("&2-Point"),
                             tr("Draws a circle from the two ends of a diameter."),
                             QStringLiteral("CIRCLE"), {QStringLiteral("2P")},
                             QStringLiteral("draw-circle-2p")));
    registry.add(variantSpec(circle, QStringLiteral("draw.circle.3-point"), tr("&3-Point"),
                             tr("Draws a circle through three points."), QStringLiteral("CIRCLE"),
                             {QStringLiteral("3P")}, QStringLiteral("draw-circle-3p")));
    registry.add(variantSpec(
        circle, QStringLiteral("draw.circle.tan-tan-radius"), tr("&Tan, Tan, Radius"),
        tr("Draws a circle of a given radius tangent to two objects."), QStringLiteral("CIRCLE"),
        {QStringLiteral("T")}, QStringLiteral("draw-circle-ttr")));
    const QString arc = QStringLiteral("draw.arc");
    registry.add(
        withIcon(commandSpec(arc, tr("&Arc"), draw, tr("Draws an arc."), QStringLiteral("ARC")),
                 QStringLiteral("draw-arc-3p")));
    registry.add(variantSpec(arc, QStringLiteral("draw.arc.3-point"), tr("&3-Point"),
                             tr("Draws an arc through its start, a second point and its end."),
                             QStringLiteral("ARC"), {}, QStringLiteral("draw-arc-3p")));
    registry.add(variantSpec(
        arc, QStringLiteral("draw.arc.start-center-end"), tr("&Start, Center, End"),
        tr("Draws an arc from its start, its center and its end."), QStringLiteral("ARC"),
        {QString(kWaitForUser), QStringLiteral("C")}, QStringLiteral("draw-arc-sce")));
    const QString ellipse = QStringLiteral("draw.ellipse");
    registry.add(withIcon(commandSpec(ellipse, tr("&Ellipse"), draw, tr("Draws an ellipse."),
                                      QStringLiteral("ELLIPSE")),
                          QStringLiteral("draw-ellipse")));
    registry.add(variantSpec(ellipse, QStringLiteral("draw.ellipse.axis-end"), tr("&Axis, End"),
                             tr("Draws an ellipse from an axis and the other semiaxis."),
                             QStringLiteral("ELLIPSE"), {}, QStringLiteral("draw-ellipse")));
    registry.add(variantSpec(ellipse, QStringLiteral("draw.ellipse.center"), tr("&Center"),
                             tr("Draws an ellipse from its center and two semiaxes."),
                             QStringLiteral("ELLIPSE"), {QStringLiteral("C")},
                             QStringLiteral("draw-ellipse")));
    registry.add(variantSpec(ellipse, QStringLiteral("draw.ellipse.arc"), tr("&Arc"),
                             tr("Draws an elliptical arc."), QStringLiteral("ELLIPSE"),
                             {QStringLiteral("A")}, QStringLiteral("draw-ellipse")));
    const QString spline = QStringLiteral("draw.spline");
    registry.add(withIcon(
        commandSpec(spline, tr("&Spline"), draw,
                    tr("Draws a smooth curve through fit points or from control vertices."),
                    QStringLiteral("SPLINE")),
        QStringLiteral("draw-spline")));
    registry.add(variantSpec(spline, QStringLiteral("draw.spline.fit"), tr("Spline &Fit"),
                             tr("Draws a spline through fit points."), QStringLiteral("SPLINE"),
                             {QStringLiteral("M"), QStringLiteral("F")},
                             QStringLiteral("draw-spline-fit")));
    registry.add(variantSpec(spline, QStringLiteral("draw.spline.cv"), tr("Spline &CV"),
                             tr("Draws a spline from control vertices."), QStringLiteral("SPLINE"),
                             {QStringLiteral("M"), QStringLiteral("CV")},
                             QStringLiteral("draw-spline-cv")));
    ActionSpec text = withIcon(commandSpec(QStringLiteral("draw.text"), tr("&Text"), draw,
                                           tr("Writes single-line texts."), QStringLiteral("TEXT")),
                               QStringLiteral("draw-text"));
    text.ribbon = QStringLiteral("home/annotation");
    registry.add(std::move(text));
    ActionSpec mtext =
        withIcon(commandSpec(QStringLiteral("draw.mtext"), tr("&Multiline Text"), draw,
                             tr("Writes multiline texts."), QStringLiteral("MTEXT")),
                 QStringLiteral("draw-mtext"));
    mtext.ribbon = QStringLiteral("home/annotation");
    registry.add(std::move(mtext));
    registry.add(withIcon(
        commandSpec(QStringLiteral("draw.hatch"), tr("&Hatch"), draw,
                    tr("Fills an enclosed area with a hatch pattern."), QStringLiteral("-HATCH")),
        QStringLiteral("draw-hatch")));
    registry.add(
        withIcon(commandSpec(QStringLiteral("draw.rectang"), tr("&Rectangle"), draw,
                             tr("Draws a rectangular polyline."), QStringLiteral("RECTANG")),
                 QStringLiteral("draw-rectang")));
    registry.add(withIcon(commandSpec(QStringLiteral("draw.polygon"), tr("&Polygon"), draw,
                                      tr("Draws a regular polygon."), QStringLiteral("POLYGON")),
                          QStringLiteral("draw-polygon")));
    const QString block = draw + QLatin1Char('/') + tr("&Block");
    ActionSpec createBlock =
        withIcon(commandSpec(QStringLiteral("block.create"), tr("&Create Block"), block,
                             tr("Creates a block definition."), QStringLiteral("-BLOCK")),
                 QStringLiteral("block-create"));
    createBlock.ribbon = QStringLiteral("insert/block");
    registry.add(std::move(createBlock));
    ActionSpec insertBlock =
        withIcon(commandSpec(QStringLiteral("block.insert"), tr("&Insert Block"), tr("&Insert"),
                             tr("Inserts a block or drawing."), QStringLiteral("-INSERT")),
                 QStringLiteral("block-insert"));
    insertBlock.ribbon = QStringLiteral("insert/block");
    registry.add(std::move(insertBlock));
    for (ActionSpec spec :
         {withIcon(commandSpec(QStringLiteral("block.attdef"), tr("Define &Attributes"), block,
                               tr("Creates an attribute definition."), QStringLiteral("-ATTDEF")),
                   QStringLiteral("block-attdef")),
          withIcon(
              commandSpec(QStringLiteral("block.attedit"), tr("Edit &Attributes"), tr("&Insert"),
                          tr("Edits block attributes."), QStringLiteral("-ATTEDIT")),
              QStringLiteral("block-attedit")),
          withIcon(commandSpec(QStringLiteral("block.attsync"), tr("&Synchronize Attributes"),
                               tr("&Insert"), tr("Synchronizes attributes with their definition."),
                               QStringLiteral("ATTSYNC")),
                   QStringLiteral("block-attsync")),
          withIcon(commandSpec(QStringLiteral("block.battman"), tr("Block Attribute &Manager"),
                               tr("&Insert"), tr("Manages block attribute definitions."),
                               QStringLiteral("BATTMAN")),
                   QStringLiteral("block-battman")),
          withIcon(commandSpec(QStringLiteral("block.attdisp"), tr("Attribute &Display"),
                               tr("&View"), tr("Controls the visibility of block attributes."),
                               QStringLiteral("ATTDISP")),
                   QStringLiteral("block-attdisp"))}) {
        spec.ribbon = QStringLiteral("insert/block");
        registry.add(std::move(spec));
    }

    const QString modify = tr("&Modify");
    // Keep each column of three small buttons together: TRIM/EXTEND/OFFSET
    // and FILLET/CHAMFER/JOIN (docs/adr/0039, point 1, area 3).
    registry.add(withIcon(commandSpec(QStringLiteral("edit.move"), tr("&Move"), modify,
                                      tr("Moves selected objects."), QStringLiteral("MOVE")),
                          QStringLiteral("edit-move")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.copy"), tr("&Copy"), modify,
                                      tr("Copies selected objects."), QStringLiteral("COPY")),
                          QStringLiteral("edit-copy")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.rotate"), tr("&Rotate"), modify,
                                      tr("Rotates selected objects."), QStringLiteral("ROTATE")),
                          QStringLiteral("edit-rotate")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.scale"), tr("&Scale"), modify,
                                      tr("Scales selected objects."), QStringLiteral("SCALE")),
                          QStringLiteral("edit-scale")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.mirror"), tr("M&irror"), modify,
                                      tr("Mirrors selected objects."), QStringLiteral("MIRROR")),
                          QStringLiteral("edit-mirror")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.explode"), tr("E&xplode"), modify,
                                      tr("Explodes polylines."), QStringLiteral("EXPLODE")),
                          QStringLiteral("edit-explode")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.trim"), tr("&Trim"), modify,
                                      tr("Trims to cutting edges."), QStringLiteral("TRIM")),
                          QStringLiteral("edit-trim")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.extend"), tr("Exten&d"), modify,
                                      tr("Extends to boundary edges."), QStringLiteral("EXTEND")),
                          QStringLiteral("edit-extend")));
    registry.add(
        withIcon(commandSpec(QStringLiteral("edit.break"), tr("&Break"), modify,
                             tr("Breaks an object between two points."), QStringLiteral("BREAK")),
                 QStringLiteral("edit-break")));
    registry.add(withIcon(
        commandSpec(QStringLiteral("edit.lengthen"), tr("&Lengthen"), modify,
                    tr("Changes the length of an open object."), QStringLiteral("LENGTHEN")),
        QStringLiteral("edit-lengthen")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.offset"), tr("&Offset"), modify,
                                      tr("Creates parallel copies."), QStringLiteral("OFFSET")),
                          QStringLiteral("edit-offset")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.fillet"), tr("&Fillet"), modify,
                                      tr("Rounds a corner."), QStringLiteral("FILLET")),
                          QStringLiteral("edit-fillet")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.chamfer"), tr("C&hamfer"), modify,
                                      tr("Bevels a corner."), QStringLiteral("CHAMFER")),
                          QStringLiteral("edit-chamfer")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.join"), tr("&Join"), modify,
                                      tr("Joins objects into one object."), QStringLiteral("JOIN")),
                          QStringLiteral("edit-join")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.pedit"), tr("Polyline &Edit"), modify,
                                      tr("Edits polylines."), QStringLiteral("PEDIT")),
                          QStringLiteral("edit-pedit")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.splinedit"), tr("S&pline Edit"), modify,
                                      tr("Edits splines."), QStringLiteral("SPLINEDIT")),
                          QStringLiteral("edit-splinedit")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.hatchedit"), tr("H&atch Edit"), modify,
                                      tr("Edits an existing hatch."), QStringLiteral("-HATCHEDIT")),
                          QStringLiteral("edit-hatchedit")));
    registry.add(withIcon(commandSpec(QStringLiteral("edit.textedit"), tr("Text Editin&g"), modify,
                                      tr("Edits text and attributes."), QStringLiteral("TEXTEDIT")),
                          QStringLiteral("edit-textedit")));

    ActionSpec ucsIcon =
        withIcon(commandSpec(QStringLiteral("view.ucsicon"), tr("&UCS Icon"), tr("&View"),
                             tr("Controls the UCS icon."), QStringLiteral("UCSICON")),
                 QStringLiteral("view-ucsicon"));
    ucsIcon.ribbon = QStringLiteral("view/navigate");
    registry.add(std::move(ucsIcon));

    const QString dimension = tr("&Dimension");
    ActionSpec linear =
        withIcon(commandSpec(QStringLiteral("dimension.linear"), tr("&Linear"), dimension,
                             tr("Creates a horizontal or vertical linear dimension."),
                             QStringLiteral("DIMLINEAR")),
                 QStringLiteral("dimension-linear"));
    linear.ribbon = QStringLiteral("annotate/dimensions");
    registry.add(std::move(linear));
    registry.add(variantSpec(QStringLiteral("dimension.linear"),
                             QStringLiteral("dimension.linear.variant"), tr("&Linear"),
                             tr("Creates a horizontal or vertical linear dimension."),
                             QStringLiteral("DIMLINEAR"), {}, QStringLiteral("dimension-linear")));
    registry.add(
        variantSpec(QStringLiteral("dimension.linear"), QStringLiteral("dimension.aligned"),
                    tr("&Aligned"), tr("Creates a dimension aligned with two points."),
                    QStringLiteral("DIMALIGNED"), {}, QStringLiteral("dimension-aligned")));
    for (ActionSpec spec :
         {withIcon(commandSpec(QStringLiteral("dimension.angular"), tr("&Angular"), dimension,
                               tr("Creates an angular dimension."), QStringLiteral("DIMANGULAR")),
                   QStringLiteral("dimension-angular")),
          withIcon(commandSpec(QStringLiteral("dimension.radius"), tr("&Radius"), dimension,
                               tr("Creates a radius dimension."), QStringLiteral("DIMRADIUS")),
                   QStringLiteral("dimension-radius")),
          withIcon(commandSpec(QStringLiteral("dimension.diameter"), tr("&Diameter"), dimension,
                               tr("Creates a diameter dimension."), QStringLiteral("DIMDIAMETER")),
                   QStringLiteral("dimension-diameter"))}) {
        spec.ribbon = QStringLiteral("annotate/dimensions");
        registry.add(std::move(spec));
    }
    ActionSpec dimensionStyle =
        withIcon(commandSpec(QStringLiteral("dimension.style"), tr("Dimension &Style"), dimension,
                             tr("Edits dimension styles."), QStringLiteral("-DIMSTYLE")),
                 QStringLiteral("dimension-style"));
    dimensionStyle.ribbon = QStringLiteral("annotate/dimensions");
    registry.add(std::move(dimensionStyle));
    ActionSpec textStyle =
        withIcon(commandSpec(QStringLiteral("text.style"), tr("Text &Style"), tr("&Format"),
                             tr("Edits text styles."), QStringLiteral("-STYLE")),
                 QStringLiteral("text-style"));
    textStyle.ribbon = QStringLiteral("annotate/text");
    registry.add(std::move(textStyle));
    // Dimension Style is available from both the Dimension and Format menus.
    registry.add(withIcon(
        commandSpec(QStringLiteral("dimension.style.format"), tr("&Dimension Style"), tr("&Format"),
                    tr("Edits dimension styles."), QStringLiteral("-DIMSTYLE")),
        QStringLiteral("dimension-style")));

    registry.add(global(anyDocument(
        withIcon(makeSpec(QStringLiteral("help.about"), tr("&About Tecnigrafo"), tr("&Help"),
                          tr("Shows the version and the license of Tecnigrafo.")),
                 QStringLiteral("help-about")))));
}

}  // namespace

void addBuiltinActions(ActionRegistry& registry) {
    BuiltinActions::add(registry);
}

}  // namespace tg::app
