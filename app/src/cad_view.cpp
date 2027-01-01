// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "cad_view.hpp"

#include "dynamic_input_box.hpp"
#include "main_window.hpp"
#include "qt_painter.hpp"
#include "text_editor_overlay.hpp"
#include "tg/cmd/value_format.hpp"
#include "tg/core/document_query.hpp"
#include "tg/core/math.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QWheelEvent>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <optional>
#include <variant>
#include <vector>

namespace tg::app {

namespace {

// Zoom factor applied for one standard wheel notch (120 units).
constexpr double kZoomPerNotch = 1.2;
constexpr double kWheelNotch = 120.0;
// Minimum pointer movement to consider a mouse press and release a drag
// gesture (AutoCAD's PICKDRAG = 2, docs/tappe/0.7/P12-finestra-trascinamento.md).
constexpr double kDragThresholdPixels = 5.0;
constexpr int kTrackingHoldMilliseconds = 500;
constexpr double kTrackingMarkHalfSizePx = 3.5;
constexpr double kCurrentVertexRadiusPx = 8.0;
constexpr double kHintOffsetPx = 14.0;
// The pick box of a click, 3 pixels on each side of the point
// (kPickBoxPixels of command_runner.cpp).
constexpr double kPickBoxPixels = 3.0;

core::Vec2 toVec2(const QPointF& point) {
    return {point.x(), point.y()};
}

// The pointer over the drawing: a thin cross whose arms stop at a square as
// large as the pick box (kPickBoxPixels of command_runner.cpp, 3 pixels on
// each side of the point), white on a dark background and black on a light one.
constexpr int kCursorArm = 30;
constexpr int kCursorBox = 3;
constexpr double kDarkLuminance = 128.0;

QCursor drawingCursor(const render::Color& background) {
    constexpr int kSide = (2 * kCursorArm) + 1;
    QPixmap pixmap(kSide, kSide);
    pixmap.fill(Qt::transparent);
    const double luminance =
        (0.299 * background.r) + (0.587 * background.g) + (0.114 * background.b);
    QPainter painter(&pixmap);
    painter.setPen(luminance < kDarkLuminance ? Qt::white : Qt::black);
    constexpr int kInner = kCursorArm - kCursorBox;
    constexpr int kOuter = kCursorArm + kCursorBox;
    painter.drawLine(0, kCursorArm, kInner - 1, kCursorArm);
    painter.drawLine(kOuter + 1, kCursorArm, kSide - 1, kCursorArm);
    painter.drawLine(kCursorArm, 0, kCursorArm, kInner - 1);
    painter.drawLine(kCursorArm, kOuter + 1, kCursorArm, kSide - 1);
    painter.drawRect(kInner, kInner, 2 * kCursorBox, 2 * kCursorBox);
    painter.end();
    return QCursor(pixmap, kCursorArm, kCursorArm);
}

/// True for the entity `id` of `document` that TEXTEDIT edits: a TEXT, an
/// MTEXT, a dimension, an ATTDEF or an INSERT with attributes
/// (docs/adr/0054, point 6), not on a locked layer, where no click selects
/// it (docs/adr/0023, point 4).
bool editableText(const core::Document& document, core::EntityId id) {
    const core::EntityRecord* record = document.find(id);
    if (record == nullptr) {
        return false;
    }
    const core::Layer* layer = document.layer(record->properties.layer);
    if (layer != nullptr && layer->locked) {
        return false;
    }
    const core::Entity& entity = record->entity;
    if (const auto* insert = std::get_if<core::Insert>(&entity)) {
        return !insert->attributes.empty();
    }
    return std::holds_alternative<core::Text>(entity) ||
           std::holds_alternative<core::MText>(entity) ||
           std::holds_alternative<core::Dimension>(entity) ||
           std::holds_alternative<core::AttributeDefinition>(entity);
}

}  // namespace

CadView::CadView(QWidget* parent)
    : QWidget(parent),
      m_dynamicInput(new DynamicInputBox(this)),
      m_textEditor(new TextEditorOverlay(this, m_viewport)),
      m_holdTimer(new QTimer(this)) {
    m_textEditor->setStyle(m_style);
    connect(m_textEditor, &TextEditorOverlay::confirmed, this, &CadView::confirmText);
    connect(m_textEditor, &TextEditorOverlay::cancelled, this, &CadView::cancelText);
    setMouseTracking(true);  // cursor coordinates without pressed buttons
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);  // we paint every pixel ourselves
    m_cursor = drawingCursor(m_style.background);
    setCursor(m_cursor);
    setMinimumSize(200, 150);
    m_holdTimer->setObjectName(QStringLiteral("trackingHoldTimer"));
    m_holdTimer->setSingleShot(true);
    m_holdTimer->setInterval(kTrackingHoldMilliseconds);
    connect(m_holdTimer, &QTimer::timeout, this, [this] {
        // A directive may have given the runner its own point since the mouse
        // stopped: the pause of the mouse must not take it away.
        if (m_session == nullptr || !m_session->pointerFollowsMouse()) {
            return;
        }
        m_session->runner().pointerHeld(toWorld(m_cursorPosition));
        update();
    });
}

