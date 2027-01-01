# SPDX-License-Identifier: GPL-3.0-or-later
#
# tg_core: geometry and drawing data model. Pure C++20, no third-party
# dependencies (docs/adr/0001).

add_library(tg_core
    src/arc.cpp
    src/arc_geometry.cpp
    src/attribute_definition.cpp
    src/block_table.cpp
    src/break.cpp
    src/circle.cpp
    src/color.cpp
    src/curve_parts.cpp
    src/dashes.cpp
    src/dim_style_table.cpp
    src/dimension.cpp
    src/dimension_angular.cpp
    src/dimension_linear.cpp
    src/dimension_radial.cpp
    src/dimension_text.cpp
    src/dwg_source.cpp
    src/ellipse.cpp
    src/entity_properties.cpp
    src/entity_properties_annotations.cpp
    src/entity_properties_shapes.cpp
    src/entity_properties_spline.cpp
    src/entity_properties_texts.cpp
    src/explode.cpp
    src/generated.cpp
    src/hatch.cpp
    src/hatch_boundary.cpp
    src/hatch_patterns.cpp
    src/insert.cpp
    src/lineweight.cpp
    src/linetype_pattern.cpp
    src/document.cpp
    src/document_query.cpp
    src/effective_properties.cpp
    src/chamfer.cpp
    src/fillet.cpp
    src/grips.cpp
    src/intersections.cpp
    src/join.cpp
    src/lengthen.cpp
    src/measure.cpp
    src/mtext.cpp
    src/mtext_edit.cpp
    src/mtext_format.cpp
    src/mtext_layout.cpp
    src/offset.cpp
    src/pedit_join.cpp
    src/layer.cpp
    src/line.cpp
    src/math.cpp
    src/polyline.cpp
    src/proximity.cpp
    src/similarity.cpp
    src/solid.cpp
    src/solid_space_bridge.cpp
    src/snap_points.cpp
    src/spline.cpp
    src/spline_fit.cpp
    src/splinedit.cpp
    src/spatial_index.cpp
    src/stations.cpp
    src/stretch.cpp
    src/text.cpp
    src/text_affine.cpp
    src/text_metrics.cpp
    src/text_style_table.cpp
    src/tolerance.cpp
    src/transform2d.cpp
)
add_library(Tecnigrafo::core ALIAS tg_core)

target_include_directories(tg_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(tg_core PUBLIC cxx_std_20)
tg_configure_target(tg_core)

# The kernel of Tecnigrafo (docs/adr/0030, points 4 and 5). PRIVATE: the
# facades of core speak the types of Tecnigrafo, and no other module sees the
# headers of solid-space. Both components use only the standard library.
target_link_libraries(tg_core PRIVATE solid_space::robust solid_space::geom2d)

add_dependencies(tg_core tg_font_metrics)
target_include_directories(tg_core PRIVATE "${PROJECT_BINARY_DIR}/tools/generated")
