# r4_debugger : le débogueur sur R4nkine (l'écran, le VGA et le chargement de r4game, l'interface de R4nkine). Le menu File lance
# les activités de chaque jeu (Strike Commander, Tactical Operations, Pacific Strike, Wings of Glory) : mission, déroulement, la
# visionneuse d'objets (ex-r4objviewer) et le lecteur de sons (ex-r4soundplayer).
# R4DebugStrike ne dépend pas de l'ancien débogueur (DebugStrike) : celui-ci pourra être retiré avec le rendu ancien.
add_executable(r4_debugger main.cpp R4DebugGame.cpp R4DebugHome.cpp R4DebugScreen.cpp R4DebugFlight.cpp R4DebugStrike.cpp R4DebugPSStrike.cpp R4DebugWOGStrike.cpp R4DebugFlow.cpp R4DebugGameFlow.cpp R4DebugTOGameFlow.cpp R4DebugPSGameFlow.cpp R4DebugWOGGameFlow.cpp R4DebugSoundPlayer.cpp R4DebugViewer.cpp R4DebugObjectViewer.cpp R4DebugMissionViewer.cpp R4DebugMidgameEditor.cpp R4MidgamePreview.cpp WorldScene.cpp TerrainDiag.cpp)
target_include_directories(r4_debugger PRIVATE ${SC_INCLUDES} ${CMAKE_SOURCE_DIR}/src ${SDL2_INCLUDE_DIRS} ${OPENGL_INCLUDE_DIR})
target_link_libraries(r4_debugger PRIVATE r4game r4bridge wings_of_glory strike_commander pacific_strike tactical_operation engine realspace commons ${SDL2_LIBRARIES} imgui::imgui ${OPENGL_LIBRARIES})
if(APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
    target_link_options(r4_debugger PRIVATE "-Wl,-no_fixup_chains")
endif()
add_custom_command(TARGET r4_debugger POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/resources"
    "$<TARGET_FILE_DIR:r4_debugger>/assets"
    COMMENT "Copie des fichiers resources vers assets $<TARGET_FILE_DIR:r4_debugger>/assets"
)
