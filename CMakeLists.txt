cmake_minimum_required(VERSION 3.20)
project(lil_engine LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_BUILD_TYPE Release)
option(PLATFORM "platform (Desktop/Web)" Desktop)
option(BACKEND "backend (Advanced/Basic)" Advanced)

# -------------------------------
# Engine Library
# -------------------------------
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/engine_lib.cmake)

# -------------------------------
# Editor Library
# -------------------------------
file(GLOB_RECURSE EDITOR_SOURCES ${CMAKE_SOURCE_DIR}/src/LilEditor/*.cpp)

add_library(lil_editor ${EDITOR_SOURCES})
target_link_libraries(lil_editor PUBLIC
    lil_engine
)
target_include_directories(lil_editor PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR}/include/LilEditor
)

# -------------------------------
# Game executable
# -------------------------------
add_executable(game 
    ${CMAKE_SOURCE_DIR}/src/main.cpp
)
target_link_libraries(game PUBLIC
    lil_editor
)
target_include_directories(game PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR}/include/LilEngine
    ${CMAKE_CURRENT_SOURCE_DIR}/include/LilEditor
)

if(ANDROID)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/android.cmake)
elseif(WIN32)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/windows.cmake)
elseif (PLATFORM STREQUAL "Web")
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/web.cmake)
elseif(UNIX AND NOT APPLE)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/linux.cmake)
else()
    message(FATAL_ERROR "Unsupported platform for prebuilt libs")
endif()

# set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address -g -O1")
# set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=address")

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O0")

# Optional desktop integration test, run with a working directory outside the project.
if(NOT PLATFORM STREQUAL "Web" AND NOT ANDROID)
    add_executable(texture_tests EXCLUDE_FROM_ALL tests/Texture3D.cpp)
    target_link_libraries(texture_tests PRIVATE lil_engine)
    target_include_directories(texture_tests PRIVATE ${B})

    add_executable(asset_tests EXCLUDE_FROM_ALL tests/Assets.cpp)
    target_link_libraries(asset_tests PRIVATE lil_engine)
    target_include_directories(asset_tests PRIVATE ${B})
    if(BACKEND STREQUAL "Advanced")
        target_compile_definitions(asset_tests PRIVATE TEST_R3D)
        target_compile_definitions(texture_tests PRIVATE TEST_R3D)
    elseif(BACKEND STREQUAL "Basic")
        add_executable(instanced_lighting_tests EXCLUDE_FROM_ALL tests/InstancedLighting.c)
        target_link_libraries(instanced_lighting_tests PRIVATE lil_engine)
    endif()
endif()
