#pragma once

#include <stddef.h>

// A non-owning view into a byte range.
//
// The bytes are not required to be NUL-terminated and may contain embedded
// NULs, so always use len rather than strlen on a Slice.
typedef struct {
  const char *ptr;
  size_t len;
} Slice;
