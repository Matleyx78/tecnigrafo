# SPDX-License-Identifier: GPL-3.0-or-later
#
# tg_cmd: interactive commands, command runner, typed coordinates.
# May depend on tg_core, tg_edit and tg_io, never on Qt (docs/adr/0001,
# docs/adr/0005, docs/adr/0017).

add_library(tg_cmd
    src/builtin_commands.cpp
    src/command_descriptions.cpp
    src/commands/aid_commands.cpp
    src/commands/align_command.cpp
    src/commands/arc_command.cpp
    src/commands/array_command.cpp
    src/commands/attdef_command.cpp
    src/commands/attedit_command.cpp
    src/commands/attribute_commands.cpp
    src/commands/block_command.cpp
    src/commands/break_command.cpp
    src/commands/chamfer_command.cpp
    src/commands/chprop_command.cpp
    src/commands/circle_command.cpp
    src/commands/construction_line_commands.cpp
    src/commands/dimension_commands.cpp
    src/commands/dimension_angular_commands.cpp
    src/commands/dimension_input.cpp
    src/commands/dimstyle_commands.cpp
    src/commands/divide_measure_commands.cpp
    src/commands/donut_revcloud_commands.cpp
    src/commands/ellipse_command.cpp
    src/commands/file_commands.cpp
    src/commands/erase_command.cpp
    src/commands/explode_command.cpp
    src/commands/fillet_command.cpp
    src/commands/grid_commands.cpp
    src/commands/hatch_command.cpp
    src/commands/hatchedit_command.cpp
    src/commands/inquiry_commands.cpp
    src/commands/insert_command.cpp
    src/commands/grip_command.cpp
    src/commands/join_command.cpp
    src/commands/lengthen_command.cpp
    src/commands/layer_commands.cpp
    src/commands/line_command.cpp
    src/commands/list_command.cpp
    src/commands/matchprop_command.cpp
    src/commands/mirror_commands.cpp
    src/commands/move_copy_commands.cpp
    src/commands/mtext_command.cpp
    src/commands/offset_command.cpp
    src/commands/pedit_command.cpp
    src/commands/pline_command.cpp
    src/commands/point_commands.cpp
    src/commands/polygon_command.cpp
    src/commands/rectang_command.cpp
    src/commands/property_commands.cpp
    src/commands/rotate_scale_commands.cpp
    src/commands/select_command.cpp
    src/commands/spline_command.cpp
    src/commands/splinedit_command.cpp
    src/commands/stretch_command.cpp
    src/commands/style_commands.cpp
    src/commands/text_command.cpp
    src/commands/textedit_command.cpp
    src/commands/trim_extend_commands.cpp
    src/commands/view_commands.cpp
    src/command_protocol.cpp
    src/command_registry.cpp
    src/command_runner.cpp
    src/coordinate_input.cpp
    src/drawing_aids.cpp
    src/drawing_session.cpp
    src/dynamic_input.cpp
    src/name_list.cpp
    src/object_tracking.cpp
    src/quick_select.cpp
    src/selection_set.cpp
    src/value_format.cpp
)
add_library(Tecnigrafo::cmd ALIAS tg_cmd)

target_include_directories(tg_cmd PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(tg_cmd PUBLIC Tecnigrafo::edit Tecnigrafo::io)
tg_configure_target(tg_cmd)
