#pragma once
#include "afif/types.h"

constexpr size_t MAX_BUFFER_CAP = (64 * 1024 * 1024); // 64 MB
constexpr size_t READ_CHUNK = 16384;

typedef struct {
  char *data;
  size_t read_pos;
  size_t len;
  size_t cap;
} Buffer;

void buffer_free(Buffer *b);
i32 buffer_reserve(Buffer *b, size_t n);
i32 buffer_append(Buffer *b, const char *str, size_t len);
