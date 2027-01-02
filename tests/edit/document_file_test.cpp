// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/edit/document_file.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace tg::edit {
namespace {

TEST(DocumentFile, StartsUntitledWithoutAFile) {
    const DocumentFile file;
    EXPECT_EQ(file.name(), "Drawing1.cadx");
    EXPECT_FALSE(file.hasFile());
}

TEST(DocumentFile, RemembersSavedNameUntilReset) {
    DocumentFile file;
    file.setSaved("pianta-caffè.cadx");
    EXPECT_EQ(file.name(), "pianta-caffè.cadx");
    EXPECT_TRUE(file.hasFile());

    file.reset("Drawing2.cadx");
    EXPECT_EQ(file.name(), "Drawing2.cadx");
    EXPECT_FALSE(file.hasFile());
}

TEST(DocumentFile, RemembersTheAcceptedLossesOfEachFile) {
    const std::vector<std::string> losses{"1 object"};
    DocumentFile file;
    file.setSaved("a.dxf");
    EXPECT_FALSE(file.acceptsLosses("a.dxf", losses));
    file.acceptLosses("a.dxf", losses);
    file.acceptLosses("copy.dxf", {"2 objects"});
    file.setSaved("a.dxf");
    EXPECT_TRUE(file.acceptsLosses("a.dxf", losses));
    EXPECT_FALSE(file.acceptsLosses("a.dxf", {"2 objects"}));
    EXPECT_TRUE(file.acceptsLosses("copy.dxf", {"2 objects"}));

    file.setSaved("copy.dxf");
    EXPECT_FALSE(file.acceptsLosses("a.dxf", losses));
    EXPECT_TRUE(file.acceptsLosses("copy.dxf", {"2 objects"}));

    // A save that lost nothing forgets those of its file only.
    file.acceptLosses("other.dxf", losses);
    file.acceptLosses("copy.dxf", {});
    EXPECT_FALSE(file.acceptsLosses("copy.dxf", {"2 objects"}));
    EXPECT_TRUE(file.acceptsLosses("other.dxf", losses));
    file.acceptLosses("copy.dxf", {"2 objects"});

    // Another drawing read from the same file.
    file.reset("copy.dxf");
    file.setSaved("copy.dxf");
    EXPECT_FALSE(file.acceptsLosses("copy.dxf", {"2 objects"}));
}

}  // namespace
}  // namespace tg::edit
