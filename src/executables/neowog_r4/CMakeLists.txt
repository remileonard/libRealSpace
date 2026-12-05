# neowog_r4 : Wings of Glory sur R4nkine (l'écran, le VGA, le chargement et la 3D de r4game) : archives
# (WOGAssetManager), menu principal (WOGMainMenu), déroulement (WOGGameFlow), conversations (WOGConvPlayer) et vol
# (R4WOGStrike, dans r4game comme R4PSStrike).
add_executable(neowog_r4 main.cpp)
target_include_directories(neowog_r4 PRIVATE ${SC_INCLUDES} ${CMAKE_SOURCE_DIR}/src ${SDL2_INCLUDE_DIRS} ${OPENGL_INCLUDE_DIR})
target_link_libraries(neowog_r4 PRIVATE r4game wings_of_glory strike_commander engine realspace commons ${SDL2_LIBRARIES} imgui::imgui ${OPENGL_LIBRARIES})
if(APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
    target_link_options(neowog_r4 PRIVATE "-Wl,-no_fixup_chains")
endif()
