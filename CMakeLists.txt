cmake_minimum_required(VERSION 3.16)

project(reas
    DESCRIPTION "REAS - auto-translation of shaders: GLSL 3.30 / GLSL 4.50 (Vulkan) / HLSL 5.0"
    LANGUAGES C)

include(GNUInstallDirs)

# ---------------------------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------------------------

option(REAS_BUILD_SHARED
       "Build a shared library (.so / .dylib / .dll) instead of a static one (.a / .lib)" OFF)
option(REAS_BUILD_TESTS "Build the doctest test-suite (needs a C++17 compiler)" OFF)
option(REAS_ENABLE_SANITIZERS "Build with AddressSanitizer and UBSan (GCC / Clang, not MinGW)" OFF)
option(REAS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(REAS_INSTALL "Generate install rules" ON)
option(REAS_ALLOW_CL_EXE "Let the build try MSVC cl.exe even though it is known not to work" OFF)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(REAS_IS_TOP_LEVEL ON)
else()
    set(REAS_IS_TOP_LEVEL OFF)
endif()

if(REAS_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------------------------
# Platform and compiler
# ---------------------------------------------------------------------------------------------

if(WIN32)
    set(REAS_PLATFORM "Windows")
elseif(APPLE)
    set(REAS_PLATFORM "macOS")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(REAS_PLATFORM "Linux")
else()
    set(REAS_PLATFORM "${CMAKE_SYSTEM_NAME}")
endif()

# True for clang-cl and cl.exe: the compiler that takes /W3 style options.
set(REAS_MSVC_STYLE OFF)
if(MSVC)
    set(REAS_MSVC_STYLE ON)
endif()

# reas_codegen.c uses GNU statement expressions ({ ... }), which plain cl.exe does not support.
# GCC, Clang, MinGW-w64 and clang-cl do.
if(CMAKE_C_COMPILER_ID STREQUAL "MSVC" AND NOT REAS_ALLOW_CL_EXE)
    message(FATAL_ERROR
        "REAS uses GNU statement expressions and cannot be built with cl.exe.\n"
        "Use MinGW-w64 (gcc) or clang-cl instead, for example:\n"
        "  cmake -B build -G Ninja -DCMAKE_C_COMPILER=clang-cl\n"
        "  cmake -B build -G \"MinGW Makefiles\"\n"
        "Pass -DREAS_ALLOW_CL_EXE=ON to try cl.exe anyway.")
endif()

if(REAS_ENABLE_SANITIZERS AND (MINGW OR REAS_MSVC_STYLE))
    message(FATAL_ERROR "REAS_ENABLE_SANITIZERS is only supported with GCC / Clang on Linux and macOS.")
endif()

# All binaries of the build tree end up together, so a shared library sits next to the tests
# (this is what lets reas.dll be found on Windows without touching PATH).
if(REAS_IS_TOP_LEVEL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
endif()

# ---------------------------------------------------------------------------------------------
# The library
# ---------------------------------------------------------------------------------------------

set(REAS_SOURCES
    source/reas.c
    source/reas_ast.c
    source/reas_codegen.c
    source/reas_str.c)

set(REAS_HEADERS
    reas.h
    reas_ast.h
    reas_codegen.h
    reas_str.h)

if(REAS_BUILD_SHARED)
    add_library(reas SHARED ${REAS_SOURCES} ${REAS_HEADERS})
else()
    add_library(reas STATIC ${REAS_SOURCES} ${REAS_HEADERS})
endif()
add_library(reas::reas ALIAS reas)

target_include_directories(reas PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/reas>)

set_target_properties(reas PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
    # a static libreas.a can then be linked into a shared object as well
    POSITION_INDEPENDENT_CODE ON)

if(WIN32 AND REAS_BUILD_SHARED)
    set_target_properties(reas PROPERTIES
        # the headers carry no dllexport markers, so export every symbol of the .obj files
        WINDOWS_EXPORT_ALL_SYMBOLS ON
        # reas.dll on every Windows toolchain (MinGW would otherwise name it libreas.dll)
        PREFIX "")
endif()

if(MINGW)
    # keep the DLL free of libgcc_s_*.dll
    target_link_options(reas PRIVATE -static-libgcc)
endif()

# ---------------------------------------------------------------------------------------------
# Warnings and sanitizers
# ---------------------------------------------------------------------------------------------

function(reas_configure_target target)
    if(REAS_MSVC_STYLE)
        target_compile_options(${target} PRIVATE /W3)
        if(REAS_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
        if(REAS_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()

    if(REAS_ENABLE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()

reas_configure_target(reas)

# ---------------------------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------------------------

if(REAS_BUILD_TESTS)
    enable_language(CXX)
    enable_testing()

    find_package(Threads REQUIRED)

    add_executable(reas_tests
        tests/test_main.cxx
        tests/test_common.cxx
        tests/test_api.cxx
        tests/test_ast_utils.cxx
        tests/test_str.cxx
        tests/test_parser.cxx
        tests/test_opengl33.cxx
        tests/test_vulkan.cxx
        tests/test_hlsl.cxx
        tests/test_regressions.cxx)

    set_target_properties(reas_tests PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF)

    target_include_directories(reas_tests PRIVATE tests)
    target_compile_definitions(reas_tests PRIVATE
        REAS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/shaders")
    target_link_libraries(reas_tests PRIVATE reas Threads::Threads)

    if(MINGW)
        # runnable without libstdc++-6.dll / libwinpthread-1.dll next to it
        target_link_options(reas_tests PRIVATE -static)
    endif()

    reas_configure_target(reas_tests)

    # Optional: if glslangValidator is installed, every tests/shaders/*.reas is translated for each
    # target and the generated source is validated (GLSL 330, Vulkan GLSL 450, HLSL).
    find_program(REAS_GLSLANG_VALIDATOR NAMES glslangValidator glslang)
    if(REAS_GLSLANG_VALIDATOR AND NOT CMAKE_CROSSCOMPILING)
        add_executable(reas_dump tests/tools/reas_dump.c)
        target_link_libraries(reas_dump PRIVATE reas)
        set_target_properties(reas_dump PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
        reas_configure_target(reas_dump)

        file(GLOB REAS_TEST_SHADERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/shaders/*.reas")
        foreach(shader_file ${REAS_TEST_SHADERS})
            get_filename_component(shader_name "${shader_file}" NAME_WE)
            foreach(reas_target gl33 vulkan hlsl)
                add_test(NAME reas.glslang.${shader_name}.${reas_target}
                    COMMAND ${CMAKE_COMMAND}
                        -DDUMP=$<TARGET_FILE:reas_dump>
                        -DVALIDATOR=${REAS_GLSLANG_VALIDATOR}
                        -DSHADER=${shader_file}
                        -DREAS_TARGET=${reas_target}
                        -DWORKDIR=${CMAKE_CURRENT_BINARY_DIR}/validate
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/validate_shader.cmake")
            endforeach()
        endforeach()
        message(STATUS "REAS: glslangValidator found, generated shaders will be validated")
    else()
        message(STATUS "REAS: glslangValidator not found, skipping validation of generated shaders")
    endif()

    # One ctest entry for everything, plus one per area for quick filtering.
    add_test(NAME reas COMMAND reas_tests)
    foreach(suite api ast-utils str parser opengl33 vulkan hlsl regressions)
        add_test(NAME reas.${suite} COMMAND reas_tests --test-suite=${suite})
    endforeach()
endif()

# ---------------------------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------------------------

if(REAS_INSTALL)
    install(TARGETS reas
        EXPORT reasTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

    install(FILES ${REAS_HEADERS} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/reas)

    # find_package(reas CONFIG REQUIRED)  ->  target_link_libraries(app PRIVATE reas::reas)
    install(EXPORT reasTargets
        FILE reasConfig.cmake
        NAMESPACE reas::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/reas)
endif()

# ---------------------------------------------------------------------------------------------
# Summary
# ---------------------------------------------------------------------------------------------

if(REAS_BUILD_SHARED)
    set(REAS_LIB_KIND "shared")
else()
    set(REAS_LIB_KIND "static")
endif()

message(STATUS "REAS: platform ${REAS_PLATFORM}, compiler ${CMAKE_C_COMPILER_ID}, ${REAS_LIB_KIND} library")
message(STATUS "REAS: tests ${REAS_BUILD_TESTS}, sanitizers ${REAS_ENABLE_SANITIZERS}")
