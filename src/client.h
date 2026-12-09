#pragma once
#include "buffer.h"
#include "slice.h"

typedef enum { SRC_NONE, SRC_LISTENER, SRC_CLIENT } SourceKind;

typedef struct {
  SourceKind kind;
  i32 fd;
} EventSource;

typedef struct {
  EventSource base;
  u32 registered_events;
  bool want_read, want_write, want_close_now, want_close_after_flush;
  Buffer in, out;
} Client;

void client_free(Client *c);

// Reply helpers: every reply is appended to c->out.
void client_reply(Client *c, const char *str, size_t len);
void encode_bulk_str(Client *c, const Slice *s);

// "-<msg>\r\n" and "+<msg>\r\n" respectively. The caller passes only the
// message body (including "ERR " for errors); the prefix and CRLF are added
// here so they cannot be mistyped or hidden behind strlen at the call site.
void client_reply_error(Client *c, const char *msg);
void client_reply_status(Client *c, const char *msg);
