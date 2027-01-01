# FBANextPlus for xSDK (https://github.com/xenosworks/xsdk). Build it with xsdk/build.sh.
cmake_minimum_required(VERSION 3.25)
project(FBANextPlus C CXX)

get_filename_component(FBA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
include(core_sources.cmake)
list(TRANSFORM FBA_CORE_SOURCES PREPEND "${FBA_ROOT}/")

set(FBA_INCLUDES
	burn burn/snd burn/devices burn/drv/capcom burn/drv/cave burn/drv/dataeast burn/drv/neogeo burn/drv/pre90s
	burn/drv/psikyo burn/drv/pst90s burn/drv/taito burn/drv/toaplan burner burner/xbox cpu cpu/arm7 cpu/c68k
	cpu/h6280 cpu/hd6309 cpu/i8039 cpu/konami cpu/m6502 cpu/m6800 cpu/m6805 cpu/m6809 cpu/m68k cpu/nec cpu/pic16c5x
	cpu/s2650 cpu/sh2 cpu/z80 dep/generated dep/libs/zlib)
list(TRANSFORM FBA_INCLUDES PREPEND "${FBA_ROOT}/src/")

add_library(fba_core STATIC ${FBA_CORE_SOURCES})
target_include_directories(fba_core PUBLIC compat ${FBA_INCLUDES})
target_compile_definitions(fba_core PUBLIC _XBOX NDEBUG USE_SPEEDHACKS NO_ASMCORE NO_COMBO NO_CHEATSEARCH
	WORDS_BIGENDIAN "INLINE=static inline" "MAME_INLINE=static inline")
target_compile_options(fba_core PUBLIC
	-include "${CMAKE_CURRENT_SOURCE_DIR}/compat/fba_compat.h"
	-UPPC            # GCC defines it for PowerPC; the core has registers by that name
	-fsigned-char    # as Visual C++ has it; GCC's PowerPC default is unsigned
	-fno-strict-aliasing -fwrapv
	$<$<COMPILE_LANGUAGE:C>:-std=gnu99>
	$<$<COMPILE_LANGUAGE:CXX>:-std=gnu++98>
	$<$<COMPILE_LANGUAGE:CXX>:-fpermissive>)
target_compile_options(fba_core PRIVATE -w)

# Neo Geo CD reads its disc through the frontend.
set_source_files_properties("${FBA_ROOT}/src/burn/drv/neogeo/neo_run.cpp" PROPERTIES
	INCLUDE_DIRECTORIES "${FBA_ROOT}/src/intf/cd")

# .zip files, for the ROMs.
file(GLOB ZLIB_SOURCES "${FBA_ROOT}/src/dep/libs/zlib/*.c")
add_library(fba_zip STATIC ${ZLIB_SOURCES} "${FBA_ROOT}/src/burner/unzip.c" "${FBA_ROOT}/src/burner/ioapi.c")
target_include_directories(fba_zip PRIVATE "${FBA_ROOT}/src/dep/libs/zlib")
target_compile_definitions(fba_zip PRIVATE NOUNCRYPT USE_FILE32API HAVE_UNISTD_H)
target_compile_options(fba_zip PRIVATE -std=gnu99 -w)

# The GPU and sound, away from the core's flags.
add_library(fba_video STATIC video.c sound.c)
set_target_properties(fba_video PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_compile_options(fba_video PRIVATE -Wall -Wextra)
# Writes fba_video_shaders.h, with game_vert and game_frag.
xsdk_add_shaders(fba_video game.vert game.frag)

# FBANext's skin: its images and fonts, as skin.cpp draws them.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(SKIN_FOLDER "${FBA_ROOT}/src/intf/Skin")
set(SKIN_FILE "${CMAKE_CURRENT_BINARY_DIR}/skin.bin")
file(GLOB SKIN_SOURCES "${SKIN_FOLDER}/*.png" "${SKIN_FOLDER}/*.ttf")
add_custom_command(OUTPUT "${SKIN_FILE}"
	COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/make_skin.py" "${SKIN_FOLDER}" "${SKIN_FILE}"
	DEPENDS make_skin.py ${SKIN_SOURCES} VERBATIM)
set_source_files_properties(skin_data.c PROPERTIES
	COMPILE_DEFINITIONS "SKIN_FILE=\"${SKIN_FILE}\"" OBJECT_DEPENDS "${SKIN_FILE}")

add_executable(FBANextPlus main.cpp frontend.cpp input.cpp menu.cpp png.cpp roms.cpp skin.cpp skin_data.c)
target_include_directories(FBANextPlus PRIVATE "${FBA_ROOT}/src/intf/cd")
target_link_libraries(FBANextPlus PRIVATE fba_core fba_zip fba_video)
xsdk_add_xex(FBANextPlus NAME "FBANextPlus")
