#include "../reas_codegen.h"
#include "../reas_str.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

#define VULKAN_PUSH_CONSTANT_BUDGET_BYTES 128

typedef struct name_int_pair
{
    char *name;
    int val;
} name_int_pair_t;

typedef struct name_pair_pair
{
    char *name;
    int set_n;
    int bind_n;
} name_pair_pair_t;

typedef struct map_name_int
{
    name_int_pair_t *items;
    size_t count;
    size_t cap;
} map_name_int_t;

typedef struct map_name_pair
{
    name_pair_pair_t *items;
    size_t count;
    size_t cap;
} map_name_pair_t;

static void map_ni_init(map_name_int_t *m)
{
    memset(m, 0, sizeof(*m));
}

static void map_ni_free(map_name_int_t *m)
{
    for (size_t i = 0; i < m->count; ++i)
        free(m->items[i].name);
    free(m->items);
    memset(m, 0, sizeof(*m));
}

static bool map_ni_has(const map_name_int_t *m, const char *name)
{
    for (size_t i = 0; i < m->count; ++i)
    {
        if (strcmp(m->items[i].name, name) == 0)
            return true;
    }
    return false;
}

static int map_ni_get(const map_name_int_t *m, const char *name, int def_val)
{
    for (size_t i = 0; i < m->count; ++i)
    {
        if (strcmp(m->items[i].name, name) == 0)
            return m->items[i].val;
    }
    return def_val;
}

static void map_ni_set(map_name_int_t *m, const char *name, int val)
{
    for (size_t i = 0; i < m->count; ++i)
    {
        if (strcmp(m->items[i].name, name) == 0)
        {
            m->items[i].val = val;
            return;
        }
    }
    if (m->count + 1 > m->cap)
    {
        m->cap = m->cap ? m->cap * 2 : 8;
        m->items = (name_int_pair_t *)realloc(m->items, m->cap * sizeof(name_int_pair_t));
    }
    m->items[m->count].name = reas_strdup(name);
    m->items[m->count].val = val;
    m->count++;
}

static void map_ni_erase(map_name_int_t *m, const char *name)
{
    for (size_t i = 0; i < m->count; ++i)
    {
        if (strcmp(m->items[i].name, name) == 0)
        {
            free(m->items[i].name);
            for (size_t j = i; j + 1 < m->count; ++j)
            {
                m->items[j] = m->items[j + 1];
            }
            m->count--;
            return;
        }
    }
}

static void map_np_init(map_name_pair_t *m)
{
    memset(m, 0, sizeof(*m));
}

static void map_np_free(map_name_pair_t *m)
{
    for (size_t i = 0; i < m->count; ++i)
        free(m->items[i].name);
    free(m->items);
    memset(m, 0, sizeof(*m));
}

static bool map_np_has(const map_name_pair_t *m, const char *name)
{
    for (size_t i = 0; i < m->count; ++i)
    {
        if (strcmp(m->items[i].name, name) == 0)
            return true;
    }
    return false;
}

static bool map_np_get(const map_name_pair_t *m, const char *name, int *set_n, int *bind_n)
{
    for (size_t i = 0; i < m->count; ++i)
    {
        if (strcmp(m->items[i].name, name) == 0)
        {
            if (set_n)
                *set_n = m->items[i].set_n;
            if (bind_n)
                *bind_n = m->items[i].bind_n;
            return true;
        }
    }
    return false;
}

static void map_np_set(map_name_pair_t *m, const char *name, int set_n, int bind_n)
{
    for (size_t i = 0; i < m->count; ++i)
    {
        if (strcmp(m->items[i].name, name) == 0)
        {
            m->items[i].set_n = set_n;
            m->items[i].bind_n = bind_n;
            return;
        }
    }
    if (m->count + 1 > m->cap)
    {
        m->cap = m->cap ? m->cap * 2 : 8;
        m->items = (name_pair_pair_t *)realloc(m->items, m->cap * sizeof(name_pair_pair_t));
    }
    m->items[m->count].name = reas_strdup(name);
    m->items[m->count].set_n = set_n;
    m->items[m->count].bind_n = bind_n;
    m->count++;
}

typedef struct set_int
{
    int *items;
    size_t count;
    size_t cap;
} set_int_t;

static void set_int_init(set_int_t *s)
{
    memset(s, 0, sizeof(*s));
}

static void set_int_free(set_int_t *s)
{
    free(s->items);
    memset(s, 0, sizeof(*s));
}

static bool set_int_has(const set_int_t *s, int val)
{
    for (size_t i = 0; i < s->count; ++i)
        if (s->items[i] == val)
            return true;
    return false;
}

static void set_int_add(set_int_t *s, int val)
{
    if (set_int_has(s, val))
        return;
    if (s->count + 1 > s->cap)
    {
        s->cap = s->cap ? s->cap * 2 : 8;
        s->items = (int *)realloc(s->items, s->cap * sizeof(int));
    }
    s->items[s->count++] = val;
}

typedef struct set_str
{
    char **items;
    size_t count;
    size_t cap;
} set_str_t;

static void set_str_init(set_str_t *s)
{
    memset(s, 0, sizeof(*s));
}

static void set_str_free(set_str_t *s)
{
    for (size_t i = 0; i < s->count; ++i)
        free(s->items[i]);
    free(s->items);
    memset(s, 0, sizeof(*s));
}

static bool set_str_has(const set_str_t *s, const char *str)
{
    for (size_t i = 0; i < s->count; ++i)
        if (strcmp(s->items[i], str) == 0)
            return true;
    return false;
}

static bool set_str_add(set_str_t *s, const char *str)
{
    if (set_str_has(s, str))
        return false;
    if (s->count + 1 > s->cap)
    {
        s->cap = s->cap ? s->cap * 2 : 8;
        s->items = (char **)realloc(s->items, s->cap * sizeof(char *));
    }
    s->items[s->count++] = reas_strdup(str);
    return true;
}

typedef struct vulkan_binding_plan
{
    int ubo_set;
    int sampler_set;
    int scalar_set;
    int struct_set;
    map_name_int_t ubo_binding;
    map_name_int_t sampler_binding;
    map_name_int_t scalar_binding;
    map_name_int_t struct_binding;
    map_name_pair_t explicit_bindings;
} vulkan_binding_plan_t;

static void vulkan_binding_plan_init(vulkan_binding_plan_t *p)
{
    p->ubo_set = -1;
    p->sampler_set = -1;
    p->scalar_set = -1;
    p->struct_set = -1;
    map_ni_init(&p->ubo_binding);
    map_ni_init(&p->sampler_binding);
    map_ni_init(&p->scalar_binding);
    map_ni_init(&p->struct_binding);
    map_np_init(&p->explicit_bindings);
}

static void vulkan_binding_plan_free(vulkan_binding_plan_t *p)
{
    map_ni_free(&p->ubo_binding);
    map_ni_free(&p->sampler_binding);
    map_ni_free(&p->scalar_binding);
    map_ni_free(&p->struct_binding);
    map_np_free(&p->explicit_bindings);
}

typedef struct var_array
{
    reas_var_t *items;
    size_t count;
    size_t cap;
} var_array_t;

static void var_array_init(var_array_t *a)
{
    memset(a, 0, sizeof(*a));
}

static void var_array_free_shallow(var_array_t *a)
{
    free(a->items);
    memset(a, 0, sizeof(*a));
}

static void var_array_push(var_array_t *a, const reas_var_t *v)
{
    if (a->count + 1 > a->cap)
    {
        a->cap = a->cap ? a->cap * 2 : 8;
        a->items = (reas_var_t *)realloc(a->items, a->cap * sizeof(reas_var_t));
    }
    a->items[a->count++] = *v;
}

// alignment and size of a non-array value inside a std430 block
static void std430_layout(const char *t, size_t *align, size_t *size)
{
    size_t scalar = 4;
    if (t[0] == 'd')
    {
        scalar = 8;
        t++;
    }
    const char *vec = strstr(t, "vec");
    if (strncmp(t, "mat", 3) == 0 && t[3])
    {
        int cols = t[3] - '0';
        int rows = t[4] == 'x' ? t[5] - '0' : cols;
        *align = scalar * (rows == 2 ? 2 : 4);
        *size = *align * (size_t)cols;
    }
    else if (vec)
    {
        int n = vec[3] - '0';
        *align = scalar * (n == 2 ? 2 : 4);
        *size = scalar * (size_t)n;
    }
    else
        *align = *size = scalar;
}

static var_array_t collect_push_constant_scalars(const reas_shader_ast_t *ast,
                                                 var_array_t *out_overflow)
{
    var_array_t result;
    var_array_init(&result);
    set_str_t seen;
    set_str_init(&seen);
    size_t running_size = 0;

#define CHECK_AND_ADD(v)                                                                           \
    do                                                                                             \
    {                                                                                              \
        if ((v).qualifier && strcmp((v).qualifier, "uniform") == 0 &&                              \
            !reas_is_sampler_type((v).type) && (!(v).array_size || !(v).array_size[0]) &&          \
            (v).explicit_set < 0 && set_str_add(&seen, (v).name))                                  \
        {                                                                                          \
            size_t align = 4, sz = 4;                                                              \
            std430_layout((v).type, &align, &sz);                                                  \
            size_t offset = (running_size + align - 1) / align * align;                            \
            if (offset + sz <= VULKAN_PUSH_CONSTANT_BUDGET_BYTES)                                  \
            {                                                                                      \
                running_size = offset + sz;                                                        \
                var_array_push(&result, &(v));                                                     \
            }                                                                                      \
            else if (out_overflow)                                                                 \
            {                                                                                      \
                var_array_push(out_overflow, &(v));                                                \
            }                                                                                      \
        }                                                                                          \
    } while (0)

    for (size_t i = 0; i < ast->vertex.var_count; ++i)
        CHECK_AND_ADD(ast->vertex.vars[i]);
    for (size_t i = 0; i < ast->fragment.var_count; ++i)
        CHECK_AND_ADD(ast->fragment.vars[i]);

    const char *raw_stages[2] = {ast->vertex.raw_code, ast->fragment.raw_code};
    for (int st = 0; st < 2; ++st)
    {
        const char *raw = raw_stages[st];
        if (!raw)
            continue;
        const char *p = raw;
        while (*p)
        {
            const char *eol = strchr(p, '\n');
            size_t len = eol ? (size_t)(eol - p) : strlen(p);
            char *line = reas_strndup(p, len);
            p = eol ? eol + 1 : p + len;
            char *tl = reas_trim_dup(line, len);
            free(line);
            if (reas_starts_with(tl, "uniform "))
            {
                reas_var_t v;
                if (reas_parse_variable_decl(tl, &v) && v.name && reas_is_known_glsl_type(v.type) &&
                    !reas_is_sampler_type(v.type))
                {
                    size_t before_result = result.count;
                    size_t before_overflow = out_overflow ? out_overflow->count : 0;
                    CHECK_AND_ADD(v);
                    bool consumed = (result.count != before_result) ||
                                    (out_overflow && out_overflow->count != before_overflow);
                    if (!consumed)
                        reas_var_free(&v);
                }
                else
                {
                    reas_var_free(&v);
                }
            }
            free(tl);
        }
    }
    set_str_free(&seen);
#undef CHECK_AND_ADD
    return result;
}

