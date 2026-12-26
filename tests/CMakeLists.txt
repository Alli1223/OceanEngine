# Headless: no window or GPU needed. Run with: ctest --test-dir build/release --output-on-failure
add_executable(ocean_tests simulation_tests.cpp)
target_link_libraries(ocean_tests PRIVATE ocean_session)
ocean_set_warnings(ocean_tests)
foreach(name floating sailing slamming weather big_ship rooms fleet anchor piers houses visits sounds soundscape mooring_sloop mooring_galleon grounding walking boarding ashore restart config tie_up session bad_network handshake hostile_input pause full_server preferences)
    add_test(NAME ${name} COMMAND ocean_tests ${name})
endforeach()
