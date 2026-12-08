cmake_minimum_required(VERSION 3.21)

project(familiar
    VERSION 0.1.0
    DESCRIPTION "A companion for your games: notes, goals and tools"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# All executables (the app and the tests) in <build>/bin.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(FAMILIAR_BUILD_TESTS "Build the unit tests" ON)
option(FAMILIAR_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
set(FAMILIAR_DEV_DATA_DIR "" CACHE PATH
    "Default data folder baked into development builds (empty: the platform data folder)")

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Widgets Network)
qt_standard_project_setup()

include(cmake/ProjectOptions.cmake)

add_subdirectory(src)

if(UNIX AND NOT APPLE)
    add_subdirectory(packaging/linux)
endif()

if(FAMILIAR_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()