static vulkan_binding_plan_t compute_vulkan_binding_plan(const reas_shader_ast_t *ast)
{
    vulkan_binding_plan_t plan;
    vulkan_binding_plan_init(&plan);

    var_array_t pc_overflow;
    var_array_init(&pc_overflow);
    var_array_t pc_scalars = collect_push_constant_scalars(ast, &pc_overflow);
    var_array_free_shallow(&pc_scalars);

    set_str_t overflow_names;
    set_str_init(&overflow_names);
    for (size_t i = 0; i < pc_overflow.count; ++i)
    {
        set_str_add(&overflow_names, pc_overflow.items[i].name);
    }
    var_array_free_shallow(&pc_overflow);

    for (size_t i = 0; i < ast->vertex.ubo_count; ++i)
    {
        if (!map_ni_has(&plan.ubo_binding, ast->vertex.ubos[i].block_name))
            map_ni_set(
                &plan.ubo_binding, ast->vertex.ubos[i].block_name, (int)plan.ubo_binding.count);
    }
    for (size_t i = 0; i < ast->fragment.ubo_count; ++i)
    {
        if (!map_ni_has(&plan.ubo_binding, ast->fragment.ubos[i].block_name))
            map_ni_set(
                &plan.ubo_binding, ast->fragment.ubos[i].block_name, (int)plan.ubo_binding.count);
    }

    const reas_stage_ast_t *stages[2] = {&ast->vertex, &ast->fragment};
    for (int st = 0; st < 2; ++st)
    {
        for (size_t i = 0; i < stages[st]->var_count; ++i)
        {
            const reas_var_t *var = &stages[st]->vars[i];
            if (!var->qualifier || strcmp(var->qualifier, "uniform") != 0)
                continue;
            if (reas_is_sampler_type(var->type))
            {
                if (!map_ni_has(&plan.sampler_binding, var->name))
                    map_ni_set(&plan.sampler_binding, var->name, (int)plan.sampler_binding.count);
            }
            else if (var->array_size && var->array_size[0])
            {
                if (!map_ni_has(&plan.struct_binding, var->name))
                    map_ni_set(&plan.struct_binding, var->name, (int)plan.struct_binding.count);
            }
            else if (set_str_has(&overflow_names, var->name))
            {
                if (!map_ni_has(&plan.struct_binding, var->name))
                    map_ni_set(&plan.struct_binding, var->name, (int)plan.struct_binding.count);
            }
            else
            {
                if (!map_ni_has(&plan.scalar_binding, var->name))
                    map_ni_set(&plan.scalar_binding, var->name, (int)plan.scalar_binding.count);
            }
        }
    }

    const char *raw_stages_bp[2] = {ast->vertex.raw_code, ast->fragment.raw_code};
    for (int st = 0; st < 2; ++st)
    {
        const char *raw = raw_stages_bp[st];
        if (!raw)
            continue;
        const char *p = raw;
        while (*p)
        {
            const char *eol = strchr(p, '\n');
            size_t len = eol ? (size_t)(eol - p) : strlen(p);
            char *line = reas_strndup(p, len);
            p = eol ? eol + 1 : p + len;
            char *tl = reas_trim_dup(line, len);
            free(line);
            if (reas_starts_with(tl, "uniform "))
            {
                reas_var_t var;
                if (reas_parse_variable_decl(tl, &var) && var.name)
                {
                    if (reas_is_sampler_type(var.type))
                    {
                        if (!map_ni_has(&plan.sampler_binding, var.name))
                            map_ni_set(
                                &plan.sampler_binding, var.name, (int)plan.sampler_binding.count);
                    }
                    else if (reas_is_known_glsl_type(var.type) &&
                             (!var.array_size || !var.array_size[0]))
                    {
                        if (set_str_has(&overflow_names, var.name))
                        {
                            if (!map_ni_has(&plan.struct_binding, var.name))
                                map_ni_set(
                                    &plan.struct_binding, var.name, (int)plan.struct_binding.count);
                        }
                        else
                        {
                            if (!map_ni_has(&plan.scalar_binding, var.name))
                                map_ni_set(
                                    &plan.scalar_binding, var.name, (int)plan.scalar_binding.count);
                        }
                    }
                    else
                    {
                        if (!map_ni_has(&plan.struct_binding, var.name))
                            map_ni_set(
                                &plan.struct_binding, var.name, (int)plan.struct_binding.count);
                    }
                }
                reas_var_free(&var);
            }
            free(tl);
        }
    }

    set_int_t pinned_sets;
    set_int_init(&pinned_sets);

    typedef struct pin_item
    {
        char *name;
        int set_n;
        int forced_binding;
    } pin_item_t;

    pin_item_t *items = NULL;
    size_t item_count = 0;
    size_t item_cap = 0;

#define ADD_PIN(n, s, b)                                                                           \
    do                                                                                             \
    {                                                                                              \
        if (item_count + 1 > item_cap)                                                             \
        {                                                                                          \
            item_cap = item_cap ? item_cap * 2 : 8;                                                \
            items = (pin_item_t *)realloc(items, item_cap * sizeof(pin_item_t));                   \
        }                                                                                          \
        items[item_count].name = (n);                                                              \
        items[item_count].set_n = (s);                                                             \
        items[item_count].forced_binding = (b);                                                    \
        item_count++;                                                                              \
    } while (0)

    for (size_t i = 0; i < ast->vertex.var_count; ++i)
        if (ast->vertex.vars[i].qualifier &&
            strcmp(ast->vertex.vars[i].qualifier, "uniform") == 0 &&
            ast->vertex.vars[i].explicit_set >= 0)
            ADD_PIN(ast->vertex.vars[i].name,
                    ast->vertex.vars[i].explicit_set,
                    ast->vertex.vars[i].explicit_binding);
    for (size_t i = 0; i < ast->fragment.var_count; ++i)
        if (ast->fragment.vars[i].qualifier &&
            strcmp(ast->fragment.vars[i].qualifier, "uniform") == 0 &&
            ast->fragment.vars[i].explicit_set >= 0)
            ADD_PIN(ast->fragment.vars[i].name,
                    ast->fragment.vars[i].explicit_set,
                    ast->fragment.vars[i].explicit_binding);
    for (size_t i = 0; i < ast->vertex.ubo_count; ++i)
        if (ast->vertex.ubos[i].explicit_set >= 0)
            ADD_PIN(ast->vertex.ubos[i].block_name,
                    ast->vertex.ubos[i].explicit_set,
                    ast->vertex.ubos[i].explicit_binding);
    for (size_t i = 0; i < ast->fragment.ubo_count; ++i)
        if (ast->fragment.ubos[i].explicit_set >= 0)
            ADD_PIN(ast->fragment.ubos[i].block_name,
                    ast->fragment.ubos[i].explicit_set,
                    ast->fragment.ubos[i].explicit_binding);

    typedef struct set_bind_reserve
    {
        int set_n;
        set_int_t used;
    } set_bind_reserve_t;

    set_bind_reserve_t *reserves = NULL;
    size_t reserve_count = 0, reserve_cap = 0;
#define GET_RESERVE(s)                                                                             \
    ({                                                                                             \
        set_bind_reserve_t *found = NULL;                                                          \
        for (size_t _ri = 0; _ri < reserve_count; ++_ri)                                           \
            if (reserves[_ri].set_n == (s))                                                        \
            {                                                                                      \
                found = &reserves[_ri];                                                            \
                break;                                                                             \
            }                                                                                      \
        if (!found)                                                                                \
        {                                                                                          \
            if (reserve_count + 1 > reserve_cap)                                                   \
            {                                                                                      \
                reserve_cap = reserve_cap ? reserve_cap * 2 : 4;                                   \
                reserves = (set_bind_reserve_t *)realloc(                                          \
                    reserves, reserve_cap * sizeof(set_bind_reserve_t));                           \
            }                                                                                      \
            reserves[reserve_count].set_n = (s);                                                   \
            set_int_init(&reserves[reserve_count].used);                                           \
            found = &reserves[reserve_count];                                                      \
            reserve_count++;                                                                       \
        }                                                                                          \
        found;                                                                                     \
    })

    for (size_t i = 0; i < item_count; ++i)
    {
        if (items[i].forced_binding >= 0)
        {
            set_bind_reserve_t *r = GET_RESERVE(items[i].set_n);
            set_int_add(&r->used, items[i].forced_binding);
        }
    }

    typedef struct set_next_bind
    {
        int set_n;
        int next;
    } set_next_bind_t;

    set_next_bind_t *nexts = NULL;
    size_t next_count = 0, next_cap = 0;
#define GET_NEXT(s)                                                                                \
    ({                                                                                             \
        set_next_bind_t *found = NULL;                                                             \
        for (size_t _ni = 0; _ni < next_count; ++_ni)                                              \
            if (nexts[_ni].set_n == (s))                                                           \
            {                                                                                      \
                found = &nexts[_ni];                                                               \
                break;                                                                             \
            }                                                                                      \
        if (!found)                                                                                \
        {                                                                                          \
            if (next_count + 1 > next_cap)                                                         \
            {                                                                                      \
                next_cap = next_cap ? next_cap * 2 : 4;                                            \
                nexts = (set_next_bind_t *)realloc(nexts, next_cap * sizeof(set_next_bind_t));     \
            }                                                                                      \
            nexts[next_count].set_n = (s);                                                         \
            nexts[next_count].next = 0;                                                            \
            found = &nexts[next_count];                                                            \
            next_count++;                                                                          \
        }                                                                                          \
        found;                                                                                     \
    })

    for (size_t i = 0; i < item_count; ++i)
    {
        pin_item_t *it = &items[i];
        if (map_np_has(&plan.explicit_bindings, it->name))
            continue;

        int binding;
        if (it->forced_binding >= 0)
        {
            binding = it->forced_binding;
        }
        else
        {
            set_bind_reserve_t *r = GET_RESERVE(it->set_n);
            set_next_bind_t *nx = GET_NEXT(it->set_n);
            while (set_int_has(&r->used, nx->next))
                nx->next++;
            binding = nx->next++;
            set_int_add(&r->used, binding);
        }

        map_np_set(&plan.explicit_bindings, it->name, it->set_n, binding);
        set_int_add(&pinned_sets, it->set_n);

        map_ni_erase(&plan.ubo_binding, it->name);
        map_ni_erase(&plan.sampler_binding, it->name);
        map_ni_erase(&plan.struct_binding, it->name);
    }
#undef GET_RESERVE
#undef GET_NEXT
    free(items);
    for (size_t i = 0; i < reserve_count; ++i)
        set_int_free(&reserves[i].used);
    free(reserves);
    free(nexts);

    int next_set = 0;
#define NEXT_FREE_SET()                                                                            \
    ({                                                                                             \
        while (set_int_has(&pinned_sets, next_set))                                                \
            next_set++;                                                                            \
        int s = next_set++;                                                                        \
        set_int_add(&pinned_sets, s);                                                              \
        s;                                                                                         \
    })

    if (plan.ubo_binding.count > 0)
        plan.ubo_set = NEXT_FREE_SET();
    if (plan.sampler_binding.count > 0)
        plan.sampler_set = NEXT_FREE_SET();
    if (plan.struct_binding.count > 0)
        plan.struct_set = NEXT_FREE_SET();

#undef NEXT_FREE_SET
#undef ADD_PIN

    set_int_free(&pinned_sets);
    set_str_free(&overflow_names);
    return plan;
}

static int var_slots(const reas_var_t *v)
{
    int n = reas_location_slots_for(v->type);
    if (v->array_size && v->array_size[0])
    {
        long count = strtol(v->array_size, NULL, 10);
        if (count > 1)
            n *= (int)count;
    }
    return n;
}

static int sampler_array_length(const reas_stage_ast_t *st, const char *name, int fallback)
{
    for (size_t i = 0; st && i < st->var_count; ++i)
    {
        const reas_var_t *v = &st->vars[i];
        if (v->name && strcmp(v->name, name) == 0 && v->array_size && v->array_size[0])
        {
            long n = strtol(v->array_size, NULL, 10);
            if (n > 0 && n <= 1024)
                return (int)n;
        }
    }
    return fallback;
}

static void hlsl_replace_var_ref(reas_sb_t *sb, const char *from, const char *to);

// is `name` ever written: `name =`, `name.xy +=`, `name[1] = ...`
static bool alias_is_written(const char *code, const char *name)
{
    size_t n = strlen(name);
    for (const char *p = code; (p = strstr(p, name)) != NULL; p += n)
    {
        if ((p != code && (reas_is_ident_char(p[-1]) || p[-1] == '.')) || reas_is_ident_char(p[n]))
            continue;
        const char *q = p + n;
        for (;;)
        {
            while (isspace((unsigned char)*q))
                q++;
            if (*q == '.')
            {
                q++;
                while (reas_is_ident_char(*q))
                    q++;
            }
            else if (*q == '[' && strchr(q, ']'))
                q = strchr(q, ']') + 1;
            else
                break;
        }
        if ((q[0] == '=' && q[1] != '=') || (q[0] && strchr("+-*/", q[0]) && q[1] == '='))
            return true;
    }
    return false;
}

static void rewrite_alias(reas_sb_t *sb, const char *alias, const char *target)
{
    if (sb->data && strcmp(alias, target) != 0 && !reas_declares_local(sb->data, alias) &&
        alias_is_written(sb->data, alias))
        hlsl_replace_var_ref(sb, alias, target);
}

static char *rewrite_gl33_sampler_array_calls(const char *body,
                                              const reas_stage_ast_t *st,
                                              reas_sb_t *helpers_out)
{
    if (!body)
        return reas_strdup("");
    reas_sb_t res;
    reas_sb_init_cap(&res, strlen(body) + 64);

    set_str_t used_samplers;
    set_str_init(&used_samplers);

    const char *p = body;
    while (*p)
    {
        const char *found = strstr(p, "texture(");
        if (!found)
        {
            reas_sb_append(&res, p);
            break;
        }

        const char *start = found + 8;
        while (*start && isspace((unsigned char)*start))
            start++;
        const char *ident_start = start;
        while (*start && reas_is_ident_char(*start))
            start++;
        size_t ident_len = start - ident_start;

        while (*start && isspace((unsigned char)*start))
            start++;
        if (*start == '[')
        {
            start++;
            const char *idx_start = start;
            while (*start && *start != ']')
                start++;
            if (*start == ']')
            {
                size_t idx_len = start - idx_start;
                start++;
                while (*start && isspace((unsigned char)*start))
                    start++;
                if (*start == ',')
                {
                    start++;
                    while (*start && isspace((unsigned char)*start))
                        start++;
                    const char *uv_start = start;
                    int paren_depth = 1;
                    while (*start && paren_depth > 0)
                    {
                        if (*start == '(')
                            paren_depth++;
                        else if (*start == ')')
                        {
                            paren_depth--;
                            if (paren_depth == 0)
                                break;
                        }
                        start++;
                    }
                    if (paren_depth == 0)
                    {
                        size_t uv_len = start - uv_start;
                        start++;

                        char *sampler = reas_strndup(ident_start, ident_len);
                        char *index = reas_trim_dup(idx_start, idx_len);
                        char *uv = reas_trim_dup(uv_start, uv_len);

                        reas_sb_append_len(&res, p, found - p);
                        reas_sb_append(&res, "sample_");
                        reas_sb_append(&res, sampler);
                        reas_sb_append(&res, "(");
                        reas_sb_append(&res, index);
                        reas_sb_append(&res, ", ");
                        reas_sb_append(&res, uv);
                        reas_sb_append(&res, ")");

                        set_str_add(&used_samplers, sampler);
                        free(sampler);
                        free(index);
                        free(uv);

                        p = start;
                        continue;
                    }
                }
            }
        }

        reas_sb_append_len(&res, p, (found - p) + 8);
        p = found + 8;
    }

    for (size_t s = 0; s < used_samplers.count; ++s)
    {
        const char *name = used_samplers.items[s];
        const char *type = "sampler2D";
        for (size_t i = 0; i < st->var_count; ++i)
            if (strcmp(st->vars[i].name, name) == 0)
                type = st->vars[i].type;

        const char *kind = type[0] == 'u' || type[0] == 'i' ? type + 1 : type;
        const char *ret = type[0] == 'u' ? "uvec4" : type[0] == 'i' ? "ivec4" : "vec4";
        const char *coord = "vec2";
        if (strcmp(kind, "sampler2DShadow") == 0)
            ret = "float", coord = "vec3";
        else if (strcmp(kind, "samplerCubeArray") == 0)
            coord = "vec4";
        else if (strcmp(kind, "sampler2D") != 0)
            coord = "vec3";

        // does any call pass a bias? (a top-level comma after the coordinate)
        bool bias = false;
        char call[160];
        snprintf(call, sizeof(call), "sample_%s(", name);
        for (const char *c = res.data; c && (c = strstr(c, call)) != NULL; ++c)
        {
            int depth = 0, commas = 0;
            for (const char *q = c + strlen(call) - 1; *q; ++q)
            {
                if (*q == '(' || *q == '[')
                    depth++;
                else if ((*q == ')' || *q == ']') && --depth == 0)
                    break;
                else if (*q == ',' && depth == 1)
                    commas++;
            }
            bias = bias || commas > 1;
        }

        int slots = sampler_array_length(st, name, 16);
        for (int variant = 0; variant < (bias ? 2 : 1); ++variant)
        {
            const char *extra = variant ? ", bias" : "";
            char line[256];
            snprintf(line,
                     sizeof(line),
                     "%s sample_%s(int slot, %s uv%s) {\n    switch (slot) {\n",
                     ret,
                     name,
                     coord,
                     variant ? ", float bias" : "");
            reas_sb_append(helpers_out, line);
            for (int i = 0; i < slots; ++i)
            {
                snprintf(line,
                         sizeof(line),
                         "        case %d: return texture(%s[%d], uv%s);\n",
                         i,
                         name,
                         i,
                         extra);
                reas_sb_append(helpers_out, line);
            }
            snprintf(
                line, sizeof(line), "    }\n    return texture(%s[0], uv%s);\n}\n\n", name, extra);
            reas_sb_append(helpers_out, line);
        }
    }
    set_str_free(&used_samplers);

    return reas_sb_detach(&res);
}

