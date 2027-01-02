// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/edit/document_file.hpp"

#include <utility>

namespace tg::edit {

void DocumentFile::setSaved(std::string name) {
    if (name != m_name) {
        std::erase_if(m_acceptedLosses,
                      [&name](const auto& accepted) { return accepted.first != name; });
    }
    m_name = std::move(name);
    m_hasFile = true;
}

void DocumentFile::reset(std::string untitled) {
    m_name = std::move(untitled);
    m_hasFile = false;
    m_acceptedLosses.clear();
}

void DocumentFile::acceptLosses(std::string name, std::vector<std::string> losses) {
    if (losses.empty()) {
        m_acceptedLosses.erase(name);
        return;
    }
    m_acceptedLosses.insert_or_assign(std::move(name), std::move(losses));
}

bool DocumentFile::acceptsLosses(const std::string& name,
                                 const std::vector<std::string>& losses) const {
    const auto found = m_acceptedLosses.find(name);
    return found != m_acceptedLosses.end() && found->second == losses;
}

}  // namespace tg::edit
