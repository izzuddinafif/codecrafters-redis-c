#include "polling.h"
#include "buffer.h"
#include <stddef.h>
#include <stdlib.h>
#include <sys/poll.h>

i32 pollset_add(PollSet *ps, i32 new_fd, i16 events) {
  if (ps->count == ps->capacity) {
    size_t new_cap = ps->capacity == 0 ? 16 : ps->capacity * 2;
    struct pollfd *tmp = realloc(ps->pfds, sizeof *ps->pfds * new_cap);
    if (!tmp) {
      return -1;
    }
    ps->pfds = tmp;
    ps->capacity = new_cap;
  }

  ps->pfds[ps->count].fd = new_fd;
  ps->pfds[ps->count].events = events;
  ps->pfds[ps->count].revents = 0;
  ps->count++;

  return 0;
}

i32 pollset_remove(PollSet *ps, i32 i) {
  if (i < 0 || i >= (i32)ps->count) {
    return -1;
  }
  ps->pfds[i] = ps->pfds[ps->count - 1];
  ps->count--;
  return 0;
}

i32 pollset_init(PollSet *ps, size_t initial_cap) {
  ps->pfds = malloc(sizeof *ps->pfds * initial_cap);
  if (!ps->pfds)
    return -1;
  ps->count = 0;
  ps->capacity = initial_cap;
  return 0;
}

void pollset_destroy(PollSet *ps) {
  free(ps->pfds);
  ps->pfds = nullptr;
  ps->count = 0;
  ps->capacity = 0;
}