static char *rewrite_body_glsl(const char *body,
                               const char *color_out_name,
                               bool is_vertex,
                               bool vulkan_semantics)
{
    if (!body)
        return reas_strdup("");
    reas_sb_t sb;
    reas_sb_init_cap(&sb, strlen(body) + 64);
    reas_sb_append(&sb, body);

    if (is_vertex)
    {
        rewrite_alias(&sb, "position", "gl_Position");
        reas_replace_word(&sb, "SE_VERTEX_ID", vulkan_semantics ? "gl_VertexIndex" : "gl_VertexID");
        reas_replace_word(
            &sb, "SE_INSTANCE_ID", vulkan_semantics ? "gl_InstanceIndex" : "gl_InstanceID");
    }
    else
    {
        rewrite_alias(&sb, "color", color_out_name ? color_out_name : "outColor");
    }

    return reas_sb_detach(&sb);
}

static bool fragment_uses_default_out(const reas_stage_ast_t *f)
{
    if ((f->body && (strstr(f->body, "outColor") || strstr(f->body, "out_color"))) ||
        (f->raw_code && (strstr(f->raw_code, "outColor") || strstr(f->raw_code, "out_color"))))
        return true;

    char *probe = rewrite_body_glsl(f->body, "outColor", false, false);
    bool uses = strstr(probe, "outColor") != NULL;
    free(probe);
    return uses;
}

static char *strip_raw_uniforms_vulkan(const char *raw,
                                       var_array_t *out_vars,
                                       const reas_stage_ast_t *stage_ast,
                                       const vulkan_binding_plan_t *plan)
{
    if (!raw || !*raw)
        return reas_strdup("");
    set_str_t declared_names;
    set_str_init(&declared_names);
    for (size_t i = 0; i < stage_ast->var_count; ++i)
    {
        set_str_add(&declared_names, stage_ast->vars[i].name);
    }

    reas_sb_t res;
    reas_sb_init_cap(&res, strlen(raw) + 64);

    const char *p = raw;
    while (*p)
    {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char *line = reas_strndup(p, len);
        p = eol ? eol + 1 : p + len;

        char *tl = reas_trim_dup(line, len);
        bool is_uniform = reas_starts_with(tl, "uniform ");
        bool is_out = reas_starts_with(tl, "out ") || reas_starts_with(tl, "flat out ");
        bool handled = false;

        if (is_uniform || is_out)
        {
            reas_var_t var;
            if (reas_parse_variable_decl(tl, &var) && var.name && *var.name)
            {
                bool known_type =
                    reas_is_known_glsl_type(var.type) || reas_is_sampler_type(var.type);
                bool has_array = var.array_size && var.array_size[0];
                bool needs_own_ubo =
                    !reas_is_sampler_type(var.type) &&
                    (!known_type || has_array || map_ni_has(&plan->struct_binding, var.name));

                if (is_out && set_str_has(&declared_names, var.name))
                {
                    handled = true;
                }
                else if (is_uniform && !needs_own_ubo && known_type)
                {
                    if (out_vars)
                        var_array_push(out_vars, &var);
                    else
                        reas_var_free(&var);
                    handled = true;
                }
                else if (is_uniform && needs_own_ubo)
                {
                    int binding = map_ni_get(&plan->struct_binding, var.name, 0);
                    reas_sb_append(&res, "layout(set = ");
                    reas_sb_append_int(&res, plan->struct_set);
                    reas_sb_append(&res, ", binding = ");
                    reas_sb_append_int(&res, binding);
                    reas_sb_append(&res, ") uniform _U_");
                    reas_sb_append(&res, var.name);
                    reas_sb_append(&res, "_Block { ");
                    reas_sb_append(&res, var.type);
                    reas_sb_append_c(&res, ' ');
                    reas_sb_append(&res, var.name);
                    if (has_array)
                    {
                        reas_sb_append(&res, "[");
                        reas_sb_append(&res, var.array_size);
                        reas_sb_append(&res, "]");
                    }
                    reas_sb_append(&res, "; };\n");
                    reas_var_free(&var);
                    handled = true;
                }
                else
                {
                    reas_var_free(&var);
                }
            }
        }

        if (!handled)
        {
            reas_sb_append(&res, line);
            reas_sb_append_c(&res, '\n');
        }
        free(line);
        free(tl);
    }

    set_str_free(&declared_names);
    return reas_sb_detach(&res);
}

reas_stage_t reas_gen_opengl33_vertex(const reas_shader_ast_t *ast)
{
    reas_stage_t stage;
    memset(&stage, 0, sizeof(stage));
    if (!ast->vertex.present)
    {
        stage.error = reas_strdup("No vertex stage declared");
        return stage;
    }
    const reas_stage_ast_t *v = &ast->vertex;
    reas_sb_t o;
    reas_sb_init(&o);

    reas_sb_append(&o, "#version 330 core\n");
    reas_sb_append(&o, "// generated by REAS\n");
    reas_sb_append(&o, "// shader: ");
    reas_sb_append(&o, ast->name ? ast->name : "unnamed");
    reas_sb_append(&o, " — vertex\n\n");

    int loc_in = 0;
    for (size_t i = 0; i < v->var_count; ++i)
    {
        const reas_var_t *var = &v->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "in") != 0)
            continue;
        reas_sb_append(&o, "layout(location = ");
        reas_sb_append_int(&o, loc_in);
        loc_in += var_slots(var);
        reas_sb_append(&o, ") ");
        if (var->is_flat)
            reas_sb_append(&o, "flat ");
        reas_sb_append(&o, "in ");
        reas_sb_append(&o, var->type);
        reas_sb_append_c(&o, ' ');
        reas_sb_append(&o, var->name);
        if (var->array_size && var->array_size[0])
        {
            reas_sb_append(&o, "[");
            reas_sb_append(&o, var->array_size);
            reas_sb_append(&o, "]");
        }
        reas_sb_append(&o, ";\n");
    }
    reas_sb_append(&o, "\n");

    for (size_t i = 0; i < v->ubo_count; ++i)
    {
        const reas_ubo_block_t *ubo = &v->ubos[i];
        reas_sb_append(&o, "layout(std140) uniform ");
        reas_sb_append(&o, ubo->block_name);
        reas_sb_append(&o, " {\n");
        for (size_t f = 0; f < ubo->field_count; ++f)
        {
            reas_sb_append(&o, "    ");
            reas_sb_append(&o, ubo->fields[f].type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, ubo->fields[f].name);
            reas_sb_append(&o, ";\n");
        }
        reas_sb_append(&o, "}");
        if (ubo->inst_name && ubo->inst_name[0])
        {
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, ubo->inst_name);
        }
        reas_sb_append(&o, ";\n\n");
    }

    bool has_uniform = false;
    for (size_t i = 0; i < v->var_count; ++i)
    {
        const reas_var_t *var = &v->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "uniform") != 0)
            continue;
        has_uniform = true;
        reas_sb_append(&o, "uniform ");
        reas_sb_append(&o, var->type);
        reas_sb_append_c(&o, ' ');
        reas_sb_append(&o, var->name);
        if (var->array_size && var->array_size[0])
        {
            reas_sb_append(&o, "[");
            reas_sb_append(&o, var->array_size);
            reas_sb_append(&o, "]");
        }
        reas_sb_append(&o, ";\n");
    }
    if (has_uniform)
        reas_sb_append(&o, "\n");

    for (size_t i = 0; i < v->var_count; ++i)
    {
        const reas_var_t *var = &v->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "out") != 0)
            continue;
        if (var->is_flat)
            reas_sb_append(&o, "flat ");
        reas_sb_append(&o, "out ");
        reas_sb_append(&o, var->type);
        reas_sb_append_c(&o, ' ');
        reas_sb_append(&o, var->name);
        if (var->array_size && var->array_size[0])
        {
            reas_sb_append(&o, "[");
            reas_sb_append(&o, var->array_size);
            reas_sb_append(&o, "]");
        }
        reas_sb_append(&o, ";\n");
    }
    reas_sb_append(&o, "\n");

    if (v->raw_code && v->raw_code[0])
    {
        reas_sb_t raw_sb;
        reas_sb_init_cap(&raw_sb, strlen(v->raw_code) + 32);
        reas_sb_append(&raw_sb, v->raw_code);
        reas_replace_word(&raw_sb, "SE_VERTEX_ID", "gl_VertexID");
        reas_replace_word(&raw_sb, "SE_INSTANCE_ID", "gl_InstanceID");
        reas_sb_append(&o, raw_sb.data);
        reas_sb_free(&raw_sb);
        reas_sb_append(&o, "\n");
    }

    char *body = rewrite_body_glsl(v->body, "", true, false);
    reas_sb_append(&o, body);
    reas_sb_append(&o, "\n");
    free(body);

    stage.source = reas_sb_detach(&o);
    stage.ok = true;
    return stage;
}

reas_stage_t reas_gen_opengl33_fragment(const reas_shader_ast_t *ast)
{
    reas_stage_t stage;
    memset(&stage, 0, sizeof(stage));
    if (!ast->fragment.present)
    {
        stage.error = reas_strdup("No fragment stage declared");
        return stage;
    }
    const reas_stage_ast_t *f = &ast->fragment;
    reas_sb_t o;
    reas_sb_init(&o);

    reas_sb_append(&o, "#version 330 core\n");
    reas_sb_append(&o, "// generated by REAS\n");
    reas_sb_append(&o, "// shader: ");
    reas_sb_append(&o, ast->name ? ast->name : "unnamed");
    reas_sb_append(&o, " — fragment\n\n");

    for (size_t i = 0; i < f->var_count; ++i)
    {
        const reas_var_t *var = &f->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "in") != 0)
            continue;
        if (var->is_flat)
            reas_sb_append(&o, "flat ");
        reas_sb_append(&o, "in ");
        reas_sb_append(&o, var->type);
        reas_sb_append_c(&o, ' ');
        reas_sb_append(&o, var->name);
        if (var->array_size && var->array_size[0])
        {
            reas_sb_append(&o, "[");
            reas_sb_append(&o, var->array_size);
            reas_sb_append(&o, "]");
        }
        reas_sb_append(&o, ";\n");
    }
    reas_sb_append(&o, "\n");

    for (size_t i = 0; i < f->ubo_count; ++i)
    {
        const reas_ubo_block_t *ubo = &f->ubos[i];
        reas_sb_append(&o, "layout(std140) uniform ");
        reas_sb_append(&o, ubo->block_name);
        reas_sb_append(&o, " {\n");
        for (size_t fld = 0; fld < ubo->field_count; ++fld)
        {
            reas_sb_append(&o, "    ");
            reas_sb_append(&o, ubo->fields[fld].type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, ubo->fields[fld].name);
            reas_sb_append(&o, ";\n");
        }
        reas_sb_append(&o, "}");
        if (ubo->inst_name && ubo->inst_name[0])
        {
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, ubo->inst_name);
        }
        reas_sb_append(&o, ";\n\n");
    }

    for (size_t i = 0; i < f->var_count; ++i)
    {
        const reas_var_t *var = &f->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "uniform") != 0)
            continue;
        reas_sb_append(&o, "uniform ");
        reas_sb_append(&o, var->type);
        reas_sb_append_c(&o, ' ');
        reas_sb_append(&o, var->name);
        if (var->array_size && var->array_size[0])
        {
            reas_sb_append(&o, "[");
            reas_sb_append(&o, var->array_size);
            reas_sb_append(&o, "]");
        }
        reas_sb_append(&o, ";\n");
    }
    reas_sb_append(&o, "\n");

    const char *color_out = "outColor";
    bool has_explicit_out = false;
    for (size_t i = 0; i < f->var_count; ++i)
    {
        const reas_var_t *var = &f->vars[i];
        if (var->qualifier && strcmp(var->qualifier, "out") == 0)
        {
            reas_sb_append(&o, "out ");
            reas_sb_append(&o, var->type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, var->name);
            reas_sb_append(&o, ";\n");
            if (!has_explicit_out)
            {
                color_out = var->name;
                has_explicit_out = true;
            }
        }
    }
    if (!has_explicit_out)
    {
        bool uses_color_out = fragment_uses_default_out(f);
        if (uses_color_out)
        {
            reas_sb_append(&o, "out vec4 outColor;\n");
        }
    }
    reas_sb_append(&o, "\n");

    reas_sb_t code;
    reas_sb_init(&code);
    if (f->raw_code && f->raw_code[0])
    {
        reas_sb_append(&code, f->raw_code);
        reas_sb_append(&code, "\n");
    }
    char *body = rewrite_body_glsl(f->body, color_out, false, false);
    reas_sb_append(&code, body);
    free(body);

    reas_sb_t helpers;
    reas_sb_init(&helpers);
    char *rewritten_body = rewrite_gl33_sampler_array_calls(code.data, f, &helpers);
    reas_sb_free(&code);

    if (helpers.data)
        reas_sb_append(&o, helpers.data);
    reas_sb_free(&helpers);

    reas_sb_append(&o, rewritten_body);
    reas_sb_append(&o, "\n");
    free(rewritten_body);

    stage.source = reas_sb_detach(&o);
    stage.ok = true;
    return stage;
}

