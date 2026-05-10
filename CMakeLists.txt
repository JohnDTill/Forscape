cmake_minimum_required(VERSION 3.5)

project(Forscape VERSION 0.0.3 LANGUAGES CXX)
set(EXE_NAME "Forscape")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(FLINT_ROOT "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
include_directories("${FLINT_ROOT}/include")
link_directories("${FLINT_ROOT}/lib")

find_path(PARALLEL_HASHMAP_INCLUDE_DIRS "parallel_hashmap/btree.h")
include_directories(${PARALLEL_HASHMAP_INCLUDE_DIRS})
find_package(Eigen3 CONFIG REQUIRED)
find_package(readerwriterqueue CONFIG REQUIRED)
find_package(rapidfuzz CONFIG REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(gmp REQUIRED IMPORTED_TARGET gmp mpfr)
find_package(Threads REQUIRED)

include(FetchContent)
FetchContent_Declare(
    KiCAS2
    GIT_REPOSITORY ${CMAKE_CURRENT_SOURCE_DIR}/../KiCAS2/.git
    GIT_TAG main)
FetchContent_MakeAvailable(KiCAS2)

FetchContent_Declare(
    ForscapeSettings
    # GIT_REPOSITORY https://github.com/JohnDTill/Forscape-settings.git
    GIT_REPOSITORY ${CMAKE_CURRENT_SOURCE_DIR}/../Forscape-settings/.git
    GIT_TAG main
)
FetchContent_MakeAvailable(ForscapeSettings)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

#add_compile_definitions(FORSCAPE_TYPESET_LAYOUT_DEBUG)
#add_compile_definitions(TYPESET_MEMORY_DEBUG)
#add_compile_definitions(FORSCAPE_LOAD_WITHOUT_CACHE_DEBUG)

add_compile_definitions(alloc_except=noexcept)
add_compile_definitions(EIGEN_NO_AUTOMATIC_RESIZING)

set(BASE ${CMAKE_CURRENT_SOURCE_DIR})
set(APP ${BASE}/app)
set(META ${BASE}/meta)
set(SRC ${BASE}/src)
include_directories(${SRC})

set(OpenGL_GL_PREFERENCE "GLVND")
find_package(QT NAMES Qt5 Qt6 COMPONENTS Widgets REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Widgets REQUIRED)
find_package(Qt${QT_VERSION_MAJOR}Svg REQUIRED)
if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    find_package(QT NAMES Qt6 COMPONENTS SvgWidgets REQUIRED)
    find_package(Qt${QT_VERSION_MAJOR} COMPONENTS SvgWidgets REQUIRED)
    qt6_add_resources(EMBEDDED_RESOURCES ${APP}/resources.qrc)
else()
    add_compile_definitions(QT5)
    qt5_add_resources(EMBEDDED_RESOURCES ${APP}/resources.qrc)
endif()

set(GEN ${SRC}/generated)
include_directories(${GEN})

set(TYPESETTING ${SRC}/typesetting)
set(TYPE_CORE ${TYPESETTING}/_core)
set(CONSTRUCT ${TYPESETTING}/constructs)
set(COMMAND ${TYPESETTING}/commands)
set(WIDGETS ${TYPESETTING}/widgets)
SET(KICAS2 ${BASE}/../KiCAS2/src)
include_directories(${TYPESETTING})
include_directories(${TYPE_CORE})
include_directories(${CONSTRUCT})
include_directories(${COMMAND})
include_directories(${WIDGETS})
include_directories(${KICAS2})
include_directories(${KICAS2}/generated)

set(COMPILER_DIR ${SRC}/compiler)
set(STAGES ${COMPILER_DIR}/stages)
include_directories(${COMPILER_DIR})
include_directories(${STAGES})

set(AST_DIR ${COMPILER_DIR}/ast)
include_directories(${AST_DIR})

set(TYPESYSTEM_DIR ${COMPILER_DIR}/typesystem)
include_directories(${TYPESYSTEM_DIR})

set(VALUESYSTEM_DIR ${COMPILER_DIR}/valuesystem)
include_directories(${VALUESYSTEM_DIR})

set(EXPR_DIR ${AST_DIR}/expressions)
include_directories(${EXPR_DIR})

set(STMT_DIR ${AST_DIR}/statements)
include_directories(${STMT_DIR})

set(TYPE_DIR ${AST_DIR}/types)
include_directories(${TYPE_DIR})

set(VALUE_DIR ${AST_DIR}/values)
include_directories(${VALUE_DIR})

set(NUMBERS_DIR ${VALUE_DIR}/numbers)
include_directories(${NUMBERS_DIR})

set(MESSAGES_DIR ${SRC}/messages)
include_directories(${MESSAGES_DIR})

set(UTILS ${SRC}/utility)
include_directories(${UTILS})

set(BROWSER ${APP}/project_file_interaction)
set(TREEREPORT ${APP}/tree_report)
include_directories(${BROWSER})
include_directories(${TREEREPORT})

set(GEN_FILES
    ${GEN}/code_ast_fields.cpp
    ${GEN}/code_ast_fields.h
    ${GEN}/code_error_types.h
    ${GEN}/code_parsenode_ops.h
    ${GEN}/code_tokentype.h
    ${GEN}/construct_codes.h
    ${GEN}/semantic_tags.h
    ${GEN}/typeset_closesymbol.h
    ${GEN}/typeset_keywords.cpp
    ${GEN}/typeset_keywords.h
    ${GEN}/typeset_shorthand.cpp
    ${GEN}/typeset_shorthand.h
    ${GEN}/typeset_themes.cpp
    ${GEN}/typeset_themes.h
    ${GEN}/unicode_subscripts.h
    ${GEN}/unicode_superscripts.h
)

set(TYPESET_CORE_FILES
    ${TYPE_CORE}/typeset_command.h
    ${TYPE_CORE}/typeset_construct.cpp
    ${TYPE_CORE}/typeset_construct.h
    ${TYPE_CORE}/typeset_controller.cpp
    ${TYPE_CORE}/typeset_controller.h
    ${TYPE_CORE}/typeset_line.cpp
    ${TYPE_CORE}/typeset_line.h
    ${TYPE_CORE}/typeset_marker.cpp
    ${TYPE_CORE}/typeset_marker.h
    ${TYPE_CORE}/typeset_model.cpp
    ${TYPE_CORE}/typeset_model.h
    ${TYPE_CORE}/typeset_painter.h
    ${TYPE_CORE}/typeset_painter_qt.cpp
    ${TYPE_CORE}/typeset_parser.cpp
    ${TYPE_CORE}/typeset_parser.h
    ${TYPE_CORE}/typeset_phrase.cpp
    ${TYPE_CORE}/typeset_phrase.h
    ${TYPE_CORE}/typeset_selection.cpp
    ${TYPE_CORE}/typeset_selection.h
    ${TYPE_CORE}/typeset_subphrase.cpp
    ${TYPE_CORE}/typeset_subphrase.h
    ${TYPE_CORE}/typeset_syntax.h
    ${TYPE_CORE}/typeset_text.cpp
    ${TYPE_CORE}/typeset_text.h
)

set(CONSTRUCT_FILES
    ${CONSTRUCT}/typeset_accentbar.cpp
    ${CONSTRUCT}/typeset_accentbar.h
    ${CONSTRUCT}/typeset_accentbreve.h
    ${CONSTRUCT}/typeset_accentdddot.h
    ${CONSTRUCT}/typeset_accentddot.h
    ${CONSTRUCT}/typeset_accentdot.h
    ${CONSTRUCT}/typeset_accenthat.h
    ${CONSTRUCT}/typeset_accenttilde.h
    ${CONSTRUCT}/typeset_big_integral.h
    ${CONSTRUCT}/typeset_big_symbol.h
    ${CONSTRUCT}/typeset_binomial.h
    ${CONSTRUCT}/typeset_cases.h
    ${CONSTRUCT}/typeset_dualscript.h
    ${CONSTRUCT}/typeset_fraction.h
    ${CONSTRUCT}/typeset_inf.h
    ${CONSTRUCT}/typeset_integral_preference.h
    ${CONSTRUCT}/typeset_limit.h
    ${CONSTRUCT}/typeset_markerlink.cpp
    ${CONSTRUCT}/typeset_markerlink.h
    ${CONSTRUCT}/typeset_matrix.h
    ${CONSTRUCT}/typeset_max.h
    ${CONSTRUCT}/typeset_min.h
    ${CONSTRUCT}/typeset_nrt.h
    ${CONSTRUCT}/typeset_settings.cpp
    ${CONSTRUCT}/typeset_settings.h
    ${CONSTRUCT}/typeset_sqrt.h
    ${CONSTRUCT}/typeset_subscript.h
    ${CONSTRUCT}/typeset_sup.h
    ${CONSTRUCT}/typeset_superscript.h
)

set(COMMAND_FILES
    ${COMMAND}/typeset_command_change_settings.cpp
    ${COMMAND}/typeset_command_change_settings.h
    ${COMMAND}/typeset_command_comment.cpp
    ${COMMAND}/typeset_command_comment.h
    ${COMMAND}/typeset_command_global_edit.cpp
    ${COMMAND}/typeset_command_global_edit.h
    ${COMMAND}/typeset_command_indent.cpp
    ${COMMAND}/typeset_command_indent.h
    ${COMMAND}/typeset_command_line.cpp
    ${COMMAND}/typeset_command_line.h
    ${COMMAND}/typeset_command_list.cpp
    ${COMMAND}/typeset_command_list.h
    ${COMMAND}/typeset_command_pair.cpp
    ${COMMAND}/typeset_command_pair.h
    ${COMMAND}/typeset_command_phrase.cpp
    ${COMMAND}/typeset_command_phrase.h
    ${COMMAND}/typeset_command_rename_file.cpp
    ${COMMAND}/typeset_command_rename_file.h
    ${COMMAND}/typeset_command_replace_construct.h
    ${COMMAND}/typeset_command_text.cpp
    ${COMMAND}/typeset_command_text.h
    ${COMMAND}/typeset_insert_chars.cpp
    ${COMMAND}/typeset_insert_chars.h
    ${COMMAND}/typeset_remove_chars.cpp
    ${COMMAND}/typeset_remove_chars.h
)

set(WIDGET_FILES
    ${WIDGETS}/typeset_console.cpp
    ${WIDGETS}/typeset_console.h
    ${WIDGETS}/typeset_editor.cpp
    ${WIDGETS}/typeset_editor.h
    ${WIDGETS}/typeset_editor_scrollbar.cpp
    ${WIDGETS}/typeset_editor_scrollbar.h
    ${WIDGETS}/typeset_label.cpp
    ${WIDGETS}/typeset_label.h
    ${WIDGETS}/typeset_line_edit.cpp
    ${WIDGETS}/typeset_line_edit.h
    ${WIDGETS}/typeset_recommender.cpp
    ${WIDGETS}/typeset_recommender.h
    ${WIDGETS}/typeset_tooltip.cpp
    ${WIDGETS}/typeset_tooltip.h
    ${WIDGETS}/typeset_view.cpp
    ${WIDGETS}/typeset_view.h
)

set(TYPESET_FILES
    ${TYPESET_CORE_FILES}
    ${CONSTRUCT_FILES}
    ${COMMAND_FILES}
    ${WIDGET_FILES}
)

set(CODE_STAGES_FILES
    ${STAGES}/00_scanner.cpp
    ${STAGES}/00_scanner.h
    ${STAGES}/01_parser.cpp
    ${STAGES}/01_parser.h
    ${STAGES}/02_03_symbol_lexical_resolver.cpp
    ${STAGES}/02_03_symbol_lexical_resolver.h
    ${STAGES}/04_local_static_eval.cpp
    ${STAGES}/04_local_static_eval.h
    ${STAGES}/05_global_static_eval.cpp
    ${STAGES}/05_global_static_eval.h
    ${STAGES}/06_interpreter.cpp
    ${STAGES}/06_interpreter.h
)

set(TYPESYSTEM_FILES
    ${TYPESYSTEM_DIR}/forscape_typekind.h
    ${TYPESYSTEM_DIR}/forscape_typesystem.cpp
    ${TYPESYSTEM_DIR}/forscape_typesystem.h
)

set(VALUESYSTEM_FILES
    ${VALUESYSTEM_DIR}/forscape_valuesystem.cpp
    ${VALUESYSTEM_DIR}/forscape_valuesystem.h
)

set(COMPILER_FILES
    ${AST_FILES}
    ${CODE_STAGES_FILES}
    ${TYPESYSTEM_FILES}
    ${VALUESYSTEM_FILES}
    ${COMPILER_DIR}/forscape_code_model.cpp
    ${COMPILER_DIR}/forscape_code_model.h
    ${COMPILER_DIR}/forscape_compiler.cpp
    ${COMPILER_DIR}/forscape_compiler.h
    ${COMPILER_DIR}/forscape_error.cpp
    ${COMPILER_DIR}/forscape_error.h
    ${COMPILER_DIR}/forscape_linker.cpp
    ${COMPILER_DIR}/forscape_linker.h
    ${COMPILER_DIR}/forscape_module.cpp
    ${COMPILER_DIR}/forscape_module.h
    ${COMPILER_DIR}/forscape_parse_tree.cpp
    ${COMPILER_DIR}/forscape_parse_tree.h
    ${COMPILER_DIR}/forscape_program_data.cpp
    ${COMPILER_DIR}/forscape_program_data.h
    ${COMPILER_DIR}/forscape_project.cpp
    ${COMPILER_DIR}/forscape_project.h
    ${COMPILER_DIR}/forscape_token.h
    ${COMPILER_DIR}/forscape_symbol.cpp
    ${COMPILER_DIR}/forscape_symbol.h
    ${COMPILER_DIR}/forscape_symbol_table.cpp
    ${COMPILER_DIR}/forscape_symbol_table.h
    ${COMPILER_DIR}/forscape_threadsafe_module_errors.cpp
    ${COMPILER_DIR}/forscape_threadsafe_module_errors.h
    ${COMPILER_DIR}/forscape_thread_shared_resources.cpp
    ${COMPILER_DIR}/forscape_thread_shared_resources.h
    ${COMPILER_DIR}/typeset_code_model_cache.h
)

SET(MESSAGE_FILES
    ${MESSAGES_DIR}/forscape_message.h
)

set(UTILITY_FILES
    ${UTILS}/forscape_common.h
    ${UTILS}/forscape_serial.h
    ${UTILS}/forscape_unicode.h
    ${UTILS}/qt_compatability.h
    ${UTILS}/typeset_to_unicode_helpers.h
    ${UTILS}/unicode_zerowidth.h
)

set(BROWSER_FILES
    ${BROWSER}/project_browser.cpp
    ${BROWSER}/project_browser.h
    ${BROWSER}/project_browser_dir.cpp
    ${BROWSER}/project_browser_dir.h
    ${BROWSER}/project_browser_file.cpp
    ${BROWSER}/project_browser_file.h
    ${BROWSER}/project_browser_item.cpp
    ${BROWSER}/project_browser_item.h
    ${BROWSER}/project_browser_layout.cpp
    ${BROWSER}/project_browser_layout.h
)

set(TREE_REPORT_FILES
    ${TREEREPORT}/file_search.cpp
    ${TREEREPORT}/file_search.h
    ${TREEREPORT}/project_search.cpp
    ${TREEREPORT}/project_search.h
    ${TREEREPORT}/search_hit.cpp
    ${TREEREPORT}/search_hit.h
    ${TREEREPORT}/tree_report_entry.cpp
    ${TREEREPORT}/tree_report_entry.h
    ${TREEREPORT}/tree_report_widget.cpp
    ${TREEREPORT}/tree_report_widget.h
)

set(APP_FILES
    ${BROWSER_FILES}
    ${TREE_REPORT_FILES}
    ${APP}/keywordsubstitutioneditor.cpp
    ${APP}/keywordsubstitutioneditor.h
    ${APP}/mainwindow.cpp
    ${APP}/mainwindow.h
    ${APP}/mainwindow.ui
    ${APP}/mathtoolbar.h
    ${APP}/mathtoolbar.cpp
    ${APP}/preferences.cpp
    ${APP}/preferences.h
    ${APP}/preferences.ui
    ${APP}/searchdialog.cpp
    ${APP}/searchdialog.h
    ${APP}/searchdialog.ui
    ${APP}/splitter.cpp
    ${APP}/splitter.h
    ${APP}/symbolsubstitutioneditor.cpp
    ${APP}/symbolsubstitutioneditor.h
)

set(APP_ICON_RESOURCE_WINDOWS "${APP}/forscape.rc")

set(PROJECT_SOURCES
    ${APP}/main.cpp
    ${EMBEDDED_RESOURCES}
    ${APP_FILES}
    ${COMPILER_FILES}
    ${GEN_FILES}
    ${TYPESET_FILES}
    ${UTILITY_FILES}
    ${MESSAGE_FILES}
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(Forscape
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )

    target_link_libraries(Forscape PRIVATE Qt${QT_VERSION_MAJOR}::SvgWidgets)
    qt_finalize_executable(Forscape)
else()
    add_executable(Forscape
        ${PROJECT_SOURCES}
        ${APP_ICON_RESOURCE_WINDOWS}
    )
endif()

FIND_PACKAGE ( Threads REQUIRED )
target_link_libraries(Forscape PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Svg
    Threads::Threads
    PkgConfig::gmp
    flint
    KiCAS2::KiCAS2
    KiCAS2::Numeric
    Forscape::QtSettings
)

set_target_properties(Forscape PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER my.example.com
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
)

if(CMAKE_BUILD_TYPE STREQUAL "Release")
  set_property(TARGET Forscape PROPERTY WIN32_EXECUTABLE true)
endif()

add_compile_definitions($<$<CONFIG:Release>:EIGEN_NO_DEBUG>)

if(MSVC)
    target_compile_options(Forscape PRIVATE
        /Ob3 /W3 #/WX #EVENTUALLY: address warnings
        $<$<CONFIG:Release>:/Oi /Oy /GL>
        $<$<CONFIG:Debug>:/bigobj> #Often needed to make Eigen unsupported compile
    )
    target_link_options(Forscape PRIVATE
        $<$<CONFIG:Release>:/OPT:REF /LTCG>
    )
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(Forscape PRIVATE
        $<$<CONFIG:Debug>:-O1> #Need optimisation for MinGW to compile w/ Eigen unsupported
        -Wall -Wextra -pedantic #-Werror #EVENTUALLY: address warnings
        $<$<CONFIG:Release>: -Ofast -fmodulo-sched -fmodulo-sched-allow-regmoves -fgcse-sm -fgcse-las -fdelete-null-pointer-checks
        -fomit-frame-pointer -funroll-loops -fvisibility=hidden>
    )
    target_link_options(Forscape PRIVATE
        -Wa,-mbig-obj
    )
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    # using Clang
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Intel")
    # using Intel C++
endif()

set_target_properties(Forscape PROPERTIES OUTPUT_NAME ${EXE_NAME})

add_custom_target(
    Forscape_codegen ALL
    COMMAND python3 all.py
    WORKING_DIRECTORY ${META}
    BYPRODUCTS ${GEN_FILES}
    COMMENT "Performing codegen"
)

add_dependencies(Forscape Forscape_codegen)

if (${MAKE_DEB})
    install(TARGETS Forscape RUNTIME)
    include(Packing.cmake)
endif ()


# Testing setup
# TODO: add tests
# if(PROJECT_IS_TOP_LEVEL)
# find_package(Catch2 CONFIG REQUIRED)

# ADD_DEFINITIONS(-DTEST_GMP_LEAKS)
# OPTION(DO_NOT_TEST_GMP_LEAKS OFF)
# IF(${DO_NOT_TEST_GMP_LEAKS})
#     REMOVE_DEFINITIONS(-DTEST_GMP_LEAKS)
# ENDIF(${DO_NOT_TEST_GMP_LEAKS})

# OPTION(CONFIRM_32BIT OFF)
# IF(${CONFIRM_32BIT})
#     ADD_DEFINITIONS(-DCONFIRM_32BIT_COMPILATION)
# ENDIF(${CONFIRM_32BIT})

# enable_testing()
# add_executable(UnitTests
#     test/unit/test_typekind.cpp
#     test/unit/test_typesystem.cpp
#     ${TYPESYSTEM_DIR}/forscape_typesystem.cpp)
# target_include_directories(UnitTests PUBLIC src)
# target_link_libraries(UnitTests PRIVATE
#     ki_cas_numeric_lib
#     Qt${QT_VERSION_MAJOR}::Widgets
#     Catch2::Catch2WithMain)
# add_test(NAME UnitTests COMMAND UnitTests)
# endif(PROJECT_IS_TOP_LEVEL)

# Benchmark setup
if(PROJECT_IS_TOP_LEVEL)
# add_executable(Benchmarks
#     benchmark/benchmark_big_num_wrapper.cpp
#     benchmark/benchmark_native_integer.cpp
#     benchmark/benchmark_native_rational.cpp)
# set_property(TARGET Benchmarks PROPERTY INTERPROCEDURAL_OPTIMIZATION OFF)
# target_include_directories(Benchmarks PUBLIC src)
# target_link_libraries(Benchmarks PRIVATE ki_cas_numeric_lib Catch2::Catch2WithMain)
endif(PROJECT_IS_TOP_LEVEL)