void CadView::setSession(DocumentSession* session) {
    if (session == m_session) {
        return;
    }
    // The editor belongs to the request of the session left: it opens again,
    // from the request, when that session comes back.
    closeTextEditor();
    // A view not yet fitted to its drawing has nothing worth keeping.
    if (m_session != nullptr && m_initialFitDone) {
        m_session->setViewState({m_viewport.center(), m_viewport.scale()});
    }
    m_session = session;
    m_holdTimer->stop();
    // A gesture in progress belonged to the session left.
    if (m_panning) {
        m_panning = false;
        setCursor(m_cursor);
    }
    m_dragSelecting = false;
    m_lastViewChange = ViewChange::Other;
    m_dynamicInput->setSession(session);
    if (session == nullptr) {
        update();
        return;
    }
    if (const auto& state = session->viewState()) {
        // The runner of the session kept its own pixel size: it received
        // nothing while another session was shown.
        m_initialFitDone = true;
        m_viewport.setScale(state->scale);
        m_viewport.setCenter(state->center);
        emit scaleChanged(m_viewport.scale());
        emitCursor(m_cursorPosition);
        refreshTextEditor();
        update();
        return;
    }
    // First shown: fitted to its drawing now, or when the view is shown.
    m_initialFitDone = false;
    if (isVisible()) {
        m_initialFitDone = true;
        m_viewport.setScreenSize(width(), height());
        fitDrawing();
        // The pointer stays, the drawing under it changes: its coordinates
        // are those of the new view.
        emitCursor(m_cursorPosition);
    }
    refreshTextEditor();
    update();
}

void CadView::refreshTextEditor() {
    std::optional<cmd::TextEditRequest> request;
    if (m_session != nullptr && m_textEditorEnabled) {
        request = m_session->runner().textEditing();
    }
    // A properties edit is owned by the panel, not by the command runner.  An
    // ordinary window refresh must therefore not dismiss it merely because
    // the runner has no request of its own.
    if (m_propertyText && !request && m_session != nullptr && !m_session->runner().isActive()) {
        m_dynamicInput->hide();
        return;
    }
    if (request != m_textEditor->request()) {
        closeTextEditor();
        if (request) {
            m_textEditor->open(*request, m_session->document());
            // The keys go to the editor, even when the owner gives the focus
            // back to the view after an input of the command line.
            setFocusProxy(m_textEditor);
            m_textEditor->setFocus(Qt::OtherFocusReason);
        }
        update();
    }
    // The box of the dynamic input would cover the text being written.
    if (m_textEditor->isOpen()) {
        m_dynamicInput->hide();
    }
}

void CadView::setTextEditorEnabled(bool enabled) {
    m_textEditorEnabled = enabled;
    refreshTextEditor();
}

void CadView::closeTextEditor() {
    m_propertyText.reset();
    if (!m_textEditor->isOpen()) {
        return;
    }
    const bool hadFocus = m_textEditor->hasFocus();
    setFocusProxy(nullptr);
    m_textEditor->close();
    if (hadFocus) {
        setFocus(Qt::OtherFocusReason);
    }
}