reas_stage_t reas_gen_vulkan_vertex(const reas_shader_ast_t *ast)
{
    reas_stage_t stage;
    memset(&stage, 0, sizeof(stage));
    if (!ast->vertex.present)
    {
        stage.error = reas_strdup("No vertex stage");
        return stage;
    }
    const reas_stage_ast_t *v = &ast->vertex;
    reas_sb_t o;
    reas_sb_init(&o);

    reas_sb_append(&o, "#version 450\n");
    reas_sb_append(&o, "// Generated by REAS (RabbitEngine Auto-translation of Shaders)\n");
    reas_sb_append(&o, "// Shader: ");
    reas_sb_append(&o, ast->name ? ast->name : "Unnamed");
    reas_sb_append(&o, " — vertex (Vulkan)\n\n");

    int loc_in = 0;
    for (size_t i = 0; i < v->var_count; ++i)
    {
        const reas_var_t *var = &v->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "in") != 0)
            continue;
        reas_sb_append(&o, "layout(location = ");
        reas_sb_append_int(&o, loc_in);
        loc_in += var_slots(var);
        reas_sb_append(&o, ") ");
        if (var->is_flat)
            reas_sb_append(&o, "flat ");
        reas_sb_append(&o, "in ");
        reas_sb_append(&o, var->type);
        reas_sb_append_c(&o, ' ');
        reas_sb_append(&o, var->name);
        if (var->array_size && var->array_size[0])
        {
            reas_sb_append(&o, "[");
            reas_sb_append(&o, var->array_size);
            reas_sb_append(&o, "]");
        }
        reas_sb_append(&o, ";\n");
    }
    reas_sb_append(&o, "\n");

    vulkan_binding_plan_t plan = compute_vulkan_binding_plan(ast);

    for (size_t i = 0; i < v->ubo_count; ++i)
    {
        const reas_ubo_block_t *ubo = &v->ubos[i];
        int set_n = plan.ubo_set;
        int bind_n = map_ni_get(&plan.ubo_binding, ubo->block_name, 0);
        map_np_get(&plan.explicit_bindings, ubo->block_name, &set_n, &bind_n);

        reas_sb_append(&o, "layout(set = ");
        reas_sb_append_int(&o, set_n);
        reas_sb_append(&o, ", binding = ");
        reas_sb_append_int(&o, bind_n);
        reas_sb_append(&o, ") uniform ");
        reas_sb_append(&o, ubo->block_name);
        reas_sb_append(&o, " {\n");
        for (size_t fld = 0; fld < ubo->field_count; ++fld)
        {
            reas_sb_append(&o, "    ");
            reas_sb_append(&o, ubo->fields[fld].type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, ubo->fields[fld].name);
            reas_sb_append(&o, ";\n");
        }
        reas_sb_append(&o, "}");
        if (ubo->inst_name && ubo->inst_name[0])
        {
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, ubo->inst_name);
        }
        reas_sb_append(&o, ";\n\n");
    }

    var_array_t pc_scalars = collect_push_constant_scalars(ast, NULL);
    if (pc_scalars.count > 0)
    {
        reas_sb_append(&o, "layout(push_constant) uniform _ScalarPC {\n");
        for (size_t i = 0; i < pc_scalars.count; ++i)
        {
            reas_sb_append(&o, "    ");
            reas_sb_append(&o, pc_scalars.items[i].type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, pc_scalars.items[i].name);
            if (pc_scalars.items[i].array_size && pc_scalars.items[i].array_size[0])
            {
                reas_sb_append(&o, "[");
                reas_sb_append(&o, pc_scalars.items[i].array_size);
                reas_sb_append(&o, "]");
            }
            reas_sb_append(&o, ";\n");
        }
        reas_sb_append(&o, "};\n\n");
    }
    var_array_free_shallow(&pc_scalars);

    for (size_t i = 0; i < v->var_count; ++i)
    {
        const reas_var_t *var = &v->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "uniform") != 0)
            continue;
        int exp_set = -1, exp_bind = -1;
        bool has_exp = map_np_get(&plan.explicit_bindings, var->name, &exp_set, &exp_bind);

        if (reas_is_sampler_type(var->type))
        {
            int set_n = has_exp ? exp_set : plan.sampler_set;
            int bind_n = has_exp ? exp_bind : map_ni_get(&plan.sampler_binding, var->name, 0);
            reas_sb_append(&o, "layout(set = ");
            reas_sb_append_int(&o, set_n);
            reas_sb_append(&o, ", binding = ");
            reas_sb_append_int(&o, bind_n);
            reas_sb_append(&o, ") uniform ");
            reas_sb_append(&o, var->type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, var->name);
            if (var->array_size && var->array_size[0])
            {
                reas_sb_append(&o, "[");
                reas_sb_append(&o, var->array_size);
                reas_sb_append(&o, "]");
            }
            reas_sb_append(&o, ";\n");
        }
        else if ((var->array_size && var->array_size[0]) ||
                 map_ni_has(&plan.struct_binding, var->name) || has_exp)
        {
            int set_n = has_exp ? exp_set : plan.struct_set;
            int bind_n = has_exp ? exp_bind : map_ni_get(&plan.struct_binding, var->name, 0);
            reas_sb_append(&o, "layout(set = ");
            reas_sb_append_int(&o, set_n);
            reas_sb_append(&o, ", binding = ");
            reas_sb_append_int(&o, bind_n);
            reas_sb_append(&o, ") uniform _U_");
            reas_sb_append(&o, var->name);
            reas_sb_append(&o, "_Block { ");
            reas_sb_append(&o, var->type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, var->name);
            if (var->array_size && var->array_size[0])
            {
                reas_sb_append(&o, "[");
                reas_sb_append(&o, var->array_size);
                reas_sb_append(&o, "]");
            }
            reas_sb_append(&o, "; };\n");
        }
    }
    reas_sb_append(&o, "\n");

    int loc_o = 0;
    for (size_t i = 0; i < v->var_count; ++i)
    {
        const reas_var_t *var = &v->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "out") != 0)
            continue;
        reas_sb_append(&o, "layout(location = ");
        reas_sb_append_int(&o, loc_o);
        reas_sb_append(&o, ") ");
        if (var->is_flat)
            reas_sb_append(&o, "flat ");
        reas_sb_append(&o, "out ");
        reas_sb_append(&o, var->type);
        reas_sb_append_c(&o, ' ');
        reas_sb_append(&o, var->name);
        if (var->array_size && var->array_size[0])
        {
            reas_sb_append(&o, "[");
            reas_sb_append(&o, var->array_size);
            reas_sb_append(&o, "]");
        }
        reas_sb_append(&o, ";\n");
        loc_o += var_slots(var);
    }
    reas_sb_append(&o, "\n");

    if (v->raw_code && v->raw_code[0])
    {
        var_array_t extra_vars;
        var_array_init(&extra_vars);
        char *filtered = strip_raw_uniforms_vulkan(v->raw_code, &extra_vars, v, &plan);

        bool emitted_extra = false;
        for (size_t i = 0; i < extra_vars.count; ++i)
        {
            const reas_var_t *var = &extra_vars.items[i];
            if (reas_is_sampler_type(var->type))
            {
                reas_sb_append(&o, "layout(set = ");
                reas_sb_append_int(&o, plan.sampler_set);
                reas_sb_append(&o, ", binding = ");
                reas_sb_append_int(&o, map_ni_get(&plan.sampler_binding, var->name, 0));
                reas_sb_append(&o, ") uniform ");
                reas_sb_append(&o, var->type);
                reas_sb_append_c(&o, ' ');
                reas_sb_append(&o, var->name);
                if (var->array_size && var->array_size[0])
                {
                    reas_sb_append(&o, "[");
                    reas_sb_append(&o, var->array_size);
                    reas_sb_append(&o, "]");
                }
                reas_sb_append(&o, ";\n");
                emitted_extra = true;
            }
        }
        if (emitted_extra)
            reas_sb_append(&o, "\n");
        for (size_t i = 0; i < extra_vars.count; ++i)
            reas_var_free(&extra_vars.items[i]);
        var_array_free_shallow(&extra_vars);

        if (filtered && filtered[0])
        {
            reas_sb_t raw_sb;
            reas_sb_init_cap(&raw_sb, strlen(filtered) + 32);
            reas_sb_append(&raw_sb, filtered);
            reas_replace_word(&raw_sb, "SE_VERTEX_ID", "gl_VertexIndex");
            reas_replace_word(&raw_sb, "SE_INSTANCE_ID", "gl_InstanceIndex");
            reas_sb_append(&o, raw_sb.data);
            reas_sb_free(&raw_sb);
            reas_sb_append(&o, "\n");
        }
        free(filtered);
    }

    char *body = rewrite_body_glsl(v->body, "", true, true);
    reas_sb_append(&o, body);
    reas_sb_append(&o, "\n");
    free(body);

    vulkan_binding_plan_free(&plan);
    stage.source = reas_sb_detach(&o);
    stage.ok = true;
    return stage;
}

reas_stage_t reas_gen_vulkan_fragment(const reas_shader_ast_t *ast)
{
    reas_stage_t stage;
    memset(&stage, 0, sizeof(stage));
    if (!ast->fragment.present)
    {
        stage.error = reas_strdup("No fragment stage");
        return stage;
    }
    const reas_stage_ast_t *f = &ast->fragment;
    reas_sb_t o;
    reas_sb_init(&o);

    reas_sb_append(&o, "#version 450\n");
    reas_sb_append(&o, "// generated by REAS\n");
    reas_sb_append(&o, "// shader: ");
    reas_sb_append(&o, ast->name ? ast->name : "unnamed");
    reas_sb_append(&o, " — fragment (vulkan)\n\n");

    map_name_int_t vert_out_locations;
    map_ni_init(&vert_out_locations);
    int loc_out_v = 0;
    for (size_t i = 0; i < ast->vertex.var_count; ++i)
    {
        const reas_var_t *var = &ast->vertex.vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "out") != 0)
            continue;
        map_ni_set(&vert_out_locations, var->name, loc_out_v);
        loc_out_v += var_slots(var);
    }

    int loc_in = 0;
    for (size_t i = 0; i < f->var_count; ++i)
    {
        const reas_var_t *var = &f->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "in") != 0)
            continue;
        int assigned_loc = map_ni_get(&vert_out_locations, var->name, loc_in);
        reas_sb_append(&o, "layout(location = ");
        reas_sb_append_int(&o, assigned_loc);
        reas_sb_append(&o, ") ");
        if (var->is_flat)
            reas_sb_append(&o, "flat ");
        reas_sb_append(&o, "in ");
        reas_sb_append(&o, var->type);
        reas_sb_append_c(&o, ' ');
        reas_sb_append(&o, var->name);
        if (var->array_size && var->array_size[0])
        {
            reas_sb_append(&o, "[");
            reas_sb_append(&o, var->array_size);
            reas_sb_append(&o, "]");
        }
        reas_sb_append(&o, ";\n");
        loc_in = assigned_loc + var_slots(var);
    }
    reas_sb_append(&o, "\n");
    map_ni_free(&vert_out_locations);

    vulkan_binding_plan_t plan = compute_vulkan_binding_plan(ast);

    for (size_t i = 0; i < f->ubo_count; ++i)
    {
        const reas_ubo_block_t *ubo = &f->ubos[i];
        int set_n = plan.ubo_set;
        int bind_n = map_ni_get(&plan.ubo_binding, ubo->block_name, 0);
        map_np_get(&plan.explicit_bindings, ubo->block_name, &set_n, &bind_n);

        reas_sb_append(&o, "layout(set = ");
        reas_sb_append_int(&o, set_n);
        reas_sb_append(&o, ", binding = ");
        reas_sb_append_int(&o, bind_n);
        reas_sb_append(&o, ") uniform ");
        reas_sb_append(&o, ubo->block_name);
        reas_sb_append(&o, " {\n");
        for (size_t fld = 0; fld < ubo->field_count; ++fld)
        {
            reas_sb_append(&o, "    ");
            reas_sb_append(&o, ubo->fields[fld].type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, ubo->fields[fld].name);
            reas_sb_append(&o, ";\n");
        }
        reas_sb_append(&o, "}");
        if (ubo->inst_name && ubo->inst_name[0])
        {
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, ubo->inst_name);
        }
        reas_sb_append(&o, ";\n\n");
    }

    var_array_t pc_scalars = collect_push_constant_scalars(ast, NULL);
    if (pc_scalars.count > 0)
    {
        reas_sb_append(&o, "layout(push_constant) uniform _ScalarPC {\n");
        for (size_t i = 0; i < pc_scalars.count; ++i)
        {
            reas_sb_append(&o, "    ");
            reas_sb_append(&o, pc_scalars.items[i].type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, pc_scalars.items[i].name);
            if (pc_scalars.items[i].array_size && pc_scalars.items[i].array_size[0])
            {
                reas_sb_append(&o, "[");
                reas_sb_append(&o, pc_scalars.items[i].array_size);
                reas_sb_append(&o, "]");
            }
            reas_sb_append(&o, ";\n");
        }
        reas_sb_append(&o, "};\n\n");
    }
    var_array_free_shallow(&pc_scalars);

    for (size_t i = 0; i < f->var_count; ++i)
    {
        const reas_var_t *var = &f->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "uniform") != 0)
            continue;
        int exp_set = -1, exp_bind = -1;
        bool has_exp = map_np_get(&plan.explicit_bindings, var->name, &exp_set, &exp_bind);

        if (reas_is_sampler_type(var->type))
        {
            int set_n = has_exp ? exp_set : plan.sampler_set;
            int bind_n = has_exp ? exp_bind : map_ni_get(&plan.sampler_binding, var->name, 0);
            reas_sb_append(&o, "layout(set = ");
            reas_sb_append_int(&o, set_n);
            reas_sb_append(&o, ", binding = ");
            reas_sb_append_int(&o, bind_n);
            reas_sb_append(&o, ") uniform ");
            reas_sb_append(&o, var->type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, var->name);
            if (var->array_size && var->array_size[0])
            {
                reas_sb_append(&o, "[");
                reas_sb_append(&o, var->array_size);
                reas_sb_append(&o, "]");
            }
            reas_sb_append(&o, ";\n");
        }
        else if ((var->array_size && var->array_size[0]) ||
                 map_ni_has(&plan.struct_binding, var->name) || has_exp)
        {
            int set_n = has_exp ? exp_set : plan.struct_set;
            int bind_n = has_exp ? exp_bind : map_ni_get(&plan.struct_binding, var->name, 0);
            reas_sb_append(&o, "layout(set = ");
            reas_sb_append_int(&o, set_n);
            reas_sb_append(&o, ", binding = ");
            reas_sb_append_int(&o, bind_n);
            reas_sb_append(&o, ") uniform _U_");
            reas_sb_append(&o, var->name);
            reas_sb_append(&o, "_Block { ");
            reas_sb_append(&o, var->type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, var->name);
            if (var->array_size && var->array_size[0])
            {
                reas_sb_append(&o, "[");
                reas_sb_append(&o, var->array_size);
                reas_sb_append(&o, "]");
            }
            reas_sb_append(&o, "; };\n");
        }
    }
    reas_sb_append(&o, "\n");

    const char *color_out = "outColor";
    bool has_out = false;
    int loc_out = 0;
    for (size_t i = 0; i < f->var_count; ++i)
    {
        const reas_var_t *var = &f->vars[i];
        if (var->qualifier && strcmp(var->qualifier, "out") == 0)
        {
            reas_sb_append(&o, "layout(location = ");
            reas_sb_append_int(&o, loc_out++);
            reas_sb_append(&o, ") out ");
            reas_sb_append(&o, var->type);
            reas_sb_append_c(&o, ' ');
            reas_sb_append(&o, var->name);
            reas_sb_append(&o, ";\n");
            if (!has_out)
            {
                color_out = var->name;
                has_out = true;
            }
        }
    }
    if (!has_out)
    {
        bool uses_color_out = fragment_uses_default_out(f);
        if (uses_color_out)
        {
            reas_sb_append(&o, "layout(location = 0) out vec4 outColor;\n");
        }
    }
    reas_sb_append(&o, "\n");

    if (f->raw_code && f->raw_code[0])
    {
        var_array_t extra_vars;
        var_array_init(&extra_vars);
        char *filtered = strip_raw_uniforms_vulkan(f->raw_code, &extra_vars, f, &plan);

        bool emitted_extra = false;
        for (size_t i = 0; i < extra_vars.count; ++i)
        {
            const reas_var_t *var = &extra_vars.items[i];
            if (reas_is_sampler_type(var->type))
            {
                reas_sb_append(&o, "layout(set = ");
                reas_sb_append_int(&o, plan.sampler_set);
                reas_sb_append(&o, ", binding = ");
                reas_sb_append_int(&o, map_ni_get(&plan.sampler_binding, var->name, 0));
                reas_sb_append(&o, ") uniform ");
                reas_sb_append(&o, var->type);
                reas_sb_append_c(&o, ' ');
                reas_sb_append(&o, var->name);
                if (var->array_size && var->array_size[0])
                {
                    reas_sb_append(&o, "[");
                    reas_sb_append(&o, var->array_size);
                    reas_sb_append(&o, "]");
                }
                reas_sb_append(&o, ";\n");
                emitted_extra = true;
            }
        }
        if (emitted_extra)
            reas_sb_append(&o, "\n");
        for (size_t i = 0; i < extra_vars.count; ++i)
            reas_var_free(&extra_vars.items[i]);
        var_array_free_shallow(&extra_vars);

        if (filtered && filtered[0])
        {
            reas_sb_append(&o, filtered);
            reas_sb_append(&o, "\n");
        }
        free(filtered);
    }

    char *body = rewrite_body_glsl(f->body, color_out, false, false);
    reas_sb_append(&o, body);
    reas_sb_append(&o, "\n");
    free(body);

    vulkan_binding_plan_free(&plan);
    stage.source = reas_sb_detach(&o);
    stage.ok = true;
    return stage;
}

