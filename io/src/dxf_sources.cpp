// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dxf_sources.hpp"

#include "dxf_entities.hpp"
#include "tg/io/dxf_groups.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <utility>
#include <variant>
#include <vector>

namespace tg::io {
namespace {

bool isAscii(std::string_view text) {
    constexpr unsigned char kFirstHighByte = 0x80;
    return std::ranges::all_of(
        text, [](char c) { return static_cast<unsigned char>(c) < kFirstHighByte; });
}

/// A group of the text of an MTEXT: no other group of its has these codes.
bool isChunk(const core::RawGroup& group) {
    return group.code == 1 || group.code == 3;
}

/// The values of the chunks of `groups`, joined.
std::string textOf(std::span<const core::RawGroup> groups) {
    std::string text;
    for (const auto& group : groups) {
        if (isChunk(group)) {
            text += group.value;
        }
    }
    return text;
}

/// restoreSources() for an MTEXT, whose groups are those of `out` from `from` on.
void restoreMText(const core::RawGroups& sources, std::size_t from, core::RawGroups& out) {
    core::RawGroups chunks;
    core::RawGroups others;
    std::ranges::partition_copy(sources, std::back_inserter(chunks), std::back_inserter(others),
                                isChunk);
    const auto begin = out.begin() + static_cast<std::ptrdiff_t>(from);
    const auto first = std::find_if(begin, out.end(), isChunk);
    // The writer puts them one after the other.
    const auto last = std::find_if_not(first, out.end(), isChunk);
    if (!chunks.empty() && textOf(chunks) == textOf({first, last})) {
        const auto at = out.erase(first, last);
        out.insert(at, chunks.begin(), chunks.end());
    }
    restoreSources(others, std::span{out}.subspan(from));
}

}  // namespace

const std::string* sourceOf(const core::RawGroup& group) {
    if (group.source == nullptr ||
        detail::decodeText(*group.source, TextEncoding::Unsupported) != group.value) {
        return nullptr;
    }
    return group.source.get();
}

core::RawGroups sourcesOf(const core::RawGroups& groups) {
    core::RawGroups sources;
    std::ranges::copy_if(groups, std::back_inserter(sources),
                         [](const core::RawGroup& group) { return group.source != nullptr; });
    return sources;
}

void restoreSources(const core::RawGroups& sources, std::span<core::RawGroup> groups) {
    if (sources.empty()) {
        return;
    }
    std::vector<bool> used(sources.size(), false);
    // The groups written as read have used theirs.
    for (const auto& group : groups) {
        if (sourceOf(group) == nullptr) {
            continue;
        }
        const auto own = std::ranges::find(sources, group.source, &core::RawGroup::source);
        if (own != sources.end()) {
            used[static_cast<std::size_t>(own - sources.begin())] = true;
        }
    }
    for (auto& group : groups) {
        if (sourceOf(group) != nullptr) {
            continue;
        }
        for (std::size_t i = 0; i < sources.size(); ++i) {
            if (!used[i] && sources[i].code == group.code && sources[i].value == group.value) {
                used[i] = true;
                group.source = sources[i].source;
                break;
            }
        }
    }
}

void keepSources(const EntityItem& item, core::EntityRecord& record) {
    const auto& groups = item.front().groups;
    auto& sources = record.extras.sources;
    sources = sourcesOf(groups);
    if (std::holds_alternative<core::MText>(record.entity) &&
        std::ranges::any_of(sources, isChunk)) {
        std::erase_if(sources, isChunk);
        std::ranges::copy_if(groups, std::back_inserter(sources), isChunk);
    }
    if (auto* insert = std::get_if<core::Insert>(&record.entity)) {
        // The attributes are the entities after the INSERT, in their order.
        for (std::size_t i = 0; i < insert->attributes.size() && i + 1 < item.size(); ++i) {
            insert->attributes[i].extras.sources = sourcesOf(item[i + 1].groups);
        }
    }
}

void restoreSources(const core::EntityRecord& record, std::size_t from, core::RawGroups& out) {
    if (std::holds_alternative<core::MText>(record.entity)) {
        restoreMText(record.extras.sources, from, out);
        return;
    }
    const auto* insert = std::get_if<core::Insert>(&record.entity);
    const std::span<core::RawGroup> groups = std::span{out}.subspan(from);
    if (insert == nullptr) {
        restoreSources(record.extras.sources, groups);
        return;
    }
    // The INSERT up to the first group 0, then each ATTRIB; the SEQEND is raw.
    const auto nextEntity = [&groups](std::size_t at) {
        while (at < groups.size() && groups[at].code != 0) {
            ++at;
        }
        return at;
    };
    std::size_t begin = nextEntity(0);
    restoreSources(record.extras.sources, groups.first(begin));
    for (const auto& attribute : insert->attributes) {
        if (begin == groups.size()) {
            break;
        }
        const std::size_t end = nextEntity(begin + 1);
        restoreSources(attribute.extras.sources, groups.subspan(begin, end - begin));
        begin = end;
    }
}

void NamePlace::next(const core::RawGroup& group) {
    const std::string_view value = trimDxf(group.value);
    m_named = {};
    m_record = false;
    if (group.code == 0) {
        m_type = value;
        m_hasName = false;
        if (value == "SECTION") {
            m_section = {};
        }
        if (value == "TABLE" || value == "ENDTAB" || value == "ENDSEC") {
            m_table = {};
        }
        return;
    }
    if (group.code == 9 && m_section == "HEADER") {
        m_variable = value;
        return;
    }
    if (group.code == 2 && m_type == "SECTION") {
        m_section = value;
        m_variable = {};
        return;
    }
    if (group.code == 2 && m_type == "TABLE") {
        if (m_table.empty()) {
            m_table = value;
        }
        return;
    }
    if (group.code == 2 && m_section == "TABLES" && m_type == m_table) {
        m_record = !m_hasName;
        m_hasName = true;
        m_named = m_record ? m_table : std::string_view{};
        return;
    }
    m_named = reference(group.code);
}

std::string_view NamePlace::reference(int code) const {
    const bool header = m_section == "HEADER";
    switch (code) {
        case 8:
        case 1003:
            return "LAYER";
        case 6:
            return "LTYPE";
        case 7:
            return "STYLE";
        case 1:
            return header && (m_variable.starts_with("$DIMBLK") || m_variable == "$DIMLDRBLK")
                       ? "BLOCK_RECORD"
                       : "";
        case 2:
            if (header) {
                return m_variable == "$DIMSTYLE" ? "DIMSTYLE" : "";
            }
            return m_type == "INSERT" || m_type == "DIMENSION" || m_type == "BLOCK" ? "BLOCK_RECORD"
                                                                                    : "";
        case 3:
            if (m_type == "BLOCK") {
                return "BLOCK_RECORD";
            }
            return m_type == "DIMENSION" ? "DIMSTYLE" : "";
        default:
            return "";
    }
}

void restoreNames(core::RawGroups& file) {
    std::map<std::pair<std::string_view, std::string>, core::RawGroup> records;
    NamePlace place;
    for (const auto& group : file) {
        place.next(group);
        // blockKey(): the names of every table compare without ASCII case.
        if (place.isRecord() && !isAscii(group.value)) {
            records.try_emplace({place.table(), blockKey(group.value)}, group);
        }
    }
    if (records.empty()) {
        return;
    }
    place = {};
    for (auto& group : file) {
        place.next(group);
        if (place.table().empty() || place.isRecord() || isAscii(group.value) ||
            sourceOf(group) != nullptr) {
            continue;
        }
        const auto record = records.find({place.table(), blockKey(group.value)});
        if (record != records.end() && sourceOf(record->second) != nullptr) {
            group.value = record->second.value;
            group.source = record->second.source;
        }
    }
}

}  // namespace tg::io
