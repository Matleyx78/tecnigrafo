// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

// The bytes of the texts of a file whose code page has no table in io
// (core::RawGroup::source; docs/tappe/fuori-tappa/F15-salvare-nella-versione-letta.md).
// There the byte E9 and `\U+00E9` both read as "é", but are two characters for
// a program that knows the code page. The raw groups carry their bytes along;
// the functions here give them back to the texts and the names of the model,
// which the writer puts in new groups. In every other file they do nothing.

#pragma once

#include "dxf_blocks.hpp"
#include "tg/core/entity_record.hpp"
#include "tg/core/raw_group.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace tg::io {

/// The source of `group` while it still reads as its value, or nullptr.
[[nodiscard]] const std::string* sourceOf(const core::RawGroup& group);

/// The groups of `groups` with a source.
[[nodiscard]] core::RawGroups sourcesOf(const core::RawGroups& groups);

/// Gives each of `groups` without a source that of the group of `sources` with
/// the same code and value; each group of `sources` is used once.
void restoreSources(const core::RawGroups& sources, std::span<core::RawGroup> groups);

/// Puts in the extras of `record`, just read from `item`, and in those of its
/// attributes, the sources of their groups. An MTEXT takes all the groups of
/// its text when one has a source: the writer divides the text its own way.
void keepSources(const EntityItem& item, core::EntityRecord& record);

/// Gives the groups of `out` from `from` on, just written for `record`, the
/// sources of its extras. The text of an MTEXT that has not changed goes back
/// in the groups it was read from; one that has changed has no source at all,
/// because a group can end in the middle of a character.
void restoreSources(const core::EntityRecord& record, std::size_t from, core::RawGroups& out);

/// Follows the groups of a file, to tell those that name a table record.
class NamePlace {
public:
    /// The next group. Its value must outlive the calls that follow.
    void next(const core::RawGroup& group);

    /// The table whose record the last group names, as its name or as a
    /// reference to it ("LAYER", "LTYPE", "STYLE", "DIMSTYLE",
    /// "BLOCK_RECORD"); "" for any other group.
    [[nodiscard]] std::string_view table() const { return m_named; }

    /// True when the last group is the name of the record itself.
    [[nodiscard]] bool isRecord() const { return m_record; }

private:
    [[nodiscard]] std::string_view reference(int code) const;

    std::string_view m_section;
    std::string_view m_table;     ///< the table of TABLES the group is in
    std::string_view m_type;      ///< the last group 0
    std::string_view m_variable;  ///< the last variable of HEADER
    std::string_view m_named;
    bool m_hasName{false};  ///< the record has had its group 2
    bool m_record{false};
};

/// Gives each name without a source in `file`, the groups of a whole DXF, the
/// bytes its table record has: an entity put on a layer must name it with the
/// same characters for every program.
void restoreNames(core::RawGroups& file);

}  // namespace tg::io
