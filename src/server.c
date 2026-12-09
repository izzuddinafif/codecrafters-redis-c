#include "server.h"
#include "client.h"
#include "networking.h"
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

constexpr i32 LISTEN_BACKLOG = 5;

static i32 set_nonblocking(i32 fd) {
  int flags = fcntl(fd, F_GETFL, 0);
  if (flags == -1) {
    perror("fcntl F_GETFL");
    return -1;
  }

  if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
    perror("fcntl F_SETFL");
    return -1;
  }

  return 0;
}

void server_remove_client(Server *s, i32 client_fd) {
  if (epoll_ctl(s->epfd, EPOLL_CTL_DEL, client_fd, NULL) == -1)
    perror("epoll_ctl: EPOLL_CTL_DEL");

  close(client_fd);
  client_free(&s->clients[client_fd]);
  if (s->listener.paused) {
    struct epoll_event ev = {.events = EPOLLIN, .data.ptr = &s->listener.base};
    if (epoll_ctl(s->epfd, EPOLL_CTL_MOD, s->listener.base.fd, &ev) == -1)
      perror("epoll_ctl: EPOLL_CTL_MOD");
    s->listener.paused = false;
  }
}

i32 server_add_client(Server *s, i32 client_fd) {
  if (client_fd < 0 || client_fd >= MAX_CLIENT_NUMBER) {
    printf("max number of client reached\n");
    close(client_fd);
    return -1;
  }

  Client *client = &s->clients[client_fd];

  client->base.fd = client_fd;
  client->base.kind = SRC_CLIENT;

  struct epoll_event ev = {.events = EPOLLIN, .data.ptr = &client->base};
  if (epoll_ctl(s->epfd, EPOLL_CTL_ADD, client_fd, &ev) == -1) {
    perror("epoll_ctl: EPOLL_CTL_ADD");
    client_free(client);
    close(client_fd);
    return -1;
  }

  client->registered_events = EPOLLIN;
  client->want_read = true;
  return 0;
}

static void client_sync_epoll(Client *c, i32 epfd) {
  if (c->want_close_now)
    return;
  u32 events = 0;
  if (c->want_read)
    events |= EPOLLIN;
  if (c->want_write)
    events |= EPOLLOUT;

  if (events != c->registered_events) {
    struct epoll_event ev = {.events = events, .data.ptr = &c->base};
    if (epoll_ctl(epfd, EPOLL_CTL_MOD, c->base.fd, &ev) == -1) {
      perror("epoll_ctl : EPOLL_CTL_MOD");
      c->want_close_now = true;
      return;
    }
    c->registered_events = events;
  }
}

static void server_accept_clients(Server *s) {
  for (i32 j = 0; j < MAX_ACCEPTS; ++j) {
    i32 new_fd = accept(s->listener.base.fd, nullptr, nullptr);
    if (new_fd == -1) {
      i32 err = errno;
      if (err == EINTR || err == ECONNABORTED)
        continue;
      if (err == EAGAIN || err == EWOULDBLOCK)
        break; // accept queue is empty

      perror("accept");
      if (err == EMFILE || err == ENFILE) {
        struct epoll_event ev = {.events = 0, .data.ptr = &s->listener.base};
        if (epoll_ctl(s->epfd, EPOLL_CTL_MOD, s->listener.base.fd, &ev) == -1)
          perror("epoll_ctl : EPOLL_CTL_MOD");
        s->listener.paused = true;
      }
      break;
    }

    if (set_nonblocking(new_fd) == -1) {
      close(new_fd);
      continue;
    }

    if (server_add_client(s, new_fd) == -1) {
      continue;
    }

    printf("new client connected!\n");
  }
}

void server_handle_events(Server *s, struct epoll_event *events, i32 n) {
  Client *to_close[MAX_EVENTS];
  i32 n_to_close = 0;
  for (i32 i = 0; i < n; ++i) {
    u32 revents = events[i].events;
    EventSource *es = (EventSource *)events[i].data.ptr;
    switch (es->kind) {
    case SRC_LISTENER:
      server_accept_clients(s);
      break;
    case SRC_CLIENT: {
      // directly cast since base is first member of the Client struct thus the
      // address is identical to Client
      Client *c = (Client *)es;
      if (revents & (EPOLLHUP | EPOLLERR)) {
        c->want_close_now = true;
        to_close[n_to_close++] = c;
        break;
      }
      if (!c->want_close_now && (revents & EPOLLIN)) {
        if (client_read_from_socket(c)) {
          client_process_input(s, c);
          client_flush(c);
        }
      }
      if (!c->want_close_now && (revents & EPOLLOUT)) {
        client_flush(c);
      }

      client_sync_epoll(c, s->epfd);
      if (c->want_close_now) {
        to_close[n_to_close++] = c;
      }
      break;
    }
    default:
      printf(
          "invalid event source on event %u at iteration %d, kind value: %x\n",
          revents, i, es->kind);
    }
  }
  for (i32 i = 0; i < n_to_close; ++i) {
    server_remove_client(s, to_close[i]->base.fd);
  }
}

i32 server_init(Server *s, u16 port) {
  memset(s, 0, sizeof *s);

  i32 server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd == -1) {
    perror("socket");
    return -1;
  }

  // Since the tester restarts your program quite often, setting SO_REUSEADDR
  // ensures that we don't run into 'Address already in use' errors
  i32 reuse = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) <
      0) {
    perror("setsockopt SO_REUSEADDR");
    close(server_fd);
    return -1;
  }

  if (set_nonblocking(server_fd) == -1) {
    close(server_fd);
    return -1;
  }

  struct sockaddr_in serv_addr = {
      .sin_family = AF_INET,
      .sin_port = htons(port),
      .sin_addr = {htonl(INADDR_ANY)},
  };

  if (bind(server_fd, (struct sockaddr *)&serv_addr, sizeof serv_addr) != 0) {
    perror("bind");
    close(server_fd);
    return -1;
  }

  if (listen(server_fd, LISTEN_BACKLOG) != 0) {
    perror("listen");
    close(server_fd);
    return -1;
  }

  s->clients = calloc(MAX_CLIENT_NUMBER, sizeof *s->clients);
  if (!s->clients) {
    perror("calloc");
    close(server_fd);
    return -1;
  }

  s->epfd = epoll_create1(EPOLL_CLOEXEC);
  if (s->epfd == -1) {
    perror("epoll_create1");
    free(s->clients);
    s->clients = nullptr;
    close(server_fd);
    return -1;
  }

  s->listener.base.fd = server_fd;
  s->listener.base.kind = SRC_LISTENER;
  s->listener.paused = false;

  // Past this point the kernel holds &s->listener.base, so `s` must stay put.
  struct epoll_event ev = {.events = EPOLLIN, .data.ptr = &s->listener.base};
  if (epoll_ctl(s->epfd, EPOLL_CTL_ADD, server_fd, &ev) == -1) {
    perror("epoll_ctl : EPOLL_CTL_ADD");
    close(s->epfd);
    free(s->clients);
    s->clients = nullptr;
    close(server_fd);
    return -1;
  }

  return 0;
}
