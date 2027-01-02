// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/cmd/command.hpp"
#include "tg/cmd/command_registry.hpp"
#include "tg/cmd/drawing_aids.hpp"
#include "tg/cmd/input.hpp"
#include "tg/cmd/selection_set.hpp"
#include "tg/core/arc_geometry.hpp"
#include "tg/core/document.hpp"
#include "tg/core/document_query.hpp"
#include "tg/core/entity_id.hpp"
#include "tg/core/snap_points.hpp"
#include "tg/core/vec2.hpp"
#include "tg/edit/editor.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tg::cmd {

/// What a click does to the selection.
enum class PickAction : std::uint8_t { Add, Remove };  ///< Remove: Shift held

/// A selection rectangle being traced, in drawing coordinates.
struct SelectionRectangle {
    core::Vec2 first;
    core::Vec2 second;     ///< follows the pointer
    bool crossing{false};  ///< second.x < first.x

    friend constexpr bool operator==(const SelectionRectangle&,
                                     const SelectionRectangle&) = default;
};

/// Runs one command at a time and turns what the user types into inputs,
/// so that the syntax is the same in every command (docs/adr/0005).
///
/// With no command running, typed text is a command name or alias; empty
/// text (Enter) or a ConfirmInput repeats the last command. U, UNDO and REDO
/// are handled here, and only work with no command running.
///
/// With a command running, empty text becomes ConfirmInput, except at a
/// Selection prompt. At a Text prompt all other text becomes TextInput
/// unchanged, spaces included. Otherwise options become KeywordInput, bare
/// numbers at Distance, Angle or Number prompts become ValueInput (angles
/// converted from degrees to radians, numbers as typed), and coordinates
/// become PointInput. Invalid input writes the message for that prompt
/// kind ("Requires a number." at a Number prompt) and the question stays
/// (docs/adr/0014 and docs/adr/0032, point 2).
///
/// Object prompts (docs/adr/0032, point 1). A click, a typed coordinate
/// (absolute, or relative to the last point) or a PointInput given with
/// submit() picks the entity there with core::pickEntity(), within 3
/// pixels, and hands it to the command as ObjectInput, with shift true for
/// a click with PickAction::Remove. An entity on a locked layer is not
/// picked: the runner writes "1 was on a locked layer." and the question
/// stays; with no entity there the question stays, without messages. Other
/// typed text writes "Invalid point or option.". Drawing aids never
/// correct these points.
///
/// Selection prompts (docs/adr/0032, point 3). The runner builds a selection
/// as it does for "Select objects:", with the same gestures, written
/// options and messages, while the command's prompt stays shown. Enter, or
/// a ConfirmInput, hands the command a SelectionInput with the ids chosen,
/// empty if none. The options of the prompt become KeywordInput, before the
/// written options; the selection built so far is then dropped, as it is
/// whenever the command receives an input at this prompt. A CancelInput
/// closes an open rectangle, or else cancels the command.
/// A CancelInput calls Command::cancel() and ends the command: the command
/// closes its transaction, keeping completed work or rolling it back
/// (docs/adr/0015).
///
/// Selection (docs/adr/0008). With no command running, and while asking
/// "Select objects:" for a command that needsSelection(), clicks build the
/// selection: a click within 3 pixels of an entity adds it (or removes it,
/// with PickAction::Remove); a click in the void opens a rectangle, whose
/// second corner follows the pointer, and the next click closes it and adds
/// (or removes, by the action of that click) the entities it selects: by
/// window if the second corner is to the right of the first, by crossing if
/// it is to the left. While the rectangle is open the prompt is "Specify
/// opposite corner:", and a CancelInput closes it.
///
/// - With no command running the gestures build the current selection,
///   without messages. A CancelInput with no open rectangle clears it.
/// - A command that needsSelection() starts at once with the current
///   selection, if there is one; otherwise the runner asks "Select
///   objects:". After each gesture it writes "<n> found, <t> total", where
///   n counts the entities the gesture found, or "<n> removed, <t> total",
///   where n counts those actually removed. Enter ends the question: with a
///   selection the runner calls start() and hands it over with one
///   SelectionInput; without, the command ends with no effect. A CancelInput
///   with no open rectangle cancels the command.
/// - Starting a command that does not need a selection, the end of every
///   command, U, UNDO and REDO clear the selection; the end of a grip edit
///   does not (see "Grips" below).
///
/// Grips (docs/adr/0034, points 1 and 3). With no command running, the
/// entities of the selection, when it holds at most kMaxGripEntities of
/// them, show their core::gripPoints(). A click with PickAction::Add and no
/// open rectangle that falls in the square of a grip (kGripSizePixels on a
/// side, centred on the grip) makes that grip hot instead of being a
/// selection gesture: of the grips whose square holds the click, the nearest,
/// and at equal distance the one of the entity with the highest identifier,
/// as core::pickEntity(). The runner then runs a command of its own, which
/// is not in the registry: it writes "** STRETCH **" and asks "Specify
/// stretch point:", a Point prompt whose base point is the hot grip, so
/// snap, ortho and polar start from there. The point moves the grip with
/// core::moveGrip() in one undo step, "Grip edit"; an invalid result changes
/// nothing and writes "Invalid grip edit.". Enter and Esc leave the grip
/// without changes. After the edit, after Enter and after Esc the selection
/// stays, with its grips.
///
/// Written selection (docs/adr/0032, point 4). While asking "Select
/// objects:" or at a Selection prompt, typed text is read, in any case, as:
/// - a coordinate, absolute or relative to the last point: the same as a
///   click there with PickAction::Add;
/// - W or C (Window, Crossing): the prompt becomes "Specify first corner:";
///   the next point, typed or clicked, opens a rectangle that selects by
///   window, or by crossing, whatever the direction of its second corner;
/// - ALL: every entity on a visible layer, as one gesture, so entities on
///   locked layers are discarded and counted as for a rectangle; the most
///   recent first (highest identifier), as AutoCAD gives them
///   (docs/adr/0056, point 1);
/// - L (Last): the visible entity with the highest identifier, if any, as
///   one gesture;
/// - P (Previous): the previous selection set, without the entities erased
///   since, as one gesture; "No previous selection set." if none is left.
/// Other text writes "Invalid selection.". While a corner is asked for,
/// "Specify first corner:" or "Specify opposite corner:", text that is not
/// a coordinate writes "Invalid point or option.". Enter ends the question
/// as usual, dropping the corner being asked for.
///
/// The previous selection set (docs/tappe/0.8.1/PT34-last-previous.md,
/// point 2) is the selection of the last question for objects that ended
/// with some: the one a command that needsSelection() starts with, typed or
/// preselected, or the one handed over at a Selection prompt. A question
/// that ends without objects, or is cancelled, leaves it as it is. It
/// belongs to the document: U, UNDO and REDO leave it, a NEW or OPEN that
/// replaces the document of this runner drops it.
///
/// Locked layers (docs/adr/0023, point 4). A gesture that adds entities
/// never selects those on a locked layer: it discards them, with a command
/// or without. While the runner asks "Select objects:", a gesture that
/// discarded some writes "<n> found, <t> total", where n counts the entities
/// it took in, and then "1 was on a locked layer." or "<n> were on a locked
/// layer."; with no command running it writes nothing. A gesture that takes
/// entities out says nothing about locked layers.
///
/// Points, options and selections given with submit() while the runner is
/// selecting are ignored, except the options of a Selection prompt, which
/// reach the command. A SelectionInput or an ObjectInput given with submit()
/// is always ignored: only the runner hands selections and objects to
/// commands.
///
/// Drawing aids (docs/adr/0008 and docs/adr/0014). While a command asks for
/// a point, distance, angle or number, the points given
/// with the mouse are corrected: the pointer handed to the command, so the
/// preview follows, and the point of a click. If object snap is on and
/// core::findSnap() finds a snap within 10 pixels, its point is used; else,
/// with ortho on and a Command::basePoint(), orthoPoint() from it; else the
/// point is left as it is. Snap wins over ortho. The base point belongs to
/// the running command: the first point of a command is never aligned to a
/// point of the previous one. Typed coordinates are never corrected, but a
/// distance typed alone ("50") at a Point prompt takes its direction from the pointer
/// corrected against the last point it is measured from, so with ortho on
/// it follows the horizontal or the vertical through that point.
/// Object snap tracking (docs/adr/0049). With tracking and object snap on,
/// pointerHeld() on a snap point, while a command asks for a point,
/// acquires it, or releases it if it is acquired already; the eighth point
/// drops the oldest. Every point acquired gives a horizontal and a vertical
/// guide. The pointer within the snap aperture of two guides of different
/// points goes to their crossing; within that of one guide, onto the guide;
/// with polar on and a base point, the polar ray the pointer is on crosses
/// the guides too. Priority: snap, crossing, guide, polar, ortho, pointer.
/// A distance typed alone at a Point prompt, while a single guide is active,
/// puts the point at that distance from the guide's acquired point, along
/// the guide, towards the pointer. The acquired points are dropped whenever
/// the command receives an input, finishes or is cancelled, and when
/// tracking or object snap is switched off.
///
/// Extension and Parallel (docs/adr/0057, points 3-5;
/// docs/tappe/0.8.1/PT31-prolungamento-parallelo.md). Their holds work with
/// tracking off too, with object snap and their mode on (see pointerHeld()),
/// in the same list of at most seven acquisitions. An extension is a guide:
/// the ray beyond the end of a line or of a straight polyline segment, the
/// rest of the circle beyond the end of an arc; a direction gives the line
/// through the base point of the command with that direction. Any two guides
/// of different acquisitions that catch the pointer give their crossing
/// (solid-space's intersection of the extended lines; an arc extension
/// crosses only straight guides, on its part beyond the end), and the polar
/// ray crosses them too. Ties: see detail::trackPoint() (object_tracking.hpp).
/// A distance typed alone along a single extension of a line, or a parallel,
/// is measured from its end or from the base point of the command, towards
/// the pointer; along an arc extension, along the arc, from its end. A
/// negative distance along an extension, or one beyond the other end of the
/// arc, gives no point there: the number is then a direct distance, as
/// without guides. Switching a mode off drops the part of every acquisition
/// that depends on it (tracking: the points; Extension: the extensions;
/// Parallel: the directions; object snap: everything), and switching it on
/// again does not bring it back; an acquisition left empty is dropped.
///
/// Points given with submit() are never corrected: they are the exact
/// points of scripts and tests. While selecting, and at Object prompts,
/// nothing is corrected: at an Object prompt the command receives the
/// pointer as it is.
///
/// Descriptions (docs/adr/0026, point 3). Every prompt that the running
/// command shows, after start() and after each input it handles, must
/// match one PromptDescription of its command; an empty text is not a
/// prompt. The runner's own prompts ("Select objects:", "Specify first
/// corner:", "Specify opposite corner:", "Specify stretch point:",
/// "Command:") are not checked. A prompt that matches none calls the
/// description check.
///
/// The registry and the editor must outlive the runner.
class CommandRunner {
public:
    /// Called with a message when a running command shows a prompt that its
    /// description lacks (docs/adr/0026, point 3).
    using DescriptionCheck = std::function<void(const std::string& message)>;

