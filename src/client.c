#include "client.h"
#include <stdio.h>
#include <string.h>

void client_free(Client *c) {
  buffer_free(&c->in);
  buffer_free(&c->out);
  *c = (Client){};
}

void client_reply(Client *c, const char *str, size_t len) {
  if (c->want_close_now)
    return;
  if (buffer_append(&c->out, str, len) == -1)
    c->want_close_now = true;
  c->out.len += len; // advance
}

void encode_bulk_str(Client *c, const Slice *s) {
  char header[24];
  int written = snprintf(header, sizeof header, "$%zu\r\n", s->len);
  if (written < 1) {
    c->want_close_now = true;
    return;
  }
  client_reply(c, header, (size_t)written);
  client_reply(c, s->ptr, s->len);
  client_reply(c, "\r\n", 2);
}

static void client_reply_prefixed(Client *c, char prefix, const char *msg) {
  client_reply(c, &prefix, 1);
  client_reply(c, msg, strlen(msg));
  client_reply(c, "\r\n", 2);
}

void client_reply_error(Client *c, const char *msg) {
  client_reply_prefixed(c, '-', msg);
}

void client_reply_status(Client *c, const char *msg) {
  client_reply_prefixed(c, '+', msg);
}
