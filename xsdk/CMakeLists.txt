# FBANextPlus for xSDK (https://github.com/xenosworks/xsdk). Build it with xsdk/build.sh.
cmake_minimum_required(VERSION 3.25)
project(FBANextPlus VERSION 0.3 LANGUAGES C CXX)	# the one the menu and the log show

include(core.cmake)

# The GPU and sound, away from the core's flags.
add_library(fba_video STATIC video.c sound.c)
set_target_properties(fba_video PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_compile_options(fba_video PRIVATE -Wall -Wextra)
# Writes fba_video_shaders.h, with game_vert and game_frag.
xsdk_add_shaders(fba_video game.vert game.frag)

# The menu's fonts and logo, as skin.cpp draws them.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(SKIN_FILE "${CMAKE_CURRENT_BINARY_DIR}/skin.bin")
file(GLOB SKIN_SOURCES fonts/*.ttf images/*.png)
add_custom_command(OUTPUT "${SKIN_FILE}"
	COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/make_skin.py" "${CMAKE_CURRENT_SOURCE_DIR}" "${SKIN_FILE}"
	DEPENDS make_skin.py ${SKIN_SOURCES} VERBATIM)
set_source_files_properties(skin_data.c PROPERTIES
	COMPILE_DEFINITIONS "SKIN_FILE=\"${SKIN_FILE}\"" OBJECT_DEPENDS "${SKIN_FILE}")

add_executable(FBANextPlus main.cpp frontend.cpp input.cpp menu.cpp screens.cpp png.cpp roms.cpp skin.cpp skin_data.c)
target_include_directories(FBANextPlus PRIVATE "${FBA_ROOT}/src/intf/cd")
target_link_libraries(FBANextPlus PRIVATE fba_core fba_zip fba_video)
set_source_files_properties(main.cpp screens.cpp PROPERTIES
	COMPILE_DEFINITIONS "FBANEXTPLUS_VERSION=\"${PROJECT_VERSION}\"")
xsdk_add_xex(FBANextPlus NAME "FBANextPlus" VERSION ${PROJECT_VERSION}.0.0)
