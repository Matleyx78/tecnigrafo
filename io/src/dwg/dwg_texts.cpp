// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a and LibreDWG 0.15 (a8f182c): see dwg_texts.hpp.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_texts.hpp"

#include <cstdint>

namespace tg::io::dwg {

bool TextData::aligned() const {
    return horizontal != 0 || vertical != 0;
}

bool MTextData::hasBackground(Version version) const {
    const std::int32_t mask = version >= Version::AC1032 ? kFill | kFrame : kFill;
    return (backgroundFlags & mask) != 0;
}

}  // namespace tg::io::dwg
