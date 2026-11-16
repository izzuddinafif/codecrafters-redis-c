#include "afif/types.h"
#include <errno.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int handle_client_connection(i32 client_fd) {
  while (1) {
    char buffer[1024];
    ssize_t bytes_read = recv(client_fd, buffer, sizeof buffer, 0);
    if (bytes_read == -1) {
      printf("failed to read from socket: %s\n", strerror(errno));
      break;
    } else if (bytes_read == 0) {
      printf("client closed the connection\n");
      break;
    } else {
      printf("received %zd bytes: %.*s\n", bytes_read, (int)bytes_read, buffer);
    }
    const char *response = "+PONG\r\n";
    ssize_t bytes_sent = send(client_fd, response, strlen(response), 0);
    if (bytes_sent == -1) {
      printf("failed to send response: %s\n", strerror(errno));
      break;
    }
  }

  close(client_fd);
  return 0;
}

int main() {
  // Disable output buffering
  setbuf(stdout, NULL);
  setbuf(stderr, NULL);

  // You can use print statements as follows for debugging, they'll be visible
  // when running tests.
  printf("Logs from your program will appear here!\n");

  i32 server_fd;
  struct sockaddr_in client_addr;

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

  struct sockaddr_in serv_addr = {
      .sin_family = AF_INET,
      .sin_port = htons(6379),
      .sin_addr = {htonl(INADDR_ANY)},
  };

  if (bind(server_fd, (struct sockaddr *)&serv_addr, sizeof serv_addr) != 0) {
    printf("Bind failed: %s \n", strerror(errno));
    return 1;
  }

  int connection_backlog = 5;
  if (listen(server_fd, connection_backlog) != 0) {
    printf("Listen failed: %s \n", strerror(errno));
    return 1;
  }

  printf("Waiting for a client to connect...\n");
  while (1) {
    socklen_t client_addr_len = sizeof client_addr;
    i32 client_fd =
        accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len);
    if (client_fd == -1) {
      printf("Accept failed: %s \n", strerror(errno));
      continue;
    }

    printf("Client connected!\n");
    handle_client_connection(client_fd);
  }

  close(server_fd);
  return 0;
}
