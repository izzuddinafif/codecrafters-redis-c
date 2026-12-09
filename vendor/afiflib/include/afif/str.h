#pragma once

#include "afif/types.h"

b8 str_starts_with(const char *str, const char *prefix);
b8 str_ends_with(const char *str, const char *suffix);
void str_remove_all_whitespace_inplace(char *str);
void str_trim_whitespace_inplace(char *str);
void str_trim_leading_whitespace_inplace(char *str);
void str_trim_trailing_whitespace_inplace(char *str);
i32 str_to_int(const char *str, i64 *out);
i32 str_to_u32(const char *str, u32 *out);
void str_to_lower(char *str);
void str_sanitize_newlines(char *dest, size_t len, const char *src);
