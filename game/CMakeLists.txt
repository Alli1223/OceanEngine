# What the game and the dedicated server have in common: the options that describe a session.
add_library(ocean_session STATIC 
    session/DedicatedServer.cpp session/DedicatedServer.hpp
    session/HostTools.cpp session/HostTools.hpp
    session/Keeper.cpp session/Keeper.hpp
    session/Preferences.cpp session/Preferences.hpp
    session/SavedWorlds.cpp session/SavedWorlds.hpp
    session/SessionOptions.cpp session/SessionOptions.hpp
    session/ShipDesigns.cpp session/ShipDesigns.hpp
    session/UserFolder.cpp session/UserFolder.hpp)
target_include_directories(ocean_session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/session)
target_link_libraries(ocean_session PUBLIC Ocean::Core)
ocean_set_warnings(ocean_session)

if(NOT OCEAN_BUILD_CLIENT)
    return()
endif()

# The game: an interactive wave-tank sandbox built on the engine.
file(GLOB OCEAN_GAME_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp)
add_executable(ocean ${OCEAN_GAME_SOURCES})
target_link_libraries(ocean PRIVATE Ocean::Engine ocean_session)
ocean_set_warnings(ocean)
set_target_properties(ocean PROPERTIES OUTPUT_NAME fairwinds) # what players see; inside, everything is still called ocean