typedef struct
{
    const reas_stage_ast_t *stage;
    set_str_t matrices; // names known to hold a matrix: variables, block fields, locals, parameters
    set_str_t arrays;   // those of them that are arrays: only `name[i]` is a matrix
} hlsl_ctx_t;

static bool is_ident_start_char(char c)
{
    return isalpha((unsigned char)c) || c == '_';
}

static bool is_glsl_matrix_type_name(const char *t)
{
    if (!t || strncmp(t, "mat", 3) != 0)
        return false;
    size_t n = strlen(t);
    if (n == 4)
        return t[3] >= '2' && t[3] <= '4';
    if (n == 6)
        return t[3] >= '2' && t[3] <= '4' && t[4] == 'x' && t[5] >= '2' && t[5] <= '4';
    return false;
}

static bool is_hlsl_matrix_ctor(const char *n, size_t len)
{
    return len == 8 && strncmp(n, "float", 5) == 0 && n[5] >= '2' && n[5] <= '4' && n[6] == 'x' &&
           n[7] >= '2' && n[7] <= '4';
}

static void hlsl_replace_var_ref(reas_sb_t *sb, const char *from, const char *to)
{
    if (!sb->data || !from || !*from)
        return;
    size_t fl = strlen(from);
    const char *src = sb->data;
    reas_sb_t res;
    reas_sb_init_cap(&res, strlen(src) + 16);
    const char *p = src;
    while (*p)
    {
        const char *f = strstr(p, from);
        if (!f)
        {
            reas_sb_append(&res, p);
            break;
        }
        bool left_ok = (f == src) || (!reas_is_ident_char(f[-1]) && f[-1] != '.');
        bool right_ok = !reas_is_ident_char(f[fl]);
        reas_sb_append_len(&res, p, (size_t)(f - p));
        if (left_ok && right_ok)
            reas_sb_append(&res, to);
        else
            reas_sb_append_len(&res, f, fl);
        p = f + fl;
    }
    reas_sb_free(sb);
    *sb = res;
}

static void hlsl_strip_instance_prefix(reas_sb_t *sb, const char *inst)
{
    if (!sb->data || !inst || !*inst)
        return;
    size_t il = strlen(inst);
    const char *src = sb->data;
    reas_sb_t res;
    reas_sb_init_cap(&res, strlen(src) + 16);
    const char *p = src;
    while (*p)
    {
        const char *f = strstr(p, inst);
        if (!f)
        {
            reas_sb_append(&res, p);
            break;
        }
        bool left_ok = (f == src) || (!reas_is_ident_char(f[-1]) && f[-1] != '.');
        reas_sb_append_len(&res, p, (size_t)(f - p));
        if (left_ok && f[il] == '.')
            p = f + il + 1;
        else
        {
            reas_sb_append_len(&res, f, il);
            p = f + il;
        }
    }
    reas_sb_free(sb);
    *sb = res;
}

static void hlsl_rewrite_texture_calls(reas_sb_t *sb, const char *fn, const char *method)
{
    if (!sb->data)
        return;
    size_t fl = strlen(fn);
    const char *src = sb->data;
    reas_sb_t res;
    reas_sb_init_cap(&res, strlen(src) + 64);
    const char *p = src;
    while (*p)
    {
        const char *f = strstr(p, fn);
        if (!f)
        {
            reas_sb_append(&res, p);
            break;
        }
        bool left_ok = (f == src) || (!reas_is_ident_char(f[-1]) && f[-1] != '.');
        if (!left_ok || f[fl] != '(')
        {
            reas_sb_append_len(&res, p, (size_t)(f - p) + fl);
            p = f + fl;
            continue;
        }

        const char *a = f + fl + 1;
        while (*a && isspace((unsigned char)*a))
            a++;
        const char *name_start = a;
        while (*a && reas_is_ident_char(*a))
            a++;
        size_t name_len = (size_t)(a - name_start);
        const char *name_end = a;
        if (name_len == 0)
        {
            reas_sb_append_len(&res, p, (size_t)(f - p) + fl);
            p = f + fl;
            continue;
        }
        if (*a == '[') // sampler array element
        {
            int depth = 0;
            while (*a)
            {
                if (*a == '[')
                    depth++;
                else if (*a == ']' && --depth == 0)
                {
                    a++;
                    break;
                }
                a++;
            }
        }
        const char *index_end = a;
        while (*a && isspace((unsigned char)*a))
            a++;
        if (*a != ',')
        {
            reas_sb_append_len(&res, p, (size_t)(f - p) + fl);
            p = f + fl;
            continue;
        }
        a++;
        while (*a && isspace((unsigned char)*a))
            a++;
        const char *args_start = a;
        int depth = 1;
        while (*a && depth > 0)
        {
            if (*a == '(')
                depth++;
            else if (*a == ')' && --depth == 0)
                break;
            a++;
        }
        if (depth != 0)
        {
            reas_sb_append(&res, p);
            break;
        }

        reas_sb_append_len(&res, p, (size_t)(f - p));
        reas_sb_append_len(&res, name_start, (size_t)(index_end - name_start)); // tex or tex[i]
        reas_sb_append_c(&res, '.');
        reas_sb_append(&res, method);
        reas_sb_append_c(&res, '(');
        reas_sb_append_len(&res, name_start, (size_t)(name_end - name_start));
        reas_sb_append(&res, "_Smp, ");
        reas_sb_append_len(&res, args_start, (size_t)(a - args_start));
        reas_sb_append_c(&res, ')');
        p = a + 1;
    }
    reas_sb_free(sb);
    *sb = res;
}

static void hlsl_collect_matrices(hlsl_ctx_t *ctx, const char *s)
{
    if (!s)
        return;
    size_t i = 0;
    while (s[i])
    {
        if (!is_ident_start_char(s[i]) || (i > 0 && reas_is_ident_char(s[i - 1])))
        {
            i++;
            continue;
        }
        size_t j = i;
        while (reas_is_ident_char(s[j]))
            j++;
        char word[16] = {0};
        if (j - i < sizeof(word))
            memcpy(word, s + i, j - i);
        if (word[0] && is_glsl_matrix_type_name(word))
        {
            size_t k = j;
            while (isspace((unsigned char)s[k]))
                k++;
            if (is_ident_start_char(s[k]))
            {
                size_t e = k;
                while (reas_is_ident_char(s[e]))
                    e++;
                size_t m = e;
                while (isspace((unsigned char)s[m]))
                    m++;
                char *name = reas_strndup(s + k, e - k);
                set_str_add(&ctx->matrices, name); // also functions returning a matrix
                if (s[m] == '[')
                    set_str_add(&ctx->arrays, name);
                free(name);
            }
        }
        i = j;
    }
}

static void hlsl_ctx_init(hlsl_ctx_t *ctx, const reas_stage_ast_t *st)
{
    ctx->stage = st;
    set_str_init(&ctx->matrices);
    set_str_init(&ctx->arrays);
    for (size_t i = 0; i < st->var_count; ++i)
    {
        if (!is_glsl_matrix_type_name(st->vars[i].type))
            continue;
        set_str_add(&ctx->matrices, st->vars[i].name);
        if (st->vars[i].array_size)
            set_str_add(&ctx->arrays, st->vars[i].name);
    }
    for (size_t b = 0; b < st->ubo_count; ++b)
    {
        for (size_t f = 0; f < st->ubos[b].field_count; ++f)
        {
            if (!is_glsl_matrix_type_name(st->ubos[b].fields[f].type))
                continue;
            const char *field = st->ubos[b].fields[f].name;
            char *name = reas_strndup(field, strcspn(field, "[ "));
            set_str_add(&ctx->matrices, name);
            if (strchr(field, '['))
                set_str_add(&ctx->arrays, name);
            free(name);
        }
    }
    hlsl_collect_matrices(ctx, st->body);
    hlsl_collect_matrices(ctx, st->raw_code);
}

static void hlsl_ctx_free(hlsl_ctx_t *ctx)
{
    set_str_free(&ctx->matrices);
    set_str_free(&ctx->arrays);
}

typedef struct
{
    long start; // first character of the term
    long end;   // one past the last character
    bool valid;
    bool is_matrix;
} hlsl_term_t;

static long match_forward(const char *s, long i, char open, char close)
{
    int depth = 0;
    for (; s[i]; ++i)
    {
        if (s[i] == open)
            depth++;
        else if (s[i] == close && --depth == 0)
            return i;
    }
    return -1;
}

static long match_backward(const char *s, long i, char open, char close)
{
    int depth = 0;
    for (; i >= 0; --i)
    {
        if (s[i] == close)
            depth++;
        else if (s[i] == open && --depth == 0)
            return i;
    }
    return -1;
}

static bool term_ident_is_matrix(const hlsl_ctx_t *ctx, const char *s, long a, long b, bool is_call)
{
    char name[128];
    size_t n = (size_t)(b - a);
    if (n == 0 || n >= sizeof(name))
        return false;
    memcpy(name, s + a, n);
    name[n] = '\0';
    if (is_call)
        return strcmp(name, "__REAS_MM") == 0 || is_hlsl_matrix_ctor(name, n) ||
               strcmp(name, "transpose") == 0 || strcmp(name, "inverse") == 0 ||
               (reas_starts_with(name, "reas_m") && n == 7) || set_str_has(&ctx->matrices, name);
    if (!set_str_has(&ctx->matrices, name))
        return false;
    int indices = 0;
    for (long i = b; s[i] == '['; ++indices)
    {
        int depth = 0;
        do
            depth += (s[i] == '[') - (s[i] == ']');
        while (s[++i] && depth > 0);
    }
    return indices == (set_str_has(&ctx->arrays, name) ? 1 : 0);
}

static hlsl_term_t hlsl_term_right(const char *s, long i, const hlsl_ctx_t *ctx);

// `(view * model)` once rewritten, or `(m)`
static bool group_is_matrix(const hlsl_ctx_t *ctx, const char *s, long open, long close)
{
    hlsl_term_t t = hlsl_term_right(s, open + 1, ctx);
    long e = t.end;
    while (t.valid && isspace((unsigned char)s[e]))
        e++;
    return t.valid && e == close && t.is_matrix;
}

static hlsl_term_t hlsl_term_right(const char *s, long i, const hlsl_ctx_t *ctx)
{
    hlsl_term_t t = {0, 0, false, false};
    while (isspace((unsigned char)s[i]))
        i++;
    t.start = i;

    long last_a = -1, last_b = -1;
    bool last_call = false;
    bool group = false;

    if (s[i] == '(')
    {
        long j = match_forward(s, i, '(', ')');
        if (j < 0)
            return t;
        group = group_is_matrix(ctx, s, i, j);
        i = j + 1;
    }
    else if (is_ident_start_char(s[i]))
    {
        long a = i;
        while (reas_is_ident_char(s[i]))
            i++;
        last_a = a;
        last_b = i;
    }
    else if (isdigit((unsigned char)s[i]) || (s[i] == '.' && isdigit((unsigned char)s[i + 1])))
    {
        while (reas_is_ident_char(s[i]) || s[i] == '.')
            i++;
        t.end = i;
        t.valid = true;
        return t;
    }
    else
        return t;

    for (;;)
    {
        if (s[i] == '(' && last_a >= 0)
        {
            long j = match_forward(s, i, '(', ')');
            if (j < 0)
                return t;
            i = j + 1;
            last_call = true;
        }
        else if (s[i] == '[')
        {
            long j = match_forward(s, i, '[', ']');
            if (j < 0)
                return t;
            i = j + 1;
        }
        else if (s[i] == '.' && is_ident_start_char(s[i + 1]))
        {
            i++;
            long a = i;
            while (reas_is_ident_char(s[i]))
                i++;
            last_a = a;
            last_b = i;
            last_call = false;
            group = false;
        }
        else
            break;
    }

    t.end = i;
    t.valid = true;
    t.is_matrix = group || (last_a >= 0 && term_ident_is_matrix(ctx, s, last_a, last_b, last_call));
    return t;
}

static hlsl_term_t hlsl_term_left(const char *s, long i, const hlsl_ctx_t *ctx)
{
    hlsl_term_t t = {0, 0, false, false};
    while (i >= 0 && isspace((unsigned char)s[i]))
        i--;
    if (i < 0)
        return t;
    t.end = i + 1;

    long last_a = -1, last_b = -1;
    bool last_call = false;
    bool first = true;

    for (;;)
    {
        bool call = false;
        if (s[i] == ')')
        {
            long j = match_backward(s, i, '(', ')');
            if (j < 0)
                return t;
            i = j - 1;
            if (i >= 0 && reas_is_ident_char(s[i]))
                call = true;
            else
            {
                t.start = j;
                t.is_matrix = first && group_is_matrix(ctx, s, j, t.end - 1);
                if (first)
                    last_a = -1;
                first = false;
                // a group may still be a member chain base: `(a).x` is not handled
                t.valid = true;
                return t;
            }
        }
        else if (s[i] == ']')
        {
            long j = match_backward(s, i, '[', ']');
            if (j < 0)
                return t;
            i = j - 1;
            if (i < 0 || !reas_is_ident_char(s[i]))
                return t;
        }
        else if (!reas_is_ident_char(s[i]))
            return t;

        long b = i + 1;
        while (i >= 0 && reas_is_ident_char(s[i]))
            i--;
        long a = i + 1;
        if (first)
        {
            last_a = a;
            last_b = b;
            last_call = call;
            first = false;
        }
        t.start = a;

        if (i >= 1 && s[i] == '.')
        {
            i--;
            continue;
        }
        break;
    }

    t.valid = true;
    t.is_matrix = last_a >= 0 && term_ident_is_matrix(ctx, s, last_a, last_b, last_call);
    return t;
}