void CadView::confirmText() {
    if (m_session == nullptr || !m_textEditor->isOpen()) {
        return;
    }
    if (m_propertyText) {
        confirmPropertyText(*m_propertyText);
        return;
    }
    const std::vector<cmd::Input> inputs = m_textEditor->confirmation();
    closeTextEditor();
    cmd::CommandRunner& runner = m_session->runner();
    for (const cmd::Input& input : inputs) {
        runner.submit(input);
    }
    refreshTextEditor();
    update();
    emit inputHandled();
}

void CadView::confirmPropertyText(core::EntityId id) {
    const std::string value = m_textEditor->value();
    const core::EntityRecord* record = m_session->document().find(id);
    const auto* old = record != nullptr ? std::get_if<core::MText>(&record->entity) : nullptr;
    m_propertyText.reset();
    closeTextEditor();
    if (old != nullptr && value != old->value && !m_session->editor().inTransaction()) {
        core::MText changed = *old;
        changed.value = value;
        m_session->editor().beginTransaction("Properties");
        if (m_session->editor().replace(id, std::move(changed))) {
            m_session->editor().commit();
        } else {
            m_session->editor().rollback();
        }
    }
    update();
    emit inputHandled();
}

void CadView::cancelText() {
    if (m_session == nullptr || !m_textEditor->isOpen()) {
        return;
    }
    const bool propertyText = m_propertyText.has_value();
    m_propertyText.reset();
    closeTextEditor();
    if (!propertyText) {
        m_session->runner().submit(cmd::CancelInput{});
    }
    refreshTextEditor();
    update();
    emit inputHandled();
}

bool CadView::editTextAt(const QPointF& screenPos) {
    if (m_session == nullptr) {
        return false;
    }
    cmd::CommandRunner& runner = m_session->runner();
    // At "Command:" only; the first click of the two may have opened a
    // selection rectangle, which the second closes.
    if (runner.isActive() || runner.selectionRectangle()) {
        return false;
    }
    const core::Document& document = m_session->document();
    const std::optional<core::EntityId> id =
        core::pickEntity(document, toWorld(screenPos), kPickBoxPixels * runner.pixelSize());
    if (!id || !editableText(document, *id)) {
        return false;
    }
    // TEXTEDIT takes one object already chosen as its first (PT11).
    if (!runner.replaceSelection({*id})) {
        return false;
    }
    runner.submitText("TEXTEDIT");
    refreshTextEditor();
    update();
    emit inputHandled();
    return true;
}

void CadView::zoomExtents() {
    // An empty drawing leaves the view as it is.
    if (m_session == nullptr || m_session->document().extents().isEmpty()) {
        return;
    }
    keepView(ViewChange::Other);
    fitDrawing();
}

void CadView::fitDrawing() {
    m_viewport.zoomToBox(m_session->document().extents());
    m_session->runner().setPixelSize(1.0 / m_viewport.scale());
    refreshCursor();
    emit scaleChanged(m_viewport.scale());
    update();
}

cmd::ViewArea CadView::view() const {
    // The pixel size of the runner is the scale as it was given: the one of
    // the viewport is its inverse, and the round trip may change its last bit.
    const QSize pixels = m_commandViewSize.value_or(size());
    return {m_viewport.center(),
            m_session != nullptr ? m_session->runner().pixelSize() : 1.0 / m_viewport.scale(),
            static_cast<double>(pixels.width()), static_cast<double>(pixels.height())};
}

void CadView::keepView(ViewChange change) {
    if (change == ViewChange::Other || change != m_lastViewChange) {
        m_session->previousViews().keep(view());
    }
    m_lastViewChange = change;
}

void CadView::setView(const core::Vec2& center, double unitsPerPixel) {
    if (m_session == nullptr) {
        return;
    }
    keepView(ViewChange::Other);
    m_changedByCommand = true;
    showView(center, unitsPerPixel);
}

bool CadView::restorePreviousView() {
    if (m_session == nullptr) {
        return false;
    }
    const std::optional<cmd::ViewArea> previous = m_session->previousViews().takeLast();
    if (!previous) {
        return false;
    }
    m_lastViewChange = ViewChange::Other;
    m_changedByCommand = true;
    showView(previous->center, previous->unitsPerPixel);
    return true;
}

