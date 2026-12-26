// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/dwg_source.hpp"

#include "tg/core/document.hpp"
#include "tg/core/raw_drawing.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace tg::core {
namespace {

DwgObject object(std::uint64_t handle, std::string dxfName) {
    DwgObject result;
    result.handle = EntityId{handle};
    result.type = 1;
    result.dxfName = std::move(dxfName);
    result.bytes = {0x0A, 0x00, 0x40};
    result.dataBits = 20;
    return result;
}

/// The objects 0x1, 0x8C, 0x8F and 0x2A0, in handle order.
DwgSource sample() {
    DwgSource source;
    source.version = "AC1032";
    source.maintenanceVersion = 4;
    source.header = {1, 2, 3};
    source.classes = {4, 5};
    source.objects = {object(0x1, "BLOCK_CONTROL"), object(0x8C, "LAYER"), object(0x8F, "REGION"),
                      object(0x2A0, "ACSH_BOX_CLASS")};
    source.objects[1].decoded = true;
    source.sections = {{"AcDb:Preview", {9, 8}}, {"AcDb:AcDsPrototype_1b", {7}}};
    source.rawDwgLayers = {LayerId{0x8C}, LayerId{}};
    return source;
}

TEST(DwgSource, FindsPresentHandlesFirstAndLastIncluded) {
    const DwgSource source = sample();
    for (const std::uint64_t handle : {0x1U, 0x8CU, 0x8FU, 0x2A0U}) {
        const DwgObject* found = source.find(EntityId{handle});
        ASSERT_NE(found, nullptr) << handle;
        EXPECT_EQ(found->handle, EntityId{handle});
    }
    EXPECT_EQ(source.find(EntityId{0x1})->dxfName, "BLOCK_CONTROL");
    EXPECT_EQ(source.find(EntityId{0x2A0})->dxfName, "ACSH_BOX_CLASS");
    EXPECT_TRUE(source.find(EntityId{0x8C})->decoded);
}

TEST(DwgSource, AbsentHandlesGiveNull) {
    const DwgSource source = sample();
    for (const std::uint64_t handle : {0x0U, 0x2U, 0x8DU, 0x90U, 0x29FU, 0x2A1U}) {
        EXPECT_EQ(source.find(EntityId{handle}), nullptr) << handle;
    }
    EXPECT_EQ(DwgSource{}.find(EntityId{0x1}), nullptr);
}

TEST(DwgSource, EqualityComparesEveryField) {
    const DwgSource source = sample();
    EXPECT_EQ(source, sample());
    DwgSource other = sample();
    other.objects[2].bytes.push_back(0);
    EXPECT_NE(source, other);
    other = sample();
    other.objects[0].decoded = true;
    EXPECT_NE(source, other);
    other = sample();
    other.sections[1].name = "AcDb:Other";
    EXPECT_NE(source, other);
    other = sample();
    other.rawDwgLayers.pop_back();
    EXPECT_NE(source, other);
    other = sample();
    other.maintenanceVersion = 0;
    EXPECT_NE(source, other);
}

TEST(DwgSource, ADocumentWithTheBitsIsCopiedAndCompared) {
    Document document = Document::newDrawing();
    EXPECT_FALSE(document.raw().dwg.has_value());
    RawDrawing raw = document.raw();
    raw.dwg = sample();
    document.setRaw(raw);
    const Document copy = document;
    EXPECT_EQ(copy.raw().dwg, std::optional<DwgSource>{sample()});
    EXPECT_EQ(copy.raw(), document.raw());
    DwgSource shorter = sample();
    shorter.objects.pop_back();
    raw.dwg = shorter;
    Document changed = document;
    changed.setRaw(raw);
    EXPECT_NE(changed.raw(), document.raw());
    raw.dwg.reset();
    changed.setRaw(raw);
    EXPECT_NE(changed.raw(), document.raw());
}

}  // namespace
}  // namespace tg::core
