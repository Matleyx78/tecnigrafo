# SPDX-License-Identifier: GPL-3.0-or-later
#
# tg_io: reading and writing drawings (DXF, .cadx). Depends only on core;
# no Qt (docs/adr/0017). The only third-party library is zlib, linked
# privately for the ZIP container (docs/adr/0019).

add_library(tg_io
    src/dxf_entity_common.cpp
    src/dxf_lwpolyline.cpp
    src/dxf_text.cpp
    src/dxf_mtext.cpp
    src/dxf_line.cpp
    src/dxf_solid.cpp
    src/dxf_circle_arc.cpp
    src/dxf_ellipse.cpp
    src/dxf_spline.cpp
    src/dxf_hatch.cpp
    src/dxf_attdef.cpp
    src/dxf_insert.cpp
    src/dxf_blocks.cpp
    src/block_import.cpp
    src/dxf_dimension.cpp
    src/dxf_extrusion.cpp
    src/dxf_entities.cpp
    src/dxf_read.cpp
    src/dxf_write.cpp
    src/dxf_skeleton.cpp
    src/dxf_tables.cpp
    src/dxf_dimstyle.cpp
    src/dxf_header.cpp
    src/dxf_groups.cpp
    src/dxf_sources.cpp
    src/encoding.cpp
    src/file_access.cpp
    src/cadx.cpp
    src/json.cpp
    src/io.cpp
    src/zip.cpp
    src/dwg/dwg_api.cpp
    src/dwg/dwg_blocks.cpp
    src/dwg/dwg_entities_simple.cpp
    src/dwg/dwg_inserts.cpp
    src/dwg/dwg_polylines.cpp
    src/dwg/dwg_checksum.cpp
    src/dwg/dwg_container.cpp
    src/dwg/dwg_lz77.cpp
    src/dwg/dwg_bits.cpp
    src/dwg/dwg_common.cpp
    src/dwg/dwg_crc.cpp
    src/dwg/dwg_classes.cpp
    src/dwg/dwg_dimensions.cpp
    src/dwg/dwg_fixed_types.cpp
    src/dwg/dwg_hatches.cpp
    src/dwg/dwg_handles.cpp
    src/dwg/dwg_header.cpp
    src/dwg/dwg_header_vars_a.cpp
    src/dwg/dwg_header_vars_b.cpp
    src/dwg/dwg_io.cpp
    src/dwg/dwg_objects.cpp
    src/dwg/dwg_styles.cpp
    src/dwg/dwg_order_blocks.cpp
    src/dwg/dwg_order_objects.cpp
    src/dwg/dwg_order_tables.cpp
    src/dwg/dwg_read.cpp
    src/dwg/dwg_spline.cpp
    src/dwg/dwg_leaders.cpp
    src/dwg/dwg_table_style.cpp
    src/dwg/dwg_tables.cpp
    src/dwg/dwg_annotations.cpp
    src/dwg/dwg_texts.cpp
    src/dwg/dwg_types.cpp
    src/dwg/dwg_visual_styles.cpp
    src/dwg/dwg_container_write.cpp
    src/dwg/dwg_groups_in.cpp
    src/dwg/dwg_header_in.cpp
    src/dwg/dwg_losses.cpp
    src/dwg/dwg_lz77_write.cpp
    src/dwg/dwg_new_objects.cpp
    src/dwg/dwg_new_objects_data.cpp
    src/dwg/dwg_objects_write.cpp
    src/dwg/dwg_rebuild.cpp
    src/dwg/dwg_sections_write.cpp
    src/dwg/dwg_write.cpp
    src/dwg/dwg_write_convert.cpp
    src/dwg/dwg_write_lists.cpp
    src/dwg/dwg_write_modified.cpp
)
add_library(Tecnigrafo::io ALIAS tg_io)

target_include_directories(tg_io PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(tg_io PUBLIC Tecnigrafo::core PRIVATE tg_zlib)
target_compile_features(tg_io PUBLIC cxx_std_20)
tg_configure_target(tg_io)

target_compile_definitions(tg_io PRIVATE TG_VERSION="${PROJECT_VERSION}")
