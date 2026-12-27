#include "../reas_ast.h"
#include "../reas_str.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

void reas_shader_ast_init(reas_shader_ast_t *ast)
{
    memset(ast, 0, sizeof(*ast));
}

void reas_var_free(reas_var_t *v)
{
    free(v->qualifier);
    free(v->type);
    free(v->name);
    free(v->array_size);
}

static void reas_ubo_block_free(reas_ubo_block_t *u)
{
    free(u->block_name);
    free(u->inst_name);
    free(u->layout_qual);
    for (size_t i = 0; i < u->field_count; ++i)
    {
        free(u->fields[i].type);
        free(u->fields[i].name);
    }
    free(u->fields);
}

static void reas_stage_ast_free(reas_stage_ast_t *st)
{
    for (size_t i = 0; i < st->var_count; ++i)
    {
        reas_var_free(&st->vars[i]);
    }
    free(st->vars);
    for (size_t i = 0; i < st->ubo_count; ++i)
    {
        reas_ubo_block_free(&st->ubos[i]);
    }
    free(st->ubos);
    free(st->body);
    free(st->raw_code);
}

void reas_shader_ast_free(reas_shader_ast_t *ast)
{
    free(ast->name);
    reas_stage_ast_free(&ast->vertex);
    reas_stage_ast_free(&ast->fragment);
    free(ast->parse_error);
    memset(ast, 0, sizeof(*ast));
}

bool reas_is_known_glsl_type(const char *t)
{
    if (!t)
        return false;
    static const char *known[] = {"float",
                                  "int",
                                  "uint",
                                  "bool",
                                  "vec2",
                                  "vec3",
                                  "vec4",
                                  "ivec2",
                                  "ivec3",
                                  "ivec4",
                                  "uvec2",
                                  "uvec3",
                                  "uvec4",
                                  "bvec2",
                                  "bvec3",
                                  "bvec4",
                                  "mat2",
                                  "mat3",
                                  "mat4",
                                  "mat2x2",
                                  "mat2x3",
                                  "mat2x4",
                                  "mat3x2",
                                  "mat3x3",
                                  "mat3x4",
                                  "mat4x2",
                                  "mat4x3",
                                  "mat4x4",
                                  "sampler2D",
                                  "sampler2DArray",
                                  "samplerCube",
                                  "sampler2DShadow",
                                  "samplerCubeArray",
                                  "sampler3D",
                                  "sampler2DMS",
                                  "usampler2D",
                                  "isampler2D",
                                  "double",
                                  "dvec2",
                                  "dvec3",
                                  "dvec4",
                                  NULL};
    for (int i = 0; known[i]; ++i)
    {
        if (strcmp(t, known[i]) == 0)
            return true;
    }
    return false;
}

bool reas_is_sampler_type(const char *t)
{
    if (!t)
        return false;
    return reas_starts_with(t, "sampler") || reas_starts_with(t, "usampler") ||
           reas_starts_with(t, "isampler");
}

int reas_location_slots_for(const char *type)
{
    if (!type)
        return 1;
    if (strcmp(type, "mat2") == 0 || strcmp(type, "mat2x2") == 0 || strcmp(type, "mat2x3") == 0 ||
        strcmp(type, "mat2x4") == 0)
        return 2;
    if (strcmp(type, "mat3") == 0 || strcmp(type, "mat3x2") == 0 || strcmp(type, "mat3x3") == 0 ||
        strcmp(type, "mat3x4") == 0)
        return 3;
    if (strcmp(type, "mat4") == 0 || strcmp(type, "mat4x2") == 0 || strcmp(type, "mat4x3") == 0 ||
        strcmp(type, "mat4x4") == 0)
        return 4;
    return 1;
}

size_t reas_glsl_scalar_pc_size(const char *type)
{
    if (!type)
        return 16;
    if (strcmp(type, "float") == 0 || strcmp(type, "int") == 0 || strcmp(type, "uint") == 0 ||
        strcmp(type, "bool") == 0)
        return 4;
    if (strcmp(type, "vec2") == 0 || strcmp(type, "ivec2") == 0 || strcmp(type, "uvec2") == 0)
        return 8;
    if (strcmp(type, "vec3") == 0 || strcmp(type, "ivec3") == 0 || strcmp(type, "uvec3") == 0)
        return 16;
    if (strcmp(type, "vec4") == 0 || strcmp(type, "ivec4") == 0 || strcmp(type, "uvec4") == 0)
        return 16;
    if (strcmp(type, "mat2") == 0)
        return 32;
    if (strcmp(type, "mat3") == 0)
        return 48;
    if (strcmp(type, "mat4") == 0)
        return 64;
    return 16;
}

