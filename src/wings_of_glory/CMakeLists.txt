file(GLOB LIBRARY_SOURCES "*.cpp")
file(GLOB LIBRARY_HEADERS "*.h")


add_library(wings_of_glory STATIC ${LIBRARY_SOURCES} ${LIBRARY_HEADERS})

target_include_directories(wings_of_glory PUBLIC ${SDL2_INCLUDE_DIRS})
target_include_directories(wings_of_glory PUBLIC ${OPENGL_INCLUDE_DIR})
target_link_libraries(wings_of_glory PRIVATE $<IF:$<TARGET_EXISTS:SDL2_mixer_ext::SDL2_mixer_ext>,SDL2_mixer_ext::SDL2_mixer_ext,SDL2_mixer_ext::SDL2_mixer_ext_Static>)
target_include_directories(wings_of_glory PUBLIC ${LIBRARY_INCLUDES})
target_link_libraries(wings_of_glory PUBLIC ${LIBRARY_LINKS})