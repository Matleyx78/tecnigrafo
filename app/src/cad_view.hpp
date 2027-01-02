// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "document_session.hpp"
#include "tg/cmd/command_runner.hpp"
#include "tg/cmd/view_host.hpp"
#include "tg/core/document.hpp"
#include "tg/render/scene_renderer.hpp"
#include "tg/render/viewport.hpp"

#include <QCursor>
#include <QPointF>
#include <QSize>
#include <QTimer>
#include <QWidget>

#include <cstdint>
#include <optional>
#include <utility>

namespace tg::app {

class DynamicInputBox;
class TextEditorOverlay;

/// Drawing area: shows a document, its selection, the command preview and
/// the marker of the object snap under the pointer, and handles zoom and
/// pan. Snap and ortho correct the clicks and the preview in the
/// CommandRunner (docs/adr/0008); the view only draws what it is told.
///
/// Mouse controls (as in AutoCAD):
///   left click            selection gesture or point for the running command
///   Shift + left click    remove from the selection
///   right click           Enter: confirm, or repeat the last command
///   wheel                 zoom towards the cursor
///   middle drag           pan
///   middle double-click   zoom extents
///   left double-click     on a TEXT, an MTEXT, a dimension, an ATTDEF or an
///                         INSERT with attributes, at "Command:": TEXTEDIT
///                         on it (docs/tappe/0.8.1/PT12-editor.md, point 4)
///
/// The editor of a text (TextEditorOverlay, docs/adr/0054, point 5) lies
/// over the view while the runner gives a cmd::TextEditRequest, unless
/// setTextEditorEnabled(false): it takes the keys, and its confirmation or
/// Esc go to the runner. Meanwhile the pointer is not handed to the runner,
/// so the request stays as the editor opened it (the Mtext option of a
/// dimension follows the pointer), while zoom and pan go on.
///
/// The view shows the session of setSession(), the active one
/// (docs/adr/0041, point 2). Without a session it paints only the
/// background and takes no input.
///
/// It is the cmd::ViewHost of the commands, for the session shown. The
/// previous views belong to the session, and count those left with the mouse
/// too: consecutive steps of the wheel are one change, as is a whole drag.
class CadView final : public QWidget, public cmd::ViewHost {
    Q_OBJECT

public:
    explicit CadView(QWidget* parent = nullptr);

    /// Shows `session` from now on; nullptr for none. The view the session
    /// left keeps its centre and scale in it (DocumentSession::viewState),
    /// and `session` gets its own back; a session never shown is fitted to
    /// its drawing. The session is borrowed: the owner calls setSession()
    /// again, with another session or nullptr, before destroying it.
    void setSession(DocumentSession* session);

    [[nodiscard]] DocumentSession* session() const { return m_session; }

    [[nodiscard]] DynamicInputBox* dynamicInputBox() const { return m_dynamicInput; }

    [[nodiscard]] TextEditorOverlay* textEditor() const { return m_textEditor; }

    /// Opens the editor on the runner's cmd::TextEditRequest, keeps it open
    /// while the request is the same, closes it (dropping what was typed)
    /// when the request changes or ends, and opens it again on a new one.
    /// The view calls it after its own inputs; the owner after the others
    /// (the command line). Without a session the editor is closed.
    void refreshTextEditor();

    /// Off, the editor never opens and the Text prompts stay on the command
    /// line: the form of the scripts (docs/adr/0054, point 5). On at first.
    void setTextEditorEnabled(bool enabled);

    [[nodiscard]] const render::Viewport& viewport() const { return m_viewport; }

    /// Fits the whole drawing in the view, and keeps the view left for
    /// restorePreviousView(). The pointer of the runner follows the mouse, as
    /// with setView(). Nothing without a session or for an empty drawing.
    void zoomExtents();

    [[nodiscard]] cmd::ViewArea view() const override;

    /// Shows `center` in the middle of the view, at `unitsPerPixel` drawing
    /// units per pixel, and keeps the view left for restorePreviousView().
    /// The runner gets exactly `unitsPerPixel` as its pixel size, as at
    /// level 1, and the view is no longer fitted to the drawing when it is
    /// first shown. The pointer of the runner follows the mouse, which stays
    /// on the screen, unless a directive gave it
    /// (DocumentSession::pointerFollowsMouse()). Nothing without a session.
    /// Precondition: unitsPerPixel > 0.
    void setView(const core::Vec2& center, double unitsPerPixel) override;

