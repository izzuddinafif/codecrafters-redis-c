#pragma once
#include "client.h"
#include "server.h"

void client_flush(Client *c);
bool client_read_from_socket(Client *c);
void client_process_input(Server *s, Client *c);
