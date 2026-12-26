#ifndef REAS_AST_H
#define REAS_AST_H

#include <stdbool.h>
#include <stddef.h>

typedef struct reas_var
{
    char *qualifier;
    char *type;
    char *name;
    char *array_size;
    bool is_flat;
    int location;
    int binding;
    int explicit_set;
    int explicit_binding;
} reas_var_t;

typedef struct reas_ubo_field
{
    char *type;
    char *name;
} reas_ubo_field_t;

typedef struct reas_ubo_block
{
    char *block_name;
    char *inst_name;
    char *layout_qual;
    reas_ubo_field_t *fields;
    size_t field_count;
    size_t field_cap;
    int explicit_set;
    int explicit_binding;
} reas_ubo_block_t;

typedef struct reas_stage_ast
{
    reas_var_t *vars;
    size_t var_count;
    size_t var_cap;

    reas_ubo_block_t *ubos;
    size_t ubo_count;
    size_t ubo_cap;

    char *body;
    char *raw_code;
    bool present;
} reas_stage_ast_t;

typedef struct reas_shader_ast
{
    char *name;
    reas_stage_ast_t vertex;
    reas_stage_ast_t fragment;
    char *parse_error;
} reas_shader_ast_t;

void reas_shader_ast_init(reas_shader_ast_t *ast);
void reas_shader_ast_free(reas_shader_ast_t *ast);

void reas_var_free(reas_var_t *v);

bool reas_is_known_glsl_type(const char *t);
bool reas_is_sampler_type(const char *t);
int reas_location_slots_for(const char *type);
size_t reas_glsl_scalar_pc_size(const char *type);

const char *reas_glsl_sampler_to_hlsl(const char *glsl_type);
const char *reas_glsl_type_to_hlsl(const char *glsl_type);

reas_shader_ast_t reas_parse(const char *src);

bool reas_parse_variable_decl(const char *line, reas_var_t *out);

#endif