static const char *integer_texture(bool is_unsigned, const char *base)
{
#define REAS_INT_TEX(name)                                                                         \
    if (strcmp(base, #name) == 0)                                                                  \
        return is_unsigned ? #name "<uint4>" : #name "<int4>";
    REAS_INT_TEX(Texture2D)
    REAS_INT_TEX(Texture2DArray)
    REAS_INT_TEX(Texture3D)
    REAS_INT_TEX(TextureCube)
    REAS_INT_TEX(TextureCubeArray)
#undef REAS_INT_TEX
    return base;
}

const char *reas_glsl_sampler_to_hlsl(const char *glsl_type)
{
    if (!glsl_type)
        return "Texture2D";
    if ((glsl_type[0] == 'u' || glsl_type[0] == 'i') && reas_starts_with(glsl_type + 1, "sampler"))
        return integer_texture(glsl_type[0] == 'u', reas_glsl_sampler_to_hlsl(glsl_type + 1));
    if (strcmp(glsl_type, "sampler2D") == 0)
        return "Texture2D";
    if (strcmp(glsl_type, "sampler2DArray") == 0)
        return "Texture2DArray";
    if (strcmp(glsl_type, "samplerCube") == 0)
        return "TextureCube";
    if (strcmp(glsl_type, "sampler2DShadow") == 0)
        return "Texture2D";
    if (strcmp(glsl_type, "samplerCubeArray") == 0)
        return "TextureCubeArray";
    if (strcmp(glsl_type, "sampler3D") == 0)
        return "Texture3D";
    return "Texture2D";
}

const char *reas_glsl_type_to_hlsl(const char *g)
{
    if (!g)
        return "";

    static const struct
    {
        const char *glsl;
        const char *hlsl;
    } k_types[] = {
        {"vec2", "float2"},   {"vec3", "float3"},   {"vec4", "float4"},   {"ivec2", "int2"},
        {"ivec3", "int3"},    {"ivec4", "int4"},    {"uvec2", "uint2"},   {"uvec3", "uint3"},
        {"uvec4", "uint4"},   {"bvec2", "bool2"},   {"bvec3", "bool3"},   {"bvec4", "bool4"},
        {"dvec2", "double2"}, {"dvec3", "double3"}, {"dvec4", "double4"}, {"mat2", "float2x2"},
        {"mat3", "float3x3"}, {"mat4", "float4x4"}, {"bool", "bool"},     {"double", "double"},
    };

    for (size_t i = 0; i < sizeof(k_types) / sizeof(k_types[0]); ++i)
    {
        if (strcmp(g, k_types[i].glsl) == 0)
            return k_types[i].hlsl;
    }

    if (strlen(g) == 6 && strncmp(g, "mat", 3) == 0 && g[3] >= '2' && g[3] <= '4' && g[4] == 'x' &&
        g[5] >= '2' && g[5] <= '4')
    {
        static const char *const k_mats[3][3] = {{"float2x2", "float2x3", "float2x4"},
                                                 {"float3x2", "float3x3", "float3x4"},
                                                 {"float4x2", "float4x3", "float4x4"}};
        return k_mats[g[3] - '2'][g[5] - '2'];
    }

    if (reas_is_sampler_type(g))
        return reas_glsl_sampler_to_hlsl(g);
    return g;
}

typedef enum token_kind
{
    TOK_IDENT,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_SEMICOLON,
    TOK_EQUALS,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_COMMA,
    TOK_LBRACKET,
    TOK_RBRACKET,
    TOK_NUMBER,
    TOK_OPERATOR,
    TOK_EOF
} token_kind_t;

typedef struct token
{
    token_kind_t kind;
    char *text;
    int line;
} token_t;

typedef struct tokenizer
{
    const char *cur;
    const char *end;
    int line;
} tokenizer_t;

static void tokenizer_init(tokenizer_t *tz, const char *src)
{
    tz->cur = src;
    tz->end = src + (src ? strlen(src) : 0);
    tz->line = 1;
}

static bool tokenizer_at_end(const tokenizer_t *tz)
{
    return tz->cur >= tz->end;
}

static void tokenizer_skip_whitespace_and_comments(tokenizer_t *tz)
{
    while (!tokenizer_at_end(tz))
    {
        if (*tz->cur == '\n')
        {
            tz->line++;
            tz->cur++;
            continue;
        }
        if (isspace((unsigned char)*tz->cur))
        {
            tz->cur++;
            continue;
        }
        if (tz->cur + 1 < tz->end && tz->cur[0] == '/' && tz->cur[1] == '/')
        {
            while (!tokenizer_at_end(tz) && *tz->cur != '\n')
                tz->cur++;
            continue;
        }
        if (tz->cur + 1 < tz->end && tz->cur[0] == '/' && tz->cur[1] == '*')
        {
            tz->cur += 2;
            while (!tokenizer_at_end(tz))
            {
                if (*tz->cur == '\n')
                    tz->line++;
                if (tz->cur + 1 < tz->end && tz->cur[0] == '*' && tz->cur[1] == '/')
                {
                    tz->cur += 2;
                    break;
                }
                tz->cur++;
            }
            continue;
        }
        break;
    }
}

static token_t tokenizer_next(tokenizer_t *tz)
{
    tokenizer_skip_whitespace_and_comments(tz);
    token_t t;
    memset(&t, 0, sizeof(t));
    t.line = tz->line;

    if (tokenizer_at_end(tz))
    {
        t.kind = TOK_EOF;
        t.text = reas_strdup("");
        return t;
    }

    char c = *tz->cur;
    if (c == '{')
    {
        tz->cur++;
        t.kind = TOK_LBRACE;
        t.text = reas_strdup("{");
        return t;
    }
    if (c == '}')
    {
        tz->cur++;
        t.kind = TOK_RBRACE;
        t.text = reas_strdup("}");
        return t;
    }
    if (c == ';')
    {
        tz->cur++;
        t.kind = TOK_SEMICOLON;
        t.text = reas_strdup(";");
        return t;
    }
    if (c == '=')
    {
        if (tz->cur + 1 < tz->end && tz->cur[1] == '=')
        {
            tz->cur += 2;
            t.kind = TOK_OPERATOR;
            t.text = reas_strdup("==");
            return t;
        }
        tz->cur++;
        t.kind = TOK_EQUALS;
        t.text = reas_strdup("=");
        return t;
    }
    if (c == '(')
    {
        tz->cur++;
        t.kind = TOK_LPAREN;
        t.text = reas_strdup("(");
        return t;
    }
    if (c == ')')
    {
        tz->cur++;
        t.kind = TOK_RPAREN;
        t.text = reas_strdup(")");
        return t;
    }
    if (c == ',')
    {
        tz->cur++;
        t.kind = TOK_COMMA;
        t.text = reas_strdup(",");
        return t;
    }
    if (c == '[')
    {
        tz->cur++;
        t.kind = TOK_LBRACKET;
        t.text = reas_strdup("[");
        return t;
    }
    if (c == ']')
    {
        tz->cur++;
        t.kind = TOK_RBRACKET;
        t.text = reas_strdup("]");
        return t;
    }

    static const char *ops2[] = {
        "+=", "-=", "*=", "/=", "!=", "<=", ">=", "->", "++", "--", "&&", "||", NULL};
    if (tz->cur + 1 < tz->end)
    {
        char buf[3] = {tz->cur[0], tz->cur[1], 0};
        for (int i = 0; ops2[i]; ++i)
        {
            if (strcmp(buf, ops2[i]) == 0)
            {
                tz->cur += 2;
                t.kind = TOK_OPERATOR;
                t.text = reas_strdup(buf);
                return t;
            }
        }
    }

    static const char *single_ops = "+-*/%<>!&|^~?.:#";
    if (strchr(single_ops, c))
    {
        tz->cur++;
        t.kind = TOK_OPERATOR;
        t.text = reas_strndup(&c, 1);
        return t;
    }

    if (isdigit((unsigned char)c) ||
        (c == '-' && tz->cur + 1 < tz->end && isdigit((unsigned char)tz->cur[1])))
    {
        const char *s = tz->cur;
        if (c == '-')
            tz->cur++;
        while (!tokenizer_at_end(tz) && (isalnum((unsigned char)*tz->cur) || *tz->cur == '.'))
            tz->cur++;
        t.kind = TOK_NUMBER;
        t.text = reas_strndup(s, tz->cur - s);
        return t;
    }

    if (isalpha((unsigned char)c) || c == '_')
    {
        const char *s = tz->cur;
        while (!tokenizer_at_end(tz) && (isalnum((unsigned char)*tz->cur) || *tz->cur == '_'))
            tz->cur++;
        t.kind = TOK_IDENT;
        t.text = reas_strndup(s, tz->cur - s);
        return t;
    }

    tz->cur++;
    t.kind = TOK_IDENT;
    t.text = reas_strndup(&c, 1);
    return t;
}

static char *tokenizer_collect_block(tokenizer_t *tz)
{
    reas_sb_t out;
    reas_sb_init(&out);
    int depth = 1;
    while (!tokenizer_at_end(tz) && depth > 0)
    {
        char c = *tz->cur;
        if (c == '\n')
        {
            tz->line++;
            reas_sb_append_c(&out, c);
            tz->cur++;
            continue;
        }
        if (c == '{')
        {
            depth++;
            reas_sb_append_c(&out, c);
            tz->cur++;
            continue;
        }
        if (c == '}')
        {
            depth--;
            if (depth > 0)
                reas_sb_append_c(&out, c);
            tz->cur++;
            continue;
        }
        if (tz->cur + 1 < tz->end && c == '/' && tz->cur[1] == '/')
        {
            while (!tokenizer_at_end(tz) && *tz->cur != '\n')
            {
                reas_sb_append_c(&out, *tz->cur++);
            }
            continue;
        }
        if (tz->cur + 1 < tz->end && c == '/' && tz->cur[1] == '*')
        {
            reas_sb_append_len(&out, "/*", 2);
            tz->cur += 2;
            while (!tokenizer_at_end(tz))
            {
                if (tz->cur + 1 < tz->end && tz->cur[0] == '*' && tz->cur[1] == '/')
                {
                    reas_sb_append_len(&out, "*/", 2);
                    tz->cur += 2;
                    break;
                }
                if (*tz->cur == '\n')
                    tz->line++;
                reas_sb_append_c(&out, *tz->cur);
                tz->cur++;
            }
            continue;
        }
        reas_sb_append_c(&out, c);
        tz->cur++;
    }
    return reas_sb_detach(&out);
}

static void token_free(token_t *t)
{
    free(t->text);
    t->text = NULL;
}

bool reas_parse_variable_decl(const char *line, reas_var_t *out)
{
    memset(out, 0, sizeof(*out));
    out->location = -1;
    out->binding = -1;
    out->explicit_set = -1;
    out->explicit_binding = -1;

    char *s = reas_trim_dup(line, strlen(line));
    size_t slen = strlen(s);
    if (slen > 0 && s[slen - 1] == ';')
    {
        s[slen - 1] = '\0';
    }
    char *trimmed = reas_trim_dup(s, strlen(s));
    free(s);
    if (!trimmed || !*trimmed)
    {
        free(trimmed);
        return false;
    }

    char **tokens = NULL;
    size_t tok_count = 0;
    size_t tok_cap = 0;

    const char *p = trimmed;
    while (*p)
    {
        while (*p && isspace((unsigned char)*p))
            p++;
        if (!*p)
            break;
        const char *start = p;
        while (*p && !isspace((unsigned char)*p))
            p++;
        if (tok_count + 1 > tok_cap)
        {
            tok_cap = tok_cap ? tok_cap * 2 : 8;
            tokens = (char **)realloc(tokens, tok_cap * sizeof(char *));
        }
        tokens[tok_count++] = reas_strndup(start, p - start);
    }
    free(trimmed);

    if (tok_count < 2)
    {
        for (size_t i = 0; i < tok_count; ++i)
            free(tokens[i]);
        free(tokens);
        return false;
    }

    size_t idx = 0;
    if (strcmp(tokens[idx], "flat") == 0)
    {
        out->is_flat = true;
        idx++;
    }
    if (idx >= tok_count)
    {
        for (size_t i = 0; i < tok_count; ++i)
            free(tokens[i]);
        free(tokens);
        return false;
    }

    static const char *qualifiers[] = {
        "in", "out", "uniform", "attribute", "varying", "layout", "centroid", "sample", NULL};
    for (int i = 0; qualifiers[i]; ++i)
    {
        if (strcmp(tokens[idx], qualifiers[i]) == 0)
        {
            out->qualifier = reas_strdup(tokens[idx++]);
            break;
        }
    }
    if (idx + 1 >= tok_count)
    {
        free(out->qualifier);
        out->qualifier = NULL;
        for (size_t i = 0; i < tok_count; ++i)
            free(tokens[i]);
        free(tokens);
        return false;
    }

    out->type = reas_strdup(tokens[idx++]);
    char *name_part = reas_strdup(tokens[idx++]);

    size_t nplen = strlen(name_part);
    if (nplen > 0 && name_part[nplen - 1] == ']')
    {
        char *lb = strchr(name_part, '[');
        if (lb)
        {
            size_t sz_len = (name_part + nplen - 1) - (lb + 1);
            out->array_size = reas_strndup(lb + 1, sz_len);
            *lb = '\0';
        }
    }
    if (idx < tok_count)
    {
        size_t cur_len = strlen(tokens[idx]);
        if (cur_len >= 2 && tokens[idx][0] == '[' && tokens[idx][cur_len - 1] == ']')
        {
            out->array_size = reas_strndup(tokens[idx] + 1, cur_len - 2);
            idx++;
        }
    }

    out->name = name_part;

    for (size_t i = 0; i < tok_count; ++i)
        free(tokens[i]);
    free(tokens);
    return true;
}

static char *strip_comments(const char *s)
{
    reas_sb_t sb;
    reas_sb_init(&sb);
    while (*s)
    {
        if (s[0] == '/' && s[1] == '/')
        {
            while (*s && *s != '\n')
                s++;
        }
        else if (s[0] == '/' && s[1] == '*')
        {
            s += 2;
            while (*s && !(s[0] == '*' && s[1] == '/'))
            {
                if (*s == '\n')
                    reas_sb_append_c(&sb, '\n');
                s++;
            }
            if (*s)
                s += 2;
            reas_sb_append_c(&sb, ' ');
        }
        else
        {
            reas_sb_append_c(&sb, *s++);
        }
    }
    return reas_sb_detach(&sb);
}

static char *trim_nocomment(const char *line, size_t len)
{
    char *tmp = reas_strndup(line, len);
    char *clean = strip_comments(tmp);
    char *t = reas_trim_dup(clean, strlen(clean));
    free(tmp);
    free(clean);
    return t;
}

static bool is_precision_word(const char *p, size_t n);

static reas_ubo_block_t parse_ubo_block(const char *header, const char *body)
{
    reas_ubo_block_t ubo;
    memset(&ubo, 0, sizeof(ubo));
    ubo.layout_qual = reas_strdup("std140");
    ubo.explicit_set = -1;
    ubo.explicit_binding = -1;

    // header token extraction
    char **htokens = NULL;
    size_t hcount = 0;
    const char *hp = header;
    while (*hp)
    {
        while (*hp && isspace((unsigned char)*hp))
            hp++;
        if (!*hp)
            break;
        const char *start = hp;
        while (*hp && !isspace((unsigned char)*hp))
            hp++;
        htokens = (char **)realloc(htokens, (hcount + 1) * sizeof(char *));
        htokens[hcount++] = reas_strndup(start, hp - start);
    }
    if (hcount >= 3)
        ubo.block_name = reas_strdup(htokens[2]);
    if (hcount >= 4)
        ubo.inst_name = reas_strdup(htokens[3]);
    for (size_t i = 0; i < hcount; ++i)
        free(htokens[i]);
    free(htokens);

    char *clean_body = strip_comments(body);
    for (const char *bp = clean_body; *bp;)
    {
        const char *end = strchr(bp, ';');
        size_t len = end ? (size_t)(end - bp) : strlen(bp);
        char *stmt = reas_trim_dup(bp, len);
        bp += len + (end ? 1 : 0);

        char type[128] = {0};
        int used = 0;
        const char *names = stmt;
        while (sscanf(names, " %127s%n", type, &used) == 1)
        {
            names += used;
            if (!is_precision_word(type, strlen(type)))
                break;
        }
        while (*names)
        {
            size_t n = strcspn(names, ",");
            char *name = reas_trim_dup(names, n);
            names += n + (names[n] == ',' ? 1 : 0);
            if (!*name)
            {
                free(name);
                continue;
            }
            if (ubo.field_count + 1 > ubo.field_cap)
            {
                ubo.field_cap = ubo.field_cap ? ubo.field_cap * 2 : 4;
                ubo.fields = (reas_ubo_field_t *)realloc(ubo.fields,
                                                         ubo.field_cap * sizeof(reas_ubo_field_t));
            }
            ubo.fields[ubo.field_count].type = reas_strdup(type);
            ubo.fields[ubo.field_count].name = name;
            ubo.field_count++;
        }
        free(stmt);
    }
    free(clean_body);

    return ubo;
}

static int extract_explicit_set(char **tl_inout, int *out_binding)
{
    if (out_binding)
        *out_binding = -1;
    if (!tl_inout || !*tl_inout)
        return -1;
    char *tl = *tl_inout;

    const char *marker = "uniform(";
    char *pos = strstr(tl, marker);
    if (!pos)
        return -1;
    char *paren_start = pos + strlen(marker) - 1;
    char *paren_end = strchr(paren_start, ')');
    if (!paren_end)
        return -1;

    reas_sb_t compact;
    reas_sb_init(&compact);
    for (const char *c = paren_start + 1; c < paren_end; ++c)
    {
        if (!isspace((unsigned char)*c))
            reas_sb_append_c(&compact, *c);
    }

    int set_val = -1;
    int bind_val = -1;
    if (compact.data)
    {
        char *sp = strstr(compact.data, "set=");
        if (sp)
        {
            const char *np = sp + 4;
            const char *ne = np;
            while (*ne && isdigit((unsigned char)*ne))
                ++ne;
            if (ne != np)
                set_val = atoi(np);
        }
        char *bp = strstr(compact.data, "binding=");
        if (bp)
        {
            const char *np = bp + 8;
            const char *ne = np;
            while (*ne && isdigit((unsigned char)*ne))
                ++ne;
            if (ne != np)
                bind_val = atoi(np);
        }
    }
    reas_sb_free(&compact);

    if (set_val < 0 && bind_val < 0)
        return -1;
    if (set_val < 0)
        set_val = 0;
    if (out_binding)
        *out_binding = bind_val;

    reas_sb_t out_line;
    reas_sb_init(&out_line);
    reas_sb_append_len(&out_line, tl, pos - tl);
    reas_sb_append(&out_line, "uniform");
    reas_sb_append(&out_line, paren_end + 1);

    char *trimmed = reas_trim_dup(out_line.data, out_line.len);
    reas_sb_free(&out_line);
    free(*tl_inout);
    *tl_inout = trimmed;
    return set_val;
}

static bool is_precision_word(const char *p, size_t n)
{
    return (n == 5 && strncmp(p, "highp", 5) == 0) || (n == 7 && strncmp(p, "mediump", 7) == 0) ||
           (n == 4 && strncmp(p, "lowp", 4) == 0);
}

static void split_one_line(reas_sb_t *out, const char *line)
{
    reas_sb_t prefix;
    reas_sb_init(&prefix);
    int depth = 0;
    const char *start = line;
    for (const char *c = line;; ++c)
    {
        if (*c == '(' || *c == '[' || *c == '{')
            depth++;
        else if (*c == ')' || *c == ']' || *c == '}')
            depth--;
        bool stop = *c == '\0' || (depth == 0 && (*c == ';' || *c == ','));
        if (!stop)
            continue;

        char *piece = reas_trim_dup(start, (size_t)(c - start));
        if (*piece)
        {
            if (prefix.len) // a further name of a `type a, b` list
                reas_sb_append(out, prefix.data);
            reas_sb_append(out, piece);
            if (*c)
                reas_sb_append(out, ";\n");

            if (*c == ',' && !prefix.len)
            {
                size_t n = strlen(piece);
                while (n > 0 && piece[n - 1] == ']')
                {
                    while (n > 0 && piece[n - 1] != '[')
                        n--;
                    if (n > 0)
                        n--;
                    while (n > 0 && isspace((unsigned char)piece[n - 1]))
                        n--;
                }
                while (n > 0 && reas_is_ident_char(piece[n - 1]))
                    n--;
                reas_sb_append_len(&prefix, piece, n);
            }
        }
        free(piece);
        if (*c != ',')
            reas_sb_clear(&prefix);
        if (!*c)
            break;
        start = c + 1;
    }
    reas_sb_append_c(out, '\n');
    reas_sb_free(&prefix);
}

static char *normalize_declarations(const char *src)
{
    reas_sb_t out;
    reas_sb_init(&out);
    int depth = 0;
    bool in_comment = false;
    const char *p = src;
    while (*p)
    {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char *line = reas_strndup(p, len);
        p = eol ? eol + 1 : p + len;

        // the line without comments, tracking `/* ... */` across lines
        reas_sb_t code;
        reas_sb_init(&code);
        reas_sb_append(&code, "");
        bool was_in_comment = in_comment;
        for (const char *c = line; *c; ++c)
        {
            if (in_comment)
            {
                if (c[0] == '*' && c[1] == '/')
                    in_comment = false, c++;
            }
            else if (c[0] == '/' && c[1] == '/')
                break;
            else if (c[0] == '/' && c[1] == '*')
                in_comment = true, c++, reas_sb_append_c(&code, ' ');
            else
                reas_sb_append_c(&code, *c);
        }

        char *tl = reas_trim_dup(code.data, code.len);
        char word[32] = {0};
        sscanf(tl, "%31[A-Za-z_]", word);
        static const char *const quals[] = {
            "in", "out", "uniform", "flat", "attribute", "varying", "centroid", "sample"};
        bool is_qual = false;
        for (size_t i = 0; i < sizeof(quals) / sizeof(quals[0]); ++i)
            is_qual = is_qual || strcmp(word, quals[i]) == 0;

        if (depth == 0 && !was_in_comment && !in_comment && is_qual && !strchr(tl, '{') &&
            !strchr(tl, '=') && !reas_starts_with(tl, "uniform block") &&
            !reas_starts_with(tl, "uniform Block"))
        {
            reas_sb_t decl;
            reas_sb_init(&decl);
            reas_sb_append(&decl, "");
            for (const char *c = tl; *c;)
            {
                if (reas_is_ident_char(*c))
                {
                    const char *w = c;
                    while (reas_is_ident_char(*c))
                        c++;
                    if (!is_precision_word(w, (size_t)(c - w)))
                        reas_sb_append_len(&decl, w, (size_t)(c - w));
                }
                else
                    reas_sb_append_c(&decl, *c++);
            }
            split_one_line(&out, decl.data);
            reas_sb_free(&decl);
        }
        else
        {
            reas_sb_append(&out, line);
            reas_sb_append_c(&out, '\n');
        }
        for (const char *c = tl; *c; ++c)
            depth += (*c == '{') - (*c == '}');
        reas_sb_free(&code);
        free(line);
        free(tl);
    }
    return reas_sb_detach(&out);
}

static const char *find_main(const char *s)
{
    for (const char *p = s; *p; ++p)
    {
        if (p[0] == '/' && p[1] == '/')
        {
            while (p[1] && p[1] != '\n')
                p++;
        }
        else if (p[0] == '/' && p[1] == '*')
        {
            const char *e = strstr(p + 2, "*/");
            if (!e)
                break;
            p = e + 1;
        }
        else if (strncmp(p, "void", 4) == 0 && isspace((unsigned char)p[4]) &&
                 (p == s || !reas_is_ident_char(p[-1])))
        {
            const char *q = p + 4;
            while (isspace((unsigned char)*q))
                q++;
            if (strncmp(q, "main", 4) == 0 && !reas_is_ident_char(q[4]))
                return p;
        }
    }
    return NULL;
}

static reas_stage_ast_t parse_stage(const char *block_body)
{
    reas_stage_ast_t stage;
    memset(&stage, 0, sizeof(stage));
    stage.present = true;

    if (!block_body)
        return stage;

    const char *main_pos = find_main(block_body);
    char *decl_part = NULL;
    if (main_pos)
    {
        decl_part = reas_strndup(block_body, main_pos - block_body);
        stage.body = reas_strdup(main_pos);
    }
    else
    {
        decl_part = reas_strdup(block_body);
        stage.body = reas_strdup("");
    }

    reas_sb_t raw_acc;
    reas_sb_init(&raw_acc);

    bool in_block_comment = false;
    char *normalized = normalize_declarations(decl_part);
    free(decl_part);
    decl_part = normalized;

    const char *p = decl_part;
    while (*p)
    {
        const char *eol = strchr(p, '\n');
        size_t line_len = eol ? (size_t)(eol - p) : strlen(p);
        char *raw_line = reas_strndup(p, line_len);
        p = eol ? eol + 1 : p + line_len;

        // inside a multi-line block comment: skip up to and including the closing line
        if (in_block_comment)
        {
            if (strstr(raw_line, "*/"))
                in_block_comment = false;
            free(raw_line);
            continue;
        }

        char *tl = reas_trim_dup(raw_line, strlen(raw_line));
        if (tl && reas_starts_with(tl, "/*") && !strstr(tl, "*/"))
            in_block_comment = true;
        if (!tl || !*tl || reas_starts_with(tl, "//") || in_block_comment)
        {
            free(raw_line);
            free(tl);
            continue;
        }

        // `in vec3 aPos; // position` - the comment must not end up inside the declaration
        {
            char *clean = strip_comments(tl);
            free(tl);
            tl = reas_trim_dup(clean, strlen(clean));
            free(clean);
            if (!*tl)
            {
                free(raw_line);
                free(tl);
                continue;
            }
        }

        int forced_binding = -1;
        int forced_set = extract_explicit_set(&tl, &forced_binding);

        if (reas_starts_with(tl, "uniform block") || reas_starts_with(tl, "uniform Block"))
        {
            reas_sb_t ubo_header;
            reas_sb_init(&ubo_header);
            reas_sb_append(&ubo_header, tl);

            char *lb = strchr(ubo_header.data, '{');
            char *ubo_body_str = NULL;
            if (lb)
            {
                char *after = reas_trim_dup(lb + 1, strlen(lb + 1));
                *lb = '\0';
                char *trimmed_hdr = reas_trim_dup(ubo_header.data, strlen(ubo_header.data));
                reas_sb_free(&ubo_header);
                reas_sb_append(&ubo_header, trimmed_hdr);
                free(trimmed_hdr);

                char *rb = strrchr(after, '}');
                if (rb)
                {
                    *rb = '\0';
                    ubo_body_str = reas_trim_dup(after, strlen(after));
                }
                else
                {
                    reas_sb_t more;
                    reas_sb_init(&more);
                    reas_sb_append(&more, after);
                    reas_sb_append_c(&more, '\n');
                    while (*p)
                    {
                        const char *neol = strchr(p, '\n');
                        size_t nlen = neol ? (size_t)(neol - p) : strlen(p);
                        char *nline = reas_strndup(p, nlen);
                        p = neol ? neol + 1 : p + nlen;
                        char *itl = reas_trim_dup(nline, strlen(nline));
                        char *chk = trim_nocomment(nline, strlen(nline));
                        free(nline);
                        if (strcmp(chk, "}") == 0 || strcmp(chk, "};") == 0)
                        {
                            free(chk);
                            free(itl);
                            break;
                        }
                        free(chk);
                        reas_sb_append(&more, itl);
                        reas_sb_append_c(&more, '\n');
                        free(itl);
                    }
                    ubo_body_str = reas_sb_detach(&more);
                }
                free(after);
            }
            else
            {
                while (*p)
                {
                    const char *neol = strchr(p, '\n');
                    size_t nlen = neol ? (size_t)(neol - p) : strlen(p);
                    char *nline = reas_strndup(p, nlen);
                    p = neol ? neol + 1 : p + nlen;
                    char *utl = trim_nocomment(nline, strlen(nline));
                    free(nline);
                    char *ulb = strchr(utl, '{');
                    if (ulb)
                    {
                        char *urb = strrchr(utl, '}');
                        if (urb && urb > ulb)
                        {
                            ubo_body_str = reas_trim_dup(ulb + 1, urb - ulb - 1);
                            free(utl);
                            break;
                        }
                        reas_sb_t inner;
                        reas_sb_init(&inner);
                        while (*p)
                        {
                            const char *ieol = strchr(p, '\n');
                            size_t ilen = ieol ? (size_t)(ieol - p) : strlen(p);
                            char *iline = reas_strndup(p, ilen);
                            p = ieol ? ieol + 1 : p + ilen;
                            char *iitl = reas_trim_dup(iline, strlen(iline));
                            char *chk = trim_nocomment(iline, strlen(iline));
                            free(iline);
                            if (strcmp(chk, "}") == 0 || strcmp(chk, "};") == 0)
                            {
                                free(chk);
                                free(iitl);
                                break;
                            }
                            free(chk);
                            reas_sb_append(&inner, iitl);
                            reas_sb_append_c(&inner, '\n');
                            free(iitl);
                        }
                        ubo_body_str = reas_sb_detach(&inner);
                        free(utl);
                        break;
                    }
                    reas_sb_append_c(&ubo_header, ' ');
                    reas_sb_append(&ubo_header, utl);
                    free(utl);
                }
            }

            reas_ubo_block_t blk =
                parse_ubo_block(ubo_header.data, ubo_body_str ? ubo_body_str : "");
            blk.explicit_set = forced_set;
            blk.explicit_binding = forced_binding;
            if (stage.ubo_count + 1 > stage.ubo_cap)
            {
                stage.ubo_cap = stage.ubo_cap ? stage.ubo_cap * 2 : 4;
                stage.ubos = (reas_ubo_block_t *)realloc(stage.ubos,
                                                         stage.ubo_cap * sizeof(reas_ubo_block_t));
            }
            stage.ubos[stage.ubo_count++] = blk;

            reas_sb_free(&ubo_header);
            free(ubo_body_str);
            free(raw_line);
            free(tl);
            continue;
        }

        char first_word[128] = {0};
        sscanf(tl, "%127s", first_word);

        static const char *qualifiers[] = {
            "in", "out", "uniform", "attribute", "varying", "centroid", "sample", "flat", NULL};
        bool is_qual = false;
        for (int i = 0; qualifiers[i]; ++i)
        {
            if (strcmp(first_word, qualifiers[i]) == 0)
            {
                is_qual = true;
                break;
            }
        }

        if (is_qual)
        {
            reas_var_t var;
            if (reas_parse_variable_decl(tl, &var) && var.name && reas_is_known_glsl_type(var.type))
            {
                var.explicit_set = forced_set;
                var.explicit_binding = forced_binding;
                if (stage.var_count + 1 > stage.var_cap)
                {
                    stage.var_cap = stage.var_cap ? stage.var_cap * 2 : 8;
                    stage.vars =
                        (reas_var_t *)realloc(stage.vars, stage.var_cap * sizeof(reas_var_t));
                }
                stage.vars[stage.var_count++] = var;
            }
            else
            {
                reas_var_free(&var);
                reas_sb_append(&raw_acc, raw_line);
                reas_sb_append_c(&raw_acc, '\n');
            }
        }
        else
        {
            reas_sb_append(&raw_acc, raw_line);
            reas_sb_append_c(&raw_acc, '\n');
            int depth = 0;
            for (const char *c = tl; *c; ++c)
            {
                if (*c == '{')
                    depth++;
                else if (*c == '}')
                    depth--;
            }
            if (depth > 0)
            {
                while (depth > 0 && *p)
                {
                    const char *neol = strchr(p, '\n');
                    size_t nlen = neol ? (size_t)(neol - p) : strlen(p);
                    char *nline = reas_strndup(p, nlen);
                    p = neol ? neol + 1 : p + nlen;
                    reas_sb_append(&raw_acc, nline);
                    reas_sb_append_c(&raw_acc, '\n');
                    for (const char *c = nline; *c; ++c)
                    {
                        if (*c == '{')
                            depth++;
                        else if (*c == '}')
                            depth--;
                    }
                    free(nline);
                }
            }
        }

        free(raw_line);
        free(tl);
    }

    stage.raw_code = reas_sb_detach(&raw_acc);
    free(decl_part);
    return stage;
}

reas_shader_ast_t reas_parse(const char *src)
{
    reas_shader_ast_t ast;
    reas_shader_ast_init(&ast);

    if (!src)
    {
        ast.parse_error = reas_strdup("Empty source");
        return ast;
    }

    const char *cur_src = src;
    if ((unsigned char)src[0] == 0xEF && (unsigned char)src[1] == 0xBB &&
        (unsigned char)src[2] == 0xBF)
    {
        cur_src += 3;
    }

    tokenizer_t tz;
    tokenizer_init(&tz, cur_src);

    token_t t = tokenizer_next(&tz);
    if (t.kind != TOK_IDENT || strcmp(t.text, "shader") != 0)
    {
        char err[128];
        snprintf(err, sizeof(err), "Expected 'shader' at top level (line %d)", t.line);
        ast.parse_error = reas_strdup(err);
        token_free(&t);
        return ast;
    }
    token_free(&t);

    t = tokenizer_next(&tz);
    if (t.kind != TOK_IDENT)
    {
        ast.parse_error = reas_strdup("Expected shader name after 'shader'");
        token_free(&t);
        return ast;
    }
    ast.name = reas_strdup(t.text);
    token_free(&t);

    t = tokenizer_next(&tz);
    while (t.kind != TOK_EOF)
    {
        if (t.kind == TOK_IDENT)
        {
            char *stage_name = reas_strdup(t.text);
            token_free(&t);
            token_t open = tokenizer_next(&tz);
            if (open.kind != TOK_LBRACE)
            {
                char err[128];
                snprintf(err, sizeof(err), "Expected '{' after '%s'", stage_name);
                ast.parse_error = reas_strdup(err);
                free(stage_name);
                token_free(&open);
                return ast;
            }
            token_free(&open);

            char *block = tokenizer_collect_block(&tz);
            if (strcmp(stage_name, "vertex") == 0)
            {
                ast.vertex = parse_stage(block);
            }
            else if (strcmp(stage_name, "fragment") == 0)
            {
                ast.fragment = parse_stage(block);
            }
            free(stage_name);
            free(block);
        }
        else
        {
            token_free(&t);
        }
        t = tokenizer_next(&tz);
    }
    token_free(&t);

    return ast;
}