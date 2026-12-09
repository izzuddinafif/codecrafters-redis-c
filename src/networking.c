#include "networking.h"
#include "buffer.h"
#include "client.h"
#include "commands.h"
#include "parser.h"
#include "server.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>

void client_flush(Client *c) {
  if (c->want_close_now)
    return;
  while (c->out.read_pos < c->out.len) {
    ssize_t sent_bytes = send(c->base.fd, c->out.data + c->out.read_pos,
                              c->out.len - c->out.read_pos, 0);
    if (sent_bytes == -1) {
      i32 err = errno;
      if (err != EINTR && err != EAGAIN && err != EWOULDBLOCK) {
        c->want_close_now = true;
        return;
      }
      if (err == EAGAIN || err == EWOULDBLOCK) {
        c->want_write = true;
        return;
      }
      if (err == EINTR)
        continue;
    }
    c->out.read_pos += (size_t)sent_bytes;
  }
  c->want_write = false;
  if (c->want_close_after_flush) {
    c->want_close_now = true;
    c->want_close_after_flush = false;
    return;
  }
  // reset so that next out buffer write starts from 0
  c->out.read_pos = 0;
  c->out.len = 0;
}

bool client_read_from_socket(Client *c) {
  if (buffer_reserve(&c->in, READ_CHUNK) == -1) {
    c->want_close_now = true;
    return false;
  }
  ssize_t read_bytes =
      recv(c->base.fd, c->in.data + c->in.len, c->in.cap - c->in.len, 0);
  if (read_bytes == -1) {
    i32 err = errno;
    if (err == EINTR || err == EAGAIN)
      return false;
    perror("recv");
    c->want_close_now = true;
    return false;
  }
  if (read_bytes == 0) {
    // conn closed by peer
    c->want_close_now = true;
    return false;
  }
  c->in.len += (size_t)read_bytes;
  return true;
}

void client_process_input(Server *s, Client *c) {
  while (c->in.read_pos < c->in.len) {
    if (c->want_close_now)
      return;
    Slice input_slice = {.ptr = c->in.data + c->in.read_pos,
                         .len = c->in.len - c->in.read_pos};
    ParseResult pr = {};
    ParseOutcome po = parse_RESP(&input_slice, &pr);
    switch (po) {
    case PARSE_ERROR:
      printf("parsing failed\n");
      client_reply_error(c, "ERR Protocol error: parsing failed");
      c->want_close_after_flush = true;
      c->want_read = false;
      return;
    case PARSE_INCOMPLETE:
      return;

    case PARSE_COMPLETE:
      command_dispatch(s, c, &pr);
      c->in.read_pos += pr.consumed; // advance
    }
  }
}
