# cmake/R4nkine.cmake - R4nkine dans libRealSpace : la bibliothèque, le pont
# r4bridge, le viewer r4objviewer, r4game, les jeux neosc_r4 et neops_r4, enhanced (neosc_enhanced, neops_enhanced)
# et r4soundplayer.
#
# Dans le CMakeLists.txt principal, après les add_subdirectory(src/...) :
#
#     include(cmake/R4nkine.cmake)
#
# R4nkine vient :
#   - d'un dossier local :  cmake -DR4NKINE_DIR=/chemin/vers/r4nkine ...
#   - sinon de GitHub (FetchContent), à la branche R4NKINE_TAG.
option(REALSPACE_R4 "Construire r4bridge, r4objviewer, r4game, neosc_r4, neops_r4 et enhanced (R4nkine)" ON)
if(NOT REALSPACE_R4)
    return()
endif()

set(R4NKINE_DIR "/Users/remi/source/r4nkine/" CACHE PATH "Un clone local de R4nkine (vide : FetchContent)")
set(R4NKINE_TAG "main" CACHE STRING "La branche ou le tag de R4nkine")

# seulement la bibliothèque : pas les applications, exemples ni tests de R4nkine
set(R4_BUILD_APPS OFF CACHE BOOL "" FORCE)
set(R4_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(R4_BUILD_TESTS OFF CACHE BOOL "" FORCE)

if(R4NKINE_DIR)
    add_subdirectory(${R4NKINE_DIR} ${CMAKE_BINARY_DIR}/r4nkine)
else()
    include(FetchContent)
    FetchContent_Declare(r4nkine
        GIT_REPOSITORY https://github.com/remileonard/r4nkine.git
        GIT_TAG ${R4NKINE_TAG}
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(r4nkine)
endif()

add_subdirectory(${CMAKE_SOURCE_DIR}/src/r4bridge)
add_subdirectory(${CMAKE_SOURCE_DIR}/src/executables/r4objviewer)

add_subdirectory(${CMAKE_SOURCE_DIR}/src/r4game)
add_subdirectory(${CMAKE_SOURCE_DIR}/src/executables/neosc_r4)
add_subdirectory(${CMAKE_SOURCE_DIR}/src/executables/neops_r4)
# enhanced sur R4nkine : neosc_enhanced (Strike Commander) et neops_enhanced (Pacific Strike)
add_subdirectory(${CMAKE_SOURCE_DIR}/src/enhanced)
add_subdirectory(${CMAKE_SOURCE_DIR}/src/executables/strike_commander_enhanced)
add_subdirectory(${CMAKE_SOURCE_DIR}/src/executables/ps_enhanced)
# le lecteur des sons du jeu, avec r4nkine_audio (OpenAL Soft)
if(TARGET r4nkine::r4nkine_audio)
    add_subdirectory(${CMAKE_SOURCE_DIR}/src/executables/r4soundplayer)
endif()
