# SPDX-License-Identifier: GPL-3.0-or-later

# Use an installed GoogleTest when available, otherwise fetch a pinned
# release. The fetched version must match docs/adr/0002.
find_package(GTest 1.14 QUIET)
if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.15.2
        GIT_SHALLOW TRUE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

include(GoogleTest)

add_executable(tg_tests
    cmd/align_command_test.cpp
    cmd/arc_command_test.cpp
    cmd/array_command_test.cpp
    cmd/attedit_command_test.cpp
    cmd/attribute_commands_test.cpp
    cmd/block_command_test.cpp
    cmd/break_command_test.cpp
    cmd/chamfer_command_test.cpp
    cmd/chprop_command_test.cpp
    cmd/circle_command_test.cpp
    cmd/construction_line_commands_test.cpp
    cmd/dimension_commands_test.cpp
    cmd/dimension_angular_commands_test.cpp
    cmd/divide_measure_commands_test.cpp
    cmd/donut_revcloud_commands_test.cpp
    cmd/ellipse_command_test.cpp
    cmd/fillet_command_test.cpp
    cmd/hatch_command_test.cpp
    cmd/hatchedit_command_test.cpp
    cmd/inquiry_commands_test.cpp
    cmd/insert_command_test.cpp
    cmd/command_protocol_test.cpp
    cmd/command_registry_test.cpp
    cmd/command_runner_test.cpp
    cmd/coordinate_input_test.cpp
    cmd/drawing_aids_test.cpp
    cmd/drawing_session_test.cpp
    cmd/dynamic_input_test.cpp
    cmd/erase_command_test.cpp
    cmd/explode_command_test.cpp
    cmd/file_commands_test.cpp
    cmd/dimstyle_commands_test.cpp
    cmd/grid_commands_test.cpp
    cmd/grip_test.cpp
    cmd/join_command_test.cpp
    cmd/lengthen_command_test.cpp
    cmd/layer_commands_test.cpp
    cmd/line_command_test.cpp
    cmd/list_command_test.cpp
    cmd/matchprop_command_test.cpp
    cmd/mirror_commands_test.cpp
    cmd/mtext_command_test.cpp
    cmd/attdef_command_test.cpp
        cmd/textedit_command_test.cpp
    cmd/move_copy_commands_test.cpp
    cmd/name_list_test.cpp
    cmd/object_tracking_test.cpp
    cmd/offset_command_test.cpp
    cmd/pedit_command_test.cpp
    cmd/pline_command_test.cpp
    cmd/point_commands_test.cpp
    cmd/polygon_command_test.cpp
    cmd/rectang_command_test.cpp
    cmd/property_commands_test.cpp
    cmd/quick_select_test.cpp
    cmd/rotate_scale_commands_test.cpp
    cmd/select_command_test.cpp
    cmd/spline_command_test.cpp
    cmd/splinedit_command_test.cpp
    cmd/selection_set_test.cpp
    cmd/stretch_command_test.cpp
    cmd/style_commands_test.cpp
    cmd/text_command_test.cpp
    cmd/trim_extend_commands_test.cpp
    cmd/value_format_test.cpp
    cmd/view_commands_test.cpp
    core/arc_geometry_test.cpp
    core/break_test.cpp
    core/grips_test.cpp
    core/hatch_test.cpp
    core/hatch_boundary_test.cpp
    core/hatch_pattern_test.cpp
    core/intersections_test.cpp
    core/join_test.cpp
    core/lengthen_test.cpp
    core/offset_test.cpp
    core/pedit_join_test.cpp
    core/arc_test.cpp
    core/attribute_definition_test.cpp
    core/attributes_test.cpp
    core/block_table_test.cpp
    core/ellipse_test.cpp
    core/ellipse_query_test.cpp
    core/entity_properties_test.cpp
    core/entity_properties_spline_test.cpp
    core/circle_test.cpp
    core/color_test.cpp
    core/curve_parts_test.cpp
    core/dashes_test.cpp
    core/chamfer_test.cpp
    core/fillet_test.cpp
    core/generated_test.cpp
    core/lineweight_test.cpp
    core/linetype_pattern_test.cpp
    core/document_query_test.cpp
    core/document_test.cpp
    core/dwg_source_test.cpp
    core/effective_properties_test.cpp
    core/explode_test.cpp
    core/layer_test.cpp
    core/geometry_test.cpp
    core/insert_test.cpp
    core/line_test.cpp
    core/math_test.cpp
    core/measure_test.cpp
    core/mtext_edit_test.cpp
    core/mtext_format_test.cpp
    core/mtext_layout_test.cpp
    core/mtext_test.cpp
    core/new_entities_test.cpp
    core/polyline_test.cpp
    core/proximity_test.cpp
    core/raw_data_test.cpp
    core/similarity_test.cpp
    core/snap_points_test.cpp
    core/solid_space_bridge_test.cpp
    core/solid_space_test.cpp
    core/solid_test.cpp
    core/spatial_index_test.cpp
    core/spline_query_test.cpp
    core/spline_skeleton_test.cpp
    core/spline_fit_test.cpp
    core/spline_grips_test.cpp
    core/spline_test.cpp
    core/splinedit_test.cpp
    core/stations_test.cpp
    core/stretch_test.cpp
    core/text_metrics_test.cpp
    core/text_test.cpp
    core/text_style_table_test.cpp
    core/dim_style_table_test.cpp
    core/dimension_angular_test.cpp
    core/dimension_test.cpp
    core/tolerance_test.cpp
    edit/document_file_test.cpp
    edit/blocks_test.cpp
    edit/document_tables_test.cpp
    edit/editor_test.cpp
    edit/layer_rules_test.cpp
    io/dxf_lwpolyline_test.cpp
    io/dxf_text_test.cpp
    io/dxf_mtext_test.cpp
    io/dxf_line_circle_arc_test.cpp
    io/dxf_solid_test.cpp
    io/dxf_ellipse_test.cpp
    io/dxf_spline_test.cpp
    io/dxf_hatch_test.cpp
    io/block_import_test.cpp
    io/dxf_blocks_test.cpp
    io/dxf_insert_test.cpp
    io/dxf_dimension_test.cpp
    io/dxf_extrusion_test.cpp
    io/dxf_read_test.cpp
    io/dxf_write_test.cpp
    io/dxf_tables_test.cpp
    io/dxf_dimstyle_test.cpp
    io/dxf_groups_test.cpp
    io/encoding_test.cpp
    io/file_access_test.cpp
    io/zip_test.cpp
    io/dwg_api_test.cpp
    io/dwg_container_test.cpp
    io/dwg_bits_test.cpp
    io/dwg_blocks_test.cpp
    io/dwg_dimensions_test.cpp
    io/dwg_inserts_test.cpp
    io/dwg_leaders_test.cpp
    io/dwg_polylines_test.cpp
    io/dwg_hatches_test.cpp
    io/dwg_handles_test.cpp
    io/dwg_header_test.cpp
    io/dwg_describe_test.cpp
    io/dwg_entities_simple_test.cpp
    io/dwg_objects_test.cpp
    io/dwg_spline_test.cpp
    io/dwg_styles_test.cpp
    io/dwg_visual_styles_test.cpp
    io/dwg_read_test.cpp
    io/dwg_table_style_test.cpp
    io/dwg_tables_test.cpp
    io/dwg_annotations_test.cpp
    io/dwg_container_write_test.cpp
    io/dwg_groups_in_test.cpp
    io/dwg_losses_test.cpp
    io/dwg_new_objects_test.cpp
    io/dwg_rebuild_blocks_test.cpp
    io/dwg_rebuild_dimensions_test.cpp
    io/dwg_rebuild_header_test.cpp
    io/dwg_rebuild_objects_test.cpp
    io/dwg_rebuild_polylines_test.cpp
    io/dwg_rebuild_simple_test.cpp
    io/dwg_rebuild_spline_test.cpp
    io/dwg_rebuild_tables_test.cpp
    io/dwg_rebuild_texts_test.cpp
    io/dwg_sections_write_test.cpp
    io/dwg_write_convert_test.cpp
    io/dwg_write_lists_test.cpp
    io/dwg_write_modified_test.cpp
    io/dwg_write_test.cpp
    io/dwg_texts_test.cpp
    io/cadx_test.cpp
    io/json_test.cpp
    mcp/server_test.cpp
    mcp/session_test.cpp
    mcp/tool_host_test.cpp
    render/generated_drawing_test.cpp
    render/linework_test.cpp
    render/scene_renderer_test.cpp
    render/spline_drawing_test.cpp
    render/viewport_test.cpp
    script/case_check_test.cpp
    script/case_form_test.cpp
    script/compare_test.cpp
    script/dwg_questions_test.cpp
    script/dxf_compare_test.cpp
    script/editor_names_test.cpp
    script/entity_reader_test.cpp
    script/file_test.cpp
    script/level1_test.cpp
    script/number_format_test.cpp
    script/questions_test.cpp
    script/report_test.cpp
    script/script_test.cpp
    script/spline_format_test.cpp
)
target_link_libraries(tg_tests PRIVATE
    Tecnigrafo::cmd
    Tecnigrafo::edit
    Tecnigrafo::io
    Tecnigrafo::mcp
    Tecnigrafo::render
    Tecnigrafo::script
    solid_space::geom2d
    GTest::gtest_main)
