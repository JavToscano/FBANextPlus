# The emulation core and its .zip reader, for the program and the test bench.
get_filename_component(FBA_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${CMAKE_CURRENT_LIST_DIR}/core_sources.cmake")
list(TRANSFORM FBA_CORE_SOURCES PREPEND "${FBA_ROOT}/")

set(FBA_INCLUDES
	burn burn/snd burn/devices burn/drv/capcom burn/drv/cave burn/drv/dataeast burn/drv/neogeo burn/drv/pre90s
	burn/drv/psikyo burn/drv/pst90s burn/drv/taito burn/drv/toaplan burner burner/xbox cpu cpu/arm7 cpu/c68k
	cpu/h6280 cpu/hd6309 cpu/i8039 cpu/konami cpu/m6502 cpu/m6800 cpu/m6805 cpu/m6809 cpu/m68k cpu/nec cpu/pic16c5x
	cpu/s2650 cpu/sh2 cpu/z80 dep/generated dep/libs/zlib)
list(TRANSFORM FBA_INCLUDES PREPEND "${FBA_ROOT}/src/")

add_library(fba_core STATIC ${FBA_CORE_SOURCES})
target_include_directories(fba_core PUBLIC "${CMAKE_CURRENT_LIST_DIR}/compat" ${FBA_INCLUDES})
if(CMAKE_C_BYTE_ORDER STREQUAL "LITTLE_ENDIAN")	# only the test bench's reference
	set(FBA_BYTE_ORDER LSB_FIRST)
else()
	set(FBA_BYTE_ORDER _XBOX WORDS_BIGENDIAN)
endif()
target_compile_definitions(fba_core PUBLIC ${FBA_BYTE_ORDER} NDEBUG USE_SPEEDHACKS NO_ASMCORE NO_COMBO NO_CHEATSEARCH
	"INLINE=static inline" "MAME_INLINE=static inline")
target_compile_options(fba_core PUBLIC
	-include "${CMAKE_CURRENT_LIST_DIR}/compat/fba_compat.h"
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
