#include "../reas_str.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

#if defined(__unix__) || defined(__linux__) || defined(__APPLE__)
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

void reas_sb_init(reas_sb_t *sb)
{
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
}

void reas_sb_init_cap(reas_sb_t *sb, size_t cap)
{
    sb->data = (char *)malloc(cap > 16 ? cap : 16);
    sb->len = 0;
    sb->cap = cap > 16 ? cap : 16;
    if (sb->data)
        sb->data[0] = '\0';
}

void reas_sb_free(reas_sb_t *sb)
{
    if (sb->data)
    {
        free(sb->data);
        sb->data = NULL;
    }
    sb->len = 0;
    sb->cap = 0;
}

void reas_sb_clear(reas_sb_t *sb)
{
    sb->len = 0;
    if (sb->data)
        sb->data[0] = '\0';
}

void reas_sb_append_len(reas_sb_t *sb, const char *str, size_t len)
{
    if (!str || len == 0)
        return;
    if (sb->len + len + 1 > sb->cap)
    {
        size_t new_cap = sb->cap ? sb->cap * 2 : 64;
        while (new_cap < sb->len + len + 1)
            new_cap *= 2;
        char *new_data = (char *)realloc(sb->data, new_cap);
        if (!new_data)
            return;
        sb->data = new_data;
        sb->cap = new_cap;
    }
    memcpy(sb->data + sb->len, str, len);
    sb->len += len;
    sb->data[sb->len] = '\0';
}

void reas_sb_append(reas_sb_t *sb, const char *str)
{
    if (!str)
        return;
    reas_sb_append_len(sb, str, strlen(str));
}

void reas_sb_append_c(reas_sb_t *sb, char c)
{
    char buf[1] = {c};
    reas_sb_append_len(sb, buf, 1);
}

void reas_sb_append_int(reas_sb_t *sb, int val)
{
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", val);
    reas_sb_append(sb, buf);
}

char *reas_sb_detach(reas_sb_t *sb)
{
    if (!sb->data)
    {
        return reas_strdup("");
    }
    char *res = sb->data;
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
    return res;
}

char *reas_strdup(const char *str)
{
    if (!str)
        return NULL;
    size_t l = strlen(str);
    char *p = (char *)malloc(l + 1);
    if (p)
    {
        memcpy(p, str, l + 1);
    }
    return p;
}

char *reas_strndup(const char *str, size_t len)
{
    if (!str)
        return NULL;
    char *p = (char *)malloc(len + 1);
    if (p)
    {
        memcpy(p, str, len);
        p[len] = '\0';
    }
    return p;
}

char *reas_trim_dup(const char *s, size_t len)
{
    if (!s)
        return reas_strdup("");
    const char *start = s;
    const char *end = s + len;
    while (start < end && isspace((unsigned char)*start))
        start++;
    while (end > start && isspace((unsigned char)*(end - 1)))
        end--;
    return reas_strndup(start, end - start);
}

bool reas_starts_with(const char *str, const char *prefix)
{
    if (!str || !prefix)
        return false;
    size_t plen = strlen(prefix);
    return strncmp(str, prefix, plen) == 0;
}

bool reas_is_ident_char(char c)
{
    return isalnum((unsigned char)c) || c == '_';
}

void reas_replace_all(reas_sb_t *sb, const char *from, const char *to)
{
    if (!sb->data || !from || !*from)
        return;
    size_t from_len = strlen(from);
    size_t to_len = to ? strlen(to) : 0;
    reas_sb_t res;
    reas_sb_init_cap(&res, sb->len + 16);

    const char *p = sb->data;
    const char *found;
    while ((found = strstr(p, from)) != NULL)
    {
        reas_sb_append_len(&res, p, found - p);
        if (to_len)
            reas_sb_append_len(&res, to, to_len);
        p = found + from_len;
    }
    reas_sb_append(&res, p);

    reas_sb_free(sb);
    *sb = res;
}

void reas_replace_word(reas_sb_t *sb, const char *from, const char *to)
{
    if (!sb->data || !from || !*from)
        return;
    size_t from_len = strlen(from);
    size_t to_len = to ? strlen(to) : 0;
    reas_sb_t res;
    reas_sb_init_cap(&res, sb->len + 16);

    const char *p = sb->data;
    size_t total_len = sb->len;

    while (*p)
    {
        const char *found = strstr(p, from);
        if (!found)
        {
            reas_sb_append(&res, p);
            break;
        }

        bool left_ok =
            (found == sb->data) || (!isalnum((unsigned char)*(found - 1)) && *(found - 1) != '_');
        bool right_ok =
            (found + from_len >= sb->data + total_len) ||
            (!isalnum((unsigned char)*(found + from_len)) && *(found + from_len) != '_');

        reas_sb_append_len(&res, p, found - p);
        if (left_ok && right_ok)
        {
            if (to_len)
                reas_sb_append_len(&res, to, to_len);
        }
        else
        {
            reas_sb_append_len(&res, from, from_len);
        }
        p = found + from_len;
    }

    reas_sb_free(sb);
    *sb = res;
}

