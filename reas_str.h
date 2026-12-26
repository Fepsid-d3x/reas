#ifndef REAS_STR_H
#define REAS_STR_H

#include <stddef.h>
#include <stdbool.h>

typedef struct reas_sb
{
    char *data;
    size_t len;
    size_t cap;
} reas_sb_t;

void reas_sb_init(reas_sb_t *sb);
void reas_sb_init_cap(reas_sb_t *sb, size_t cap);
void reas_sb_free(reas_sb_t *sb);
void reas_sb_clear(reas_sb_t *sb);
void reas_sb_append_len(reas_sb_t *sb, const char *str, size_t len);
void reas_sb_append(reas_sb_t *sb, const char *str);
void reas_sb_append_c(reas_sb_t *sb, char c);
void reas_sb_append_int(reas_sb_t *sb, int val);
char *reas_sb_detach(reas_sb_t *sb);
char *reas_strdup(const char *str);
char *reas_strndup(const char *str, size_t len);

char *reas_trim_dup(const char *s, size_t len);
bool reas_starts_with(const char *str, const char *prefix);
bool reas_is_ident_char(char c);

void reas_replace_all(reas_sb_t *sb, const char *from, const char *to);
void reas_replace_word(reas_sb_t *sb, const char *from, const char *to);
bool reas_declares_local(const char *code, const char *name);
void reas_replace_assignment_alias(reas_sb_t *sb, const char *alias, const char *target);

char *reas_load_file(const char *path);

#endif