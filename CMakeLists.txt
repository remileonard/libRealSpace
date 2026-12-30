cmake_minimum_required(VERSION 3.26.0)
foreach(policy CMP0156 CMP0167)
    if(POLICY ${policy})
        cmake_policy(SET ${policy} NEW)
    endif()
endforeach()
project(LibRealSpace VERSION 0.9.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
add_definitions(-D_CRT_SECURE_NO_WARNINGS)

# Trouver Google Test
find_package(GTest CONFIG REQUIRED)

# Activer les tests
enable_testing()

find_package(SDL2 REQUIRED)
find_package(SDL2_mixer_ext CONFIG REQUIRED)
find_package(SDL2_ttf CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
if (APPLE)
    set(CMAKE_FIND_FRAMEWORK FIRST)
endif()
set (OpenGL_GL_PREFERENCE LEGACY)
find_package(OpenGL REQUIRED)
find_package(Boost COMPONENTS system filesystem REQUIRED)
find_package(MT32Emu CONFIG REQUIRED)
if (WIN32)
    # NOMINMAX must be defined before the targets are added: debugger and config include
    # SimpleIni.h, whose std::numeric_limits<size_t>::max() is broken by the max() macro of windows.h.
    add_compile_definitions(NOMINMAX)
endif()
add_subdirectory(src/executables/sc)
add_subdirectory(src/executables/to)
add_subdirectory(src/executables/ps)
add_subdirectory(src/executables/debugger)
add_subdirectory(src/executables/config)
if (WIN32)
    add_subdirectory(src/executables/vrstrike)
    add_subdirectory(src/executables/vrpacific)
endif()
add_subdirectory(src/strike_commander)
add_subdirectory(src/tactical_operation)
add_subdirectory(src/pacific_strike)

add_subdirectory(src/engine)
add_subdirectory(src/realspace)
add_subdirectory(src/commons/pklib)
add_subdirectory(src/commons/Nuked-OPL3)
add_subdirectory(src/commons)

# R4nkine : un clone local (R4NKINE_DIR) ou GitHub (FetchContent) à la branche R4NKINE_TAG.
set(R4NKINE_DIR "" CACHE PATH "Un clone local de R4nkine (vide : FetchContent)")
set(R4NKINE_TAG "main" CACHE STRING "La branche ou le tag de R4nkine")

# seulement la bibliothèque : pas les applications, exemples ni tests de R4nkine
set(R4_BUILD_APPS OFF CACHE BOOL "" FORCE)
set(R4_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(R4_BUILD_TESTS OFF CACHE BOOL "" FORCE)
# r4nkine_audio est obligatoire : R4nkine ne cherche OpenAL Soft qu'en QUIET
set(R4_BUILD_AUDIO ON CACHE BOOL "" FORCE)
find_package(OpenAL CONFIG REQUIRED)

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

# R4nkine optimisé même en Debug : glm sans optimisation rend l'élimination et le tri plusieurs fois plus lents.
# libRealSpace reste en Debug. MSVC : /Ob2 seul (l'expansion en ligne), /O2 est refusé avec le /RTC1 du Debug.
set(R4NKINE_OPTIMIZE_DEBUG ON CACHE BOOL "Compiler R4nkine optimisé quand libRealSpace est en Debug")
if(R4NKINE_OPTIMIZE_DEBUG)
    foreach(r4target r4nkine r4nkine_audio r4nkine_xr)
        if(TARGET ${r4target})
            if(MSVC)
                target_compile_options(${r4target} PRIVATE $<$<CONFIG:Debug>:/Ob2>)
            else()
                target_compile_options(${r4target} PRIVATE $<$<CONFIG:Debug>:-O2>)
            endif()
        endif()
    endforeach()
endif()

add_subdirectory(src/r4bridge)
add_subdirectory(src/r4game)
add_subdirectory(src/wings_of_glory)
add_subdirectory(src/executables/neosc_r4)
add_subdirectory(src/executables/neops_r4)
add_subdirectory(src/executables/neowog_r4)
add_subdirectory(src/executables/r4_debugger)
add_subdirectory(src/enhanced)
add_subdirectory(src/executables/strike_commander_enhanced)
add_subdirectory(src/executables/ps_enhanced)

# Tests unitaires
add_subdirectory(tests)

# Configuration du package CPack
set(CPACK_GENERATOR "ZIP")
set(CPACK_PACKAGE_NAME "NeoSC")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "NeoSC - Strike Commander")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)

set(CPACK_NSIS_ENABLE OFF CACHE BOOL "Ne pas utiliser NSIS" FORCE)
set(CPACK_SOURCE_GENERATOR "ZIP")

# Configuration du packaging et des assets
include(InstallRequiredSystemLibraries)
include(CPack)

# Dossier où seront copiés les assets et les DLLs pour le développement
set(ASSETS_DIR "${CMAKE_BINARY_DIR}/assets")
set(FONTS_DIR "${ASSETS_DIR}/fonts")

# Création des dossiers pour les assets
file(MAKE_DIRECTORY ${ASSETS_DIR})
file(MAKE_DIRECTORY ${FONTS_DIR})

# Copie des assets (ajustez les chemins selon votre structure de projet)

file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_1.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_2.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_3.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_4.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_5.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_12.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_14.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_15.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_16.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_17.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_20.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_33.iff" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_36.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/MID_36.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/PS_INTRO_1.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/PS_INTRO_2.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/PS_ENDING_1.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/PS_ENDING_2.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/PS_ENDING_3.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/PS_ENDING_4.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/PS_ENDING_5.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/TO1MID1.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/TO1MID2.IFF" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/TO1MID3.IFF" DESTINATION "${ASSETS_DIR}")
file(GLOB WOG_MIDGAMES "${CMAKE_SOURCE_DIR}/resources/WOG_MID_*.IFF")
file(COPY ${WOG_MIDGAMES} DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/AcPlus_IBM_VGA_9x16.ttf" DESTINATION "${ASSETS_DIR}")
file(COPY "${CMAKE_SOURCE_DIR}/resources/config.ini" DESTINATION "${CMAKE_BINARY_DIR}")
# Installation des exécutables et des DLLs
install(TARGETS ${SCE_TARGET_NAME} ${SC_TARGET_NAME} ${TO_TARGET_NAME} ${PS_TARGET_NAME} ${DEBUGGER_TARGET_NAME} ${CONFIG_TARGET_NAME} DESTINATION ".")
set(R4_INSTALL_TARGETS ${PSE_TARGET_NAME} neosc_r4 neops_r4 r4_debugger)
install(TARGETS ${R4_INSTALL_TARGETS} DESTINATION ".")
if (WIN32)
    # OpenAL Soft (r4nkine_audio) et les autres DLL liées aux exécutables R4nkine
    foreach(target ${R4_INSTALL_TARGETS})
        install(FILES $<TARGET_RUNTIME_DLLS:${target}> DESTINATION ".")
    endforeach()
endif()
if (NOT APPLE)
    install(TARGETS ${VRSTRIKE_TARGET_NAME} ${VRPACIFIC_TARGET_NAME} DESTINATION ".")
endif()
# Installation des assets
install(DIRECTORY "${ASSETS_DIR}/" DESTINATION "assets")
install(FILES "${CMAKE_SOURCE_DIR}/resources/config.ini" DESTINATION ".")


# Pour les DLLs des dépendances (Windows)
if(WIN32)
    # Récupération des DLLs de runtime Visual C++
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ".")
    include(InstallRequiredSystemLibraries)
    
    # Récupération des DLLs depuis VCPKG
    if(DEFINED VCPKG_INSTALLED_DIR)
        # Obtention de l'architecture cible
        if(CMAKE_SIZEOF_VOID_P EQUAL 8)
            set(VCPKG_TARGET_TRIPLET "x64-windows")
        else()
            set(VCPKG_TARGET_TRIPLET "x86-windows")
        endif()
        
        # Chemin vers les DLLs dans VCPKG
        set(VCPKG_BIN_DIR "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
        
        # Installation des DLLs requises
        file(GLOB VCPKG_DLLS
            "${VCPKG_BIN_DIR}/SDL2.dll"
            "${VCPKG_BIN_DIR}/SDL2_ttf.dll"
            "${VCPKG_BIN_DIR}/SDL2_mixer.dll"
            "${VCPKG_BIN_DIR}/SDL2_mixer_ext.dll"
            "${VCPKG_BIN_DIR}/openmpt.dll"
            "${VCPKG_BIN_DIR}/libmpg123-0.dll"
            "${VCPKG_BIN_DIR}/libopusfile-0.dll"
            "${VCPKG_BIN_DIR}/libopus-0.dll"
            "${VCPKG_BIN_DIR}/libflac.dll"
            "${VCPKG_BIN_DIR}/libogg.dll"
            "${VCPKG_BIN_DIR}/zlib1.dll"
            "${VCPKG_BIN_DIR}/freetype.dll"
            "${VCPKG_BIN_DIR}/bz2.dll"
            "${VCPKG_BIN_DIR}/brotlidec.dll"
            "${VCPKG_BIN_DIR}/brotlicommon.dll"
            "${VCPKG_BIN_DIR}/libpng16.dll"
            "${VCPKG_BIN_DIR}/adlmidi.dll"
            "${VCPKG_BIN_DIR}/opnmidi.dll"
            "${VCPKG_BIN_DIR}/nfd.dll"
            "${VCPKG_BIN_DIR}/openxr_loader.dll"
            "${VCPKG_BIN_DIR}/boost_atomic-vc144-mt-x64-1_85.dll"
            "${VCPKG_BIN_DIR}/boost_filesystem-vc144-mt-x64-1_85.dll"
            "${VCPKG_BIN_DIR}/boost_system-vc144-mt-x64-1_85.dll"
            "${VCPKG_BIN_DIR}/mt32emu-2.dll"
            "${VCPKG_BIN_DIR}/jsoncpp.dll"
            "${VCPKG_BIN_DIR}/poly2tri.dll"
            "${VCPKG_BIN_DIR}/libminizip.dll"
            "${VCPKG_BIN_DIR}/libz.dll"
            "${VCPKG_BIN_DIR}/fmt.dll"
            "${VCPKG_BIN_DIR}/pugixml.dll"
            "${VCPKG_BIN_DIR}/kubazip.dll"
        )
        
        message(STATUS "VCPKG DLLs: ${VCPKG_DLLS}")
        install(FILES ${VCPKG_DLLS} DESTINATION ".")
    else()
        message(WARNING "VCPKG_INSTALLED_DIR n'est pas défini. Impossible de localiser les DLLs VCPKG automatiquement.")
    endif()
endif()
