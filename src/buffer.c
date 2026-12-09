#include "buffer.h"
#include "afif/types.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void buffer_free(Buffer *b) {
  free(b->data);
  b->data = nullptr;
  b->read_pos = b->len = b->cap = 0;
}

i32 buffer_reserve(Buffer *b, size_t n) {
  if (n > MAX_BUFFER_CAP) {
    printf("requested size is too large\n");
    return -1;
  }
  if (b->cap - b->len < n) {
    size_t unread = b->len - b->read_pos;
    if (unread > 0 && b->read_pos > 0)
      memmove(b->data, b->data + b->read_pos, unread);

    b->read_pos = 0;
    b->len = unread;
    if (b->cap - b->len >= n) {
      return 0;
    }
    size_t new_cap = 2 * b->cap;
    size_t needed = n + b->len;

    if (needed > MAX_BUFFER_CAP) {
      printf("requested size is too large\n");
      return -1;
    }

    if (new_cap < needed) {
      new_cap = needed;
    }

    if (new_cap > MAX_BUFFER_CAP) {
      // clamp
      new_cap = MAX_BUFFER_CAP;
    }

    char *tmp = realloc(b->data, new_cap);
    if (!tmp) {
      perror("realloc buffer");
      return -1;
    }
    b->data = tmp;
    b->cap = new_cap;
  }
  return 0;
}

i32 buffer_append(Buffer *b, const char *str, size_t len) {
  if (buffer_reserve(b, len) == -1) {
    return -1;
  }
  memcpy(b->data + b->len, str, len);

  return 0;
}
