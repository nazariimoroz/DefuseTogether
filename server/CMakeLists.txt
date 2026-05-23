cmake_minimum_required(VERSION 3.20)

project(defuse_together
    VERSION 0.1.0
    DESCRIPTION "Defuse Together — cooperative 2-player browser game server"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /permissive- /Zc:__cplusplus /utf-8 /EHsc)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

find_package(Drogon CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
# vcpkg ships sqlite3 via the unofficial-sqlite3 config package,
# exporting unofficial::sqlite3::sqlite3 (not CMake's built-in
# SQLite::SQLite3 imported target).
find_package(unofficial-sqlite3 CONFIG REQUIRED)

# --- core library (everything except main()) ---------------------------
# Pulled into both the server executable and the test binary so logic
# code can be unit-tested without re-linking the whole tree.
add_library(defuse_core STATIC
    src/db/database.cpp
    src/game/session.cpp
    src/game/session_manager.cpp
    src/controllers/session_controller.cpp
    src/controllers/game_ws_controller.cpp
    src/generators/wires_gen.cpp
    src/generators/simon_gen.cpp
    src/generators/maze_gen.cpp
    src/generators/quantum_gen.cpp
    src/game/side3_wires.cpp
    src/game/side1_simon.cpp
    src/game/side2_maze.cpp
    src/game/side4_quantum.cpp
    src/game/side_factory.cpp
)

target_include_directories(defuse_core PUBLIC src)

target_link_libraries(defuse_core PUBLIC
    Drogon::Drogon
    nlohmann_json::nlohmann_json
    unofficial::sqlite3::sqlite3
)

# --- server executable -------------------------------------------------
add_executable(defuse_server
    src/main.cpp
)

target_link_libraries(defuse_server PRIVATE defuse_core)

set_target_properties(defuse_server PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# --- tests -------------------------------------------------------------
option(DEFUSE_BUILD_TESTS "Build defuse_tests binary (requires Catch2)" ON)
if(DEFUSE_BUILD_TESTS)
    find_package(Catch2 3 CONFIG REQUIRED)
    enable_testing()
    add_executable(defuse_tests
        tests/test_main.cpp
        tests/protocol_test.cpp
        tests/wires_test.cpp
        tests/side3_test.cpp
        tests/session_test.cpp
    )
    target_link_libraries(defuse_tests PRIVATE defuse_core Catch2::Catch2WithMain)
    set_target_properties(defuse_tests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    include(Catch)
    catch_discover_tests(defuse_tests)
endif()
