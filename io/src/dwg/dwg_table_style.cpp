// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_table_style.hpp"

#include "dwg_objects.hpp"

#include <string_view>
#include <utility>
#include <vector>

namespace tg::io::dwg {

std::vector<DxfOnlyObject> dxfOnlyObjects(const TableStyleObject& object, Version version,
                                          const GroupsContext& context, NewHandles& handles) {
    constexpr std::string_view kMapEntry = "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";
    const bool needsDictionary =
        object.common.noXdictionary || object.common.xdictionary.value == 0;
    const auto owner = needsDictionary ? handles.take() : object.common.xdictionary.value;
    const auto handle = handles.take();

    CommonObject common;
    common.handle.value = handle;
    common.owner.value = owner;
    common.reactors = {common.owner};
    common.reactorCount = 1;
    GroupsOut io{version, context};
    describe(io, common);
    io.subclass("AcDbCellStyleMap");
    io.dxfOnly(90, object.styles.size());
    for (const auto& entry : object.styles) {
        auto cell = entry.style;
        table_style::describeCell(io, cell, {.map = true});
    }
    DxfOnlyObject map{
        "CELLSTYLEMAP", std::move(io).finish().groups, {owner, std::string{kMapEntry}, handle}};
    if (needsDictionary) {
        DictionaryObject dictionary;
        dictionary.common.handle.value = owner;
        dictionary.common.owner = object.common.handle;
        dictionary.entries.hardOwner = 1;
        dictionary.entries.count = 1;
        dictionary.entries.names.emplace_back(kMapEntry);
        dictionary.entries.objects.push_back({3, handle});
        map.newDictionary = objectGroups(dictionary, version, context).groups;
    }
    std::vector<DxfOnlyObject> created;
    created.push_back(std::move(map));
    return created;
}

}  // namespace tg::io::dwg
