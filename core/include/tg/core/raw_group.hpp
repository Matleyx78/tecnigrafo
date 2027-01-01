// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace tg::core {

/// A DXF group as read, never converted (docs/adr/0018, point 1).
///
/// `core` keeps these groups and gives them back unchanged; it never
/// interprets them. Only module `io` knows what a code means.
struct RawGroup {
    std::int16_t code{0};
    std::string value;  ///< UTF-8, exactly as written (numbers stay text)
    /// The bytes of the value in a file whose code page `io` has no table for,
    /// when they are not those of `value`; null for every other group. `io`
    /// writes them back while they still read as `value`, so whoever changes
    /// `value` need not touch them (docs/tappe/fuori-tappa/F15).
    std::shared_ptr<const std::string> source{nullptr};

    friend bool operator==(const RawGroup& a, const RawGroup& b) {
        return a.code == b.code && a.value == b.value &&
               (a.source == b.source ||
                (a.source != nullptr && b.source != nullptr && *a.source == *b.source));
    }
};

/// An ordered sequence of groups, in file order.
using RawGroups = std::vector<RawGroup>;

}  // namespace tg::core
