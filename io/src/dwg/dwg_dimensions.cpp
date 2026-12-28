// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors
// Fields from ACadSharp 4ef6c6a and LibreDWG 0.15 (a8f182c): see dwg_dimensions.hpp.
// Copyright (c) 2021 Albert Domenech (MIT; see LICENSE.ACadSharp).
// Copyright (C) 2009-2010, 2018-2026 Free Software Foundation, Inc. (GPL-3.0-or-later).

#include "dwg_dimensions.hpp"

namespace tg::io::dwg {

int DimensionData::flags70(DimensionType type) const {
    constexpr int kOwnBlockFlag = 32;
    constexpr int kUserTextFlag = 128;
    return static_cast<int>(type) + ((flags & kOwnBlock) != 0 ? kOwnBlockFlag : 0) +
           ((flags & kDefaultTextPlace) != 0 ? 0 : kUserTextFlag);
}

int OrdinateDimension::ordinateFlags70() const {
    constexpr int kMeasuresXFlag = 64;
    return flags70(DimensionType::Ordinate) +
           ((ordinateFlags & kMeasuresX) != 0 ? kMeasuresXFlag : 0);
}

}  // namespace tg::io::dwg
