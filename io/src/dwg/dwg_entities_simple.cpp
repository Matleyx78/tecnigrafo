// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg_entities_simple.hpp"

#include "tg/core/math.hpp"

#include <cmath>
#include <numbers>

namespace tg::io::dwg::detail {

double angleInDegrees(double radians) {
    const double degrees = core::radiansToDegrees(radians);
    // Keep the direction if a finite DWG angle would overflow in degrees.
    return std::isfinite(degrees)
               ? degrees
               : core::radiansToDegrees(std::remainder(radians, 2.0 * std::numbers::pi));
}

bool hasExtrusion(const Point3& normal) {
    return normal != kDefaultNormal;
}

Point3 ellipseDxfNormal(const Point3& normal) {
    // The DXF twin of ellipse 9A in dwg-ellissi uses +Z for a DWG normal
    // whose length is one ulp above 1. Its direction is exactly axial.
    // Normalize only the DXF groups and leave the DWG fields as read.
    constexpr double kUnitTolerance = 1e-12;
    if (normal[0] == 0.0 && normal[1] == 0.0 &&
        std::abs(std::abs(normal[2]) - 1.0) <= kUnitTolerance) {
        return {normal[0], normal[1], std::copysign(1.0, normal[2])};
    }
    return normal;
}

}  // namespace tg::io::dwg::detail
