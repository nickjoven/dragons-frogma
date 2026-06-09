# dd2coop — out-of-tree REFramework native plugin.
# Build on the WINDOWS box (MSVC). Produces dd2coop.dll, dropped into the game's
# reframework/plugins/ folder. See plugin/README.md.
cmake_minimum_required(VERSION 3.21)
project(dd2coop LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# REFramework plugin headers (include/reframework/API.hpp + API.h). By default we
# fetch them; point -DREFRAMEWORK_INCLUDE=<path-to-reframework>/include at a local
# clone to build offline.
set(REFRAMEWORK_INCLUDE "" CACHE PATH "Path to a local reframework/include dir")
if(NOT REFRAMEWORK_INCLUDE)
    include(FetchContent)
    FetchContent_Declare(reframework
        GIT_REPOSITORY https://github.com/praydog/reframework.git
        GIT_TAG        master
        GIT_SHALLOW    ON)
    FetchContent_GetProperties(reframework)
    if(NOT reframework_POPULATED)
        FetchContent_Populate(reframework)   # headers only; we don't build it
    endif()
    set(REFRAMEWORK_INCLUDE "${reframework_SOURCE_DIR}/include")
endif()

add_library(dd2coop SHARED
    src/plugin.cpp
    src/net.cpp
    src/engine.cpp)

target_include_directories(dd2coop PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${REFRAMEWORK_INCLUDE})

target_compile_definitions(dd2coop PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(dd2coop PRIVATE ws2_32)

# REFramework loads any *.dll in reframework/plugins/; keep a clean name.
set_target_properties(dd2coop PROPERTIES PREFIX "" OUTPUT_NAME "dd2coop")
