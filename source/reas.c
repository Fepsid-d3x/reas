#include "../reas.h"
#include "../reas_str.h"
#include "../reas_ast.h"
#include "../reas_codegen.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

const char *reas_target_name(reas_target_t target)
{
    switch (target)
    {
    case REAS_TARGET_OPENGL33:
        return "OpenGL 3.3 (GLSL 330 core)";
    case REAS_TARGET_VULKAN:
        return "Vulkan (GLSL 450)";
    case REAS_TARGET_HLSL:
        return "DirectX (HLSL 5.0)";
    }
    return "Unknown";
}

void reas_stage_free(reas_stage_t *stage)
{
    if (!stage)
        return;
    free(stage->source);
    free(stage->error);
    memset(stage, 0, sizeof(*stage));
}

void reas_result_free(reas_result_t *res)
{
    if (!res)
        return;
    reas_stage_free(&res->vertex);
    reas_stage_free(&res->fragment);
    free(res->name);
    free(res->error);
    memset(res, 0, sizeof(*res));
}

void reas_all_targets_free(reas_all_targets_t *all)
{
    if (!all)
        return;
    reas_result_free(&all->gl33);
    reas_result_free(&all->vulkan);
    reas_result_free(&all->hlsl);
}

reas_result_t reas_translate_source(const char *source, reas_target_t target)
{
    reas_result_t result;
    memset(&result, 0, sizeof(result));

    if (!source || !*source)
    {
        result.error = reas_strdup("Empty source passed to reas_translate_source");
        result.ok = false;
        return result;
    }

    reas_shader_ast_t ast = reas_parse(source);
    result = reas_compile(&ast, target);
    reas_shader_ast_free(&ast);
    return result;
}

reas_result_t reas_translate_file(const char *path, reas_target_t target)
{
    reas_result_t result;
    memset(&result, 0, sizeof(result));

    char *content = reas_load_file(path);
    if (!content)
    {
        char err[256];
        snprintf(err, sizeof(err), "Could not read file: %s", path ? path : "(null)");
        result.error = reas_strdup(err);
        result.ok = false;
        return result;
    }

    result = reas_translate_source(content, target);
    free(content);
    return result;
}

reas_all_targets_t reas_translate_all(const char *source)
{
    reas_all_targets_t all;
    memset(&all, 0, sizeof(all));

    if (!source || !*source)
    {
        all.gl33.error = reas_strdup("Empty source");
        all.vulkan.error = reas_strdup("Empty source");
        all.hlsl.error = reas_strdup("Empty source");
        return all;
    }

    reas_shader_ast_t ast = reas_parse(source);
    all.gl33 = reas_compile(&ast, REAS_TARGET_OPENGL33);
    all.vulkan = reas_compile(&ast, REAS_TARGET_VULKAN);
    all.hlsl = reas_compile(&ast, REAS_TARGET_HLSL);
    reas_shader_ast_free(&ast);

    return all;
}