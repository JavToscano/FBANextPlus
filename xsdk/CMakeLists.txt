# FBANextPlus for xSDK (https://github.com/xenosworks/xsdk). Build it with xsdk/build.sh.
cmake_minimum_required(VERSION 3.25)
project(FBANextPlus VERSION 0.5 LANGUAGES C CXX)	# the one the menu and the log show

# HTTPS for the updates: libcurl on Mbed TLS, before the core's flags, which aren't theirs.
set(MBEDTLS_XENON_DIR "/mbedtls" CACHE PATH "mbedtls-xenon's checkout")
set(CURL_XENON_DIR "/curl" CACHE PATH "curl-xenon's checkout")
set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory("${MBEDTLS_XENON_DIR}" mbedtls EXCLUDE_FROM_ALL)
# curl takes mbedtls-xenon's own targets, which carry the configuration Mbed TLS is built with.
set(MBEDTLS_INCLUDE_DIR "${MBEDTLS_XENON_DIR}/include" CACHE PATH "")
set(MBEDTLS_LIBRARY mbedtls CACHE STRING "")
set(MBEDX509_LIBRARY mbedx509 CACHE STRING "")
set(MBEDCRYPTO_LIBRARY mbedcrypto CACHE STRING "")
set(CURL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
add_subdirectory("${CURL_XENON_DIR}" curl EXCLUDE_FROM_ALL)
# cJSON's two files, as curl-xenon carries them.
add_library(cjson STATIC "${CURL_XENON_DIR}/tests/xsdk/cjson/cJSON.c")
target_include_directories(cjson PUBLIC "${CURL_XENON_DIR}/tests/xsdk/cjson")

include(core.cmake)

# The GPU and sound, away from the core's flags.
# The menu's sounds, as arrays in menu_sounds.h.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(SOUNDS_HEADER "${CMAKE_CURRENT_BINARY_DIR}/menu_sounds.h")
file(GLOB SOUND_SOURCES sounds/*.wav)
add_custom_command(OUTPUT "${SOUNDS_HEADER}"
	COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/make_sounds.py" "${CMAKE_CURRENT_SOURCE_DIR}/sounds"
		"${SOUNDS_HEADER}"
	DEPENDS make_sounds.py ${SOUND_SOURCES} VERBATIM)

add_library(fba_video STATIC video.c sound.c menu_sound.c "${SOUNDS_HEADER}")
target_include_directories(fba_video PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
set_target_properties(fba_video PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_compile_options(fba_video PRIVATE -Wall -Wextra)
# Writes fba_video_shaders.h, with game_vert, game_frag and scale2x_frag.
xsdk_add_shaders(fba_video game.vert game.frag scale2x.frag)

# The menu's fonts and logo, as skin.cpp draws them.
set(SKIN_FILE "${CMAKE_CURRENT_BINARY_DIR}/skin.bin")
file(GLOB SKIN_SOURCES fonts/*.ttf images/*.png)
add_custom_command(OUTPUT "${SKIN_FILE}"
	COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/make_skin.py" "${CMAKE_CURRENT_SOURCE_DIR}" "${SKIN_FILE}"
	DEPENDS make_skin.py ${SKIN_SOURCES} VERBATIM)
set_source_files_properties(skin_data.c PROPERTIES
	COMPILE_DEFINITIONS "SKIN_FILE=\"${SKIN_FILE}\"" OBJECT_DEPENDS "${SKIN_FILE}")

# The languages built in, as arrays in lang_data.h.
set(LANG_HEADER "${CMAKE_CURRENT_BINARY_DIR}/lang_data.h")
file(GLOB LANG_SOURCES CONFIGURE_DEPENDS lang/*.txt)
add_custom_command(OUTPUT "${LANG_HEADER}"
	COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/make_lang.py" "${CMAKE_CURRENT_SOURCE_DIR}/lang"
		"${LANG_HEADER}"
	DEPENDS make_lang.py ${LANG_SOURCES} VERBATIM)
set_source_files_properties(lang.cpp PROPERTIES OBJECT_DEPENDS "${LANG_HEADER}")

add_executable(FBANextPlus main.cpp "${LANG_HEADER}" frontend.cpp input.cpp menu.cpp lang.cpp screens.cpp png.cpp roms.cpp skin.cpp skin_data.c states.cpp state_files.cpp game_options.cpp pause.cpp cheats.cpp update.cpp update_screen.cpp cacert_data.c)
target_include_directories(FBANextPlus PRIVATE "${FBA_ROOT}/src/intf/cd" "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(FBANextPlus PRIVATE fba_core fba_zip fba_video CURL::libcurl mbedtls cjson)
set(CACERT_FILE "${MBEDTLS_XENON_DIR}/programs/xsdk/cacert.pem")
set_source_files_properties(cacert_data.c PROPERTIES
	COMPILE_DEFINITIONS "CACERT_FILE=\"${CACERT_FILE}\"" OBJECT_DEPENDS "${CACERT_FILE}")
set_source_files_properties(main.cpp screens.cpp update_screen.cpp PROPERTIES
	COMPILE_DEFINITIONS "FBANEXTPLUS_VERSION=\"${PROJECT_VERSION}\"")
xsdk_add_xex(FBANextPlus NAME "FBANextPlus" VERSION ${PROJECT_VERSION}.0.0)
