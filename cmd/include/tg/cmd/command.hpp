// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/cmd/command_protocol.hpp"
#include "tg/cmd/input.hpp"
#include "tg/cmd/text_editing.hpp"
#include "tg/core/document.hpp"
#include "tg/core/entity_id.hpp"
#include "tg/core/math.hpp"
#include "tg/core/similarity.hpp"
#include "tg/core/vec2.hpp"
#include "tg/edit/document_file.hpp"
#include "tg/edit/editor.hpp"

#include <optional>
#include <span>
#include <string>

namespace tg::io {
class FileAccess;
}

namespace tg::cmd {

enum class ArrayType : std::uint8_t { Rectangular, Polar };
enum class LengthenMode : std::uint8_t { Delta, DeltaAngle, Percent, Total, TotalAngle };
enum class SplineMethod : std::uint8_t { Fit, ControlVertices };
enum class SplineKnots : std::uint8_t { Chord, SquareRoot, Uniform };

class DocumentHost;
class ViewHost;

/// Values commands remember for the whole session (docs/adr/0014).
struct CommandDefaults {
    double textHeight{2.5};
    double textRotation{0.0};            ///< radians
    std::optional<double> circleRadius;  ///< none before the first circle
    double mtextLineSpacing{1.0};
    double rotation{0.0};  ///< the last rotation of ROTATE, radians
    /// POLARANG, the increment of polar tracking, radians: 90 degrees at
    /// start-up (docs/adr/0033, point 8).
    double polarAngle{core::kPi / 2.0};
    double filletRadius{0.0};
    double chamferFirstDistance{0.0};
    double chamferSecondDistance{0.0};
    double chamferLength{0.0};
    double chamferAngle{0.0};  ///< radians
    LengthenMode lengthenMode{LengthenMode::Total};
    double lengthenDelta{0.0};
    double lengthenDeltaAngle{0.0};  ///< radians
    double lengthenPercent{100.0};
    double lengthenTotal{1.0};
    double lengthenTotalAngle{core::degreesToRadians(57.0)};
    bool lengthenDynamic{false};
    double rectangChamferFirst{0.0};
    double rectangChamferSecond{0.0};
    double rectangFilletRadius{0.0};
    double rectangWidth{0.0};
    double rectangElevation{0.0};
    double rectangThickness{0.0};
    double rectangRotation{0.0};  ///< radians
    double rectangLength{10.0};
    double rectangOtherWidth{10.0};
    double hatchScale{1.0};
    double hatchAngle{0.0};                               ///< radians
    core::Vec2 hatchOrigin{0.0, 0.0};                     ///< HPORIGIN for newly created hatches.
    std::optional<double> offsetDistance = std::nullopt;  ///< none means Through
    /// HPNAME, HPSCALE and HPANG for the next -HATCH (docs/adr/0048, point 6).
    std::string hatchPattern{"ANSI31"};
    /// INSNAME: the block -INSERT proposes, the last one it accepted; none
    /// at start-up (docs/tappe/0.8/PT21-comando-insert.md).
    std::optional<std::string> insertBlock = std::nullopt;
    /// TRIMEXTENDMODE: 1 (quick) at start-up, or 0 (standard); the mode
    /// TRIM and EXTEND start in (docs/adr/0035, point 3).
    int trimExtendMode{1};
    int polygonSides{4};
    ArrayType arrayType{ArrayType::Rectangular};  ///< the last type chosen in ARRAY
    /// MIRRTEXT: 0 (Readable) at start-up (docs/adr/0031, point 3).
    core::MirrorText mirrorText{core::MirrorText::Readable};
    /// HPISLANDDETECTION: 0 Normal, 1 Outer (the start-up value), 2 Ignore.
    core::IslandStyle hatchIslands{core::IslandStyle::Outer};
    bool mtextExactSpacing{false};
    bool offsetEraseSource{false};
    bool offsetCurrentLayer{false};  ///< false means Source
    bool chamferUseAngle{false};
    bool trimMode{true};
    bool peditAccept{false};      ///< PEDITACCEPT, session-only (docs/adr/0050).
    bool textEditMultiple{true};  ///< TEXTEDIT mode, kept for the session (ADR 0054).
    bool attributeRequest{true};  ///< ATTREQ, session-only (docs/adr/0056, point 3).
    int attributeFlags{16};       ///< AFLAGS, session-only (docs/adr/0056, point 2).
    bool rectangUseFillet{false};
    bool polygonCircumscribed{false};
    SplineMethod splineMethod{SplineMethod::Fit};
    SplineKnots splineKnots{SplineKnots::Chord};
    int splineDegree{3};
    int splineditPrecision{10};
};

/// What a command of the drawing works with: the protocol's context
/// (docs/adr/0041, point 5) and the drawing's. The runner preserves this
/// state between commands, so `lastPoint` carries over, as the "@" of
/// AutoCAD does. Ortho uses the running command's base point
/// (Command::basePoint()).
/// When adding a field, update CommandRunner::setDocumentFile to preserve it
/// when rebinding the file reference.
struct CommandContext : ProtocolContext {
    CommandContext(ProtocolContext initialProtocol, edit::Editor& initialEditor,
                   edit::DocumentFile& initialFile, std::optional<core::Vec2> initialLastPoint = {},
                   CommandDefaults initialDefaults = {}, io::FileAccess* initialFiles = nullptr,
                   bool initiallyReplaced = false, DocumentHost* initialHost = nullptr,
                   ViewHost* initialView = nullptr);

