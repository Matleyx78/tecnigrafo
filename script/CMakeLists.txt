# SPDX-License-Identifier: GPL-3.0-or-later
#
# tg_script: the control mode at level 1 (docs/adr/0011): scripts, reports,
# questions to the model and their comparison with expected results.
# May depend on tg_core, tg_edit, tg_cmd and tg_io only, never on Qt
# (docs/adr/0001).

add_library(tg_script
    src/announced_questions.cpp
    src/case_check.cpp
    src/case_files.cpp
    src/case_form.cpp
    src/compare.cpp
    src/construction_questions.cpp
    src/curve_questions.cpp
    src/dwg_questions.cpp
    src/dxf_compare.cpp
    src/entity_reader.cpp
    src/file_questions.cpp
    src/hatch_questions.cpp
    src/level1.cpp
    src/modify_questions.cpp
    src/new_entities_format.cpp
    src/number_format.cpp
    src/pedit_questions.cpp
    src/property_questions.cpp
    src/question_table.cpp
    src/questions.cpp
    src/report.cpp
    src/script.cpp
    src/text_format.cpp
    src/text_questions.cpp
)
add_library(Tecnigrafo::script ALIAS tg_script)

target_include_directories(tg_script PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(tg_script PUBLIC Tecnigrafo::cmd Tecnigrafo::io)
tg_configure_target(tg_script)

# tecnigrafo-script: a development tool for agents and CI, never installed
# with the program (docs/adr/0011, point 10).
add_executable(tecnigrafo-script tool/main.cpp)
target_link_libraries(tecnigrafo-script PRIVATE Tecnigrafo::script)
target_compile_definitions(tecnigrafo-script PRIVATE TG_VERSION="${PROJECT_VERSION}")
tg_configure_target(tecnigrafo-script)