    CommandRunner(const CommandRegistry& registry, edit::Editor& editor);

    // The context hands commands a callback bound to this object.
    CommandRunner(const CommandRunner&) = delete;
    CommandRunner& operator=(const CommandRunner&) = delete;
    CommandRunner(CommandRunner&&) = delete;
    CommandRunner& operator=(CommandRunner&&) = delete;
    ~CommandRunner() = default;

    /// The environment commands are typed in (docs/adr/0041, point 6):
    /// "drawing2d" until set. Precondition: no command is running.
    void setEnvironment(std::string id);
    [[nodiscard]] const std::string& environment() const;

    /// Text from the command line; empty text means Enter. Leading and
    /// trailing white space is ignored except at a Text prompt.
    void submitText(std::string_view text);

    /// Input from the mouse and the keyboard.
    void submit(const Input& input);

    /// The pointer moved to `point`, in drawing coordinates. Gives the
    /// direction of distances typed alone ("50") and the second corner of an
    /// open selection rectangle. While a command asks for a point, the
    /// command receives it corrected by the drawing aids.
    void pointerMoved(const core::Vec2& point);

    /// The pointer stays on `point` long enough to acquire or release a snap
    /// point, an extension or a direction (docs/adr/0049, point 2;
    /// docs/adr/0057, point 3). Same as pointerMoved() otherwise.
    ///
    /// Only while a command asks for a point, with object snap on. The hold
    /// takes the snap that wins with the snap modes (core::findSnapHit(),
    /// from the base point), except that with Extension on the ends of the
    /// lines, the arcs and the end segments of the open polylines compete as
    /// Endpoint even with Endpoint off (only for the hold: the click and the
    /// preview do not see them). Then:
    /// - a snap point (not Nearest nor Center) wins: with tracking on, its
    ///   point is acquired, an Endpoint only with Endpoint on; with Extension
    ///   on and an Endpoint of one of those curves, its extension too;
    /// - otherwise: with tracking on, the point of a Nearest or a Center that
    ///   wins; with Parallel on and a base point, the direction of the line,
    ///   or of the straight polyline segment, that a click within the snap
    ///   aperture picks (core::pickEntity(), then the earliest nearest
    ///   segment), if the pointer is farther than the aperture from both its
    ///   ends.
    /// What one hold acquires is one Acquisition. A hold that finds the point,
    /// the extension (the same entity, segment and end) or the direction (the
    /// same entity and segment) of an acquisition releases that whole
    /// acquisition instead; the eighth acquisition drops the oldest.
    void pointerHeld(const core::Vec2& point);

