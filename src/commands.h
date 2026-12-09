#pragma once

#include "client.h"
#include "parser.h"
#include "server.h"

constexpr i32 MAX_CMD_LEN = 128;

void command_dispatch(Server *s, Client *c, const ParseResult *pr);
