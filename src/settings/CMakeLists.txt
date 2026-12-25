cmake_minimum_required(VERSION 3.16)

project(ForscapeSettings VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(INC ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(META ${CMAKE_CURRENT_SOURCE_DIR}/meta)

set(GEN_FILES
    ${SRC}/forscape_settings.cpp
    ${INC}/forscape_settings.h
    ${SRC}/forscape_settings_diff.cpp
    ${INC}/forscape_settings_diff.h
)

add_custom_command(
    OUTPUT ${GEN_FILES}
    COMMAND ${Python3_EXECUTABLE} codegen.py
    DEPENDS
        ${META}/codegen.py
        ${META}/settings_definition.json
    WORKING_DIRECTORY ${META}
    COMMENT "Generating Forscape settings"
)

add_library(ForscapeSettingsLib ${GEN_FILES})
add_library(Forscape::Settings ALIAS ForscapeSettingsLib)

set_target_properties(ForscapeSettingsLib PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    WINDOWS_EXPORT_ALL_SYMBOLS ON
)

target_include_directories(ForscapeSettingsLib
    PUBLIC
        $<BUILD_INTERFACE:${INC}>
        $<INSTALL_INTERFACE:include>
)

# Unit tests (headless — no Qt dependency)
if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()

if(BUILD_TESTING)
    find_package(Catch2 CONFIG REQUIRED)
    set(TEST ${CMAKE_CURRENT_SOURCE_DIR}/test)
    add_executable(ForscapeSettingsTests
        ${TEST}/test_settings.cpp
        ${TEST}/test_settings_diff.cpp
    )
    target_link_libraries(ForscapeSettingsTests PRIVATE
        Forscape::Settings
        Catch2::Catch2WithMain
    )
    add_test(NAME ForscapeSettingsTests COMMAND ForscapeSettingsTests)
endif()

# Qt UI layer
set(OpenGL_GL_PREFERENCE "GLVND")
find_package(Qt6 QUIET COMPONENTS Widgets)
if(Qt6_FOUND)
    set(UI_CODEGEN_FILES
        ${SRC}/forscape_settings_diff_dialog.ui
        ${INC}/forscape_settings_diff_dialog_codegen.h
        ${SRC}/forscape_settings_colour_palette.cpp
        ${INC}/forscape_settings_colour_palette.h
        ${SRC}/forscape_settings_info.hpp
    )

    add_custom_command(
        OUTPUT ${UI_CODEGEN_FILES}
        BYPRODUCTS ${SRC}/forscape_settings_diff_dialog_codegen.cpp
        COMMAND ${Python3_EXECUTABLE} codegen_ui.py
        DEPENDS
            ${META}/codegen_ui.py
            ${META}/settings_definition.json
            ${META}/forscape_settings_diff_dialog.ui
        WORKING_DIRECTORY ${META}
        COMMENT "Generating Forscape settings UI"
    )

    set(QT_FILES
        ${UI_CODEGEN_FILES}
        ${SRC}/forscape_q_settings_diff.cpp
        ${INC}/forscape_q_settings_diff.h
        ${SRC}/forscape_settings_diff_dialog.cpp
        ${INC}/forscape_settings_diff_dialog.h
    )

    add_library(QtForscapeSettingsLib ${QT_FILES})
    add_library(Forscape::QtSettings ALIAS QtForscapeSettingsLib)

    target_link_libraries(QtForscapeSettingsLib PUBLIC
        Qt${QT_VERSION_MAJOR}::Widgets
        Forscape::Settings
    )

    set_target_properties(QtForscapeSettingsLib PROPERTIES
        AUTOMOC ON
        AUTOUIC ON
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        WINDOWS_EXPORT_ALL_SYMBOLS ON
    )

    target_include_directories(QtForscapeSettingsLib
        PUBLIC
            $<BUILD_INTERFACE:${INC}>
            $<INSTALL_INTERFACE:include>
        PRIVATE
            ${SRC}
    )

    if(PROJECT_IS_TOP_LEVEL)
        qt_add_executable(DiffDialog MANUAL_FINALIZATION
            ${CMAKE_CURRENT_SOURCE_DIR}/test/visualise_diff_dialog.cpp
        )
        target_include_directories(DiffDialog PRIVATE ${SRC})
        target_link_libraries(DiffDialog PRIVATE
            Qt${QT_VERSION_MAJOR}::Widgets
            Forscape::QtSettings
        )
        qt_finalize_executable(DiffDialog)
        file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/test/lambda.ico
             DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
    endif()
endif()
