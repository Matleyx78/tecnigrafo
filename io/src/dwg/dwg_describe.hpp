// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

// The single description of a DWG type (docs/adr/0062, point 3).
//
// Every type is a struct with its fields and one function template
//
//     template <class Io> void describe(Io& io, LineObject& line);
//
// instantiated with the three adapters of dwg_io.hpp: BitIn reads the fields
// from the three streams of the object, BitOut writes them, and GroupsOut
// gives the DXF groups of the fields already filled. Reader and writer
// cannot diverge, because they are the same function. No macros.
//
// Each adapter has the same members, so a description reads as a list of
// fields:
//
//   - one member per DWG encoding, with the field and its DXF group code
//     (kNoDxf for a DWG-only field): b, bb, b3, bs, bl, bll, bd, rc, rs, rl,
//     rd, rd2, rd3, bd2, bd3, mc, ms, umc, dd (with its default), bt, be, ot,
//     sn;
//     text (TV, from the string stream); handle (from the handle stream; the
//     group is the hexadecimal handle); name (from the handle stream; the
//     group is the name of the record, from the resolver of GroupsOut);
//     objectHandle (the handle of the object, in the data stream); color
//     (CMC, or ENC with its book handle); binary (raw bytes, as 310 chunks);
//     xdata (the extended data, 1001-1071); dataText (RS units and UTF-16 in
//     the data stream, as in an XRECORD); handlesToEnd (the handles left in
//     the handle stream, DWG only);
//   - require(condition, failure): BitIn fails unless the fields already read
//     agree; false when a loop of the description must stop, always true for
//     the other adapters;
//   - since(v) and before(v) for the version conditions (AC1027, AC1032);
//   - subclass(marker) for the groups 100, which the DWG does not have;
//   - dxfOnly(code, value) for the groups that the DXF has and the DWG does
//     not, with the value computed from fields already read (a value, or a
//     callable that gives it: only GroupsOut calls it);
//   - onlyIf(keep): GroupsOut gives the groups of the next member only when
//     keep is true (AutoCAD leaves out many groups at their default value);
//   - beginOrder(), rank(n), endOrder(): the groups between beginOrder and
//     endOrder come out sorted by the rank set before them (a stable sort),
//     where AutoCAD writes the DXF in another order than the bits (X and Y
//     interleaved in the bits, 10/20/30 in the DXF). No type writes its
//     groups in another function;
//   - beginUnit(), endUnit(): in HEADER the unit of a name that cannot be
//     read is one variable, not the object (PT11, point 3);
//   - resize(items, count, stream, minBits): a count read before sizes a
//     vector, but never beyond the bits left in the stream (ADR 0017,
//     point 7);
//   - spline(make): the fit data of a spline that GroupsOut hands over
//     beside the groups (PT10, point 1.4); the bit adapters ignore it. SPLINE
//     also takes from GroupsOut alone, by name, the extended data that the DXF
//     does not have (takeXdata, PT24);
//   - spaceOwner(mode, code), paperSpaceFlag(mode, owner, code): the 330 and
//     67 of an entity, which depend on the drawing and not on its bits.
//
// A field that depends on another one (a count, a flag) is read before and
// used in the same function, the same way in the three directions.

#include "dwg_bits.hpp"

#include <cstdint>
#include <limits>

namespace tg::io::dwg {

/// The DWG versions that are read (docs/adr/0062, point 12), in order.
enum class Version : std::uint8_t {
    AC1024,  ///< AutoCAD 2010
    AC1027,  ///< AutoCAD 2013
    AC1032,  ///< AutoCAD 2018
};

/// A handle reference: the code as on the wire and the absolute value.
using Handle = HandleReference;

/// The DXF group code of a field.
using Dxf = std::int16_t;

/// The code of a field that has no DXF group (a DWG-only field).
inline constexpr Dxf kNoDxf = std::numeric_limits<Dxf>::min();

/// The groups of a colour: the colour index, the true colour (24 bits),
/// the colour name ("BOOK$COLOR") and the transparency. kNoDxf leaves one
/// out.
struct ColorGroups {
    Dxf index{62};
    Dxf rgb{420};
    Dxf name{430};
    Dxf transparency{440};
};

/// The three streams of an object (docs/adr/0062, point 5).
enum class Stream : std::uint8_t { Data, Strings, Handles };

}  // namespace tg::io::dwg