    /// Object snap tracking (docs/adr/0049) and the guides of Extension and
    /// Parallel (docs/adr/0057, points 3-5): what is acquired and what the
    /// guides do to the pointer.
    struct TrackingState {
        /// What one hold acquired (docs/tappe/0.8.1/PT31-prolungamento-parallelo.md,
        /// point 1). At least one of the three is set.
        struct Acquisition {
            /// The extension of a line, of an arc or of the first or last
            /// segment of an open polyline, beyond one of its ends.
            struct Extension {
                core::EntityId entity;
                std::optional<std::size_t> segment;  ///< for a polyline
                bool atStart{false};                 ///< the start of the curve or segment
                core::Vec2 end;                      ///< the end acquired, as the snap gives it
                /// A straight extension: the direction away from the other
                /// end, not normalized; the ray starts at `end`.
                core::Vec2 direction;
                /// An arc extension: the rest of its circle, from the angle of
                /// `end`, turning away from the arc, up to its other end.
                std::optional<core::ArcGeometry> beyond;

                friend bool operator==(const Extension&, const Extension&) = default;
            };

            /// The line, or the straight polyline segment, whose direction
            /// is acquired.
            struct Parallel {
                core::EntityId entity;
                std::optional<std::size_t> segment;  ///< for a polyline
                core::Vec2 start;
                core::Vec2 end;

