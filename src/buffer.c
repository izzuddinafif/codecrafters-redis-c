#include "buffer.h"
#include "afif/types.h"
#include <stdlib.h>

i32 buf_init(Buffer *b, size_t initial_cap) {
  b->data = malloc(initial_cap);
  if (!b->data)
    return -1;
  b->read_pos = 0;
  b->len = 0;
  b->cap = initial_cap;
  return 0;
}

void buf_free(Buffer *b) {
  free(b->data);
  b->data = nullptr;
  b->read_pos = b->len = b->cap = 0;
}
