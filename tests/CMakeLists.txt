# doctest: header-only. Its own CMakeLists declares a CMake version older than
# CMake 4 accepts, so point SOURCE_SUBDIR at a folder that doesn't exist: CMake
# downloads the sources but never adds doctest's CMakeLists, and we use only
# the header plus its test-discovery script.
FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG        v2.4.12
    GIT_SHALLOW    ON
    SOURCE_SUBDIR  _header_only
)
FetchContent_MakeAvailable(doctest)

add_library(pf_doctest INTERFACE)
target_include_directories(pf_doctest SYSTEM INTERFACE ${doctest_SOURCE_DIR})

add_executable(pathcore_tests
    test_main.cpp
    test_generator.cpp
    test_grid.cpp
    test_maze_io.cpp
    test_search.cpp
)
target_link_libraries(pathcore_tests PRIVATE pathcore::pathcore pf_doctest)
target_compile_definitions(pathcore_tests PRIVATE
    PF_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
pf_set_warnings(pathcore_tests)
if(MINGW)
    target_link_options(pathcore_tests PRIVATE -static)
endif()

# One CTest entry per doctest TEST_CASE. An entry whose filter matched no test
# (e.g. a name CMake split at a ';') would otherwise pass vacuously, so treat
# "0 test cases run" as a failure. (doctest prints "test cases: 0 | ...";
# the regex avoids '|' because it passes through cmd.exe on Windows.)
include(${doctest_SOURCE_DIR}/scripts/cmake/doctest.cmake)
doctest_discover_tests(pathcore_tests
    PROPERTIES FAIL_REGULAR_EXPRESSION "test cases: +0 "
)

# pathd API + HTTP tests (only when the server is built).
if(TARGET pathd_lib)
    add_executable(pathd_tests
        test_main.cpp
        test_api.cpp
        test_http.cpp
    )
    target_link_libraries(pathd_tests PRIVATE pathd_lib pf_doctest)
    target_compile_definitions(pathd_tests PRIVATE PF_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    pf_set_warnings(pathd_tests)
    if(MINGW)
        target_link_options(pathd_tests PRIVATE -static)
    endif()
    doctest_discover_tests(pathd_tests
        TEST_PREFIX "pathd/"
        PROPERTIES FAIL_REGULAR_EXPRESSION "test cases: +0 "
    )
endif()
