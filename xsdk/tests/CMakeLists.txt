# The test bench, for this machine or for big-endian PowerPC. Build it with run.sh.
cmake_minimum_required(VERSION 3.25)
project(FBANextPlusTests C CXX)

include(../core.cmake)
target_compile_definitions(fba_core PUBLIC MAX_PATH=260)
target_compile_options(fba_core PUBLIC "SHELL:-include stdint.h" -g1 -fno-omit-frame-pointer)

add_executable(bench bench.cpp memory.cpp ../frontend.cpp ../roms.cpp ../states.cpp)
target_include_directories(bench PRIVATE include .. "${FBA_ROOT}/src/intf/cd")
target_link_libraries(bench PRIVATE fba_core fba_zip)
# BurnMalloc(INT32) and _BurnFree(void *) go through memory.cpp, and files through bench.cpp.
target_link_options(bench PRIVATE -static -Wl,--wrap=_Z10BurnMalloci -Wl,--wrap=_Z9_BurnFreePv -Wl,--wrap=realloc
	-Wl,--wrap=fopen -Wl,--wrap=fopen64 -Wl,--wrap=opendir)

# The DAT of the games (../dat/make.sh).
add_executable(dat EXCLUDE_FROM_ALL ../dat/main.cpp "${FBA_ROOT}/src/burn/dat.cpp" ../frontend.cpp)
# Its own burner.h, ahead of the removed interface's.
target_include_directories(dat BEFORE PRIVATE ../dat)
target_include_directories(dat PRIVATE .. "${FBA_ROOT}/src/intf/cd")
target_link_libraries(dat PRIVATE fba_core fba_zip)
