#pragma once
#include "client.h"
#include <sys/epoll.h>

constexpr i32 MAX_CLIENT_NUMBER = 10000;
constexpr i32 MAX_ACCEPTS = 1000;
constexpr i32 MAX_EVENTS = 64;

typedef struct {
  EventSource base; // (kind = SRC_LISTENER, fd)
  bool paused;
} Listener;

typedef struct {
  i32 epfd;
  Listener listener;
  Client *clients;
  // put config here later
} Server;

// The kernel stores &s->listener.base as the listener's epoll data pointer, so
// once this returns, `s` must never be copied or moved.
i32 server_init(Server *s, u16 port);
i32 server_add_client(Server *s, i32 client_fd);
void server_remove_client(Server *s, i32 client_fd);
void server_handle_events(Server *s, struct epoll_event *events, i32 n);