                friend bool operator==(const Parallel&, const Parallel&) = default;
            };

            std::optional<core::Vec2> point;     ///< a point of the tracking
            std::optional<Extension> extension;  ///< with Extension on
            std::optional<Parallel> parallel;    ///< with Parallel on

            friend bool operator==(const Acquisition&, const Acquisition&) = default;
        };

        /// A guide that gives the point (docs/tappe/0.8.1/PT31, point 2):
        /// what the view draws, without rebuilding anything.
        struct ActiveGuide {
            enum class Kind : std::uint8_t { Horizontal, Vertical, Extension, Parallel };
            Kind kind{Kind::Horizontal};
            std::size_t acquisition{0};  ///< its index in `acquisitions`
            /// The point acquired, the end of the extension or the base point.
            core::Vec2 origin;
            /// A straight guide: (1,0) and (0,1) for the whole horizontal and
            /// vertical lines through `origin`, the direction of the ray of a
            /// straight extension, that of the whole parallel line through the
            /// base point. Not normalized.
            core::Vec2 direction;
            /// An arc extension instead: the part of the circle beyond `origin`.
            std::optional<core::ArcGeometry> arc;

            friend bool operator==(const ActiveGuide&, const ActiveGuide&) = default;
        };

        /// The points of the tracking among the acquisitions, oldest first.
        std::vector<core::Vec2> acquired;
        /// Oldest first, at most kMaxAcquired.
        std::vector<Acquisition> acquisitions;
        std::optional<core::Vec2> guidePoint;  // the point the guides give
        enum class Guide : std::uint8_t {
            None,
            Horizontal,
            Vertical,
            Crossing,
            WithPolar,
            Extension,
            Parallel
        } guide{Guide::None};
        /// The point acquired of a single guide: for an extension its end,
        /// for a parallel the base point.
        std::optional<core::Vec2> from;
        /// The guides that give guidePoint: one for a single guide and for a
        /// crossing with the polar ray (the ray is activePolar()), two for a
        /// crossing, that of the more recent acquisition first. Empty with
        /// Guide::None.
        std::vector<ActiveGuide> guides;
    };

