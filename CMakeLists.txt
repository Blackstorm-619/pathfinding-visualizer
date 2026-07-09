cmake_minimum_required(VERSION 3.10)
project(PathfindingVisualizer)

# Skip CMake's compiler feature detection (fails on very new MSVC versions)
# and set the standard flag directly instead
if(MSVC)
    add_compile_options(/std:c++17)
else()
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

# SFML 3.0 uses capitalized component names
find_package(SFML 3 COMPONENTS System Window Graphics REQUIRED)

# Add executable
add_executable(PathfindingVisualizer
    src/main.cpp
    src/Grid.cpp
    src/Algorithms.cpp
    src/Visualizer.cpp
    src/Utils.cpp
)

# Link SFML 3.0 targets (namespaced)
target_link_libraries(PathfindingVisualizer PRIVATE SFML::Graphics SFML::Window SFML::System)

# Include directories
target_include_directories(PathfindingVisualizer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)