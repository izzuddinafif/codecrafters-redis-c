#include "afif/str.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

b8 str_starts_with(const char *str, const char *prefix) {
  if (!str || !prefix)
    return false;
  return strncmp(str, prefix, strlen(prefix)) == 0;
}

b8 str_ends_with(const char *str, const char *suffix) {
  if (!str || !suffix)
    return false;

  usize len_str = strlen(str);
  usize len_suffix = strlen(suffix);
  if (len_str < len_suffix)
    return false;

  return strcmp(str + (len_str - len_suffix), suffix) == 0;
}

void str_remove_all_whitespace_inplace(char *str) {
  if (!str)
    return;

  char *write = str;
  const char *read = str;
  while (*read) {
    if (!isspace((unsigned char)*read)) {
      *write++ = *read;
    }
    read++;
  }
  *write = '\0';
}

void str_trim_leading_whitespace_inplace(char *str) {
  if (!str)
    return;

  const char *start = str;
  while (*start && isspace((unsigned char)*start)) {
    start++;
  }
  if (start != str) {
    memmove(str, start, strlen(start) + 1);
  }
}

void str_trim_trailing_whitespace_inplace(char *str) {
  if (!str)
    return;

  usize len = strlen(str);
  while (len > 0 && isspace((unsigned char)str[len - 1])) {
    len--;
  }
  str[len] = '\0';
}

void str_trim_whitespace_inplace(char *str) {
  if (!str)
    return;
  str_trim_leading_whitespace_inplace(str);
  str_trim_trailing_whitespace_inplace(str);
}

i32 str_to_int(const char *str, i64 *out) {
  if (!str || !out || *str == '\0')
    return 1;

  // Reject leading whitespace (strtol skips spaces/tabs/newlines by default)
  if (isspace((unsigned char)*str))
    return 1;

  char *end_ptr = NULL;
  errno = 0;
  long value = strtol(str, &end_ptr, 10);

  if (errno == ERANGE || value < INT32_MIN || value > INT32_MAX)
    return 1;
  if (str == end_ptr || *end_ptr != '\0')
    return 1;

  *out = (i64)value;
  return 0;
}

i32 str_to_u32(const char *str, u32 *out) {
  if (!str || !out || !isdigit((unsigned char)*str))
    return 1;

  char *end_ptr = NULL;
  errno = 0;
  unsigned long value = strtoul(str, &end_ptr, 10);

  if (errno == ERANGE || value > UINT32_MAX)
    return 1;
  if (str == end_ptr || *end_ptr != '\0')
    return 1;

  *out = (u32)value;
  return 0;
}

void str_to_upper(char *str) {
  if (!str)
    return;
  for (usize i = 0; str[i] != '\0'; i++) {
    str[i] = (char)toupper((unsigned char)str[i]);
  }
}

void str_to_lower(char *str) {
  if (!str)
    return;
  for (usize i = 0; str[i] != '\0'; i++) {
    str[i] = (char)tolower((unsigned char)str[i]);
  }
}

void str_sanitize_newlines(char *dest, size_t len, const char *src) {
  memcpy(dest, src, len);
  for (size_t i = 0; i < len; i++) {
    char *c = (dest + i);
    if (*c == '\r' || *c == '\n')
      *c = ' ';
  }
}
