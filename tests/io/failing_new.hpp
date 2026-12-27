// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include <cstddef>

// An operator new that fails when a test asks it: failing_new.cpp replaces
// the one of the whole program, so it is linked only by tg_memory_tests.
namespace tg::io::testing {

/// While it lives, `allocations` calls of operator new succeed and all those
/// after them fail, as when the memory ends. One at a time, in one thread.
class MemoryLimit {
public:
    explicit MemoryLimit(std::size_t allocations);
    ~MemoryLimit();
    MemoryLimit(const MemoryLimit&) = delete;
    MemoryLimit& operator=(const MemoryLimit&) = delete;
    MemoryLimit(MemoryLimit&&) = delete;
    MemoryLimit& operator=(MemoryLimit&&) = delete;

    /// True if some call failed since the last limit began.
    [[nodiscard]] static bool reached();
};

}  // namespace tg::io::testing
