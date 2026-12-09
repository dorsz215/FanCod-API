cmake_minimum_required(VERSION 3.21)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(FanCodFanGame LANGUAGES CXX)

if("$ENV{GEODE_SDK}" STREQUAL "")
    message(FATAL_ERROR "Set GEODE_SDK to a Geode SDK checkout before building this project.")
endif()

add_subdirectory("$ENV{GEODE_SDK}" "${CMAKE_CURRENT_BINARY_DIR}/geode")

add_library(${PROJECT_NAME} SHARED
    src/main.cpp
    src/gdlvl.cpp
    src/gdps_url.cpp
    src/geode_gdlvl.cpp
    src/level_catalog.cpp
    src/level_menu.cpp
    src/profile_store.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE include)
setup_geode_mod(${PROJECT_NAME})