    /// At most this many acquisitions (docs/adr/0049, point 2; docs/adr/0057,
    /// point 3).
    static constexpr std::size_t kMaxAcquired = 7;

    /// The tracking state: the guide fields are computed on each call, as
    /// activeSnap() is, from the last pointer position and the drawing as it
    /// is now; they are empty when no command asks for a point, or when the
    /// snap wins.
    [[nodiscard]] const TrackingState& tracking() const;

    /// Drawing units per screen pixel; the view sets it at every zoom.
    /// Pick box and snap aperture, defined in pixels, follow it. While a
    /// command asks for a point, a change hands the command the pointer
    /// corrected again, since the snap may have changed.
    /// Precondition: > 0. Default 1.
    void setPixelSize(double drawingUnitsPerPixel);

    /// The size of a pixel last set with setPixelSize(): what a host hands
    /// the runner of a document it opens, as the view stays.
    [[nodiscard]] double pixelSize() const { return m_pixelSize; }

    /// Left click in the view, in drawing coordinates (docs/adr/0008). While
    /// selecting it is a selection gesture; at an Object prompt it picks an
    /// entity; at a Point, Distance, Angle or Number prompt it becomes a
    /// PointInput, corrected by the drawing aids. Text prompts ignore it.
    void click(const core::Vec2& point, PickAction action);

    /// Object snap and ortho. While a command asks for a point, a change
    /// hands the command the pointer corrected again, so that the preview
    /// follows the new settings without waiting for the pointer to move.
    void setDrawingAids(const DrawingAids& aids);

    [[nodiscard]] const DrawingAids& drawingAids() const { return m_drawingAids; }

    /// AutoCAD's GRIPOBJLIMIT (docs/adr/0034, point 1): above this many
    /// selected entities no grip is shown.
    static constexpr std::size_t kMaxGripEntities = 100;
    /// Side of the grip square, in screen pixels (docs/adr/0034, point 3).
    static constexpr double kGripSizePixels = 10.0;

