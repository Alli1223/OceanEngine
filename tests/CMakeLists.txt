# Headless: no window or GPU needed. Run with: ctest --test-dir build/release --output-on-failure
add_executable(ocean_tests simulation_tests.cpp)
target_link_libraries(ocean_tests PRIVATE ocean_session)
ocean_set_warnings(ocean_tests)
foreach(name shipmates shared_town pack shared_pack berth_sizes town town_works paths_and_quays full_town floating sailing slamming weather big_ship barge junk great_britain royal_clipper rooms rooms_barge rooms_junk rooms_great_britain rooms_royal_clipper fleet rowboat rowboat_aboard rowboat_tow rowboat_davits rowboat_errands harbour_offices harbour_trade anchor piers traders shared_traders houses house_plans dry_piers house_extension visits items treasure shared_items furnishing furniture_shop shared_furniture damage shared_damage trade shared_trade reputation festival shared_festival settlements villagers shared_talk sounds soundscape mooring_sloop mooring_galleon mooring_barge mooring_junk mooring_great_britain mooring_royal_clipper grounding walking rigging trim bell lookout shared_lookout sea_chart shared_chart boarding ashore restart fresh_restart wide_world docked config tie_up session bad_network handshake hostile_input pause host_tools full_server packet_sizes world_file saved_world saved_tackle dedicated saved_worlds any_world_1 any_world_2 preferences characters looks barber gunnery shared_guns hand_weapons weapons_in_hand weapon_shop shared_weapons target_practice using shared_use fishing fish_keeping shared_fishing finds_temperate finds_tropical finds_volcanic finds_snowy finds_cherry far_islands paper_village older_world gathering rock_pools catching shared_foraging chosen_ship ship_designs brought_ships designing casting_off big_harbours harbour_fronts quay_stairs pier_ladders sea_life sunken_places diving salvage options crew_sloop crew_barge crew_junk crew_galleon crew_great_britain crew_royal_clipper crew_alone aboard_sloop aboard_barge aboard_junk aboard_galleon aboard_great_britain aboard_royal_clipper crew_galley crew_galley_barge crew_galley_junk crew_galley_great_britain crew_galley_royal_clipper galleys crew_cabins ship_stores stores_sloop stores_barge stores_junk stores_galleon stores_great_britain stores_royal_clipper sea_routes ports_for_all crew_port_call crew_port_sloop crew_port_galleon crew_port_barge crew_port_junk crew_port_great_britain crew_port_royal_clipper crew_dinner_great_britain crew_dinner_royal_clipper crew_dinner_galleon crew_dinner_barge crew_stairs_barge crew_stairs_junk crew_stairs_galleon crew_stairs_great_britain crew_stairs_royal_clipper crew_lookout crew_boards crew_carpenter crew_bailing crew_gunner crew_shore crew_mate crew_life build_table landscaping homestead shared_homestead homestead_trade farming wagon sail_orders pushing_off pushing_off_galleon crafting own_villagers livestock herd pets music busking gestures village_dance village_houses main_building harbour_plans)
    add_test(NAME ${name} COMMAND ocean_tests ${name})
endforeach()

# The interface: what it does, without a window to show it in.
if(OCEAN_BUILD_CLIENT)
    add_executable(ocean_ui_tests ui_tests.cpp)
    target_link_libraries(ocean_ui_tests PRIVATE Ocean::Engine)
    target_compile_definitions(ocean_ui_tests PRIVATE OCEAN_ASSETS="${CMAKE_SOURCE_DIR}/assets")
    ocean_set_warnings(ocean_ui_tests)
    foreach(name ui_buttons ui_text ui_sliding ui_dragging ui_drawing)
        add_test(NAME ${name} COMMAND ocean_ui_tests ${name})
    endforeach()
endif()
