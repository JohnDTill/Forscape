find_package(Catch2 CONFIG REQUIRED)

set(_TEST_RUNTIME_ENV "")
if(WIN32)
    if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
        list(APPEND _TEST_RUNTIME_ENV
            "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin"
        )
        if(EXISTS "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/bin")
            list(APPEND _TEST_RUNTIME_ENV
                "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/bin"
            )
        endif()
    endif()
endif()

# ------------------------------------------------------------------------------
# Headless unit tests (no Qt dependency)
# ------------------------------------------------------------------------------
add_executable(ForscapeUnitTests
    unit/test_monotonic_arena.cpp
    unit/test_typekind.cpp
    unit/test_typesystem.cpp
    unit/test_valuesystem.cpp
    unit/test_unicode.cpp
    unit/test_serial.cpp
)
target_compile_definitions(ForscapeUnitTests PRIVATE
    BASE_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(ForscapeUnitTests PRIVATE
    Forscape::Semantics
    Catch2::Catch2WithMain
)
forscape_apply_compiler_options(ForscapeUnitTests)

add_test(NAME ForscapeUnitTests COMMAND ForscapeUnitTests)
if(_TEST_RUNTIME_ENV)
    set_tests_properties(ForscapeUnitTests PROPERTIES
        ENVIRONMENT_MODIFICATION "${_TEST_RUNTIME_ENV}"
    )
endif()

# ------------------------------------------------------------------------------
# IDE / Compiler / Typesetting tests (Qt offscreen)
# ------------------------------------------------------------------------------
if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt6_add_resources(IDE_TEST_RESOURCES ${CMAKE_SOURCE_DIR}/app/resources.qrc)
else()
    qt5_add_resources(IDE_TEST_RESOURCES ${CMAKE_SOURCE_DIR}/app/resources.qrc)
endif()

add_executable(ForscapeIdeTests
    ide/test_ide_smoke.cpp
    ide/test_ide_features.cpp
    ide/test_typeset.cpp
    ide/test_scanner_parser.cpp
    ${IDE_TEST_RESOURCES}
)
target_compile_definitions(ForscapeIdeTests PRIVATE
    BASE_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(ForscapeIdeTests PRIVATE
    Forscape::Core
    Catch2::Catch2
)
forscape_apply_compiler_options(ForscapeIdeTests)

add_test(NAME ForscapeIdeTests COMMAND ForscapeIdeTests)
set(_IDE_TEST_ENV_MOD "${_TEST_RUNTIME_ENV}")
if(WIN32)
    list(APPEND _IDE_TEST_ENV_MOD
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt${QT_VERSION_MAJOR}::Core>"
    )
endif()
set_tests_properties(ForscapeIdeTests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
if(_IDE_TEST_ENV_MOD)
    set_tests_properties(ForscapeIdeTests PROPERTIES
        ENVIRONMENT_MODIFICATION "${_IDE_TEST_ENV_MOD}"
    )
endif()

# ------------------------------------------------------------------------------
# Interpreter script integration tests (Qt offscreen)
# ------------------------------------------------------------------------------
add_executable(ForscapeScriptTests
    scripts/test_interpreter_scripts.cpp
    ${IDE_TEST_RESOURCES}
)
target_compile_definitions(ForscapeScriptTests PRIVATE
    BASE_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(ForscapeScriptTests PRIVATE
    Forscape::Core
    Catch2::Catch2
)
forscape_apply_compiler_options(ForscapeScriptTests)

add_test(NAME ForscapeScriptTests COMMAND ForscapeScriptTests)
set_tests_properties(ForscapeScriptTests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
if(_IDE_TEST_ENV_MOD)
    set_tests_properties(ForscapeScriptTests PROPERTIES
        ENVIRONMENT_MODIFICATION "${_IDE_TEST_ENV_MOD}"
    )
endif()