void CadView::setScriptView(const core::Vec2& center, double unitsPerPixel) {
    if (m_session == nullptr) {
        return;
    }
    m_lastViewChange = ViewChange::Other;
    m_changedByCommand = false;
    showView(center, unitsPerPixel);
}

void CadView::showView(const core::Vec2& center, double unitsPerPixel) {
    assert(unitsPerPixel > 0.0 && "a view needs a positive scale");
    m_initialFitDone = true;
    m_viewport.setScale(1.0 / unitsPerPixel);
    m_viewport.setCenter(center);
    // Not 1 / m_viewport.scale(): the round trip may change the last bit,
    // and the pick and snap tolerances in pixels must be those of level 1.
    m_session->runner().setPixelSize(unitsPerPixel);
    emit scaleChanged(m_viewport.scale());
    // The mouse stays, the drawing under it changes: the runner gets the point
    // shown, so that a distance typed now takes its direction from there
    // (docs/adr/0008, point 6). The pointer of a directive stays at its point
    // of the drawing. While writing, the request of the editor stays the one it
    // opened on.
    if (m_session->pointerFollowsMouse() && !m_textEditor->isOpen()) {
        m_session->runner().pointerMoved(toWorld(m_cursorPosition));
    }
    refreshCursor();
    emitCursor(m_cursorPosition);
    update();
}

void CadView::setStyle(const render::SceneStyle& style) {
    m_style = style;
    m_textEditor->setStyle(style);
    m_cursor = drawingCursor(m_style.background);
    if (!m_panning) {
        setCursor(m_cursor);
    }
    update();
}

void CadView::setCurrentVertex(core::EntityId entity, int vertex) {
    m_currentVertex = std::pair{entity, vertex};
    update();
}

bool CadView::editMText(core::EntityId entity) {
    if (m_session == nullptr || m_session->editor().inTransaction() ||
        m_session->runner().isActive()) {
        return false;
    }
    const core::EntityRecord* record = m_session->document().find(entity);
    const auto* mtext = record != nullptr ? std::get_if<core::MText>(&record->entity) : nullptr;
    if (mtext == nullptr) {
        return false;
    }
    closeTextEditor();
    m_propertyText = entity;
    m_textEditor->open(cmd::TextEditRequest{entity, *mtext, mtext->value, std::nullopt},
                       m_session->document());
    setFocusProxy(m_textEditor);
    m_textEditor->setFocus(Qt::OtherFocusReason);
    update();
    return true;
}

