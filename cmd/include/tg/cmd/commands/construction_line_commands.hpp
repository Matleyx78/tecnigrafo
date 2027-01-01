// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

namespace tg::cmd {

class CommandRegistry;

/// Adds the commands of this family, each with its description
/// (docs/adr/0026). Empty until its package is merged.
void registerConstructionLineCommands(CommandRegistry& registry);

}  // namespace tg::cmd