    /// The grips to draw (docs/adr/0034, point 1): those of the idle selection,
    /// when no command runs and it holds at most kMaxGripEntities entities.
    [[nodiscard]] std::vector<core::Vec2> grips() const;

    /// The hot grip, while a grip is being stretched.
    [[nodiscard]] std::optional<core::Vec2> hotGrip() const { return m_hotGrip; }

    /// The snap the pointer is on, for the marker; std::nullopt if none or
    /// if no command is asking for a point, distance, angle or number. Computed on each call, from
    /// the last pointer position and the drawing as it is now.
    [[nodiscard]] std::optional<core::SnapPoint> activeSnap() const;

    /// The base and projected point of an active polar ray, for the view.
    /// Uses the same aperture, base and priority as aidedPoint(): none while
    /// a guide or a crossing of object snap tracking wins; at a crossing of a
    /// guide with the polar ray, `point` is that crossing.
    struct PolarTracking {
        core::Vec2 base;
        core::Vec2 point;
    };

    [[nodiscard]] std::optional<PolarTracking> activePolar() const;

    /// The base point of the running command's prompt (Command::basePoint()),
    /// which ortho, polar and the dynamic input measure from
    /// (docs/adr/0042, point 2); std::nullopt with no command running and
    /// while asking "Select objects:" for one.
    [[nodiscard]] std::optional<core::Vec2> basePoint() const;

    /// The point a click at `position` would hand the running command: at a
    /// Point, Distance, Angle or Number prompt corrected by snap, ortho and
    /// polar as click() does; otherwise `position` as it is. Changes nothing.
    [[nodiscard]] core::Vec2 clickPoint(const core::Vec2& position) const;

    /// True while a command is running, including while asking "Select
    /// objects:" for it.
    [[nodiscard]] bool isActive() const { return m_command != nullptr; }

    /// True while the running command asks for Text: the view then treats
    /// the space bar as a character, not as Enter.
    [[nodiscard]] bool acceptsText() const;

    /// True with no command running, while asking "Select objects:" and at a
    /// Selection prompt of the running command.
    [[nodiscard]] bool isSelecting() const { return !m_command || inSelectionQuestion(); }

    /// The current selection, or the one being built for a command.
    [[nodiscard]] const SelectionSet& selection() const { return m_selection; }

    /// Replaces the idle selection without messages; false while a command runs.
    [[nodiscard]] bool replaceSelection(std::vector<core::EntityId> ids);

    /// The rectangle being traced, if any.
    [[nodiscard]] std::optional<SelectionRectangle> selectionRectangle() const {
        return m_rectangle;
    }

    /// "Specify opposite corner:" with an open rectangle, "Specify first
    /// corner:" after a written W or C, "Select objects:" while asking for a
    /// selection, otherwise the prompt of the running command, or "Command:"
    /// with none.
    [[nodiscard]] std::string promptText() const;

    /// The structured question, including file-dialog metadata, for the UI:
    /// the running command's, unless the runner asks its own question.
    [[nodiscard]] Prompt prompt() const;

    /// The entities the running command highlights (Command::highlighted()),
    /// empty with none or while asking "Select objects:" for it.
    [[nodiscard]] std::span<const core::EntityId> highlighted() const;

    /// The preview of the running command, empty with none or while asking
    /// for a selection.
    [[nodiscard]] std::span<const core::Entity> preview() const;

    /// The running command's editor request, if it is asking for editable text.
    [[nodiscard]] std::optional<TextEditRequest> textEditing() const {
        return m_command && !m_askingSelection ? m_command->textEditing() : std::nullopt;
    }

    /// The running command's attribute-dialog request, if any.
    [[nodiscard]] std::optional<core::EntityId> attributeEditing() const {
        return m_command && !m_askingSelection ? m_command->attributeEditing() : std::nullopt;
    }

    /// File access for commands, not owned. nullptr disables file commands.
    void setFileAccess(io::FileAccess* files);