void CadView::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    m_style.devicePixelRatio = devicePixelRatioF();
    QtPainter backend(painter);
    if (m_session == nullptr) {
        backend.clear(m_style.background);
        return;
    }
    const core::Document& document = m_session->document();
    const cmd::CommandRunner& runner = m_session->runner();
    render::renderScene(document, m_viewport, m_style, backend);
    render::renderHighlight(document, runner.selection().ids(), m_viewport, m_style, backend);
    render::renderHighlight(document, runner.highlighted(), m_viewport, m_style, backend);
    render::renderPreview(document, runner.preview(), m_viewport, m_style, backend);
    if (const auto rectangle = runner.selectionRectangle()) {
        render::renderSelectionRectangle(rectangle->first, rectangle->second, rectangle->crossing,
                                         m_viewport, m_style, backend);
    }
    if (const auto polar = runner.activePolar()) {
        const core::Vec2 direction = polar->point - polar->base;
        const double distance = direction.length();
        // A zero-length ray has no visible direction or angle.
        if (distance > 0.0) {
            const core::Vec2 base = m_viewport.worldToScreen(polar->base);
            const core::Vec2 point = m_viewport.worldToScreen(polar->point);
            const core::Vec2 screenDirection = point - base;
            // Long enough to cover the visible part, even with an offscreen base.
            const double extent = std::hypot(width(), height()) +
                                  (base - core::Vec2{width() * 0.5, height() * 0.5}).length();
            const core::Vec2 end = base + screenDirection * (extent / screenDirection.length());
            backend.setPen(m_style.snapMarker, 0.0, render::LineStyle::Dashed);
            backend.drawLine(base, end);
            double angle = std::atan2(direction.y, direction.x);
            if (angle < 0.0) {
                angle += core::kTwoPi;
            }
            const QString text = tr("Polar: %1 < %2°")
                                     .arg(QString::fromStdString(cmd::formatLength(distance)))
                                     .arg(QString::fromStdString(cmd::formatAngle(angle)));
            painter.drawText(QPointF(point.x + kHintOffsetPx, point.y - kHintOffsetPx), text);
        }
    }
    const cmd::CommandRunner::TrackingState& tracking = runner.tracking();
    backend.setPen(m_style.snapMarker, 0.0, render::LineStyle::Solid);
    for (const core::Vec2& acquired : tracking.acquired) {
        const core::Vec2 point = m_viewport.worldToScreen(acquired);
        backend.drawLine({point.x - kTrackingMarkHalfSizePx, point.y},
                         {point.x + kTrackingMarkHalfSizePx, point.y});
        backend.drawLine({point.x, point.y - kTrackingMarkHalfSizePx},
                         {point.x, point.y + kTrackingMarkHalfSizePx});
    }
    if (tracking.guidePoint) {
        const core::Vec2 point = m_viewport.worldToScreen(*tracking.guidePoint);
        backend.setPen(m_style.snapMarker, 0.0, render::LineStyle::Dashed);
        if (tracking.from) {
            const core::Vec2 direction = *tracking.guidePoint - *tracking.from;
            double angle = std::atan2(direction.y, direction.x);
            if (angle < 0.0) {
                angle += core::kTwoPi;
            }
            const QString text =
                tr("Endpoint: %1 < %2°")
                    .arg(QString::fromStdString(cmd::formatLength(direction.length())))
                    .arg(QString::fromStdString(cmd::formatAngle(angle)));
            painter.drawText(QPointF(point.x + kHintOffsetPx, point.y - kHintOffsetPx), text);
        }
    }
    backend.setPen(m_style.snapMarker, 0.0, render::LineStyle::Dashed);
    for (const auto& guide : tracking.guides) {
        if (guide.arc) {
            constexpr int kArcPieces = 96;
            std::vector<core::Vec2> points;
            points.reserve(kArcPieces + 1);
            const double sweep = guide.arc->sweep;
            for (int piece = 0; piece <= kArcPieces; ++piece) {
                const double angle =
                    guide.arc->startAngle + sweep * static_cast<double>(piece) / kArcPieces;
                points.push_back(m_viewport.worldToScreen(
                    guide.arc->center +
                    core::Vec2{std::cos(angle), std::sin(angle)} * guide.arc->radius));
            }
            backend.drawPolyline(points, false);
            continue;
        }
        const core::Vec2 origin = m_viewport.worldToScreen(guide.origin);
        const core::Vec2 next = m_viewport.worldToScreen(guide.origin + guide.direction);
        const core::Vec2 direction = next - origin;
        if (direction.length() == 0.0) {
            continue;
        }
        const double extent = 2.0 * (std::hypot(width(), height()) +
                                     (origin - core::Vec2{width() * 0.5, height() * 0.5}).length());
        const core::Vec2 delta = direction * (extent / direction.length());
        const bool ray =
            guide.kind == cmd::CommandRunner::TrackingState::ActiveGuide::Kind::Extension;
        backend.drawLine(ray ? origin : origin - delta, origin + delta);
    }
    render::renderGrips(runner.grips(), runner.hotGrip(), m_viewport, m_style, backend);
    if (m_currentVertex) {
        const auto selected = runner.selection().ids();
        if (selected.size() == 1 && selected.front() == m_currentVertex->first) {
            const core::EntityRecord* record = document.find(m_currentVertex->first);
            std::optional<core::Vec2> vertex;
            const int index = m_currentVertex->second;
            if (record != nullptr) {
                if (const auto* polyline = std::get_if<core::Polyline>(&record->entity);
                    polyline != nullptr && index >= 0 &&
                    static_cast<std::size_t>(index) < polyline->vertices().size()) {
                    vertex = polyline->vertices()[static_cast<std::size_t>(index)].position;
                } else if (const auto* solid = std::get_if<core::Solid>(&record->entity);
                           solid != nullptr && index >= 0 &&
                           static_cast<std::size_t>(index) < solid->vertices.size()) {
                    vertex = solid->vertices.at(static_cast<std::size_t>(index));
                } else if (const auto* spline = std::get_if<core::Spline>(&record->entity);
                           spline != nullptr) {
                    if (index < 0 &&
                        static_cast<std::size_t>(-index - 1) < spline->fitPoints.size()) {
                        vertex = spline->fitPoints.at(static_cast<std::size_t>(-index - 1));
                    } else if (index >= 0 &&
                               static_cast<std::size_t>(index) < spline->controlPoints.size()) {
                        vertex = spline->controlPoints.at(static_cast<std::size_t>(index));
                    }
                }
            }
            if (!vertex) {
                m_currentVertex.reset();
                return;
            }
            const core::Vec2 center = m_viewport.worldToScreen(*vertex);
            constexpr std::size_t kPieces = 32;
            std::array<core::Vec2, kPieces> circle{};
            for (std::size_t piece = 0; piece < kPieces; ++piece) {
                const double angle =
                    core::kTwoPi * static_cast<double>(piece) / static_cast<double>(kPieces);
                circle.at(piece) =
                    center + core::Vec2{std::cos(angle), std::sin(angle)} * kCurrentVertexRadiusPx;
            }
            backend.setPen(m_style.highlight, 0.0, render::LineStyle::Solid);
            backend.drawPolyline(circle, true);
        } else {
            m_currentVertex.reset();
        }
    }
    // Above everything, so that the preview never hides it.
    if (const auto snap = runner.activeSnap()) {
        render::renderSnapMarker(*snap, m_viewport, m_style, backend);
        if (const auto* window = qobject_cast<const MainWindow*>(this->window());
            window != nullptr && window->snapMagnet()) {
            const core::Vec2 point = m_viewport.worldToScreen(snap->point);
            painter.setPen(m_style.background.r + m_style.background.g + m_style.background.b <
                                   3 * kDarkLuminance
                               ? Qt::white
                               : Qt::black);
            painter.drawLine(QPointF(point.x - kCursorArm, point.y),
                             QPointF(point.x - kCursorBox - 1, point.y));
            painter.drawLine(QPointF(point.x + kCursorBox + 1, point.y),
                             QPointF(point.x + kCursorArm, point.y));
            painter.drawLine(QPointF(point.x, point.y - kCursorArm),
                             QPointF(point.x, point.y - kCursorBox - 1));
            painter.drawLine(QPointF(point.x, point.y + kCursorBox + 1),
                             QPointF(point.x, point.y + kCursorArm));
            painter.drawRect(
                QRectF(point.x - kCursorBox, point.y - kCursorBox, 2 * kCursorBox, 2 * kCursorBox));
        }
    }
}

