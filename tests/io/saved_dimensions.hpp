// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// The dimensions of a DXF written by a test, with the blocks *D… they name
// (docs/tappe/0.8.3/PT28-insert-dwg.md), for the tests of io and of cmd.

#include "tg/core/raw_group.hpp"
#include "tg/io/dxf_groups.hpp"

#include <gtest/gtest.h>

#include <array>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::testing {

/// What an object of a DXF says before its XDATA, out of its reactors: its
/// type and its first groups 5, 330 and 2.
struct SavedObject {
    std::string type;
    std::string handle;
    std::string owner;
    std::string name;
};

inline std::vector<SavedObject> savedObjects(const core::RawGroups& groups) {
    std::vector<SavedObject> objects;
    bool inBraces = false;
    bool extended = false;
    for (const core::RawGroup& group : groups) {
        if (group.code == 0) {
            objects.push_back({group.value, {}, {}, {}});
            inBraces = false;
            extended = false;
        } else if (group.code == 102) {
            inBraces = group.value.starts_with('{');
        } else if (group.code == 1001) {
            extended = true;
        }
        if (objects.empty() || inBraces || extended) {
            continue;
        }
        SavedObject& object = objects.back();
        const std::array<std::pair<int, std::string*>, 3> fields{
            {{5, &object.handle}, {330, &object.owner}, {2, &object.name}}};
        for (const auto& [code, text] : fields) {
            if (group.code == code && text->empty()) {
                *text = group.value;
            }
        }
    }
    return objects;
}

/// For each dimension of `dxf`, in its order, the types of the entities of the
/// block it names, "LINE POINT"; "" if there is no such block. A test failure
/// if two dimensions name the same block, or if one of these has another owner:
/// a BLOCK_RECORD than its table, a block or an entity of a block than the
/// BLOCK_RECORD of the block, a VERTEX or a SEQEND than its POLYLINE.
inline std::vector<std::string> dimensionGraphics(std::string_view dxf) {
    const auto read = readGroups(dxf);
    if (!read.ok()) {
        ADD_FAILURE() << read.error().message;
        return {};
    }
    constexpr std::array<std::string_view, 3> kDimensions{"DIMENSION", "ARC_DIMENSION",
                                                          "LARGE_RADIAL_DIMENSION"};
    std::map<std::string, std::string> records;  // handles by name
    std::map<std::string, std::string> graphics;
    std::vector<std::string> named;
    std::string table;     // the handle of the BLOCK_RECORD table
    std::string block;     // the one that is open
    std::string polyline;  // the handle of the one that is open
    for (const SavedObject& object : savedObjects(read.value().groups)) {
        if (object.type == "TABLE" && object.name == "BLOCK_RECORD") {
            table = object.handle;
            EXPECT_FALSE(table.empty());
        }
        if (object.type == "BLOCK_RECORD") {
            EXPECT_EQ(object.owner, table) << object.name;
            EXPECT_TRUE(records.emplace(object.name, object.handle).second) << object.name;
            continue;
        }
        if (object.type == "BLOCK") {
            block = object.name;
            EXPECT_TRUE(graphics.emplace(block, "").second) << block;
        }
        if (object.type == "POLYLINE") {
            polyline = object.handle;
        } else if (!polyline.empty()) {
            if (object.type == "VERTEX" || object.type == "SEQEND") {
                EXPECT_EQ(object.owner, polyline)
                    << block << ": " << object.type << " " << object.handle;
            }
            if (object.type != "VERTEX") {
                polyline.clear();
            }
        }
        // These have the INSERT or the POLYLINE as owner.
        const bool member =
            object.type == "ATTRIB" || object.type == "VERTEX" || object.type == "SEQEND";
        if (!block.empty() && !member) {
            EXPECT_EQ(object.owner, records[block])
                << block << ": " << object.type << " " << object.handle;
        }
        if (object.type == "ENDBLK") {
            block.clear();
        } else if (!block.empty() && object.type != "BLOCK") {
            std::string& types = graphics[block];
            types += (types.empty() ? "" : " ") + object.type;
        }
        for (const std::string_view type : kDimensions) {
            if (object.type == type) {
                named.push_back(object.name);
            }
        }
    }
    EXPECT_EQ(std::set<std::string>(named.begin(), named.end()).size(), named.size());
    std::vector<std::string> result;
    result.reserve(named.size());
    for (const std::string& name : named) {
        result.push_back(graphics[name]);
    }
    return result;
}

}  // namespace tg::io::testing
