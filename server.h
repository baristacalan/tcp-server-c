#ifndef SERVER_H
#define SERVER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>

#define PORT 4040
#define BUFFER_SIZE 4096
#define MAX_CLIENTS 1024
#define POLL_SIZE (MAX_CLIENTS + 2)   // 0: listen, 1: stdin, 2..: clients

#define SOCKET_CLOSED -1


typedef struct Socket {

    int sockfd;
    struct sockaddr_in sa_in;

} Socket;

void set_pollfds(Socket* listen_sock, Socket clients[], struct pollfd pfd[]);

void init_socket(Socket* sock);

void start_server(Socket* sock, uint16_t port);

void close_socket(Socket* sock);

int accept_client(Socket* listen_sock, Socket* client);

ssize_t read_message(const Socket client, char* buffer, size_t buf_len);

ssize_t write_message(Socket client, char* buffer);

void broadcast_message(Socket clients[], int sender_client, char* buffer);

void handle_clients(Socket listen_sock, Socket clients[], struct pollfd pfd[], int* running);

void handle_server_commands(Socket clients[], struct pollfd pfd[], int* running);

void remove_clients(Socket clients[], struct pollfd pfd[]);

#endif //SERVER_H