void CadView::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    m_viewport.setScreenSize(width(), height());
    m_textEditor->setGeometry(rect());
    emitCursor(m_cursorPosition);
}

void CadView::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    if (!m_initialFitDone) {
        m_initialFitDone = true;
        m_viewport.setScreenSize(width(), height());
        // Not zoomExtents(): nobody saw the view left, so it is not kept.
        if (m_session != nullptr) {
            fitDrawing();
        }
    }
}

void CadView::wheelEvent(QWheelEvent* event) {
    const double notches = event->angleDelta().y() / kWheelNotch;
    if (notches == 0.0 || m_session == nullptr) {
        event->ignore();
        return;
    }
    keepView(ViewChange::Wheel);
    m_viewport.zoomAt(toVec2(event->position()), std::pow(kZoomPerNotch, notches));
    m_session->runner().setPixelSize(1.0 / m_viewport.scale());
    refreshCursor();
    emit scaleChanged(m_viewport.scale());
    emitCursor(event->position());
    update();
    event->accept();
}

void CadView::mousePressEvent(QMouseEvent* event) {
    if (m_session == nullptr) {
        QWidget::mousePressEvent(event);
        return;
    }
    cmd::CommandRunner& runner = m_session->runner();
    if (event->button() == Qt::LeftButton) {
        const bool hadRectangle = runner.selectionRectangle().has_value();
        const cmd::PickAction action = event->modifiers().testFlag(Qt::ShiftModifier)
                                           ? cmd::PickAction::Remove
                                           : cmd::PickAction::Add;
        runner.click(toWorld(event->position()), action);
        m_leftPressPos = event->position();
        m_dragSelecting = !hadRectangle && runner.selectionRectangle().has_value();
        update();
        emit inputHandled();
        event->accept();
        return;
    }
    if (event->button() == Qt::RightButton) {
        submit(cmd::ConfirmInput{});
        event->accept();
        return;
    }
    if (event->button() == Qt::MiddleButton) {
        m_panning = true;
        if (m_lastViewChange == ViewChange::Drag) {
            m_lastViewChange = ViewChange::Other;  // each drag is a change of its own
        }
        m_lastPanPos = event->position();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void CadView::mouseMoveEvent(QMouseEvent* event) {
    m_holdTimer->stop();
    if (m_panning) {
        const QPointF delta = event->position() - m_lastPanPos;
        m_lastPanPos = event->position();
        if (m_session != nullptr && !delta.isNull()) {
            keepView(ViewChange::Drag);
        }
        m_viewport.panByPixels(toVec2(delta));
        update();
    }
    // While writing, the request stays the one the editor opened on.
    const bool editing = m_textEditor->isOpen();
    if (m_session != nullptr && !editing && !m_panning) {
        cmd::CommandRunner& runner = m_session->runner();
        runner.pointerMoved(toWorld(event->position()));
        m_session->setPointerFollowsMouse(true);
        refreshCursor();
        if (runner.isActive() || runner.selectionRectangle()) {
            update();  // the preview or selection rectangle follows the pointer
        }
    }
    emitCursor(event->position());
    if (m_session != nullptr && !m_panning && !editing) {
        m_holdTimer->start();
    }
    QWidget::mouseMoveEvent(event);
}

void CadView::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_dragSelecting && m_session != nullptr) {
        m_dragSelecting = false;
        const double dx = event->position().x() - m_leftPressPos.x();
        const double dy = event->position().y() - m_leftPressPos.y();
        const double distance = std::hypot(dx, dy);
        cmd::CommandRunner& runner = m_session->runner();
        if (distance > kDragThresholdPixels && runner.selectionRectangle()) {
            const cmd::PickAction action = event->modifiers().testFlag(Qt::ShiftModifier)
                                               ? cmd::PickAction::Remove
                                               : cmd::PickAction::Add;
            runner.click(toWorld(event->position()), action);
            update();
            emit inputHandled();
            event->accept();
            return;
        }
    }
    if (event->button() == Qt::MiddleButton && m_panning) {
        m_panning = false;
        setCursor(m_cursor);
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void CadView::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::MiddleButton) {
        zoomExtents();
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && editTextAt(event->position())) {
        event->accept();
        return;
    }
    // Otherwise a second click, as before (QWidget calls mousePressEvent()).
    QWidget::mouseDoubleClickEvent(event);
}

