# Cross-compiling for Windows from Linux / macOS with MinGW-w64.
#
#   cmake -B build/mingw -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64.cmake
#   cmake -B build/mingw -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64.cmake -DREAS_BUILD_SHARED=ON
#
# 32-bit Windows: -DREAS_MINGW_TRIPLET=i686-w64-mingw32
# Debian / Ubuntu packages: gcc-mingw-w64-x86-64 g++-mingw-w64-x86-64 (and the i686 pair).

set(CMAKE_SYSTEM_NAME Windows)

if(NOT REAS_MINGW_TRIPLET)
    set(REAS_MINGW_TRIPLET x86_64-w64-mingw32)
endif()

if(REAS_MINGW_TRIPLET MATCHES "^i[3-6]86")
    set(CMAKE_SYSTEM_PROCESSOR x86)
else()
    set(CMAKE_SYSTEM_PROCESSOR x86_64)
endif()

set(CMAKE_C_COMPILER   ${REAS_MINGW_TRIPLET}-gcc)
set(CMAKE_CXX_COMPILER ${REAS_MINGW_TRIPLET}-g++)
set(CMAKE_RC_COMPILER  ${REAS_MINGW_TRIPLET}-windres)

# Never pick up Linux libraries or headers; programs (the compiler itself) come from the host.
set(CMAKE_FIND_ROOT_PATH /usr/${REAS_MINGW_TRIPLET})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# If Wine is installed, `ctest` can run the Windows test binary.
find_program(REAS_WINE NAMES wine64 wine)
if(REAS_WINE)
    set(CMAKE_CROSSCOMPILING_EMULATOR ${REAS_WINE})
endif()
