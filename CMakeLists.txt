# FetchContent's FIND_PACKAGE_ARGS (try an installed SFML first) needs 3.24.
cmake_minimum_required(VERSION 3.24)

project(PathfindingVisualizer
    VERSION 0.1.0
    DESCRIPTION "Pathfinding algorithm visualizer (Dijkstra, A*, BFS, DFS)"
    LANGUAGES CXX
)

# ---------------------------------------------------------------------------
# Language standard and global settings
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Old toolchains (e.g. MinGW.org GCC 6.x) cannot build SFML 3; fail early
# with a clear message instead of deep inside SFML's sources.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
    message(FATAL_ERROR
        "GCC ${CMAKE_CXX_COMPILER_VERSION} is too old (need >= 9). "
        "On Windows use MSYS2 UCRT64 (C:/msys64/ucrt64/bin) first on PATH.")
endif()

option(PF_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(PF_BUILD_DESKTOP "Build the SFML desktop app (fetches SFML if not installed)" ON)
option(PF_BUILD_SERVER "Build the pathd HTTP API server (fetches cpp-httplib, nlohmann/json)" ON)
option(PF_BUILD_TESTS "Build the unit tests (fetches doctest)" ON)

include(FetchContent)

# Strict warnings for project targets only (never for third-party code).
function(pf_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
        if(PF_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion)
        if(PF_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

# ---------------------------------------------------------------------------
# pathcore: grid model + search algorithms. Standard library only (no SFML),
# so the desktop app, the HTTP server and the unit tests can all link it.
# ---------------------------------------------------------------------------
add_library(pathcore STATIC
    core/src/Grid.cpp
    core/src/MazeGenerator.cpp
    core/src/Search.cpp
)
add_library(pathcore::pathcore ALIAS pathcore)
target_include_directories(pathcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core/include)
target_compile_features(pathcore PUBLIC cxx_std_17)
pf_set_warnings(pathcore)

# ---------------------------------------------------------------------------
# Desktop application (SFML 3: installed package if found, else built from source)
# ---------------------------------------------------------------------------
if(PF_BUILD_DESKTOP)
    set(SFML_BUILD_AUDIO   OFF CACHE BOOL "" FORCE)
    set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS  OFF CACHE BOOL "Build static libraries" FORCE)

    FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG        3.0.2
        GIT_SHALLOW    ON
        EXCLUDE_FROM_ALL
        SYSTEM
        FIND_PACKAGE_ARGS 3 COMPONENTS Graphics Window System
    )
    FetchContent_MakeAvailable(SFML)

    add_executable(PathfindingVisualizer
        app/main.cpp
        app/Visualizer.cpp
    )
    target_link_libraries(PathfindingVisualizer PRIVATE
        pathcore::pathcore SFML::Graphics SFML::Window SFML::System)
    pf_set_warnings(PathfindingVisualizer)
    # Fallback maze file for the L/S keys when not run from the repo root.
    target_compile_definitions(PathfindingVisualizer PRIVATE
        PF_DEFAULT_MAZE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/mazes/maze1.txt")

    # MinGW: link the GCC runtime statically so the .exe runs outside the MSYS2
    # shell without libstdc++-6.dll / libgcc_s_seh-1.dll / libwinpthread-1.dll.
    if(MINGW)
        target_link_options(PathfindingVisualizer PRIVATE -static)
    endif()
endif()

# ---------------------------------------------------------------------------
# pathd: JSON HTTP API over pathcore (for the web frontend)
# ---------------------------------------------------------------------------
if(PF_BUILD_SERVER)
    add_subdirectory(server)
endif()

# ---------------------------------------------------------------------------
# Unit tests (pathcore only; no SFML). Run with: ctest --preset <name>
# ---------------------------------------------------------------------------
if(PF_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
