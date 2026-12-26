// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/document.hpp"
#include "tg/core/spline.hpp"
#include "tg/io/dxf_groups.hpp"
#include "tg/script/compare.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The comparison of a drawing read from a DWG with its DXF twin written by
// AutoCAD, object by object (docs/verifica/domande.md, "I DWG";
// docs/tappe/0.8.3/PT4-domande-dwg.md, point 4). Not installed, not public:
// the question `twin` answers with it.
namespace tg::script::detail {

/// The band of the control points and knots of a SPLINE, relative to the
/// size of its data (rule N1, docs/REGOLE-NUMERICHE.md, section 5): the value
/// of kRelativeFitError of solid_space/geom2d/spline_fit.hpp, which only core
/// sees (docs/adr/0030, point 5). A test keeps the two equal.
inline constexpr double kSplineBand = 0x1p-44;

/// How far a date of the header may be from its twin, in days (rule N2).
inline constexpr double kDateTolerance = 1e-8;

/// The pseudo-types of the sections without handles: a header variable is
/// matched by its name, a class by its DXF name.
inline constexpr std::string_view kHeaderType = "HEADER";
inline constexpr std::string_view kClassesType = "CLASSES";

/// What compareWithTwin() compares.
struct TwinComparison {
    const io::GroupFile& drawing;  ///< the drawing written as DXF, in its version
    const io::GroupFile& twin;     ///< the DXF of AutoCAD, the reference
    /// The drawing itself: raw().dwg says which handles the DWG has and which
    /// objects stayed raw, the entities give the fit points of rule N1.
    const core::Document& document;
    /// The types compared, ordered and reported; empty for every type. The
    /// objects are matched and classified on the whole files all the same.
    std::span<const std::string> types;
    const Tolerances& tolerances;
};

/// The items of the answer of `twin`, empty when nothing is to be said:
/// "different <handle> <TYPE> <code>", "missing …", "extra …", "order
/// <SECTION> <handle>", and the counts "raw <TYPE> <n>", "not-in-dwg …",
/// "dwg-only …".
[[nodiscard]] std::vector<std::string> compareWithTwin(const TwinComparison& comparison);

/// M of rule N1: the largest absolute coordinate of the fit points of
/// `spline`, or of its control points when it has none: X, Y and the common Z.
[[nodiscard]] double splineMagnitude(const core::Spline& spline);

/// A handle in upper case hexadecimal, without prefix.
[[nodiscard]] std::string hexHandle(std::uint64_t value);

}  // namespace tg::script::detail
