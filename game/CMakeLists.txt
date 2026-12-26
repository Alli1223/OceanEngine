# The game: an interactive wave-tank sandbox built on the engine.
file(GLOB OCEAN_GAME_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp)
add_executable(ocean ${OCEAN_GAME_SOURCES})
target_link_libraries(ocean PRIVATE Ocean::Engine)
ocean_set_warnings(ocean)
