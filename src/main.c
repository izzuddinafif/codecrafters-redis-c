#include "afif/types.h"
#include "client.h"
#include "polling.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define MAX_CLIENT_NUMBER 10000
#define MAX_ACCEPTS 1000

typedef struct {
  PollSet ps;
  i32 server_fd;
  Client *clients;
  bool accept_paused;
  i32 listener_index;
  // put config here later
} Server;

void client_remove(Server *srv, i32 i, bool cls) {
  PollSet *ps = &srv->ps;
  if (cls)
    close(ps->pfds[i].fd);
  pollset_remove(ps, i);
  if (srv->accept_paused == true && cls) {
    // target listener's fd at index 0
    assert(ps->pfds[srv->listener_index].fd == srv->server_fd);
    ps->pfds[0].events = POLLIN;
    srv->accept_paused = false;
  }
}

void handle_poll_events(Server *srv) {
  PollSet *ps = &srv->ps;
  i32 server_fd = srv->server_fd;
  for (i32 i = ps->count - 1; i >= 0; --i) {
    if (ps->pfds[i].revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)) {
      if (ps->pfds[i].fd == server_fd) {
        // new connection
        for (int j = 0; j < MAX_ACCEPTS; ++j) {
          struct sockaddr_in client_addr;
          socklen_t client_addr_len = sizeof client_addr;
          i32 new_fd = accept(server_fd, (struct sockaddr *)&client_addr,
                              &client_addr_len);
          if (new_fd == -1) {
            i32 err = errno;
            perror("accept");
            if (err == EINTR || err == ECONNABORTED)
              continue;
            if (err == EAGAIN || err == EWOULDBLOCK)
              break; // accept queue is empty
            if (err == EMFILE || err == ENFILE) {
              ps->pfds[i].events = 0;
              srv->accept_paused = true;
            }
            break;
          }

          // set new client fd to non blocking
          int flags = fcntl(new_fd, F_GETFL, 0);
          if (flags == -1) {
            perror("fcntl F_GETFL");
            close(new_fd);
            continue;
          }

          if (fcntl(new_fd, F_SETFL, flags | O_NONBLOCK) == -1) {
            perror("fcntl F_SETFL");
            close(new_fd);
            continue;
          }

          i32 ps_add_res = pollset_add(ps, new_fd, POLLIN);
          if (ps_add_res == -1) {
            printf("failed to add pollset, no memory left\n");
            close(new_fd);
            break;
          }
          printf("new client connected!\n");
        }
      } else {
        // handle client poll events here
        if (ps->pfds[i].revents & POLLNVAL) {
          client_remove(srv, i, false);
          continue;
        }
        char buffer[1024]; // sementara
        ssize_t bytes_read = recv(ps->pfds[i].fd, buffer, sizeof buffer, 0);
        if (bytes_read == 0) {
          client_remove(srv, i, true);
          continue;
        }
        if (bytes_read == -1) {
          if (errno == EINTR || errno == EAGAIN) {
            continue;
          } else {
            perror("recv");
            client_remove(srv, i, true);
            continue;
          }
        }
        printf("received %zd bytes: %.*s\n", bytes_read, (int)bytes_read,
               buffer);
        char send_buf[] = "+PONG\r\n";
        ssize_t bytes_sent =
            send(ps->pfds[i].fd, send_buf, strlen(send_buf), 0);
        if (bytes_sent == -1) {
          i32 err = errno;
          perror("send");
          if (err == EAGAIN) {
            // todo for partial send
          } else if (err == EINTR)
            continue;
          else
            client_remove(srv, i, true);
          continue;
        }
      }
    }
  }
}

int main() {
  // Disable output buffering
  setbuf(stdout, nullptr);
  setbuf(stderr, nullptr);

  // ignore sigpipe globally
  signal(SIGPIPE, SIG_IGN);

  // You can use print statements as follows for debugging, they'll be visible
  // when running tests.
  printf("Logs from your program will appear here!\n");

  i32 server_fd;

  server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd == -1) {
    printf("Socket creation failed: %s...\n", strerror(errno));
    return 1;
  }

  // Since the tester restarts your program quite often, setting SO_REUSEADDR
  // ensures that we don't run into 'Address already in use' errors
  i32 reuse = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) <
      0) {
    printf("SO_REUSEADDR failed: %s \n", strerror(errno));
    return 1;
  }

  // set server_fd to non-blocking mode
  int flags = fcntl(server_fd, F_GETFL, 0);
  if (flags == -1) {
    printf("fcntl F_GETFL failed: %s \n", strerror(errno));
    return 1;
  }
  if (fcntl(server_fd, F_SETFL, flags | O_NONBLOCK) == -1) {
    printf("fcntl F_SETFL failed: %s \n", strerror(errno));
    return 1;
  }

  struct sockaddr_in serv_addr = {
      .sin_family = AF_INET,
      .sin_port = htons(6379),
      .sin_addr = {htonl(INADDR_ANY)},
  };

  if (bind(server_fd, (struct sockaddr *)&serv_addr, sizeof serv_addr) != 0) {
    printf("Bind failed: %s \n", strerror(errno));
    return 1;
  }

  i32 connection_backlog = 5;
  if (listen(server_fd, connection_backlog) != 0) {
    printf("Listen failed: %s \n", strerror(errno));
    return 1;
  }

  Server server = {.server_fd = server_fd, .accept_paused = false};

  PollSet *ps = &server.ps;
  int r = pollset_init(ps, 16);
  if (r == -1) {
    printf("failed to add pollset, no memory left\n");
    return 1;
  }
  printf("Waiting for a client to connect...\n");

  server.listener_index = server.ps.count;
  i32 ps_add_res = pollset_add(&server.ps, server_fd, POLLIN);

  if (ps_add_res == -1) {
    printf("failed to add pollset, no memory left\n");
    close(server_fd);
    return 1;
  }

  while (1) {
    int poll_count = poll(ps->pfds, ps->count, -1);
    if (poll_count == -1) {
      if (errno == EINTR)
        continue;
      perror("poll");
      exit(1);
    }

    handle_poll_events(&server);
  }

  close(server_fd);
  return 0;
}
