# Two static libraries, so games link against them without knowing their internals:
#   ocean_core    simulation, world generation and networking. No window, GPU or sound card.
#   ocean_engine  platform, Vulkan RHI, rendering and the sound card on top of it.
file(GLOB_RECURSE OCEAN_CORE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp)
set(OCEAN_ENGINE_SOURCES ${OCEAN_CORE_SOURCES})
set(OCEAN_DEVICE_FILES "/engine/(app|platform|render|rhi|ui)/|/audio/(AudioDevice|Miniaudio)|/boats/(BoatView|DamageView)\\.|/physics/fluid/|/physics/ocean/OceanSimulation\\.")
list(FILTER OCEAN_CORE_SOURCES EXCLUDE REGEX "${OCEAN_DEVICE_FILES}")
list(FILTER OCEAN_ENGINE_SOURCES INCLUDE REGEX "${OCEAN_DEVICE_FILES}")

find_package(Threads REQUIRED)
add_library(ocean_core STATIC ${OCEAN_CORE_SOURCES})
add_library(Ocean::Core ALIAS ocean_core)
target_include_directories(ocean_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(ocean_core PUBLIC glm::glm Threads::Threads)
target_compile_definitions(ocean_core PUBLIC
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    GLM_FORCE_RADIANS)
if(WIN32)
    target_compile_definitions(ocean_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(ocean_core PUBLIC ws2_32 winmm)
endif()
ocean_set_warnings(ocean_core)

if(NOT OCEAN_BUILD_CLIENT)
    return()
endif()

ocean_add_shaders(ocean_shaders ${CMAKE_SOURCE_DIR}/shaders)

add_library(ocean_engine STATIC ${OCEAN_ENGINE_SOURCES})
add_library(Ocean::Engine ALIAS ocean_engine)
target_link_libraries(ocean_engine PUBLIC
    Ocean::Core Vulkan::Vulkan glfw GPUOpen::VulkanMemoryAllocator imgui
    PRIVATE miniaudio stb)
target_compile_definitions(ocean_engine PUBLIC
    VMA_STATIC_VULKAN_FUNCTIONS=1
    VMA_DYNAMIC_VULKAN_FUNCTIONS=0)
ocean_set_warnings(ocean_engine)

# Third-party implementation TU: don't apply our warning policy to it.
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/engine/rhi/VmaImpl.cpp PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/engine/audio/MiniaudioImpl.cpp PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/engine/ui/StbTruetypeImpl.cpp PROPERTIES COMPILE_OPTIONS "-w")

# Shaders are runtime data of the engine; build them whenever the engine builds.
add_dependencies(ocean_engine ocean_shaders)

# Fonts and the like are found next to the program, as shaders are.
file(GLOB_RECURSE OCEAN_ASSETS CONFIGURE_DEPENDS RELATIVE ${CMAKE_SOURCE_DIR}/assets ${CMAKE_SOURCE_DIR}/assets/*)
set(asset_outputs "")
foreach(asset ${OCEAN_ASSETS})
    set(out ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets/${asset})
    add_custom_command(OUTPUT ${out} COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/assets/${asset} ${out}
        DEPENDS ${CMAKE_SOURCE_DIR}/assets/${asset} VERBATIM)
    list(APPEND asset_outputs ${out})
endforeach()
add_custom_target(ocean_assets DEPENDS ${asset_outputs})
add_dependencies(ocean_engine ocean_assets)