bool reas_declares_local(const char *code, const char *name)
{
    if (!code || !name || !*name)
        return false;

    size_t clen = strlen(code);
    char *clean = (char *)malloc(clen + 1);
    if (!clean)
        return false;
    size_t out = 0;
    for (size_t i = 0; i < clen; )
    {
        if (code[i] == '/' && i + 1 < clen && code[i + 1] == '/')
        {
            i += 2;
            while (i < clen && code[i] != '\n')
                i++;
        }
        else if (code[i] == '/' && i + 1 < clen && code[i + 1] == '*')
        {
            i += 2;
            while (i + 1 < clen && !(code[i] == '*' && code[i + 1] == '/'))
                i++;
            i = (i + 1 < clen) ? i + 2 : clen;
        }
        else
        {
            clean[out++] = code[i++];
        }
    }
    clean[out] = '\0';

    bool found = false;
    size_t nlen = strlen(name);
    for (const char *p = clean; (p = strstr(p, name)) != NULL; p += nlen)
    {
        if (p != clean && (reas_is_ident_char(*(p - 1)) || *(p - 1) == '.'))
            continue;
        if (reas_is_ident_char(p[nlen]))
            continue;

        const char *q = p;
        while (q > clean && isspace((unsigned char)*(q - 1)))
            q--;
        if (q == p || q == clean || !reas_is_ident_char(*(q - 1)))
            continue;

        const char *e = q;
        while (q > clean && reas_is_ident_char(*(q - 1)))
            q--;
        size_t wl = (size_t)(e - q);
        static const char *const kw[] = {"else", "return", "do", "case", "discard"};
        bool is_kw = false;
        for (size_t i = 0; i < sizeof(kw) / sizeof(kw[0]); ++i)
            if (strlen(kw[i]) == wl && strncmp(q, kw[i], wl) == 0)
                is_kw = true;
        if (!is_kw)
        {
            found = true;
            break;
        }
    }
    free(clean);
    return found;
}

void reas_replace_assignment_alias(reas_sb_t *sb, const char *alias, const char *target)
{
    if (!sb->data || !alias || !*alias)
        return;
    if (reas_declares_local(sb->data, alias))
        return;
    size_t alias_len = strlen(alias);
    size_t target_len = target ? strlen(target) : 0;
    reas_sb_t res;
    reas_sb_init_cap(&res, sb->len + 16);

    const char *p = sb->data;
    size_t total_len = sb->len;

    while (*p)
    {
        const char *found = strstr(p, alias);
        if (!found)
        {
            reas_sb_append(&res, p);
            break;
        }

        bool left_ok =
            (found == sb->data) || (!reas_is_ident_char(*(found - 1)) && *(found - 1) != '.');
        const char *after = found + alias_len;
        bool right_ok = (after >= sb->data + total_len) || !reas_is_ident_char(*after);

        const char *scan = after;
        while (scan < sb->data + total_len && isspace((unsigned char)*scan))
            scan++;

        bool is_assignment = (scan < sb->data + total_len && *scan == '=' &&
                              !(scan + 1 < sb->data + total_len && *(scan + 1) == '='));

        reas_sb_append_len(&res, p, found - p);
        if (left_ok && right_ok && is_assignment)
        {
            if (target_len)
                reas_sb_append_len(&res, target, target_len);
        }
        else
        {
            reas_sb_append_len(&res, alias, alias_len);
        }
        p = after;
    }

    reas_sb_free(sb);
    *sb = res;
}

char *reas_load_file(const char *path)
{
    if (!path)
        return NULL;
#if defined(__unix__) || defined(__linux__) || defined(__APPLE__)
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return NULL;
    struct stat st;
    if (fstat(fd, &st) < 0)
    {
        close(fd);
        return NULL;
    }
    if (st.st_size == 0)
    {
        close(fd);
        return reas_strdup("");
    }
    void *addr = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (addr == MAP_FAILED)
        return NULL;
    char *result = reas_strndup((const char *)addr, (size_t)st.st_size);
    munmap(addr, (size_t)st.st_size);
    return result;
#elif defined(_WIN32)
    HANDLE hFile = CreateFileA(
        path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return NULL;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(hFile, &sz))
    {
        CloseHandle(hFile);
        return NULL;
    }
    if (sz.QuadPart == 0)
    {
        CloseHandle(hFile);
        return reas_strdup("");
    }
    HANDLE hMap = CreateFileMappingA(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!hMap)
    {
        CloseHandle(hFile);
        return NULL;
    }
    void *view = MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0);
    CloseHandle(hMap);
    CloseHandle(hFile);
    if (!view)
        return NULL;
    char *result = reas_strndup((const char *)view, (size_t)sz.QuadPart);
    UnmapViewOfFile(view);
    return result;
#else
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len <= 0)
    {
        fclose(f);
        return reas_strdup("");
    }
    char *result = (char *)malloc(len + 1);
    if (!result)
    {
        fclose(f);
        return NULL;
    }
    size_t read_bytes = fread(result, 1, len, f);
    result[read_bytes] = '\0';
    fclose(f);
    return result;
#endif
}
