#ifndef REAS_CODEGEN_H
#define REAS_CODEGEN_H

#include "reas.h"
#include "reas_ast.h"

reas_stage_t reas_gen_opengl33_vertex(const reas_shader_ast_t *ast);
reas_stage_t reas_gen_opengl33_fragment(const reas_shader_ast_t *ast);

reas_stage_t reas_gen_vulkan_vertex(const reas_shader_ast_t *ast);
reas_stage_t reas_gen_vulkan_fragment(const reas_shader_ast_t *ast);

reas_stage_t reas_gen_hlsl_vertex(const reas_shader_ast_t *ast);
reas_stage_t reas_gen_hlsl_fragment(const reas_shader_ast_t *ast);

reas_result_t reas_compile(const reas_shader_ast_t *ast, reas_target_t target);

#endif