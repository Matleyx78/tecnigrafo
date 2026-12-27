// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "failing_new.hpp"

#include <cstddef>
#include <cstdlib>
#include <new>

namespace {

struct Limit {
    bool active{false};
    bool reached{false};
    std::size_t left{0};
};

Limit& limit() {
    thread_local Limit current;
    return current;
}

/// The memory, or nullptr beyond the limit.
void* allocate(std::size_t size) {
    Limit& current = limit();
    if (current.active) {
        if (current.left == 0) {
            current.reached = true;
            return nullptr;
        }
        --current.left;
    }
    // An operator new cannot be made of another one.
    // NOLINTNEXTLINE(cppcoreguidelines-no-malloc)
    return std::malloc(size == 0 ? 1 : size);
}

void release(void* memory) {
    // The memory of allocate().
    // NOLINTNEXTLINE(cppcoreguidelines-no-malloc)
    std::free(memory);
}

}  // namespace

// The forms for arrays and the aligned ones are not replaced: the containers
// of the reader do not use them.

void* operator new(std::size_t size) {
    void* memory = allocate(size);
    if (memory == nullptr) {
        throw std::bad_alloc{};
    }
    return memory;
}

void* operator new(std::size_t size, const std::nothrow_t& /*tag*/) noexcept {
    return allocate(size);
}

void operator delete(void* memory) noexcept {
    release(memory);
}

void operator delete(void* memory, std::size_t /*size*/) noexcept {
    release(memory);
}

void operator delete(void* memory, const std::nothrow_t& /*tag*/) noexcept {
    release(memory);
}

namespace tg::io::testing {

MemoryLimit::MemoryLimit(std::size_t allocations) {
    limit() = {true, false, allocations};
}

MemoryLimit::~MemoryLimit() {
    limit().active = false;
}

bool MemoryLimit::reached() {
    return limit().reached;
}

}  // namespace tg::io::testing
