// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
//
// readDwg and recodeDwg when the memory ends (docs/tappe/0.8.3/PT10-read-dwg.md,
// point 7), at each of their allocations. In a program of its own, for the
// operator new of failing_new.hpp.

#include "dwg/dwg_common.hpp"
#include "dwg/dwg_fixed_types.hpp"
#include "dwg_build.hpp"
#include "failing_new.hpp"
#include "tg/io/dwg.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

namespace tg::io {
namespace {

using testing::MemoryLimit;

/// What `read` gives with room for `allocations` allocations. The limit ends
/// as soon as `read` returns, and its result is not moved: with the standard
/// library of MSVC the move of a map allocates, which is no fault of `read`.
template <class Read>
auto readWithin(std::size_t allocations, const Read& read) {
    const MemoryLimit limit{allocations};
    return read();
}

/// Calls `read` with room for 0, 1, 2… allocations, until it needs no more,
/// and gives how many it took. Until then the result is TooLarge: the memory
/// is still missing when the error is made and handed over.
template <class Read>
std::size_t expectTooLargeUntilItFits(const Read& read) {
    constexpr std::size_t kMost = 100'000;
    for (std::size_t allocations = 0; allocations < kMost; ++allocations) {
        try {
            const auto result = readWithin(allocations, read);
            if (!MemoryLimit::reached()) {
                return allocations;
            }
            if (result.ok()) {
                continue;  // what failed had another way, as the buffer of a stable sort
            }
            const Error& error = result.error();
            if (error.kind != Error::Kind::TooLarge || error.message.empty()) {
                ADD_FAILURE() << "after " << allocations << " allocations: " << error.message;
                return allocations;
            }
        } catch (const std::exception& exception) {
            ADD_FAILURE() << "after " << allocations << " allocations: " << exception.what();
            return allocations;
        }
    }
    ADD_FAILURE() << "more than " << kMost << " allocations";
    return kMost;
}

/// Two SHAPE that stay raw: one of the model space, one without data, which
/// has a warning.
std::string builtFile() {
    constexpr auto kShape = static_cast<std::uint16_t>(dwg::FixedType::Shape);
    dwg::CommonEntity common;
    common.object.handle = {0, 0x20};
    dwg::testing::DwgBuild file;
    file.objects.push_back(dwg::testing::objectOf(0x20, kShape, common));
    file.objects.push_back({0x2F, kShape, {}, {}, {}});
    return file.build();
}

TEST(DwgMemory, ReadDwgIsTooLargeWhereverTheMemoryEnds) {
    const std::string bytes = builtFile();
    EXPECT_GT(expectTooLargeUntilItFits([&bytes] { return readDwg(bytes); }), 10U);
    const auto read = readDwg(bytes);
    ASSERT_TRUE(read.ok());
    EXPECT_EQ(read.value().document.rawEntities().size(), 1U);
    // The SHAPE without data, and the header section, which has no variables.
    EXPECT_EQ(read.value().report.warnings.size(), 2U);
}

TEST(DwgMemory, RecodeDwgIsTooLargeWhereverTheMemoryEnds) {
    const std::string bytes = builtFile();
    EXPECT_GT(expectTooLargeUntilItFits([&bytes] { return recodeDwg(bytes, {}); }), 10U);
}

TEST(DwgMemory, TheErrorOfADamagedFileNeedsMemoryToo) {
    // The copies of its message are allocations as the others.
    EXPECT_GT(expectTooLargeUntilItFits([] { return readDwg("AC1032"); }), 1U);
    const auto read = readDwg("AC1032");
    ASSERT_FALSE(read.ok());
    EXPECT_EQ(read.error().kind, Error::Kind::Malformed);
}

}  // namespace
}  // namespace tg::io
