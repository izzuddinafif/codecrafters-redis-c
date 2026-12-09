#include "server.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/epoll.h>
#include <unistd.h>

constexpr u16 DEFAULT_PORT = 6379;

int main(void) {
  // Disable output buffering
  setbuf(stdout, nullptr);
  setbuf(stderr, nullptr);

  // ignore sigpipe globally
  signal(SIGPIPE, SIG_IGN);

  // You can use print statements as follows for debugging, they'll be visible
  // when running tests.
  printf("Logs from your program will appear here!\n");

  Server server;
  if (server_init(&server, DEFAULT_PORT) == -1) {
    fprintf(stderr, "server init failed\n");
    return 1;
  }

  printf("Waiting for a client to connect...\n");

  struct epoll_event events[MAX_EVENTS];
  while (1) {
    int poll_count = epoll_wait(server.epfd, events, MAX_EVENTS, -1);
    if (poll_count == -1) {
      if (errno == EINTR)
        continue;
      perror("epoll");
      exit(EXIT_FAILURE);
    }

    server_handle_events(&server, events, poll_count);
  }

  close(server.listener.base.fd);
  return 0;
}
