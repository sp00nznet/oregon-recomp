# The Oregon Trail Deluxe (MECC, DOS, 1992), statically recompiled.
#
# Run `py tools/lift.py` first (your own copy in game/); the lifted C
# goes to work/ot/gen and is never committed. Needs pcrecomp main.
#
#   cmake -B build -A Win32 -DPCRECOMP_HOME=../pcrecomp
#   cmake --build build --config Release --target oregon
cmake_minimum_required(VERSION 3.20)
project(oregon C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
option(OT_TRACE "record lifted calls (slow)" OFF)

set(PCRECOMP_HOME "$ENV{PCRECOMP_HOME}" CACHE PATH "pcrecomp checkout")
if(NOT PCRECOMP_HOME)
    get_filename_component(PCRECOMP_HOME "${CMAKE_SOURCE_DIR}/../pcrecomp" ABSOLUTE)
endif()
if(NOT EXISTS "${PCRECOMP_HOME}/runtime/recomp16/codeblob.h")
    message(FATAL_ERROR "pcrecomp not found: set PCRECOMP_HOME to a checkout of https://github.com/sp00nznet/pcrecomp")
endif()
include("${PCRECOMP_HOME}/cmake/pcrecomp_present.cmake")

if(MSVC)
    # What the lifted code is tested with. Both languages: a Visual Studio project takes the
    # C++ flags for a target that has any C++ in it.
    string(REPLACE "/O2" "/O1" CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")
    string(REPLACE "/O2" "/O1" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
    add_compile_options(/W1 /wd4996 /wd4244 /wd4146 /wd4102 /wd4101 /wd4267 /wd4018 /wd4305 /bigobj)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
    add_link_options(/STACK:67108864)   # lifted call chains are deep
else()
    add_compile_options(-w -fwrapv -fno-strict-aliasing)   # 16-bit arithmetic wraps, and the lifted C aliases freely
endif()

add_library(ymfm STATIC
    third_party/ymfm/ymfm_opl.cpp third_party/ymfm/ymfm_adpcm.cpp third_party/ymfm/ymfm_pcm.cpp)
target_include_directories(ymfm PUBLIC third_party/ymfm)

if(EXISTS "${CMAKE_SOURCE_DIR}/work/ot/gen/files.cmake")
    include(work/ot/gen/files.cmake)
    add_executable(oregon src/main.c src/machine.c src/dos.c src/vga.c src/audio.c src/host.c src/sharp.c src/smooth.c src/opl.cpp
                   ${lifted})
    target_include_directories(oregon PRIVATE src "${PCRECOMP_HOME}/runtime")
    target_link_libraries(oregon PRIVATE ymfm winmm)
    pcrecomp_present(oregon)
    if(OT_TRACE)
        target_compile_definitions(oregon PRIVATE RECOMP_TRACE OT_DEBUG)
        target_compile_options(oregon PRIVATE /Zi /Oy- $<$<C_COMPILER_ID:Clang>:/clang:-fno-omit-frame-pointer>)
        target_link_options(oregon PRIVATE /DEBUG /PDBALTPATH:%_PDB%)
    endif()
else()
    message(STATUS "no lifted code in work/ -- run tools/lift.py")
endif()

# The hardware models on their own, no game data needed: what CI runs.
add_executable(selftest tests/selftest.c src/vga.c src/sharp.c src/smooth.c src/audio.c src/opl.cpp)
target_include_directories(selftest PRIVATE src "${PCRECOMP_HOME}/runtime")
target_link_libraries(selftest PRIVATE ymfm)
