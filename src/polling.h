#include "afif/types.h"
#include <sys/poll.h>

typedef struct {
  struct pollfd *pfds;
  size_t count;
  size_t capacity;
} PollSet;

i32 pollset_add(PollSet *ps, i32 new_fd, i16 events);
i32 pollset_remove(PollSet *ps, i32 i);
i32 pollset_init(PollSet *ps, size_t initial_cap);
void pollset_destroy(PollSet *ps);
