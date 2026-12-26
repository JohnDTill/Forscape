cmake_minimum_required(VERSION 3.21)

project(Forscape VERSION 0.0.3 LANGUAGES CXX)
set(EXE_NAME "Forscape")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

#add_compile_definitions(FORSCAPE_TYPESET_LAYOUT_DEBUG)
#add_compile_definitions(TYPESET_MEMORY_DEBUG)
#add_compile_definitions(FORSCAPE_LOAD_WITHOUT_CACHE_DEBUG)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)
include(CTest)

# External dependencies
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_path(PARALLEL_HASHMAP_INCLUDE_DIRS "parallel_hashmap/btree.h" REQUIRED)
find_package(Eigen3 CONFIG REQUIRED)
find_package(readerwriterqueue CONFIG REQUIRED)
find_package(rapidfuzz CONFIG REQUIRED)
find_package(Threads REQUIRED)

set(OpenGL_GL_PREFERENCE "GLVND")
find_package(QT NAMES Qt5 Qt6 COMPONENTS Widgets REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Widgets REQUIRED)
find_package(Qt${QT_VERSION_MAJOR}Svg REQUIRED)
if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    find_package(QT NAMES Qt6 COMPONENTS SvgWidgets REQUIRED)
    find_package(Qt${QT_VERSION_MAJOR} COMPONENTS SvgWidgets REQUIRED)
endif()

include(FetchContent)
FetchContent_Declare(
    KiCAS
    # GIT_REPOSITORY https://github.com/JohnDTill/KiCAS.git
    # GIT_TAG main
    # Local version to modify KiCAS offline (or pass -DFETCHCONTENT_SOURCE_DIR_KICAS=...):
    SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../KiCAS-Number
)
FetchContent_MakeAvailable(KiCAS)

# Project layers
add_subdirectory(src/settings)
add_subdirectory(src)
add_subdirectory(app)

if(BUILD_TESTING)
    add_subdirectory(test)
endif()
