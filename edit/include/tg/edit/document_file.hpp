// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include <map>
#include <string>
#include <vector>

namespace tg::edit {

/// The file of an open document (docs/adr/0041, point 3). The editor
/// tracks whether the document is modified using its history.
class DocumentFile {
public:
    DocumentFile() = default;  ///< "Drawing1.cadx", no file

    /// The name, UTF-8: "Drawing1.cadx" until the first save or load.
    [[nodiscard]] const std::string& name() const { return m_name; }

    /// True once the document has been saved or loaded under a name.
    [[nodiscard]] bool hasFile() const { return m_hasFile; }

    /// After a save or a load: the document is now the file `name`. When the
    /// name changes, only the losses accepted for the new one are kept.
    void setSaved(std::string name);

    /// A new document without a file, named `untitled`. The accepted losses,
    /// which were of another drawing, are forgotten: a load calls it too,
    /// before setSaved().
    void reset(std::string untitled);

    /// The user accepted to lose `losses`, the lines shown, in the file
    /// `name`: the next saves on it do not ask until they change
    /// (docs/tappe/0.8.4/PT7-avviso-di-perdita.md, point 4). Each file has
    /// its own, since SAVE writes copies beside the file of the document.
    /// No `losses` forgets those accepted before for the file, so that they
    /// are asked again if they come back.
    void acceptLosses(std::string name, std::vector<std::string> losses);

    /// True when `losses` are those accepted for the file `name`.
    [[nodiscard]] bool acceptsLosses(const std::string& name,
                                     const std::vector<std::string>& losses) const;

private:
    std::string m_name{"Drawing1.cadx"};
    bool m_hasFile{false};
    std::map<std::string, std::vector<std::string>> m_acceptedLosses;  ///< by file name
};

}  // namespace tg::edit