// `v *= m` -> `v = v * (m)`, so the product rewrite below sees it
static void hlsl_expand_compound_mul(reas_sb_t *sb, const hlsl_ctx_t *ctx)
{
    for (long i = 1; sb->data && sb->data[0] && sb->data[i]; ++i)
    {
        const char *s = sb->data;
        if (s[i] != '*' || s[i + 1] != '=' || s[i - 1] == '/')
            continue;
        hlsl_term_t l = hlsl_term_left(s, i - 1, ctx);
        hlsl_term_t r = hlsl_term_right(s, i + 2, ctx);
        if (!l.valid || !r.valid || !(l.is_matrix || r.is_matrix))
            continue;
        long end = i + 2;
        for (int depth = 0; s[end] && !(depth == 0 && strchr(";,)", s[end])); ++end)
            depth += (s[end] == '(') - (s[end] == ')');

        reas_sb_t res;
        reas_sb_init(&res);
        reas_sb_append_len(&res, s, (size_t)i);
        reas_sb_append(&res, "= ");
        reas_sb_append_len(&res, s + l.start, (size_t)(l.end - l.start));
        reas_sb_append(&res, " * (");
        reas_sb_append_len(&res, s + r.start, (size_t)(end - r.start));
        reas_sb_append_c(&res, ')');
        reas_sb_append(&res, s + end);
        reas_sb_free(sb);
        *sb = res;
    }
}

static void hlsl_rewrite_matrix_mul(reas_sb_t *sb, const hlsl_ctx_t *ctx)
{
    hlsl_expand_compound_mul(sb, ctx);
    for (int guard = 0; guard < 100000 && sb->data; ++guard)
    {
        const char *s = sb->data;
        size_t len = strlen(s);
        bool changed = false;

        for (size_t i = 0; i < len; ++i)
        {
            if (s[i] != '*' || s[i + 1] == '=' || s[i + 1] == '/' || (i > 0 && s[i - 1] == '/'))
                continue;

            hlsl_term_t l = hlsl_term_left(s, (long)i - 1, ctx);
            hlsl_term_t r = hlsl_term_right(s, (long)i + 1, ctx);
            if (!l.valid || !r.valid || !(l.is_matrix || r.is_matrix))
                continue;

            // `a / b * M` and `a % b * M` bind differently: leave those alone
            long k = l.start - 1;
            while (k >= 0 && isspace((unsigned char)s[k]))
                k--;
            if (k >= 0 && (s[k] == '/' || s[k] == '%'))
                continue;

            reas_sb_t res;
            reas_sb_init_cap(&res, len + 32);
            reas_sb_append_len(&res, s, (size_t)l.start);
            reas_sb_append(&res, (l.is_matrix && r.is_matrix) ? "__REAS_MM(" : "__REAS_MV(");
            // operands swap because HLSL code holds transposed matrices
            reas_sb_append_len(&res, s + r.start, (size_t)(r.end - r.start));
            reas_sb_append(&res, ", ");
            reas_sb_append_len(&res, s + l.start, (size_t)(l.end - l.start));
            reas_sb_append_c(&res, ')');
            reas_sb_append(&res, s + r.end);
            reas_sb_free(sb);
            *sb = res;
            changed = true;
            break;
        }
        if (!changed)
            break;
    }
    reas_replace_all(sb, "__REAS_MM(", "mul(");
    reas_replace_all(sb, "__REAS_MV(", "mul(");
}

// length of `floatN`, `intN`, `uintN`, `boolN`, `doubleN`, `floatRxC`, `float`, `int` at `p`
static size_t hlsl_type_len(const char *p, bool *is_vec, bool *is_mat)
{
    static const char *const bases[] = {"float", "uint", "int", "bool", "double"};
    for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); ++i)
    {
        size_t n = strlen(bases[i]);
        if (strncmp(p, bases[i], n) != 0)
            continue;
        *is_vec = p[n] >= '2' && p[n] <= '4';
        *is_mat = *is_vec && p[n + 1] == 'x' && p[n + 2] >= '2' && p[n + 2] <= '4';
        size_t len = n + (*is_mat ? 3 : *is_vec ? 1 : 0);
        *is_vec = *is_vec && !*is_mat;
        return reas_is_ident_char(p[len]) ? 0 : len;
    }
    return 0;
}

static int split_args(const char *s, long open, long close, long *commas, int max)
{
    int count = 0, depth = 0;
    for (long i = open + 1; i < close; ++i)
    {
        if (s[i] == '(' || s[i] == '[' || s[i] == '{')
            depth++;
        else if (s[i] == ')' || s[i] == ']' || s[i] == '}')
            depth--;
        else if (s[i] == ',' && depth == 0)
        {
            if (count < max)
                commas[count] = i;
            count++;
        }
    }
    return count;
}

static void splice(reas_sb_t *sb, long from, long to, const char *text)
{
    reas_sb_t res;
    reas_sb_init(&res);
    reas_sb_append_len(&res, sb->data, (size_t)from);
    reas_sb_append(&res, text);
    reas_sb_append(&res, sb->data + to);
    reas_sb_free(sb);
    *sb = res;
}

// `float3(x)` needs a cast, `float3x3(x)` a helper, `float[2](a, b)` braces
static void hlsl_rewrite_constructors(reas_sb_t *sb)
{
    // from the end, so inner constructors are handled before the outer ones
    for (long i = sb->data ? (long)strlen(sb->data) - 1 : -1; i >= 0; --i)
    {
        const char *s = sb->data;
        bool is_vec = false, is_mat = false;
        if (i > 0 && (reas_is_ident_char(s[i - 1]) || s[i - 1] == '.'))
            continue;
        size_t len = hlsl_type_len(s + i, &is_vec, &is_mat);
        if (!len)
            continue;
        long open = i + (long)len;
        bool array = false;
        while (isspace((unsigned char)s[open]))
            open++;
        if (s[open] == '[')
        {
            long rb = match_forward(s, open, '[', ']');
            if (rb < 0)
                continue;
            open = rb + 1;
            array = true;
        }
        if (s[open] != '(')
            continue;
        long close = match_forward(s, open, '(', ')');
        if (close < 0)
            continue;

        long commas[1];
        bool single = split_args(s, open, close, commas, 1) == 0;
        reas_sb_t r;
        reas_sb_init(&r);
        if (array)
        {
            reas_sb_append(&r, "{");
            reas_sb_append_len(&r, s + open + 1, (size_t)(close - open - 1));
            reas_sb_append(&r, "}");
        }
        else if (single && is_vec)
        {
            reas_sb_append(&r, "((");
            reas_sb_append_len(&r, s + i, len);
            reas_sb_append(&r, ")(");
            reas_sb_append_len(&r, s + open + 1, (size_t)(close - open - 1));
            reas_sb_append(&r, "))");
        }
        else if (single && is_mat && s[i + 5] == s[i + 7])
        {
            reas_sb_append(&r, "reas_m");
            reas_sb_append_c(&r, s[i + 5]);
            reas_sb_append_len(&r, s + open, (size_t)(close - open + 1));
        }
        if (r.data)
            splice(sb, i, close + 1, r.data);
        reas_sb_free(&r);
    }
}

static const char *stage_var_type(const reas_stage_ast_t *st, const char *name, size_t n)
{
    for (size_t i = 0; i < st->var_count; ++i)
        if (strlen(st->vars[i].name) == n && strncmp(st->vars[i].name, name, n) == 0)
            return st->vars[i].type;
    return "";
}

// calls that hlsl_rewrite_texture_calls does not cover: shadow, bias, grad, fetch, size, atan
static void hlsl_rewrite_calls(reas_sb_t *sb, const reas_stage_ast_t *st)
{
    static const char *const fns[] = {
        "texture", "textureLod", "textureGrad", "texelFetch", "textureSize", "atan"};
    for (long i = sb->data ? (long)strlen(sb->data) - 1 : -1; i >= 0; --i)
    {
        const char *s = sb->data;
        if (i > 0 && (reas_is_ident_char(s[i - 1]) || s[i - 1] == '.'))
            continue;
        int fn = -1;
        for (int k = 0; k < 6; ++k)
        {
            size_t n = strlen(fns[k]);
            if (strncmp(s + i, fns[k], n) == 0 && s[i + (long)n] == '(')
                fn = k;
        }
        if (fn < 0)
            continue;
        long open = i + (long)strlen(fns[fn]);
        long close = match_forward(s, open, '(', ')');
        if (close < 0)
            continue;
        long commas[3];
        int nc = split_args(s, open, close, commas, 3);

        if (fn == 5)
        {
            if (nc == 1)
                splice(sb, i + 4, i + 4, "2");
            continue;
        }
        if (nc < 1 || nc > 3)
            continue;
        char *arg[4] = {0};
        long from = open + 1;
        for (int k = 0; k <= nc; ++k)
        {
            long to = k < nc ? commas[k] : close;
            arg[k] = reas_trim_dup(s + from, (size_t)(to - from));
            from = to + 1;
        }
        size_t name_len = strcspn(arg[0], "[ ");
        bool shadow = strcmp(stage_var_type(st, arg[0], name_len), "sampler2DShadow") == 0;
        char *smp = reas_strndup(arg[0], name_len);

        reas_sb_t r;
        reas_sb_init(&r);
#define PUT(x) reas_sb_append(&r, (x))
        if (shadow && fn <= 1)
        {
            PUT(arg[0]), PUT(fn ? ".SampleCmpLevelZero(" : ".SampleCmp("), PUT(smp);
            PUT("_Smp, ("), PUT(arg[1]), PUT(").xy, ("), PUT(arg[1]), PUT(").z)");
        }
        else if ((fn == 0 && nc == 2) || (fn == 2 && nc == 3))
        {
            PUT(arg[0]), PUT(fn ? ".SampleGrad(" : ".SampleBias("), PUT(smp);
            PUT("_Smp, "), PUT(arg[1]), PUT(", "), PUT(arg[2]);
            if (fn == 2)
                PUT(", "), PUT(arg[3]);
            PUT(")");
        }
        else if (fn == 3 && nc == 2)
        {
            PUT(arg[0]), PUT(".Load(reas_loadpos("), PUT(arg[1]), PUT(", "), PUT(arg[2]), PUT("))");
        }
        else if (fn == 4 && nc == 1)
        {
            PUT("reas_textureSize("), PUT(arg[0]), PUT(", "), PUT(arg[1]), PUT(")");
        }
#undef PUT
        if (r.data)
            splice(sb, i, close + 1, r.data);
        reas_sb_free(&r);
        free(smp);
        for (int k = 0; k < 4; ++k)
            free(arg[k]);
    }
}

// GLSL globals are private constants/variables; without `static` HLSL turns them into uniforms
static void hlsl_make_globals_static(reas_sb_t *sb)
{
    int depth = 0;
    bool at_start = true;
    for (long i = 0; sb->data && sb->data[i]; ++i)
    {
        const char *s = sb->data;
        if (s[i] == '/' && s[i + 1] == '/')
        {
            while (s[i + 1] && s[i + 1] != '\n')
                i++;
            continue;
        }
        if (s[i] == '/' && s[i + 1] == '*')
        {
            const char *e = strstr(s + i + 2, "*/");
            if (!e)
                break;
            i = (long)(e - s) + 1;
            continue;
        }
        if (isspace((unsigned char)s[i]))
            continue;
        if (at_start && depth == 0 && reas_is_ident_char(s[i]))
        {
            bool v = false, m = false;
            bool decl = strncmp(s + i, "const ", 6) == 0;
            if (!decl && hlsl_type_len(s + i, &v, &m))
                decl = s[i + strcspn(s + i, "(=;")] != '(';
            if (decl)
            {
                splice(sb, i, i, "static ");
                i += 7;
                s = sb->data;
            }
        }
        depth += (s[i] == '{') - (s[i] == '}');
        at_start = s[i] == ';' || s[i] == '}';
    }
}

static char *hlsl_convert_code(const char *text, const hlsl_ctx_t *ctx)
{
    reas_sb_t sb;
    reas_sb_init_cap(&sb, (text ? strlen(text) : 0) + 64);
    reas_sb_append(&sb, text ? text : "");

    for (size_t i = 0; i < ctx->stage->ubo_count; ++i)
        hlsl_strip_instance_prefix(&sb, ctx->stage->ubos[i].inst_name);

    hlsl_rewrite_calls(&sb, ctx->stage);
    hlsl_rewrite_texture_calls(&sb, "texture", "Sample");
    hlsl_rewrite_texture_calls(&sb, "textureLod", "SampleLevel");

    static const char *const k_intrinsics[][2] = {
        {"mix", "lerp"},
        {"fract", "frac"},
        {"mod", "reas_mod"}, // fmod differs for negative numbers
        {"dFdx", "ddx"},
        {"dFdy", "ddy"},
        {"inversesqrt", "rsqrt"}};
    for (size_t i = 0; i < sizeof(k_intrinsics) / sizeof(k_intrinsics[0]); ++i)
        reas_replace_word(&sb, k_intrinsics[i][0], k_intrinsics[i][1]);

    static const char *const k_types[] = {
        "vec2",   "vec3",   "vec4",   "ivec2",  "ivec3",  "ivec4",  "uvec2",  "uvec3",  "uvec4",
        "bvec2",  "bvec3",  "bvec4",  "dvec2",  "dvec3",  "dvec4",  "mat2",   "mat3",   "mat4",
        "mat2x2", "mat2x3", "mat2x4", "mat3x2", "mat3x3", "mat3x4", "mat4x2", "mat4x3", "mat4x4"};
    for (size_t i = 0; i < sizeof(k_types) / sizeof(k_types[0]); ++i)
        reas_replace_word(&sb, k_types[i], reas_glsl_type_to_hlsl(k_types[i]));

    reas_replace_word(&sb, "highp", "");
    reas_replace_word(&sb, "mediump", "");
    reas_replace_word(&sb, "lowp", "");

    hlsl_rewrite_constructors(&sb);
    hlsl_rewrite_matrix_mul(&sb, ctx);
    return reas_sb_detach(&sb);
}

static void hlsl_split_main(const char *body, char **inner_out, char **trailing_out)
{
    *inner_out = reas_strdup("");
    *trailing_out = reas_strdup("");
    if (!body)
        return;
    const char *m = strstr(body, "void main");
    if (!m)
        return;
    const char *lb = strchr(m, '{');
    if (!lb)
        return;
    long close = match_forward(lb, 0, '{', '}');
    free(*inner_out);
    free(*trailing_out);
    if (close < 0)
    {
        *inner_out = reas_strdup(lb + 1);
        *trailing_out = reas_strdup("");
        return;
    }
    *inner_out = reas_strndup(lb + 1, (size_t)close - 1);
    *trailing_out = reas_strdup(lb + close + 1);
}

static bool has_non_space(const char *s)
{
    for (; s && *s; ++s)
    {
        if (!isspace((unsigned char)*s))
            return true;
    }
    return false;
}