    /// Document file for commands, borrowed and required to outlive this runner.
    /// Passing nullptr selects the runner's own file.
    void setDocumentFile(edit::DocumentFile* file);

    /// Carries session variables to a newly opened drawing's runner.
    void setDefaults(CommandDefaults defaults) { context().defaults = std::move(defaults); }

    /// The active file, either borrowed or owned by the runner.
    [[nodiscard]] const edit::DocumentFile& documentFile() const { return context().file; }

    /// The documents NEW and OPEN open (docs/adr/0041, point 2), borrowed:
    /// the host must outlive this runner. nullptr, the default: NEW and OPEN
    /// replace the document of this runner, as in the unit tests that build
    /// a runner alone.
    void setDocumentHost(DocumentHost* host);

    /// The view of the document of this runner, for the commands that change
    /// it, borrowed: it must outlive this runner. nullptr, the default: no
    /// view. The host calls setPixelSize() at every change of the scale.
    void setViewHost(ViewHost* view);

    /// AutoCAD script sequences (ADR 0032, points 6-8). Default false.
    void setScriptSequences(bool on);

    /// Where messages go (the history of the command line). An empty
    /// function discards them.
    void setMessageSink(std::function<void(std::string)> sink);

    /// The default check writes the message to std::cerr and calls
    /// std::abort(), so that any test fails. An empty function turns the check
    /// off, as the application does outside --script.
    void setDescriptionCheck(DescriptionCheck check);

private:
    void startCommand(std::string_view text);
    void beginCommand();
    void repeatLastCommand();
    void handleTypedWhileActive(std::string_view text);
    /// Text at a Text prompt.
    void typedText(std::string_view text, const Prompt& prompt);
    /// Text at a Point, Distance or Angle prompt.
    void typedPoint(std::string_view text, const Prompt& prompt);
    /// Text at a Number prompt.
    void typedNumber(std::string_view text, const Prompt& prompt);
    /// Text at an Object prompt.
    void typedObject(std::string_view text, const Prompt& prompt);
    /// Text at a Selection prompt of the running command.
    void typedAtSelectionPrompt(std::string_view text, const Prompt& prompt);
    /// Written selection, shared by "Select objects:" and Selection prompts.
    void typedSelection(std::string_view text);
    /// Forwards the keyword of `prompt` that `text` names; false if none.
    bool forwardKeyword(std::string_view text, const Prompt& prompt);
    /// A typed coordinate, absolute or relative to the last point, as a point
    /// that needs no pointer; std::nullopt if `text` is none.
    [[nodiscard]] std::optional<core::Vec2> typedPosition(std::string_view text) const;
    void submitWhileAskingSelection(const Input& input);
    void submitAtSelectionPrompt(const Input& input);
    void endSelectionQuestion();
    /// Enter at a Selection prompt: hands over what has been chosen.
    void endSelectionPrompt();
    void selectionClick(const core::Vec2& point, PickAction action);
    /// The written Last and Previous of a selection question.
    void selectLast();
    void selectPrevious();
    /// Makes hot the grip whose square holds `point`, and starts stretching
    /// it; false if no grip square holds it.
    bool clickGrip(const core::Vec2& point);
    void applyToSelection(std::span<const core::EntityId> ids, PickAction action);
    /// Picks the entity at `point` for an Object prompt.
    void pickObject(const core::Vec2& point, bool shift);
    /// Closes an open rectangle, and the written W or C that opened it, if
    /// any; false if no rectangle is open.
    bool closeRectangle();
    void forward(const Input& input);
    /// Calls the description check if the running command shows a prompt
    /// that its description lacks.
    void checkPrompt() const;

    /// The kind of the running command's prompt; std::nullopt with no
    /// command, or while the runner asks "Select objects:" before starting
    /// it.
    [[nodiscard]] std::optional<PromptKind> promptKind() const;

    /// Point, Distance, Angle and Number prompts accept points from the
    /// mouse, corrected by the drawing aids.
    [[nodiscard]] bool asksForPoint() const;