    bool restorePreviousView() override;

    void redraw() override { update(); }

    /// The "!view" of the control mode (docs/adr/0011) and of the assistant
    /// (docs/adr/0051): as setView(), but the previous views stay as they are,
    /// and changedByCommand() is false from now on.
    void setScriptView(const core::Vec2& center, double unitsPerPixel);

    /// The size in pixels that view() gives to the commands: that of the
    /// assistant's session while its requests run (docs/adr/0051, point 4),
    /// since the window keeps the size the user gave it. std::nullopt, as at
    /// first: the widget's own.
    void setCommandViewSize(std::optional<QSize> size) { m_commandViewSize = size; }

    /// setView() or restorePreviousView() has changed the view since the
    /// start or the last setScriptView(): the report writes "view:" then.
    [[nodiscard]] bool changedByCommand() const { return m_changedByCommand; }

    /// Draws with `style` from now on: the colours of grid, entities,
    /// preview, selection and snap marker.
    void setStyle(const render::SceneStyle& style);
    void setCurrentVertex(core::EntityId entity, int vertex);

    /// Shows the pointer of the mouse again when the cross drawn on the snap,
    /// which took its place (the magnet), is gone: an input may end the command
    /// that asked for the point while the mouse stays. The owner calls it after
    /// every input.
    void restoreCursor();

    bool editMText(core::EntityId entity);

signals:
    /// Cursor position in drawing units.
    void cursorMoved(double worldX, double worldY);
    /// Pixels per drawing unit changed.
    void scaleChanged(double pixelsPerUnit);
    /// A click was sent to the runner: the drawing, the prompt and what can
    /// be undone may have changed.
    void inputHandled();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    /// What last changed the view: the next step of the same mouse gesture
    /// does not keep the view again.
    enum class ViewChange : std::uint8_t { Other, Wheel, Drag };

    /// Keeps the current view of the session, about to change because of
    /// `change`, unless it goes on with the same mouse gesture.
    void keepView(ViewChange change);
    /// Shows a view without keeping the one left. Precondition: a session.
    void showView(const core::Vec2& center, double unitsPerPixel);
    /// Fits the drawing without keeping the view left. Precondition: a session.
    void fitDrawing();
    /// After a change of the view under a mouse that stays: the runner, the
    /// pointer drawn and the coordinates shown get the point now under it.
    /// Precondition: a session, whose runner has the new pixel size.
    void followStillMouse();
    void emitCursor(const QPointF& screenPos);
    /// The pointer of the mouse, or none while the cross drawn on the snap
    /// under it takes its place (the magnet). Nothing while panning.
    void refreshCursor();
    [[nodiscard]] core::Vec2 toWorld(const QPointF& screenPos) const;
    void submit(const cmd::Input& input);
    void closeTextEditor();
    /// The editor's confirmation, or Esc, handed to the runner.
    void confirmText();
    void confirmPropertyText(core::EntityId id);
    void cancelText();
    /// The left double click at `screenPos`: TEXTEDIT on the text there.
    /// False, and nothing done, when the runner is not at "Command:" or no
    /// text that TEXTEDIT edits is there.
    [[nodiscard]] bool editTextAt(const QPointF& screenPos);

    DocumentSession* m_session{nullptr};
    DynamicInputBox* m_dynamicInput{nullptr};
    render::Viewport m_viewport;
    render::SceneStyle m_style;
    QPointF m_cursorPosition;
    QPointF m_lastPanPos;
    QPointF m_leftPressPos;
    /// The pointer over the drawing, coloured against its background.
    QCursor m_cursor;
    bool m_panning{false};
    bool m_dragSelecting{false};
    bool m_initialFitDone{false};
    bool m_changedByCommand{false};
    std::optional<QSize> m_commandViewSize;
    ViewChange m_lastViewChange{ViewChange::Other};
    bool m_textEditorEnabled{true};
    /// After the viewport, which it keeps a reference to.
    TextEditorOverlay* m_textEditor{nullptr};
    QTimer* m_holdTimer{nullptr};
    std::optional<std::pair<core::EntityId, int>> m_currentVertex;
    std::optional<core::EntityId> m_propertyText;
};

}  // namespace tg::app
