// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/cmd/command.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tg::io {
struct SaveLosses;
}  // namespace tg::io

namespace tg::cmd {

/// The message that refuses to save `document` as `name`, or nullopt when
/// it can be saved (decision D1 of docs/tappe/0.8.3-dwg-lettura.md): until
/// 0.8.4-PT20 a drawing read from a DWG is not saved as a .dwg file.
[[nodiscard]] std::optional<std::string> saveRefusal(const core::Document& document,
                                                     std::string_view name);

/// What a save loses, one message for each kind of loss, shown before "Save
/// anyway?" (docs/tappe/0.8.4/PT7-avviso-di-perdita.md, point 2).
[[nodiscard]] std::vector<std::string> lossMessages(const io::SaveLosses& losses);

/// SAVE writes a copy unless the chosen name is the current drawing's name.
class SaveCommand : public Command {
public:
    SaveCommand() = default;
    void start(CommandContext& context) override;
    Status handle(CommandContext& context, const Input& input) override;

    void pointerMoved(const core::Vec2& /*point*/) override {}

    [[nodiscard]] Prompt prompt() const override;

    [[nodiscard]] std::span<const core::Entity> preview() const override { return {}; }

protected:
    enum class Mode : std::uint8_t { Save, Saveas, Qsave };

    explicit SaveCommand(Mode mode) : m_mode(mode) {}

private:
    enum class Stage : std::uint8_t { Name, Replace, Losses, Done };
    Status chooseName(CommandContext& context, std::string name);
    /// Saves, or asks first when the format loses something not accepted yet.
    Status checkLosses(CommandContext& context);
    Status save(CommandContext& context);
    Status fail(CommandContext& context, const std::string& reason);

    Mode m_mode{Mode::Save};
    Stage m_stage{Stage::Name};
    std::string m_defaultName;
    std::string m_name;
    bool m_dxf{false};
    std::vector<std::string> m_losses;  ///< lossMessages() of this save
};

class QsaveCommand final : public SaveCommand {
public:
    QsaveCommand() : SaveCommand(Mode::Qsave) {}
};

class SaveasCommand final : public SaveCommand {
public:
    SaveasCommand() : SaveCommand(Mode::Saveas) {}
};

/// NEW and OPEN share the unsaved-changes question and delegate saving to QSAVE.
class NewCommand : public Command {
public:
    NewCommand() = default;
    void start(CommandContext& context) override;
    Status handle(CommandContext& context, const Input& input) override;

    void pointerMoved(const core::Vec2& /*point*/) override {}

    [[nodiscard]] Prompt prompt() const override;

    [[nodiscard]] std::span<const core::Entity> preview() const override { return {}; }

protected:
    explicit NewCommand(bool open) : m_open(open) {}

private:
    enum class Stage : std::uint8_t { Changes, Saving, Name, Done };
    Status proceed(CommandContext& context);
    Status afterSave(CommandContext& context);
    Status open(CommandContext& context, const std::string& name);

    bool m_open{false};
    Stage m_stage{Stage::Done};
    std::string m_currentName;
    QsaveCommand m_save;
};

class OpenCommand final : public NewCommand {
public:
    OpenCommand() : NewCommand(true) {}
};

/// INSUNITS changes the document's units in one undoable transaction.
class InsunitsCommand final : public Command {
public:
    void start(CommandContext& context) override;
    Status handle(CommandContext& context, const Input& input) override;

    void pointerMoved(const core::Vec2& /*point*/) override {}

    [[nodiscard]] Prompt prompt() const override;

    [[nodiscard]] std::span<const core::Entity> preview() const override { return {}; }

private:
    int m_units{core::Document::kDefaultUnits};
};

}  // namespace tg::cmd