    edit::Editor& editor;
    edit::DocumentFile& file;
    std::optional<core::Vec2> lastPoint;  ///< updated by the command
    CommandDefaults defaults{};
    io::FileAccess* files{nullptr};
    bool documentReplaced{false};
    /// Who keeps the open documents, for NEW and OPEN (docs/adr/0041, point
    /// 2); nullptr: NEW and OPEN replace the document of this context.
    DocumentHost* host{nullptr};
    /// The view of the document (view_host.hpp), for the commands that change
    /// it; nullptr: there is none, as for a runner alone.
    ViewHost* view{nullptr};
};

/// An interactive command (docs/adr/0005). Commands never read text: they
/// receive inputs already interpreted by CommandRunner.
class Command {
public:
    Command() = default;
    Command(const Command&) = delete;
    Command& operator=(const Command&) = delete;
    Command(Command&&) = delete;
    Command& operator=(Command&&) = delete;
    virtual ~Command() = default;

    /// Called once, before any input. Opens the command's transaction.
    virtual void start(CommandContext& context) = 0;

    /// Handles one input; never a CancelInput, which the runner handles by
    /// calling cancel(). Before returning Finished the command
    /// commits or rolls back its transaction.
    virtual Status handle(CommandContext& context, const Input& input) = 0;

    /// Esc: the command keeps what it has completed and closes its
    /// transaction (docs/adr/0015). The default rolls everything back.
    virtual void cancel(CommandContext& context) {
        if (context.editor.inTransaction()) {
            context.editor.rollback();
        }
    }

    /// The pointer moved to `point`, in drawing coordinates.
    virtual void pointerMoved(const core::Vec2& point) = 0;

    [[nodiscard]] virtual Prompt prompt() const = 0;

    /// Entities drawn as a preview, not part of the document. Valid until the
    /// next call to a non-const function of the command.
    [[nodiscard]] virtual std::span<const core::Entity> preview() const = 0;

    /// The point of this command that the next point is drawn from, which
    /// ortho aligns the mouse to (docs/adr/0008); std::nullopt while the
    /// command asks for its first point, so that a first click lands where
    /// the user clicks, as in AutoCAD. Unlike CommandContext::lastPoint it
    /// never comes from a previous command.
    [[nodiscard]] virtual std::optional<core::Vec2> basePoint() const { return std::nullopt; }

    /// A command-specific meaning for typed text before the runner applies the
    /// shared coordinate syntax. Most commands do not have one.
    [[nodiscard]] virtual std::optional<core::Vec2> pointFromText(std::string_view /*text*/) const {
        return std::nullopt;
    }

    /// The text currently offered to the editor in the window.
    [[nodiscard]] virtual std::optional<TextEditRequest> textEditing() const {
        return std::nullopt;
    }

    /// The attribute entity currently offered to an attributes dialog.
    [[nodiscard]] virtual std::optional<core::EntityId> attributeEditing() const {
        return std::nullopt;
    }

    /// Entities of the drawing the command shows highlighted while it runs,
    /// for example those it has chosen and still works on; none by default.
    /// Valid until the next call to a non-const function of the command.
    [[nodiscard]] virtual std::span<const core::EntityId> highlighted() const { return {}; }

    /// True for commands that work on existing entities. The runner asks
    /// "Select objects:" itself and calls start() only once it has a
    /// selection, then hands it over with one SelectionInput
    /// (docs/adr/0008).
    [[nodiscard]] virtual bool needsSelection() const { return false; }
};

}  // namespace tg::cmd