static void hlsl_fix_empty_returns(reas_sb_t *sb)
{
    if (!sb->data)
        return;
    const char *src = sb->data;
    reas_sb_t res;
    reas_sb_init_cap(&res, strlen(src) + 32);
    const char *p = src;
    while (*p)
    {
        const char *f = strstr(p, "return");
        if (!f)
        {
            reas_sb_append(&res, p);
            break;
        }
        reas_sb_append_len(&res, p, (size_t)(f - p));
        bool left_ok = (f == src) || !reas_is_ident_char(f[-1]);
        const char *q = f + 6;
        while (*q && isspace((unsigned char)*q))
            q++;
        if (left_ok && !reas_is_ident_char(f[6]) && *q == ';')
        {
            reas_sb_append(&res, "return output");
            p = q;
        }
        else
        {
            reas_sb_append_len(&res, f, 6);
            p = f + 6;
        }
    }
    reas_sb_free(sb);
    *sb = res;
}

static void hlsl_append_array_suffix(reas_sb_t *o, const reas_var_t *v)
{
    if (v->array_size && v->array_size[0])
    {
        reas_sb_append_c(o, '[');
        reas_sb_append(o, v->array_size);
        reas_sb_append_c(o, ']');
    }
}

static int hlsl_array_registers(const reas_var_t *v)
{
    if (v->array_size && v->array_size[0])
    {
        long n = strtol(v->array_size, NULL, 10);
        if (n > 1)
            return (int)n;
    }
    return 1;
}

// std140 and HLSL packing offsets of a block; false if a type is unknown
static bool hlsl_block_offsets(const reas_ubo_block_t *ubo, size_t *std140, bool *differs)
{
    size_t a = 0, b = 0;
    *differs = false;
    for (size_t i = 0; i < ubo->field_count; ++i)
    {
        const char *t = ubo->fields[i].type;
        const char *br = strchr(ubo->fields[i].name, '[');
        long count = br ? strtol(br + 1, NULL, 10) : 0;
        if (!reas_is_known_glsl_type(t) || reas_is_sampler_type(t) || t[0] == 'd' ||
            (br && count < 1))
            return false;

        size_t align, size, hsize;
        std430_layout(t, &align, &size);
        hsize = size;
        bool whole_register = false;
        if (strncmp(t, "mat", 3) == 0)
        {
            int rows = t[4] == 'x' ? t[5] - '0' : t[3] - '0';
            align = 16;
            size = 16 * (size_t)(t[3] - '0');
            hsize = size - 16 + 4 * (size_t)rows;
            whole_register = true;
        }
        if (count)
        {
            size_t stride = (size + 15) / 16 * 16;
            hsize = stride * (size_t)(count - 1) + hsize;
            size = stride * (size_t)count;
            align = 16;
            whole_register = true;
        }
        a = (a + align - 1) / align * align;
        if (whole_register || b % 16 + hsize > 16)
            b = (b + 15) / 16 * 16;
        if (std140)
            std140[i] = a;
        if (a != b)
            *differs = true;
        a += size;
        b += hsize;
    }
    return true;
}

static void hlsl_append_member_type(reas_sb_t *o, const char *glsl_type)
{
    if (is_glsl_matrix_type_name(glsl_type))
        reas_sb_append(o, "row_major "); // same bytes in memory as a std140 column-major matrix
    reas_sb_append(o, reas_glsl_type_to_hlsl(glsl_type));
}

static void hlsl_emit_resources(reas_sb_t *o, const reas_stage_ast_t *st)
{
    int tex_reg = 0, samp_reg = 0;
    for (size_t i = 0; i < st->var_count; ++i)
    {
        const reas_var_t *var = &st->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "uniform") != 0 ||
            !reas_is_sampler_type(var->type))
            continue;
        reas_sb_append(o, reas_glsl_sampler_to_hlsl(var->type));
        reas_sb_append_c(o, ' ');
        reas_sb_append(o, var->name);
        hlsl_append_array_suffix(o, var);
        reas_sb_append(o, " : register(t");
        reas_sb_append_int(o, tex_reg);
        tex_reg += hlsl_array_registers(var);
        reas_sb_append(o,
                       strcmp(var->type, "sampler2DShadow") == 0 ? ");\nSamplerComparisonState "
                                                                 : ");\nSamplerState ");
        reas_sb_append(o, var->name);
        reas_sb_append(o, "_Smp : register(s");
        reas_sb_append_int(o, samp_reg++);
        reas_sb_append(o, ");\n");
    }

    int cbuf_reg = 0;
    for (size_t i = 0; i < st->ubo_count; ++i)
    {
        const reas_ubo_block_t *ubo = &st->ubos[i];
        reas_sb_append(o, "cbuffer ");
        reas_sb_append(o, ubo->block_name);
        reas_sb_append(o, " : register(b");
        reas_sb_append_int(o, cbuf_reg++);
        reas_sb_append(o, ") {\n");
        size_t *offsets = (size_t *)calloc(ubo->field_count + 1, sizeof(size_t));
        bool differs = false;
        bool known = hlsl_block_offsets(ubo, offsets, &differs);
        for (size_t fld = 0; fld < ubo->field_count; ++fld)
        {
            reas_sb_append(o, "    ");
            hlsl_append_member_type(o, ubo->fields[fld].type);
            reas_sb_append_c(o, ' ');
            reas_sb_append(o, ubo->fields[fld].name);
            if (known && differs) // keep the std140 layout the other targets use
            {
                char pack[64];
                snprintf(pack,
                         sizeof(pack),
                         " : packoffset(c%zu.%c)",
                         offsets[fld] / 16,
                         "xyzw"[offsets[fld] % 16 / 4]);
                reas_sb_append(o, pack);
            }
            reas_sb_append(o, ";\n");
        }
        free(offsets);
        reas_sb_append(o, "};\n\n");
    }

    bool has_plain = false;
    for (size_t i = 0; i < st->var_count; ++i)
    {
        if (st->vars[i].qualifier && strcmp(st->vars[i].qualifier, "uniform") == 0 &&
            !reas_is_sampler_type(st->vars[i].type))
        {
            has_plain = true;
            break;
        }
    }
    if (has_plain)
    {
        reas_sb_append(o, "cbuffer ReasUniforms : register(b");
        reas_sb_append_int(o, cbuf_reg++);
        reas_sb_append(o, ") {\n");
        for (size_t i = 0; i < st->var_count; ++i)
        {
            const reas_var_t *var = &st->vars[i];
            if (!var->qualifier || strcmp(var->qualifier, "uniform") != 0 ||
                reas_is_sampler_type(var->type))
                continue;
            reas_sb_append(o, "    ");
            hlsl_append_member_type(o, var->type);
            reas_sb_append_c(o, ' ');
            reas_sb_append(o, var->name);
            hlsl_append_array_suffix(o, var);
            reas_sb_append(o, ";\n");
        }
        reas_sb_append(o, "};\n\n");
    }
}

static void hlsl_emit_varying(reas_sb_t *o, const reas_var_t *var, int index)
{
    reas_sb_append(o, "    ");
    if (var->is_flat)
        reas_sb_append(o, "nointerpolation ");
    reas_sb_append(o, reas_glsl_type_to_hlsl(var->type));
    reas_sb_append_c(o, ' ');
    reas_sb_append(o, var->name);
    hlsl_append_array_suffix(o, var);
    reas_sb_append(o, " : TEXCOORD");
    reas_sb_append_int(o, index);
    reas_sb_append(o, ";\n");
}

static int hlsl_vertex_out_index(const reas_stage_ast_t *vs, const char *name)
{
    int idx = 0;
    for (size_t i = 0; i < vs->var_count; ++i)
    {
        const reas_var_t *var = &vs->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "out") != 0)
            continue;
        if (strcmp(var->name, name) == 0)
            return idx;
        idx += var_slots(var);
    }
    return -1;
}

static void
hlsl_append_converted_raw(reas_sb_t *o, const reas_stage_ast_t *st, const hlsl_ctx_t *ctx)
{
    if (!st->raw_code || !st->raw_code[0])
        return;
    char *rc = hlsl_convert_code(st->raw_code, ctx);
    reas_sb_append(o, rc);
    reas_sb_append(o, "\n");
    free(rc);
}

static bool uses_word(const char *code, const char *word)
{
    size_t n = strlen(word);
    for (const char *p = code; p && (p = strstr(p, word)) != NULL; p += n)
        if ((p == code || (!reas_is_ident_char(p[-1]) && p[-1] != '.')) &&
            !reas_is_ident_char(p[n]))
            return true;
    return false;
}

// functions GLSL has and HLSL lacks, added only when the shader calls them
static void hlsl_insert_prelude(reas_sb_t *o)
{
    reas_sb_t p;
    reas_sb_init(&p);
    const char *code = o->data;
    if (uses_word(code, "reas_mod"))
        reas_sb_append(&p, "#define reas_mod(x, y) ((x) - (y) * floor((x) / (y)))\n");
    if (uses_word(code, "reas_loadpos"))
        reas_sb_append(&p,
                       "int3 reas_loadpos(int2 p, int lod) { return int3(p, lod); }\n"
                       "int4 reas_loadpos(int3 p, int lod) { return int4(p, lod); }\n");
    if (uses_word(code, "reas_textureSize"))
        reas_sb_append(&p,
                       "int2 reas_textureSize(Texture2D t, int l) { uint w, h, n; "
                       "t.GetDimensions(l, w, h, n); return int2(w, h); }\n"
                       "int2 reas_textureSize(TextureCube t, int l) { uint w, h, n; "
                       "t.GetDimensions(l, w, h, n); return int2(w, h); }\n"
                       "int3 reas_textureSize(Texture2DArray t, int l) { uint w, h, e, n; "
                       "t.GetDimensions(l, w, h, e, n); return int3(w, h, e); }\n"
                       "int3 reas_textureSize(Texture3D t, int l) { uint w, h, d, n; "
                       "t.GetDimensions(l, w, h, d, n); return int3(w, h, d); }\n");
    for (int n = 2; n <= 4; ++n)
    {
        char name[16], line[320];
        snprintf(name, sizeof(name), "reas_m%d", n);
        if (!uses_word(code, name))
            continue;
        snprintf(line,
                 sizeof(line),
                 "float%dx%d %s(float s) { float%dx%d r = (float%dx%d)0; "
                 "for (int i = 0; i < %d; ++i) r[i][i] = s; return r; }\n",
                 n,
                 n,
                 name,
                 n,
                 n,
                 n,
                 n,
                 n);
        reas_sb_append(&p, line);
        for (int m = 2; m <= 4; ++m)
        {
            if (m >= n)
                snprintf(line,
                         sizeof(line),
                         "float%dx%d %s(float%dx%d m) { return (float%dx%d)m; }\n",
                         n,
                         n,
                         name,
                         m,
                         m,
                         n,
                         n);
            else
                snprintf(line,
                         sizeof(line),
                         "float%dx%d %s(float%dx%d m) { float%dx%d r = %s(1.0); "
                         "for (int i = 0; i < %d; ++i) for (int j = 0; j < %d; ++j) "
                         "r[i][j] = m[i][j]; return r; }\n",
                         n,
                         n,
                         name,
                         m,
                         m,
                         n,
                         n,
                         name,
                         m,
                         m);
            reas_sb_append(&p, line);
        }
        if (n == 2)
            reas_sb_append(&p, "float2x2 reas_m2(float4 v) { return float2x2(v); }\n");
    }
    // a shader that defines its own inverse() keeps it
    if (uses_word(code, "inverse") && !strstr(code, "x2 inverse(") &&
        !strstr(code, "x3 inverse(") && !strstr(code, "x4 inverse("))
        reas_sb_append(
            &p,
            "float2x2 inverse(float2x2 m) { return float2x2(m[1][1], -m[0][1], -m[1][0], m[0][0]) "
            "/ determinant(m); }\n"
            "float3x3 inverse(float3x3 m) { float3x3 c = float3x3(cross(m[1], m[2]), "
            "cross(m[2], m[0]), cross(m[0], m[1])); return transpose(c) / dot(m[0], c[0]); }\n"
            "float4x4 inverse(float4x4 m) {\n"
            "    float4x4 c;\n"
            "    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) {\n"
            "        int3 r = int3(i < 1 ? 1 : 0, i < 2 ? 2 : 1, i < 3 ? 3 : 2);\n"
            "        int3 k = int3(j < 1 ? 1 : 0, j < 2 ? 2 : 1, j < 3 ? 3 : 2);\n"
            "        float3x3 s = float3x3(m[r.x][k.x], m[r.x][k.y], m[r.x][k.z],\n"
            "                              m[r.y][k.x], m[r.y][k.y], m[r.y][k.z],\n"
            "                              m[r.z][k.x], m[r.z][k.y], m[r.z][k.z]);\n"
            "        c[j][i] = ((i + j) % 2 ? -1.0 : 1.0) * determinant(s);\n"
            "    }\n"
            "    return c / dot(m[0], float4(c[0][0], c[1][0], c[2][0], c[3][0]));\n"
            "}\n");
    if (p.data)
    {
        const char *at = strstr(o->data, "\n\n"); // after the header comment
        splice(o, at ? (long)(at - o->data) + 2 : 0, at ? (long)(at - o->data) + 2 : 0, p.data);
    }
    reas_sb_free(&p);
}

// Stage inputs and outputs as static globals plus a main() that copies them, for shaders
// whose helper functions use them (HLSL has no global inputs).
typedef struct
{
    reas_sb_t globals, copy_in, copy_out;
    bool needed;
} hlsl_io_t;

static void hlsl_io_add(hlsl_io_t *io,
                        const char *helpers,
                        const char *type,
                        const char *name,
                        const reas_var_t *array,
                        const char *member,
                        bool is_out)
{
    if (helpers && uses_word(helpers, name) && !reas_declares_local(helpers, name))
        io->needed = true;
    reas_sb_append(&io->globals, "static ");
    reas_sb_append(&io->globals, type);
    reas_sb_append_c(&io->globals, ' ');
    reas_sb_append(&io->globals, name);
    if (array)
        hlsl_append_array_suffix(&io->globals, array);
    reas_sb_append(&io->globals, ";\n");

    reas_sb_t *c = is_out ? &io->copy_out : &io->copy_in;
    reas_sb_append(c, "    ");
    reas_sb_append(c, is_out ? member : name);
    reas_sb_append(c, " = ");
    reas_sb_append(c, is_out ? name : member);
    reas_sb_append(c, ";\n");
}

static void hlsl_io_vars(hlsl_io_t *io, const char *helpers, const reas_stage_ast_t *st)
{
    for (size_t i = 0; i < st->var_count; ++i)
    {
        const reas_var_t *var = &st->vars[i];
        bool in = var->qualifier && strcmp(var->qualifier, "in") == 0;
        bool out = var->qualifier && strcmp(var->qualifier, "out") == 0;
        if (!in && !out)
            continue;
        char member[256];
        snprintf(member, sizeof(member), "%s%s", in ? "input." : "output.", var->name);
        hlsl_io_add(io, helpers, reas_glsl_type_to_hlsl(var->type), var->name, var, member, out);
    }
}

