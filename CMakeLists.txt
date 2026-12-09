cmake_minimum_required(VERSION 3.21)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(FanCodAPI VERSION 0.4.7 LANGUAGES CXX)

add_library(fancod_gdlvl_core STATIC src/gdlvl.cpp)
target_include_directories(fancod_gdlvl_core PUBLIC include)
target_compile_features(fancod_gdlvl_core PUBLIC cxx_std_17)
set_target_properties(fancod_gdlvl_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

option(FANCOD_BUILD_GEODE_MOD "Build the Geode plugin when GEODE_SDK is available" ON)
if(FANCOD_BUILD_GEODE_MOD AND NOT "$ENV{GEODE_SDK}" STREQUAL "")
    add_subdirectory("$ENV{GEODE_SDK}" "${CMAKE_CURRENT_BINARY_DIR}/geode")

    file(GLOB_RECURSE MOD_SOURCES CONFIGURE_DEPENDS src/*.cpp)
    list(REMOVE_ITEM MOD_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/gdlvl.cpp")
    add_library(${PROJECT_NAME} SHARED ${MOD_SOURCES})
    target_include_directories(${PROJECT_NAME} PRIVATE include)
    target_link_libraries(${PROJECT_NAME} fancod_gdlvl_core)
    setup_geode_mod(${PROJECT_NAME})
elseif(FANCOD_BUILD_GEODE_MOD)
    message(STATUS "GEODE_SDK is not set; building the standalone parser and tests only")
endif()

option(FANCOD_BUILD_TESTS "Build standalone parser tests" ON)
if(FANCOD_BUILD_TESTS)
    enable_testing()
    add_executable(gdlvl_test tests/gdlvl_test.cpp)
    target_link_libraries(gdlvl_test PRIVATE fancod_gdlvl_core)
    add_test(NAME gdlvl_test COMMAND gdlvl_test)

    add_executable(gdps_url_test tests/gdps_url_test.cpp src/gdps_url.cpp)
    target_include_directories(gdps_url_test PRIVATE include)
    add_test(NAME gdps_url_test COMMAND gdps_url_test)

    add_executable(ui_scale_test tests/ui_scale_test.cpp)
    target_include_directories(ui_scale_test PRIVATE include)
    add_test(NAME ui_scale_test COMMAND ui_scale_test)
endif()
