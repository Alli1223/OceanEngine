cmake_minimum_required(VERSION 3.25)
project(Ocean VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(OCEAN_SHADER_OUTPUT_DIR ${CMAKE_BINARY_DIR}/bin/shaders)

option(OCEAN_BUILD_CLIENT "Build the game itself (needs Vulkan); OFF = only the headless server and tests" ON)
option(OCEAN_SHADER_DEBUG_INFO "Emit debug info into SPIR-V (for RenderDoc/Nsight)" OFF)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)
include(CompilerWarnings)
include(Dependencies)
if(OCEAN_BUILD_CLIENT)
    include(Shaders)
endif()

add_subdirectory(engine)
add_subdirectory(game)
add_subdirectory(server)

option(OCEAN_BUILD_TESTS "Build the headless simulation and network tests" ON)
if(OCEAN_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
