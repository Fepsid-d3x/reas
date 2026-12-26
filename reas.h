#ifndef REAS_H
#define REAS_H

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdbool.h>
#include <stddef.h>

////////////////////////////////
// BSD 2-Clause License       //
//                            //
// Copyright (c) 2026, Fepsid //
//////////////////////////////////////////////////////////////////////////////
// reas.h - RabbitEngine Auto-translation of Shaders  (Pure C99/C11)        //
//                                                                          //
// translates .reas source files (or inline strings) into platform-native   //
// shader source for OpenGL 3.3, Vulkan/GLSL 4.50, and DirectX/HLSL 5.0     //
//////////////////////////////////////////////////////////////////////////////

typedef enum reas_target
{
    REAS_TARGET_OPENGL33 = 0, // GLSL 3.30 core - #version 330 core           //
    REAS_TARGET_VULKAN = 1,   // GLSL 4.50 - #version 450                     //
    REAS_TARGET_HLSL = 2      // HLSL 5.0 - cbuffer, register, SV_* semantics //
} reas_target_t;

typedef struct reas_stage
{
    char *source;
    bool ok;
    char *error;
}

reas_stage_t;

typedef struct reas_result
{
    reas_stage_t vertex;
    reas_stage_t fragment;
    bool ok;
    char *name;
    char *error;
} reas_result_t;

typedef struct reas_all_targets
{
    reas_result_t gl33;
    reas_result_t vulkan;
    reas_result_t hlsl;
} reas_all_targets_t;

reas_result_t reas_translate_source(const char *source, reas_target_t target);
reas_result_t reas_translate_file(const char *path, reas_target_t target);
reas_all_targets_t reas_translate_all(const char *source);
const char *reas_target_name(reas_target_t target);
void reas_stage_free(reas_stage_t *stage);
void reas_result_free(reas_result_t *res);
void reas_all_targets_free(reas_all_targets_t *all);

#ifdef __cplusplus
}
#endif

#endif