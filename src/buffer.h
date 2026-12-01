#include "afif/types.h"

#define MAX_BUFFER_CAP (64 * 1024 * 1024) // 64 MB

typedef struct {
  char *data;
  size_t read_pos;
  size_t len;
  size_t cap;
} Buffer;

i32 buf_init(Buffer *b, size_t initial_cap);
void buf_free(Buffer *b);
