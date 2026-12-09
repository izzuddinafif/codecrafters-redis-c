#include "commands.h"
#include "afif/str.h"
#include "client.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static void wrong_number_argument_error(Client *c, const char *name) {
  char msg[46 + 32];
  snprintf(msg, sizeof msg, "ERR wrong number of arguments for '%s' command",
           name);
  client_reply_error(c, msg);
}
// function pointer for command handler
typedef void (*CommandHandler)(Server *s, Client *c, const ParseResult *pr);

typedef struct {
  const char *name;
  i32 arity;
  CommandHandler handler;
} Command;

static void command_echo(Server *s, Client *c, const ParseResult *pr) {
  (void)s;
  encode_bulk_str(c, &pr->slices[1]);
}

static void command_ping(Server *s, Client *c, const ParseResult *pr) {
  (void)s;
  if (pr->n_args > 2) {
    wrong_number_argument_error(c, "ping");
    return;
  }
  if (pr->n_args == 2) {
    encode_bulk_str(c, &pr->slices[1]);
    return;
  }
  client_reply_status(c, "PONG");
}

// for arity, a positive number means exactly that many: ECHO is 2, a negative
// number means at least that many: -1 means "the name, plus any number of
// arguments"
static const Command cmd[] = {
    {.name = "ping", .arity = -1, .handler = command_ping},
    {.name = "echo", .arity = 2, .handler = command_echo},
    {nullptr, 0, nullptr}};

void command_dispatch(Server *s, Client *c, const ParseResult *pr) {
  i32 j = 0;
  bool command_ran = false;
  // linear search for now
  while (cmd[j].name) {
    if (strlen(cmd[j].name) == pr->slices[0].len &&
        strncasecmp(cmd[j].name, pr->slices[0].ptr, pr->slices[0].len) == 0) {
      if ((cmd[j].arity < 0 && pr->n_args < (u32)-cmd[j].arity) ||
          (cmd[j].arity > 0 && pr->n_args != (u32)cmd[j].arity)) {
        wrong_number_argument_error(c, cmd[j].name);
        return;
      }

      cmd[j].handler(s, c, pr);
      command_ran = true;
      break;
    }
    j++;
  }
  if (!command_ran) {
    size_t len =
        pr->slices[0].len > MAX_CMD_LEN ? MAX_CMD_LEN : pr->slices[0].len;
    char name[MAX_CMD_LEN];
    str_sanitize_newlines(name, len, pr->slices[0].ptr);

    char msg[MAX_CMD_LEN + 64];
    int written =
        snprintf(msg, sizeof msg, "ERR unknown command '%.*s'", (int)len, name);
    if (written < 0 || (size_t)written >= sizeof msg) {
      client_reply_error(c, "ERR unknown command");
      return;
    }
    client_reply_error(c, msg);
  }
}
