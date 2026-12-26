# Ocean engine: platform, Vulkan RHI, rendering, physics and world generation.
# Built as a static library so games link against it without knowing its internals.
ocean_add_shaders(ocean_shaders ${CMAKE_SOURCE_DIR}/shaders)

file(GLOB_RECURSE OCEAN_ENGINE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp)

add_library(ocean_engine STATIC ${OCEAN_ENGINE_SOURCES})
add_library(Ocean::Engine ALIAS ocean_engine)
target_include_directories(ocean_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(ocean_engine PUBLIC
    Vulkan::Vulkan glfw glm::glm GPUOpen::VulkanMemoryAllocator imgui
    PRIVATE miniaudio)
target_compile_definitions(ocean_engine PUBLIC
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    GLM_FORCE_RADIANS
    VMA_STATIC_VULKAN_FUNCTIONS=1
    VMA_DYNAMIC_VULKAN_FUNCTIONS=0)
ocean_set_warnings(ocean_engine)

# Third-party implementation TU: don't apply our warning policy to it.
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/engine/rhi/VmaImpl.cpp PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/engine/audio/MiniaudioImpl.cpp PROPERTIES COMPILE_OPTIONS "-w")

# Shaders are runtime data of the engine; build them whenever the engine builds.
add_dependencies(ocean_engine ocean_shaders)