    [[nodiscard]] bool asksForObject() const { return promptKind() == PromptKind::Object; }

    /// "Select objects:" or a Selection prompt of the running command: the
    /// questions where gestures write messages.
    [[nodiscard]] bool inSelectionQuestion() const {
        return m_askingSelection || promptKind() == PromptKind::Selection;
    }

    [[nodiscard]] std::optional<core::SnapPoint> snapAt(const core::Vec2& point) const;
    /// Object snap on and something acquired, while a command asks for a
    /// point: the guides may catch the pointer.
    [[nodiscard]] bool followsGuides() const;
    /// What the guides of the acquisitions make of `point`, with the polar
    /// ray from `polarBase`, if any, and the parallels through the base point
    /// of the command (docs/adr/0049, points 3-5; docs/adr/0057, point 4); the
    /// guide fields of a TrackingState, Guide::None if no guide catches it.
    /// Does not look at the snap, which wins anyway.
    [[nodiscard]] TrackingState trackedPoint(const core::Vec2& point,
                                             const std::optional<core::Vec2>& polarBase) const;
    /// What a hold at `point` acquires (pointerHeld()); nothing set if nothing.
    [[nodiscard]] TrackingState::Acquisition acquisitionAt(const core::Vec2& point) const;
    /// The point on the polar ray from `base` that the pointer is on, if any.
    [[nodiscard]] std::optional<core::Vec2> polarFoot(const core::Vec2& base,
                                                      const core::Vec2& point) const;

    /// Drops the acquisitions.
    void clearAcquired() { m_acquisitions.clear(); }

    /// Drops the parts of the acquisitions whose mode is off, and the
    /// acquisitions left empty (docs/tappe/0.8.1/PT31, point 1).
    void dropSwitchedOff();

    /// `point` corrected by the snap or, failing that, by object snap
    /// tracking or, failing that, by ortho or polar from `orthoBase`, if
    /// any.
    [[nodiscard]] core::Vec2 aidedPoint(const core::Vec2& point,
                                        const std::optional<core::Vec2>& orthoBase) const;
    void refreshPointer();
    void cancel();
    void finish();
    void clearSelection();
    void undo();
    void redo();
    void message(std::string text) const;

    [[nodiscard]] CommandContext& context();
    [[nodiscard]] const CommandContext& context() const;

    const CommandRegistry& m_registry;
    edit::Editor& m_editor;
    edit::DocumentFile m_ownFile;
    std::optional<CommandContext> m_context;
    std::unique_ptr<Command> m_command;
    std::string m_environment{"drawing2d"};
    std::string m_lastCommand;            ///< canonical name, empty before the first one
    std::optional<core::Vec2> m_pointer;  ///< as given, before the drawing aids
    std::function<void(std::string)> m_sink;
    DescriptionCheck m_descriptionCheck;
    const CommandDescription* m_description{nullptr};  ///< of the running command
    SelectionSet m_selection;
    /// The previous selection set, in the order it was chosen; empty: none.
    std::vector<core::EntityId> m_previous;
    std::optional<SelectionRectangle> m_rectangle;
    /// After a written W or C: the mode of the rectangle, whatever its
    /// direction, asked for or open.
    std::optional<core::RectangleMode> m_writtenMode;
    DrawingAids m_drawingAids;
    /// Oldest first, at most kMaxAcquired.
    std::vector<TrackingState::Acquisition> m_acquisitions;
    /// Recomputed by tracking(), which is const as activeSnap() is.
    mutable TrackingState m_tracking;
    double m_pixelSize{1.0};
    bool m_askingSelection{false};  ///< m_command exists but is not started yet
    /// The grip being stretched: m_command is then the runner's own grip
    /// command, which keeps the selection when it ends.
    std::optional<core::Vec2> m_hotGrip;
};

}  // namespace tg::cmd
