// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/edit/layer_rules.hpp"

#include "tg/core/dimension.hpp"
#include "tg/core/line.hpp"
#include "tg/edit/blocks.hpp"
#include "tg/edit/document_tables.hpp"
#include "tg/edit/editor.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace tg::edit {
namespace {

core::LayerId addNamed(core::Document& doc, const std::string& name) {
    core::Layer layer;
    layer.name = name;
    layer.linetype = doc.continuousLinetype();
    return doc.addLayer(layer);
}

TEST(LayerRules, NamesAndProtectedLayers) {
    core::Document doc = core::Document::newDrawing();
    const auto first = addNamed(doc, "Walls");
    const auto second = addNamed(doc, "Doors");
    EXPECT_EQ(checkNewLayer(doc, ""), LayerProblem::InvalidName);
    EXPECT_EQ(checkNewLayer(doc, "bad/name"), LayerProblem::InvalidName);
    EXPECT_EQ(checkNewLayer(doc, "wALLS"), LayerProblem::NameInUse);
    EXPECT_EQ(checkNewLayer(doc, "New"), LayerProblem::None);
    EXPECT_EQ(checkRename(doc, {}, "New"), LayerProblem::NotFound);
    EXPECT_EQ(checkRename(doc, doc.layerZero(), "New"), LayerProblem::LayerZero);
    EXPECT_EQ(checkRename(doc, first, " bad"), LayerProblem::InvalidName);
    EXPECT_EQ(checkRename(doc, first, "DOORS"), LayerProblem::NameInUse);
    EXPECT_EQ(checkRename(doc, first, "wALLS"), LayerProblem::None);
    EXPECT_EQ(checkRename(doc, second, "New"), LayerProblem::None);
    EXPECT_EQ(checkRemove(doc, {}), LayerProblem::NotFound);
    EXPECT_EQ(checkRemove(doc, doc.layerZero()), LayerProblem::LayerZero);
    EXPECT_EQ(checkRemove(doc, first), LayerProblem::None);
    EXPECT_EQ(checkFreeze(doc, {}), LayerProblem::NotFound);
    EXPECT_EQ(checkFreeze(doc, doc.layerZero()), LayerProblem::Current);
    EXPECT_EQ(checkFreeze(doc, first), LayerProblem::None);
    auto current = doc.current();
    current.layer = first;
    doc.setCurrent(current);
    EXPECT_EQ(checkRemove(doc, first), LayerProblem::Current);
    EXPECT_EQ(checkFreeze(doc, first), LayerProblem::Current);
    EXPECT_EQ(checkFreeze(doc, doc.layerZero()), LayerProblem::None);
}

TEST(LayerRules, HandledAndUnhandledEntitiesAndBlocksPreventRemoval) {
    core::Document doc = core::Document::newDrawing();
    const auto handled = addNamed(doc, "Handled");
    const auto raw = addNamed(doc, "Raw");
    const auto block = addNamed(doc, "Block");
    const auto other = addNamed(doc, "Other");
    const auto id = doc.add(core::Line{{0, 0}, {1, 0}});
    auto properties = doc.current();
    properties.layer = handled;
    doc.setProperties(id, properties);
    doc.insertRaw({core::EntityId{1000}, 2, "HATCH", {{8, "rAW"}}});
    core::RawDrawing drawing;
    drawing.sections = {{"BLOCKS", {{0, "LINE"}, {8, "bLOCK"}}}, {"OBJECTS", {{8, "Other"}}}};
    doc.setRaw(drawing);
    EXPECT_EQ(checkRemove(doc, handled), LayerProblem::InUse);
    EXPECT_EQ(checkRemove(doc, raw), LayerProblem::InUse);
    EXPECT_EQ(checkRemove(doc, block), LayerProblem::InUse);
    EXPECT_EQ(checkRemove(doc, other), LayerProblem::None);
    EXPECT_EQ(checkRename(doc, handled, "Renamed"), LayerProblem::None);
}

/// A layer that only entities of a DWG kept only as bits use, as
/// AC-REGIONI (8C) in dwg-acis-2018, with the current layer 0.
class DwgBitsLayerTest : public testing::Test {
protected:
    DwgBitsLayerTest() {
        m_used = addNamed(m_document, "AC-REGIONI");
        m_free = addNamed(m_document, "Free");
    }

    [[nodiscard]] core::Document& document() { return m_document; }

    [[nodiscard]] Editor& editor() { return m_editor; }

    [[nodiscard]] core::LayerId used() const { return m_used; }

    [[nodiscard]] core::LayerId unused() const { return m_free; }

