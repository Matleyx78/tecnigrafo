// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "tg/core/spline.hpp"

#include "tg/core/document.hpp"
#include "tg/core/generated.hpp"
#include "tg/core/grips.hpp"
#include "tg/core/similarity.hpp"
#include "tg/core/snap_points.hpp"

#include <cassert>
#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

// The skeleton of the type (docs/tappe/0.8.2/PT5-scheletro.md): supported()
// is false, so no function below is ever reached; each checks its
// precondition and gives an empty answer.
// docs/tappe/0.8.2/PT6-spline-core.md gives them their bodies.
namespace tg::core {

bool supported(const Spline& /*spline*/) {
    return false;
}

BBox boundingBox([[maybe_unused]] const Spline& spline) {
    assert(supported(spline));
    return {};
}

double distanceOf([[maybe_unused]] const Spline& spline, const Vec2& /*point*/) {
    assert(supported(spline));
    return std::numeric_limits<double>::infinity();
}

bool isInsideOf([[maybe_unused]] const Spline& spline, const BBox& /*rectangle*/) {
    assert(supported(spline));
    return false;
}

bool intersectsOf([[maybe_unused]] const Spline& spline, const BBox& /*rectangle*/) {
    assert(supported(spline));
    return false;
}

void appendSnapPointsOf([[maybe_unused]] const Spline& spline, const SnapModes& /*modes*/,
                        std::vector<SnapPoint>& /*out*/, const std::optional<Vec2>& /*from*/) {
    assert(supported(spline));
}

std::vector<GeneratedItem> generateOf(const Document& /*document*/, const EntityRecord& /*record*/,
                                      [[maybe_unused]] const Spline& spline) {
    assert(supported(spline));
    return {};
}

BBox extentOf(const Document& /*document*/, const EntityRecord& /*record*/,
              [[maybe_unused]] const Spline& spline) {
    assert(supported(spline));
    return {};
}

double distanceOf(const Document& /*document*/, const EntityRecord& /*record*/,
                  [[maybe_unused]] const Spline& spline, const Vec2& /*point*/) {
    assert(supported(spline));
    return std::numeric_limits<double>::infinity();
}

bool isInsideOf(const Document& /*document*/, const EntityRecord& /*record*/,
                [[maybe_unused]] const Spline& spline, const BBox& /*rectangle*/) {
    assert(supported(spline));
    return false;
}

bool intersectsOf(const Document& /*document*/, const EntityRecord& /*record*/,
                  [[maybe_unused]] const Spline& spline, const BBox& /*rectangle*/) {
    assert(supported(spline));
    return false;
}

void appendOwnSnapPointsOf(const Document& /*document*/, const EntityRecord& /*record*/,
                           [[maybe_unused]] const Spline& spline, const SnapModes& /*modes*/,
                           std::vector<SnapPoint>& /*out*/, const std::optional<Vec2>& /*from*/) {
    assert(supported(spline));
}

TransformOutcome transformedOf(const Document& /*document*/, const Spline& spline,
                               const Similarity& /*similarity*/, MirrorText /*mirrorText*/) {
    assert(supported(spline));
    return {Entity{spline}, {}};
}

std::vector<Vec2> gripPointsOf([[maybe_unused]] const Spline& spline) {
    assert(supported(spline));
    return {};
}

GripResult moveGripOf(const Document& /*document*/, const Spline& spline,
                      [[maybe_unused]] std::size_t index, const Vec2& /*target*/) {
    assert(supported(spline));
    assert(index < gripPointsOf(spline).size());
    return {GripOutcome::Invalid, Entity{spline}, {}};
}

}  // namespace tg::core
