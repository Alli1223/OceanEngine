# The dedicated server: headless, no window or GPU needed.
add_executable(ocean_server main.cpp)
target_link_libraries(ocean_server PRIVATE ocean_session)
ocean_set_warnings(ocean_server)
