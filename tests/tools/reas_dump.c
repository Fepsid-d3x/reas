// reas_dump <file.reas> <gl33|vulkan|hlsl> <output-prefix>
//
// Translates a shader and writes <prefix>.vert.<ext> and <prefix>.frag.<ext> (glsl or hlsl).
// Used by the glslang validation tests; handy on its own to look at what REAS generates.
#include "reas.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f)
    {
        fprintf(stderr, "cannot write %s\n", path);
        return 0;
    }
    fputs(text ? text : "", f);
    fclose(f);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 4)
    {
        fprintf(stderr, "usage: %s <file.reas> <gl33|vulkan|hlsl> <output-prefix>\n", argv[0]);
        return 2;
    }

    reas_target_t target;
    const char *ext = "glsl";
    if (strcmp(argv[2], "gl33") == 0)
        target = REAS_TARGET_OPENGL33;
    else if (strcmp(argv[2], "vulkan") == 0)
        target = REAS_TARGET_VULKAN;
    else if (strcmp(argv[2], "hlsl") == 0)
    {
        target = REAS_TARGET_HLSL;
        ext = "hlsl";
    }
    else
    {
        fprintf(stderr, "unknown target '%s'\n", argv[2]);
        return 2;
    }

    reas_result_t r = reas_translate_file(argv[1], target);
    if (!r.ok)
    {
        fprintf(
            stderr, "%s: translation failed: %s\n", argv[1], r.error ? r.error : "(no message)");
        reas_result_free(&r);
        return 1;
    }

    char path[1024];
    int ok = 1;
    snprintf(path, sizeof(path), "%s.vert.%s", argv[3], ext);
    ok &= write_file(path, r.vertex.source);
    snprintf(path, sizeof(path), "%s.frag.%s", argv[3], ext);
    ok &= write_file(path, r.fragment.source);

    reas_result_free(&r);
    return ok ? 0 : 1;
}