void CadView::emitCursor(const QPointF& screenPos) {
    m_cursorPosition = screenPos;
    const core::Vec2 world = toWorld(screenPos);
    // Its box stays hidden while the editor is open.
    if (!m_textEditor->isOpen()) {
        m_dynamicInput->updatePointer(world, screenPos.toPoint());
    }
    emit cursorMoved(world.x, world.y);
}

void CadView::refreshCursor() {
    if (m_panning) {
        return;
    }
    // On the snap of a directive the cross is drawn too, but the mouse is
    // elsewhere and keeps its pointer.
    const auto* window = qobject_cast<const MainWindow*>(this->window());
    const bool crossInstead = window != nullptr && window->snapMagnet() && m_session != nullptr &&
                              m_session->pointerFollowsMouse() && m_session->runner().activeSnap();
    setCursor(crossInstead ? QCursor(Qt::BlankCursor) : m_cursor);
}

void CadView::restoreCursor() {
    if (cursor().shape() == Qt::BlankCursor) {
        refreshCursor();
    }
}

core::Vec2 CadView::toWorld(const QPointF& screenPos) const {
    return m_viewport.screenToWorld(toVec2(screenPos));
}

void CadView::submit(const cmd::Input& input) {
    m_session->runner().submit(input);
    update();
    emit inputHandled();
}

}  // namespace tg::app