# Scripts and reports of the module's own tests (not verification cases),
# and a folder for the files that the tests of tecnigrafo-script write.
target_compile_definitions(tg_tests PRIVATE
    TG_SCRIPT_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/script/dati"
    TG_SCRIPT_TEST_OUTPUT="${CMAKE_CURRENT_BINARY_DIR}/script-output"
    TG_IO_TEST_OUTPUT="${CMAKE_CURRENT_BINARY_DIR}/io-output"
    TG_IO_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/io/dati")
# The ZIP container is internal to io (io/src/zip.hpp), the lineweights and
# linetypes on the screen to render (render/src/linework.hpp), the lines
# of the entity types of stage 0.8 to script
# (script/src/new_entities_format.hpp), and the paragraphs of an MTEXT to
# core (core/src/mtext_layout.hpp); their tests reach them here.
target_include_directories(tg_tests PRIVATE "${PROJECT_SOURCE_DIR}/io/src"
    "${PROJECT_SOURCE_DIR}/render/src" "${PROJECT_SOURCE_DIR}/script/src"
    "${PROJECT_SOURCE_DIR}/core/src")
tg_configure_target(tg_tests)

gtest_discover_tests(tg_tests DISCOVERY_MODE PRE_TEST)

# What io does when the memory ends (docs/tappe/0.8.3/PT10-read-dwg.md, point
# 7): a program of its own, because it replaces operator new.
add_executable(tg_memory_tests io/dwg_memory_test.cpp io/failing_new.cpp)
target_link_libraries(tg_memory_tests PRIVATE Tecnigrafo::io GTest::gtest_main)
target_include_directories(tg_memory_tests PRIVATE "${PROJECT_SOURCE_DIR}/io/src")
tg_configure_target(tg_memory_tests)
gtest_discover_tests(tg_memory_tests DISCOVERY_MODE PRE_TEST)

# The protocol of commands depends on nothing of the drawing (docs/adr/0041,
# point 5): its test also compiles with the include folder of cmd alone, so
# that an include of core, edit or io in command_protocol.hpp stops the build.
add_library(tg_command_protocol_alone OBJECT cmd/command_protocol_test.cpp)
target_include_directories(tg_command_protocol_alone PRIVATE "${PROJECT_SOURCE_DIR}/cmd/include")
target_link_libraries(tg_command_protocol_alone PRIVATE GTest::gtest)
tg_configure_target(tg_command_protocol_alone)

# tecnigrafo-script describe (docs/adr/0026): the twelve built-in commands,
# one of them by alias, and an unknown name (exit code 2).
add_test(NAME script_describe_all COMMAND tecnigrafo-script describe)
set_tests_properties(script_describe_all PROPERTIES PASS_REGULAR_EXPRESSION
    "command: ARC\n.*command: CIRCLE\n.*command: ERASE\n.*command: INSUNITS\n.*command: LINE\n.*command: NEW\n.*command: OPEN\n.*command: PLINE\n.*command: QSAVE\n.*command: SAVE\n.*command: SAVEAS\n.*command: TEXT\n")
add_test(NAME script_describe_one COMMAND tecnigrafo-script describe pl)
set_tests_properties(script_describe_one PROPERTIES PASS_REGULAR_EXPRESSION
    "^command: PLINE\naliases: PL\nsummary: [^\n]+\.\nprompt start-point: Specify start point: \\(point\\)\n")
add_test(NAME script_describe_unknown COMMAND tecnigrafo-script describe NOSUCHCOMMAND)
set_tests_properties(script_describe_unknown PROPERTIES WILL_FAIL TRUE)

# tecnigrafo-script check --no-early-checks (docs/adr/0037, point 9) only
# with --pending: alone it is a usage error, exit code 2. The case folder is
# never read.
add_test(NAME script_check_exempt_needs_pending
    COMMAND tecnigrafo-script check no-such-case --no-early-checks)
set_tests_properties(script_check_exempt_needs_pending PROPERTIES
    PASS_REGULAR_EXPRESSION "^usage:\n")

# tecnigrafo-mcp (docs/adr/0027): it is built, and its options are checked.
# The protocol and the tools are tested in memory (mcp/server_test.cpp,
# mcp/session_test.cpp); the equivalence with tecnigrafo-script on every
# verification case is in tests/verifica (mcp/equivalence_test.cpp).
add_test(NAME mcp_version COMMAND tecnigrafo-mcp --version)
set_tests_properties(mcp_version PROPERTIES PASS_REGULAR_EXPRESSION "^tecnigrafo-mcp [0-9]+\\.[0-9]+\\.[0-9]+")
add_test(NAME mcp_root_must_exist
    COMMAND tecnigrafo-mcp --root "${CMAKE_CURRENT_BINARY_DIR}/no-such-folder")
set_tests_properties(mcp_root_must_exist PROPERTIES WILL_FAIL TRUE)
add_test(NAME mcp_unknown_option COMMAND tecnigrafo-mcp --port 80)
set_tests_properties(mcp_unknown_option PROPERTIES WILL_FAIL TRUE)

# docs/adr/0038, point 4: the floating-point rule stops a configuration with a
# forbidden option and gives the deterministic option to every target of ours.
add_test(NAME cmake_determinism
    COMMAND "${CMAKE_COMMAND}"
        "-DTG_DETERMINISM_MODULE=${PROJECT_SOURCE_DIR}/cmake/TecnigrafoDeterminism.cmake"
        "-DTG_DETERMINISM_PROBE=${CMAKE_CURRENT_SOURCE_DIR}/cmake/determinism"
        "-DTG_DETERMINISM_OUTPUT=${CMAKE_CURRENT_BINARY_DIR}/cmake/determinism"
        "-DTG_DETERMINISM_GENERATOR=${CMAKE_GENERATOR}"
        "-DTG_DETERMINISM_COMPILER=${CMAKE_CXX_COMPILER}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/determinism_test.cmake")
# Eleven configurations of a small project; MSVC detection is the slowest.
set_tests_properties(cmake_determinism PROPERTIES TIMEOUT 600)

# Verification cases of the control mode (docs/adr/0011), label "verifica".
add_subdirectory(verifica)
set_source_files_properties(
    io/dwg_container_write_test.cpp
    io/dwg_groups_in_test.cpp
    io/dwg_losses_test.cpp
    io/dwg_new_objects_test.cpp
    io/dwg_rebuild_blocks_test.cpp
    io/dwg_rebuild_dimensions_test.cpp
    io/dwg_rebuild_header_test.cpp
    io/dwg_rebuild_objects_test.cpp
    io/dwg_rebuild_polylines_test.cpp
    io/dwg_rebuild_simple_test.cpp
    io/dwg_rebuild_spline_test.cpp
    io/dwg_rebuild_tables_test.cpp
    io/dwg_rebuild_texts_test.cpp
    io/dwg_sections_write_test.cpp
    io/dwg_write_convert_test.cpp
    io/dwg_write_lists_test.cpp
    io/dwg_write_modified_test.cpp
    io/dwg_write_test.cpp
    PROPERTIES COMPILE_DEFINITIONS "TG_DWG_WRITE_TEST_SOURCES=\"${TG_VERIFICA_SOURCES_DIR}\"")
set_source_files_properties(io/dwg_table_style_test.cpp PROPERTIES COMPILE_DEFINITIONS
    "TG_DWG_TABLE_STYLE_TEST_DATA=\"${TG_VERIFICA_SOURCES_DIR}\"")
set_source_files_properties(io/dwg_dimensions_test.cpp PROPERTIES
    COMPILE_DEFINITIONS "TG_DWG_DIMENSIONS_TEST_SOURCES=\"${TG_VERIFICA_SOURCES_DIR}\"")
set_source_files_properties(io/dwg_inserts_test.cpp io/dwg_polylines_test.cpp PROPERTIES
    COMPILE_DEFINITIONS "TG_DWG_PT17_TEST_SOURCES=\"${TG_VERIFICA_SOURCES_DIR}\"")
set_source_files_properties(io/dwg_leaders_test.cpp PROPERTIES
    COMPILE_DEFINITIONS "TG_DWG_LEADERS_TEST_SOURCES=\"${TG_VERIFICA_SOURCES_DIR}\"")
set_source_files_properties(io/dwg_hatches_test.cpp PROPERTIES
    COMPILE_DEFINITIONS "TG_DWG_HATCH_TEST_SOURCES=\"${TG_VERIFICA_SOURCES_DIR}\"")
set_source_files_properties(io/dwg_spline_test.cpp PROPERTIES
    COMPILE_DEFINITIONS "TG_DWG_SPLINE_TEST_SOURCES=\"${TG_VERIFICA_SOURCES_DIR}\"")
set_source_files_properties(io/dwg_visual_styles_test.cpp PROPERTIES
    COMPILE_DEFINITIONS "TG_DWG_VISUAL_STYLES_TEST_SOURCES=\"${TG_VERIFICA_SOURCES_DIR}\"")
set_source_files_properties(io/dwg_annotations_test.cpp PROPERTIES
    COMPILE_DEFINITIONS "TG_DWG_ANNOTATIONS_TEST_SOURCES=\"${TG_VERIFICA_SOURCES_DIR}\"")

if(TG_FUZZ)
    add_subdirectory(fuzz)
endif()

# Performance is measured manually in Release, never as a timing gate in ctest.
add_executable(tg_bench bench/selection_bench.cpp)
target_link_libraries(tg_bench PRIVATE Tecnigrafo::core Tecnigrafo::edit)
target_compile_definitions(tg_bench PRIVATE TG_BENCH_BUILD_TYPE="$<CONFIG>")
tg_configure_target(tg_bench)

# The time of each step of readDwgFull, which is internal to io
# (docs/tappe/0.8.3/PT30-tempo-e-grezzi.md); the CI runs it in Release.
add_executable(tg_dwg_bench bench/dwg_bench.cpp)
target_link_libraries(tg_dwg_bench PRIVATE Tecnigrafo::io)
target_include_directories(tg_dwg_bench PRIVATE "${PROJECT_SOURCE_DIR}/io/src")
target_compile_definitions(tg_dwg_bench PRIVATE TG_BENCH_BUILD_TYPE="$<CONFIG>")
tg_configure_target(tg_dwg_bench)
# The measure is not a test: these only check that without its source the
# program exits with 0 and says so (with a pattern ctest ignores the exit code).
add_test(NAME dwg_bench_without_source_exits_0
    COMMAND tg_dwg_bench "${CMAKE_CURRENT_BINARY_DIR}/no-such-folder")
add_test(NAME dwg_bench_without_source_says_so
    COMMAND tg_dwg_bench "${CMAKE_CURRENT_BINARY_DIR}/no-such-folder")
set_tests_properties(dwg_bench_without_source_says_so PROPERTIES
    PASS_REGULAR_EXPRESSION "The source dwg-grande-2018 is missing in ")

# Widgets of the application, driven with the Qt Test module and no display
# (docs/adr/0005). Built only together with the application.
if(TG_BUILD_APP)
    find_package(Qt6 6.12 REQUIRED COMPONENTS Network Svg Test Widgets)
    add_executable(tg_crash_child app/crash_child.cpp)
    target_link_libraries(tg_crash_child PRIVATE tg_app_ui)
    tg_configure_target(tg_crash_child)

    add_executable(tg_app_tests
        app/color_dialog_test.cpp
        app/property_widgets_test.cpp
        app/property_grid_test.cpp
        app/action_registry_test.cpp
        app/assistant_channel_test.cpp
        app/assistant_panel_test.cpp
        app/battman_dialog_test.cpp
        app/attribute_dialogs_test.cpp
        app/auto_hide_test.cpp
        app/ui_builder_test.cpp
        app/command_line_test.cpp
        app/document_tabs_test.cpp
        app/dynamic_input_test.cpp
        app/drawing_aids_test.cpp
        app/environments_test.cpp
        app/drawing_test.cpp
        app/file_menu_test.cpp
        app/icons_test.cpp
        app/layer_panel_test.cpp
        app/log_file_test.cpp
        app/properties_panel_test.cpp
        app/quick_select_dialog_test.cpp
        app/recent_files_test.cpp
        app/theme_test.cpp
        app/style_test.cpp
        app/shortcut_map_test.cpp
        app/shortcuts_dialog_test.cpp
        app/settings_test.cpp
        app/qt_painter_test.cpp
        app/ribbon_smoke_test.cpp
        app/script_session_test.cpp
        app/selection_test.cpp
        app/session_test.cpp
        app/text_input_test.cpp
        app/text_editor_overlay_test.cpp
        app/text_format_bar_test.cpp
    )
    target_link_libraries(tg_app_tests PRIVATE
        tg_app_ui Qt6::Network Qt6::Svg Qt6::Test Qt6::Widgets GTest::gtest)
    # Level 2 of the control mode: the scripts of module script's own tests,
    # a folder for what the tests write, the program and the test tool
    # confronta_immagini (tests/verifica).
    target_compile_definitions(tg_app_tests PRIVATE
        TG_ICONS_DIR="${PROJECT_SOURCE_DIR}/resources/icons"
        TG_SCRIPT_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/script/dati"
        TG_APP_TEST_OUTPUT="${CMAKE_CURRENT_BINARY_DIR}/app-output"
        TG_CRASH_CHILD="$<TARGET_FILE:tg_crash_child>"
        TG_TECNIGRAFO="$<TARGET_FILE:tecnigrafo>"
        TG_CONFRONTA_IMMAGINI="$<TARGET_FILE:confronta_immagini>")
    if(TG_SANITIZE OR TG_FUZZ)
        target_compile_definitions(tg_app_tests PRIVATE TG_CRASH_TEST_UNDER_SANITIZER)
    endif()
    add_dependencies(tg_app_tests tecnigrafo confronta_immagini tg_crash_child)
    tg_configure_target(tg_app_tests)
    # One test entry: listing the cases would already need a QApplication.
    # The limit is three times the measured duration, rounded up to 30 s and
    # never below 120 s. It should only stop a real hang.
    # - Builds without sanitizers: the slowest place is the VM of the agent
    #   chain with three jobs at once, not the CI (27 s on Linux, 53 s on
    #   Windows). There the old 120 s limit stopped it 21 times out of 21, at
    #   best after 349 of 398 tests (#1412): an estimated 137 s, hence 420 s.
    # - Linux ASan/UBSan CI, in parallel with the other tests (F13): run
    #   47079810088 measured 101.25 s, and run 47104890871 stopped it at the
    #   120 s limit while it was still passing cases; about 120 s, hence 360 s.
    if(TG_SANITIZE OR TG_FUZZ)
        set(tg_app_widgets_timeout 360)
    else()
        set(tg_app_widgets_timeout 420)
    endif()
    add_test(NAME app_widgets COMMAND tg_app_tests)
    set_tests_properties(app_widgets PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT ${tg_app_widgets_timeout})
    # The screenshot gallery (0.7.5-P3) runs the whole program for two themes,
    # about ten seconds on Windows: its own entry keeps it out of app_widgets'
    # time limit. Under ASan/UBSan it takes 4.65-8.43 s (F13), well within
    # half of 120 s, so its limit stays the same in every build.
    add_executable(tg_app_gallery_tests app/gallery_test.cpp)
    target_link_libraries(tg_app_gallery_tests PRIVATE Qt6::Gui GTest::gtest_main)
    target_compile_definitions(tg_app_gallery_tests PRIVATE
        TG_GALLERY="$<TARGET_FILE:tecnigrafo-galleria>")
    add_dependencies(tg_app_gallery_tests tecnigrafo-galleria)
    tg_configure_target(tg_app_gallery_tests)
    add_test(NAME app_gallery COMMAND tg_app_gallery_tests)
    set_tests_properties(app_gallery PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 120)
endif()

# Generate twice, independently of core's table, and compare byte for byte.
foreach(copy RANGE 1 2)
    add_test(NAME fontmetrics_generate_${copy}
        COMMAND fontmetrics "${PROJECT_SOURCE_DIR}/resources/fonts/LiberationSans-Regular.ttf"
                            "${CMAKE_CURRENT_BINARY_DIR}/font_metrics_${copy}.inc")
    set_tests_properties(fontmetrics_generate_${copy} PROPERTIES FIXTURES_SETUP fontmetrics_generated)
endforeach()
add_test(NAME fontmetrics_reproducible
    COMMAND ${CMAKE_COMMAND} -E compare_files
        "${CMAKE_CURRENT_BINARY_DIR}/font_metrics_1.inc"
        "${CMAKE_CURRENT_BINARY_DIR}/font_metrics_2.inc")
set_tests_properties(fontmetrics_reproducible PROPERTIES FIXTURES_REQUIRED fontmetrics_generated)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/truncated.ttf" CONTENT "invalid")
add_test(NAME fontmetrics_rejects_truncated
    COMMAND fontmetrics "${CMAKE_CURRENT_BINARY_DIR}/truncated.ttf"
                        "${CMAKE_CURRENT_BINARY_DIR}/invalid.inc")
set_tests_properties(fontmetrics_rejects_truncated PROPERTIES WILL_FAIL TRUE)
