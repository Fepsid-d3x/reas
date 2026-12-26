# Translates one .reas shader and feeds both generated stages to glslangValidator.
#
#   cmake -DDUMP=<reas_dump> -DVALIDATOR=<glslangValidator> -DSHADER=<file.reas>
#         -DREAS_TARGET=<gl33|vulkan|hlsl> -DWORKDIR=<dir> -P validate_shader.cmake

file(MAKE_DIRECTORY "${WORKDIR}")
get_filename_component(name "${SHADER}" NAME_WE)
set(prefix "${WORKDIR}/${name}.${REAS_TARGET}")

execute_process(COMMAND "${DUMP}" "${SHADER}" "${REAS_TARGET}" "${prefix}"
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "reas_dump failed (${rc}) for ${SHADER} / ${REAS_TARGET}\n${out}${err}")
endif()

if(REAS_TARGET STREQUAL "gl33")
    set(ext glsl)
    set(flags "")                  # OpenGL semantics, #version 330 core
elseif(REAS_TARGET STREQUAL "vulkan")
    set(ext glsl)
    set(flags -V)                  # Vulkan semantics, SPIR-V
else()
    set(ext hlsl)
    set(flags -V -D -e main)       # HLSL front-end, SPIR-V
endif()

foreach(stage vert frag)
    set(file "${prefix}.${stage}.${ext}")
    set(args ${flags} -S ${stage} "${file}")
    if(NOT REAS_TARGET STREQUAL "gl33")
        list(APPEND args -o "${prefix}.${stage}.spv")
    endif()

    execute_process(COMMAND "${VALIDATOR}" ${args}
                    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
        file(READ "${file}" generated)
        message(FATAL_ERROR
            "glslangValidator rejected ${stage} of ${SHADER} (${REAS_TARGET}):\n${out}${err}\n"
            "---- generated ${file} ----\n${generated}")
    endif()
endforeach()
