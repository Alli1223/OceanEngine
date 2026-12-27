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
if(MINGW)
    add_link_options(-static) # the programs need nothing beside them but what Windows and the graphics driver have
endif()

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

# What players download: cmake --install build/release --component ocean --strip --prefix DIRECTORY
# The component leaves out what the dependencies would install.
install(TARGETS ocean_server RUNTIME DESTINATION . COMPONENT ocean)
install(FILES README.md DESTINATION . COMPONENT ocean)
if(OCEAN_BUILD_CLIENT)
    install(TARGETS ocean RUNTIME DESTINATION . COMPONENT ocean)
    install(DIRECTORY ${OCEAN_SHADER_OUTPUT_DIR} DESTINATION . COMPONENT ocean FILES_MATCHING PATTERN *.spv)
    install(DIRECTORY assets DESTINATION . COMPONENT ocean)
endif()
foreach(dependency glm glfw VulkanMemoryAllocator imgui miniaudio stb)
    string(TOLOWER ${dependency} name)
    file(GLOB license ${${name}_SOURCE_DIR}/LICENSE* ${${name}_SOURCE_DIR}/copying.txt)
    if(${name}_SOURCE_DIR AND license)
        install(FILES ${license} DESTINATION licenses/${name} COMPONENT ocean)
    endif()
endforeach()