    /// checkRemove() of the used layer, before and after a rename, and of
    /// the free one.
    void expectUsedAfterRename() {
        EXPECT_EQ(document().current().layer, document().layerZero());
        EXPECT_EQ(checkRemove(document(), used()), LayerProblem::InUse);
        editor().beginTransaction("Rename");
        ASSERT_TRUE(editor().tables().renameLayer(used(), "Renamed"));
        editor().commit();
        EXPECT_EQ(checkRemove(document(), used()), LayerProblem::InUse);
        EXPECT_EQ(checkRemove(document(), unused()), LayerProblem::None);
    }

private:
    core::Document m_document = core::Document::newDrawing();
    Editor m_editor{m_document};
    core::LayerId m_used;
    core::LayerId m_free;
};

TEST_F(DwgBitsLayerTest, RegionsWithoutGroupsInModelSpaceUseTheLayer) {
    // The REGION 8F, 91 and 93 of dwg-acis-2018: raw entities without groups,
    // their layers only in the list of DwgSource.
    const std::uint64_t first = document().nextId() + 0x10;
    core::RawDrawing raw = document().raw();
    raw.dwg = core::DwgSource{};
    raw.dwg->version = "AC1032";
    for (std::uint64_t index = 0; index < 3; ++index) {
        document().insertRaw({core::EntityId{first + (2 * index)}, index + 1, "REGION", {}});
        raw.dwg->rawDwgLayers.push_back(used());
    }
    raw.dwg->rawDwgLayers.push_back(core::LayerId{});  // a layer that cannot be read
    document().setRaw(raw);
    expectUsedAfterRename();
}

TEST_F(DwgBitsLayerTest, ABlockUsesTheLayerUntilItIsRedefinedWithoutBits) {
    core::BlockDefinition definition{"B"};
    definition.rawDwgLayers = {used()};
    document().replaceBlock("B", definition);
    expectUsedAfterRename();

    editor().beginTransaction("Block");
    const core::EntityId line = editor().add(core::Line{{0, 0}, {1, 0}});
    const std::array ids{line};
    ASSERT_TRUE(defineBlock(editor(), "B", {0, 0}, ids));
    editor().commit();
    EXPECT_TRUE(document().blocks().find("B")->rawDwgLayers.empty());
    EXPECT_EQ(checkRemove(document(), used()), LayerProblem::None);
    ASSERT_TRUE(editor().undo());
    EXPECT_EQ(checkRemove(document(), used()), LayerProblem::InUse);
}

TEST_F(DwgBitsLayerTest, TheGraphicsOfADimensionUseTheLayer) {
    core::Dimension dimension;
    dimension.rawDwgLayers = {used()};
    document().add(dimension);
    expectUsedAfterRename();
}

TEST_F(DwgBitsLayerTest, TheGraphicsOfADimensionInABlockUseTheLayer) {
    core::Dimension dimension;
    dimension.rawDwgLayers = {used()};
    core::BlockDefinition definition{"B"};
    definition.entities.push_back({core::EntityId{document().nextId() + 0x10}, dimension});
    document().replaceBlock("B", definition);
    expectUsedAfterRename();
}

TEST(LayerRules, LayerGroupsAreUpdatedButOtherDataNeedsAWarning) {
    core::Document doc = core::Document::newDrawing();
    const auto id = addNamed(doc, "Walls");
    EXPECT_FALSE(namedInOtherUnhandledData(doc, {}));
    EXPECT_FALSE(namedInOtherUnhandledData(doc, id));
    doc.insertRaw({core::EntityId{1000}, 1, "HATCH", {{8, "wALLS"}}});
    core::RawDrawing raw;
    raw.sections = {{"BLOCKS", {{0, "LINE"}, {8, "WALLS"}}}};
    doc.setRaw(raw);
    EXPECT_FALSE(namedInOtherUnhandledData(doc, id));
    raw.sections.push_back({"OBJECTS", {{1, "walls"}}});
    doc.setRaw(raw);
    EXPECT_TRUE(namedInOtherUnhandledData(doc, id));
    raw.sections.pop_back();
    raw.sections[0].groups.push_back({1001, "APP"});
    raw.sections[0].groups.push_back({1000, "walls"});
    doc.setRaw(raw);
    EXPECT_TRUE(namedInOtherUnhandledData(doc, id));
}

TEST(LayerRules, FindsXdataAndEveryKindOfEntityAndTableExtra) {
    core::Document doc = core::Document::newDrawing();
    const auto id = addNamed(doc, "Walls");
    const auto entity = doc.add(core::Line{{0, 0}, {1, 0}});
    const auto original = *doc.find(entity);
    for (auto member : {&core::EntityExtras::beforeEntity, &core::EntityExtras::common,
                        &core::EntityExtras::specific, &core::EntityExtras::placement,
                        &core::EntityExtras::extended}) {
        ASSERT_TRUE(doc.remove(entity).has_value());
        auto record = original;
        record.extras.*member = {{1000, "wALLS"}};
        doc.restore(record);
        EXPECT_TRUE(namedInOtherUnhandledData(doc, id));
    }
    doc.remove(entity);
    auto layer = *doc.layer(id);
    layer.extras = {{1000, "WALLS"}};
    doc.replaceLayer(layer);
    EXPECT_TRUE(namedInOtherUnhandledData(doc, id));
    layer.extras.clear();
    doc.replaceLayer(layer);
    core::Linetype linetype;
    linetype.name = "Custom";
    linetype.extras = {{1000, "Walls"}};
    doc.addLinetype(linetype);
    EXPECT_TRUE(namedInOtherUnhandledData(doc, id));
}

TEST(LayerRules, RawXdataReferencesDoNotCountAsEntityLayerGroups) {
    core::Document doc = core::Document::newDrawing();
    const auto id = addNamed(doc, "Walls");
    core::RawEntity hatch;
    hatch.id = core::EntityId{1000};
    hatch.order = 1;
    hatch.type = "HATCH";
    hatch.groups = {{8, "0"}, {1001, "APP"}, {1000, "WALLS"}};
    doc.insertRaw(hatch);
    EXPECT_EQ(checkRemove(doc, id), LayerProblem::None);
    EXPECT_TRUE(namedInOtherUnhandledData(doc, id));
}

}  // namespace
}  // namespace tg::edit
