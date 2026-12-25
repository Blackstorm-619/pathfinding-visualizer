# Header-only dependencies. SOURCE_SUBDIR points at a folder that doesn't exist,
# so their own CMakeLists (and optional TLS/compression autodetection) never runs.
FetchContent_Declare(httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG        v0.20.0
    GIT_SHALLOW    ON
    SOURCE_SUBDIR  _header_only
)
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    SOURCE_SUBDIR  _header_only
)
FetchContent_MakeAvailable(httplib nlohmann_json)

add_library(pf_httplib INTERFACE)
target_include_directories(pf_httplib SYSTEM INTERFACE ${httplib_SOURCE_DIR})
if(WIN32)
    # cpp-httplib requires Windows 10+ APIs and Winsock (auto-linked only on MSVC).
    target_compile_definitions(pf_httplib INTERFACE _WIN32_WINNT=0x0A00)
    target_link_libraries(pf_httplib INTERFACE ws2_32)
endif()

add_library(pf_json INTERFACE)
target_include_directories(pf_json SYSTEM INTERFACE ${nlohmann_json_SOURCE_DIR}/single_include)

# Request handling + routing as a library, so tests can drive it without a process.
add_library(pathd_lib STATIC
    src/Api.cpp
    src/Server.cpp
)
target_include_directories(pathd_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(pathd_lib PUBLIC pathcore::pathcore pf_json pf_httplib)
target_compile_definitions(pathd_lib PRIVATE PATHD_VERSION="${PROJECT_VERSION}")
pf_set_warnings(pathd_lib)

add_executable(pathd src/main.cpp)
target_link_libraries(pathd PRIVATE pathd_lib)
target_compile_definitions(pathd PRIVATE
    PF_DEFAULT_MAZES_DIR="${PROJECT_SOURCE_DIR}/mazes")
pf_set_warnings(pathd)
if(MINGW)
    target_link_options(pathd PRIVATE -static)
endif()
