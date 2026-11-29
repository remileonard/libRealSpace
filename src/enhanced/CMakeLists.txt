# enhanced : les effets, l'orbite de la caméra, le cockpit 3D et les panneaux de neosc_enhanced et neops_enhanced, sur R4nkine (r4game).
file (GLOB SCE_SOURCE "*.cpp")
file (GLOB SCE_HEADER "*.h")
add_library (strike_commander_enhanced STATIC ${SCE_SOURCE} ${SCE_HEADER})
target_include_directories(strike_commander_enhanced PUBLIC ${CMAKE_SOURCE_DIR}/src ${SDL2_INCLUDE_DIRS} ${OPENGL_INCLUDE_DIR})
target_link_libraries(strike_commander_enhanced PUBLIC r4game realspace engine commons)
