// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

namespace tg::cmd {

class CommandRegistry;

/// Adds ARRAY and its aliases with their command description (docs/adr/0026).
void registerArrayCommand(CommandRegistry& registry);

}  // namespace tg::cmd