static void hlsl_io_emit(reas_sb_t *o,
                         hlsl_io_t *io,
                         const char *helpers,
                         const char *body,
                         const char *in_type,
                         const char *out_type)
{
    reas_sb_append(o, io->globals.data ? io->globals.data : "");
    reas_sb_append(o, helpers);
    reas_sb_append(o, "\nvoid reas_main() {\n");
    reas_sb_append(o, body);
    reas_sb_append(o, "\n}\n\n");
    reas_sb_append(o, out_type);
    reas_sb_append(o, " main(");
    reas_sb_append(o, in_type);
    reas_sb_append(o, " input) {\n    ");
    reas_sb_append(o, out_type);
    reas_sb_append(o, " output;\n");
    reas_sb_append(o, io->copy_in.data ? io->copy_in.data : "");
    reas_sb_append(o, "    reas_main();\n");
    reas_sb_append(o, io->copy_out.data ? io->copy_out.data : "");
    reas_sb_append(o, "    return output;\n}\n");
}

static void hlsl_io_free(hlsl_io_t *io)
{
    reas_sb_free(&io->globals);
    reas_sb_free(&io->copy_in);
    reas_sb_free(&io->copy_out);
}

static char *hlsl_helpers(const reas_stage_ast_t *st, const char *trailing, const hlsl_ctx_t *ctx)
{
    reas_sb_t h;
    reas_sb_init(&h);
    reas_sb_append(&h, "");
    hlsl_append_converted_raw(&h, st, ctx);
    if (has_non_space(trailing))
    {
        char *t = hlsl_convert_code(trailing, ctx);
        reas_sb_append(&h, t);
        reas_sb_append(&h, "\n");
        free(t);
    }
    hlsl_make_globals_static(&h);
    return reas_sb_detach(&h);
}

reas_stage_t reas_gen_hlsl_vertex(const reas_shader_ast_t *ast)
{
    reas_stage_t stage;
    memset(&stage, 0, sizeof(stage));
    if (!ast->vertex.present)
    {
        stage.error = reas_strdup("No vertex stage");
        return stage;
    }
    const reas_stage_ast_t *v = &ast->vertex;
    reas_sb_t o;
    reas_sb_init(&o);

    reas_sb_append(&o, "// Generated by REAS (RabbitEngine Auto-translation of Shaders)\n");
    reas_sb_append(&o, "// Shader: ");
    reas_sb_append(&o, ast->name ? ast->name : "Unnamed");
    reas_sb_append(&o, " — vertex (HLSL 5.0)\n\n");

    hlsl_emit_resources(&o, v);

    bool uses_vertex_id =
        (strstr(v->body, "SE_VERTEX_ID") || (v->raw_code && strstr(v->raw_code, "SE_VERTEX_ID")));
    bool uses_instance_id = (strstr(v->body, "SE_INSTANCE_ID") ||
                             (v->raw_code && strstr(v->raw_code, "SE_INSTANCE_ID")));

    reas_sb_append(&o, "struct VS_IN {\n");
    int sem_in = 0;
    for (size_t i = 0; i < v->var_count; ++i)
    {
        const reas_var_t *var = &v->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "in") != 0)
            continue;
        hlsl_emit_varying(&o, var, sem_in);
        sem_in += var_slots(var);
    }
    if (uses_vertex_id)
        reas_sb_append(&o, "    uint SE_VERTEX_ID : SV_VertexID;\n");
    if (uses_instance_id)
        reas_sb_append(&o, "    uint SE_INSTANCE_ID : SV_InstanceID;\n");
    reas_sb_append(&o, "};\n\n");

    // the pixel stage starts counting at 0 and matches outputs by name, so do the same here
    reas_sb_append(&o, "struct VS_OUT {\n    float4 position : SV_Position;\n");
    int sem_out = 0;
    for (size_t i = 0; i < v->var_count; ++i)
    {
        const reas_var_t *var = &v->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "out") != 0)
            continue;
        hlsl_emit_varying(&o, var, sem_out);
        sem_out += var_slots(var);
    }
    reas_sb_append(&o, "};\n\n");

    hlsl_ctx_t ctx;
    hlsl_ctx_init(&ctx, v);

    char *inner = NULL, *trailing = NULL;
    hlsl_split_main(v->body, &inner, &trailing);

    char *helpers = hlsl_helpers(v, trailing, &ctx);
    hlsl_io_t io;
    memset(&io, 0, sizeof(io));
    hlsl_io_add(&io, helpers, "float4", "position", NULL, "output.position", true);
    hlsl_io_vars(&io, helpers, v);
    if (uses_vertex_id)
        hlsl_io_add(&io, helpers, "int", "SE_VERTEX_ID", NULL, "int(input.SE_VERTEX_ID)", false);
    if (uses_instance_id)
        hlsl_io_add(
            &io, helpers, "int", "SE_INSTANCE_ID", NULL, "int(input.SE_INSTANCE_ID)", false);

    char *conv = hlsl_convert_code(inner, &ctx);
    reas_sb_t body_sb;
    reas_sb_init(&body_sb);
    reas_sb_append(&body_sb, conv);
    free(conv);

    if (io.needed)
    {
        hlsl_replace_var_ref(&body_sb, "gl_Position", "position");
        hlsl_io_emit(&o, &io, helpers, body_sb.data, "VS_IN", "VS_OUT");
    }
    else
    {
        reas_sb_append(&o, helpers);
        reas_sb_append(&o, "VS_OUT main(VS_IN input) {\n    VS_OUT output;\n");
        hlsl_replace_var_ref(&body_sb, "gl_Position", "output.position");
        if (!reas_declares_local(body_sb.data, "position"))
            hlsl_replace_var_ref(&body_sb, "position", "output.position");
        for (size_t i = 0; i < v->var_count; ++i)
        {
            const reas_var_t *var = &v->vars[i];
            if (!var->qualifier)
                continue;
            const char *prefix = NULL;
            if (strcmp(var->qualifier, "in") == 0)
                prefix = "input.";
            else if (strcmp(var->qualifier, "out") == 0)
                prefix = "output.";
            if (!prefix)
                continue;
            char qualified[256];
            snprintf(qualified, sizeof(qualified), "%s%s", prefix, var->name);
            hlsl_replace_var_ref(&body_sb, var->name, qualified);
        }
        if (uses_vertex_id)
            hlsl_replace_var_ref(&body_sb, "SE_VERTEX_ID", "int(input.SE_VERTEX_ID)");
        if (uses_instance_id)
            hlsl_replace_var_ref(&body_sb, "SE_INSTANCE_ID", "int(input.SE_INSTANCE_ID)");
        hlsl_fix_empty_returns(&body_sb);

        reas_sb_append(&o, body_sb.data);
        reas_sb_append(&o, "\n    return output;\n}\n");
    }
    hlsl_insert_prelude(&o);
    hlsl_io_free(&io);
    free(helpers);

    reas_sb_free(&body_sb);
    free(inner);
    free(trailing);
    hlsl_ctx_free(&ctx);

    stage.source = reas_sb_detach(&o);
    stage.ok = true;
    return stage;
}

reas_stage_t reas_gen_hlsl_fragment(const reas_shader_ast_t *ast)
{
    reas_stage_t stage;
    memset(&stage, 0, sizeof(stage));
    if (!ast->fragment.present)
    {
        stage.error = reas_strdup("No fragment stage");
        return stage;
    }
    const reas_stage_ast_t *f = &ast->fragment;
    reas_sb_t o;
    reas_sb_init(&o);

    reas_sb_append(&o, "// Generated by REAS (RabbitEngine Auto-translation of Shaders)\n");
    reas_sb_append(&o, "// Shader: ");
    reas_sb_append(&o, ast->name ? ast->name : "Unnamed");
    reas_sb_append(&o, " — fragment (HLSL 5.0 / pixel shader)\n\n");

    hlsl_emit_resources(&o, f);

    reas_sb_append(&o, "struct PS_IN {\n    float4 position : SV_Position;\n");
    int sem = 0;
    for (size_t i = 0; i < ast->vertex.var_count; ++i)
    {
        const reas_var_t *var = &ast->vertex.vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "out") != 0)
            continue;
        const reas_var_t *decl = var;
        for (size_t k = 0; k < f->var_count; ++k)
            if (f->vars[k].qualifier && strcmp(f->vars[k].qualifier, "in") == 0 &&
                strcmp(f->vars[k].name, var->name) == 0)
                decl = &f->vars[k];
        hlsl_emit_varying(&o, decl, sem);
        sem += var_slots(var);
    }
    for (size_t i = 0; i < f->var_count; ++i)
    {
        const reas_var_t *var = &f->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "in") != 0 ||
            hlsl_vertex_out_index(&ast->vertex, var->name) >= 0)
            continue;
        hlsl_emit_varying(&o, var, sem);
        sem += var_slots(var);
    }
    reas_sb_append(&o, "};\n\n");

    bool uses_depth =
        (strstr(f->body, "gl_FragDepth") || (f->raw_code && strstr(f->raw_code, "gl_FragDepth")));

    reas_sb_append(&o, "struct PS_OUT {\n");
    const char *first_out = NULL;
    int target = 0;
    for (size_t i = 0; i < f->var_count; ++i)
    {
        const reas_var_t *var = &f->vars[i];
        if (!var->qualifier || strcmp(var->qualifier, "out") != 0)
            continue;
        reas_sb_append(&o, "    ");
        reas_sb_append(&o, reas_glsl_type_to_hlsl(var->type));
        reas_sb_append_c(&o, ' ');
        reas_sb_append(&o, var->name);
        reas_sb_append(&o, " : SV_Target");
        if (target > 0)
            reas_sb_append_int(&o, target);
        reas_sb_append(&o, ";\n");
        if (!first_out)
            first_out = var->name;
        target++;
    }
    if (!first_out)
        reas_sb_append(&o, "    float4 color : SV_Target;\n");
    if (uses_depth)
        reas_sb_append(&o, "    float depth : SV_Depth;\n");
    reas_sb_append(&o, "};\n\n");

    hlsl_ctx_t ctx;
    hlsl_ctx_init(&ctx, f);

    char *inner = NULL, *trailing = NULL;
    hlsl_split_main(f->body, &inner, &trailing);

    char *helpers = hlsl_helpers(f, trailing, &ctx);
    hlsl_io_t io;
    memset(&io, 0, sizeof(io));
    hlsl_io_add(&io, helpers, "float4", "gl_FragCoord", NULL, "input.position", false);
    hlsl_io_vars(&io, helpers, f);
    if (!first_out)
        hlsl_io_add(&io, helpers, "float4", "color", NULL, "output.color", true);
    if (uses_depth)
        hlsl_io_add(&io, helpers, "float", "gl_FragDepth", NULL, "output.depth", true);

    char *conv = hlsl_convert_code(inner, &ctx);
    reas_sb_t body_sb;
    reas_sb_init(&body_sb);
    reas_sb_append(&body_sb, conv);
    free(conv);

    if (io.needed)
    {
        if (first_out)
            rewrite_alias(&body_sb, "color", first_out);
        hlsl_io_emit(&o, &io, helpers, body_sb.data, "PS_IN", "PS_OUT");
    }
    else
    {
        reas_sb_append(&o, helpers);
        reas_sb_append(&o, "PS_OUT main(PS_IN input) {\n    PS_OUT output;\n");
        hlsl_replace_var_ref(&body_sb, "gl_FragCoord", "input.position");
        hlsl_replace_var_ref(&body_sb, "gl_FragDepth", "output.depth");

        // `color` is an alias of the first output; with no explicit out it is the generated one
        if (!first_out)
        {
            if (!reas_declares_local(body_sb.data, "color"))
                hlsl_replace_var_ref(&body_sb, "color", "output.color");
        }
        else if (strcmp(first_out, "color") != 0)
        {
            char target_name[256];
            snprintf(target_name, sizeof(target_name), "output.%s", first_out);
            rewrite_alias(&body_sb, "color", target_name);
        }
        for (size_t i = 0; i < f->var_count; ++i)
        {
            const reas_var_t *var = &f->vars[i];
            if (!var->qualifier)
                continue;
            const char *prefix = NULL;
            if (strcmp(var->qualifier, "in") == 0)
                prefix = "input.";
            else if (strcmp(var->qualifier, "out") == 0)
                prefix = "output.";
            if (!prefix)
                continue;
            char qualified[256];
            snprintf(qualified, sizeof(qualified), "%s%s", prefix, var->name);
            hlsl_replace_var_ref(&body_sb, var->name, qualified);
        }
        hlsl_fix_empty_returns(&body_sb);

        reas_sb_append(&o, body_sb.data);
        reas_sb_append(&o, "\n    return output;\n}\n");
    }
    hlsl_insert_prelude(&o);
    hlsl_io_free(&io);
    free(helpers);

    reas_sb_free(&body_sb);
    free(inner);
    free(trailing);
    hlsl_ctx_free(&ctx);

    stage.source = reas_sb_detach(&o);
    stage.ok = true;
    return stage;
}

reas_result_t reas_compile(const reas_shader_ast_t *ast, reas_target_t target)
{
    reas_result_t result;
    memset(&result, 0, sizeof(result));
    result.name = reas_strdup(ast->name);

    if (ast->parse_error && ast->parse_error[0])
    {
        result.error = reas_strdup(ast->parse_error);
        result.ok = false;
        return result;
    }

    const reas_stage_ast_t *stages[2] = {&ast->vertex, &ast->fragment};
    for (int st = 0; st < 2; ++st)
    {
        for (size_t i = 0; i < stages[st]->ubo_count; ++i)
        {
            if (!stages[st]->ubos[i].block_name)
            {
                result.error = reas_strdup("A 'uniform block' has no name");
                return result;
            }
        }
    }

    switch (target)
    {
    case REAS_TARGET_OPENGL33:
        result.vertex = reas_gen_opengl33_vertex(ast);
        result.fragment = reas_gen_opengl33_fragment(ast);
        break;
    case REAS_TARGET_VULKAN:
        result.vertex = reas_gen_vulkan_vertex(ast);
        result.fragment = reas_gen_vulkan_fragment(ast);
        break;
    case REAS_TARGET_HLSL:
        result.vertex = reas_gen_hlsl_vertex(ast);
        result.fragment = reas_gen_hlsl_fragment(ast);
        break;
    }

    result.ok = result.vertex.ok && result.fragment.ok;
    if (!result.ok)
    {
        reas_sb_t err_acc;
        reas_sb_init(&err_acc);
        if (!result.vertex.ok && result.vertex.error)
        {
            reas_sb_append(&err_acc, "[vertex] ");
            reas_sb_append(&err_acc, result.vertex.error);
            reas_sb_append(&err_acc, " ");
        }
        if (!result.fragment.ok && result.fragment.error)
        {
            reas_sb_append(&err_acc, "[fragment] ");
            reas_sb_append(&err_acc, result.fragment.error);
        }
        result.error = reas_sb_detach(&err_acc);
    }
    return result;
}