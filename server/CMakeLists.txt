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
find_package(SQLite3 REQUIRED)

add_executable(defuse_server
    src/main.cpp
    src/db/database.cpp
    src/game/session.cpp
    src/game/session_manager.cpp
    src/controllers/session_controller.cpp
    src/controllers/game_ws_controller.cpp
    src/generators/wires_gen.cpp
    src/game/side3_wires.cpp
)

target_include_directories(defuse_server PRIVATE src)

target_link_libraries(defuse_server PRIVATE
    Drogon::Drogon
    nlohmann_json::nlohmann_json
    SQLite::SQLite3
)

set_target_properties(defuse_server PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
