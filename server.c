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

void set_pollfds(Socket* listen_sock, Socket clients[], struct pollfd pfd[]) {
    
    // listen socket
    pfd[0].fd     = listen_sock->sockfd;
    pfd[0].events = POLLIN | POLLHUP | POLLERR;
    
    // stdin
    pfd[1].fd     = STDIN_FILENO;
    pfd[1].events = POLLIN;
    
    // clients
    
    for (int i = 2; i < POLL_SIZE; i++) {
        pfd[i].fd = SOCKET_CLOSED;
        pfd[i].events = 0;
        
        int idx = i - 2;
        clients[idx].sockfd = SOCKET_CLOSED;
        memset(&clients[idx].sa_in, 0, sizeof(clients[idx].sa_in));
    }
    
}


void init_socket(Socket* sock) {
    memset(&sock->sa_in, 0, sizeof(sock->sa_in));
    sock->sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock->sockfd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }
    int opt = 1;
    if (setsockopt(sock->sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }
}


void start_server(Socket* sock, uint16_t port) {
    sock->sa_in.sin_family      = AF_INET;
    sock->sa_in.sin_port        = htons(port);
    sock->sa_in.sin_addr.s_addr = htonl(INADDR_ANY);
    
    socklen_t addrlen = sizeof(sock->sa_in);
    
    if (bind(sock->sockfd, (struct sockaddr*)&sock->sa_in, addrlen) < 0) {
        perror("bind");
        exit(EXIT_FAILURE);
    }
    
    if (listen(sock->sockfd, SOMAXCONN) < 0) {
        perror("listen");
        exit(EXIT_FAILURE);
    }
    
    char server_ip[16] = {0};
    
    if (inet_ntop(AF_INET, &sock->sa_in.sin_addr, server_ip, sizeof(server_ip)) == NULL) {
        perror("inet_ntop");
        strcpy(server_ip, "0.0.0.0");
    }
    
    printf("Server is listening on %s:%hu\n", server_ip, port);
}



void close_socket(Socket* sock) {
    if (sock->sockfd >= 0) {
        if (close(sock->sockfd) < 0) {
            perror("close");
        }
        sock->sockfd = SOCKET_CLOSED;
    }
}


int accept_client(Socket* listen_sock, Socket* client) {
    struct sockaddr_in client_addr;
    socklen_t addrlen = sizeof(client_addr);

    int client_fd = accept(listen_sock->sockfd, (struct sockaddr*)&client_addr, &addrlen);
    if (client_fd < 0) {
        perror("accept");
        return -1;
    }

    client->sockfd = client_fd;
    client->sa_in  = client_addr;

    char client_ip[16] = {0};
    if (inet_ntop(AF_INET, &client->sa_in.sin_addr, client_ip, sizeof(client_ip)) == NULL) {
        perror("inet_ntop");
        strcpy(client_ip, "unknown");
    }

    uint16_t client_port = ntohs(client->sa_in.sin_port);
    printf("%s:%hu connected to the server.\n", client_ip, client_port);

    return 0;
}


ssize_t read_message(const Socket client, char* buffer, size_t buf_len) {
    if (client.sockfd == SOCKET_CLOSED) return 0;
    if (buf_len == 0) return 0;

    ssize_t bytes_read = recv(client.sockfd, buffer, buf_len - 1, 0);

    if (bytes_read <= 0) {
        // 0 = closed, <0 = error
        return bytes_read;
    }

    buffer[bytes_read] = '\0';
    return bytes_read;
}


ssize_t write_message(Socket client, char* buffer) {

    if(client.sockfd == SOCKET_CLOSED) return 0;
    size_t buf_len = strlen(buffer);
    if(buf_len == 0) return 0;

    ssize_t bytes_sent = send(client.sockfd, buffer, buf_len, 0);

    if(bytes_sent <= 0) return 0;

    buffer[bytes_sent] = '\0';

    //printf("\n%s\n", buffer);

    return bytes_sent;

}


void broadcast_message(Socket clients[], int sender_client, char* buffer) {

    size_t buf_len = strlen(buffer);

    if(buf_len == 0) return;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].sockfd == SOCKET_CLOSED) continue;
        if(i == sender_client) continue;;
        ssize_t sent = write_message(clients[i], buffer);
        if (sent < 0) perror("send (server -> client)");
    }
}


void handle_clients(Socket listen_sock, Socket clients[], struct pollfd pfd[], int* running) {

    char buffer[BUFFER_SIZE] = {0};

    if (pfd[0].revents & (POLLERR | POLLHUP)) {
        fprintf(stderr, "Server error!\n");
        return;
    }

    /*Polls to accept clients.*/
    if (pfd[0].revents & POLLIN) {
        int free_slot = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].sockfd == SOCKET_CLOSED) {
                free_slot = i;
                break;
            }
        }

        if (free_slot == -1) {
            fprintf(stderr, "Max clients reached!\n");
            // accept and close one connection to clear backlog
            struct sockaddr_in tmp_addr;
            socklen_t tmp_len = sizeof(tmp_addr);
            int tmp_fd = accept(pfd[0].fd, (struct sockaddr*)&tmp_addr, &tmp_len);
            if (tmp_fd >= 0) close(tmp_fd);
        } 
        // Listen socket accepts the incoming client and places to the free_slot.
        if (accept_client(&listen_sock, &clients[free_slot]) == 0) {
            int poll_index = free_slot + 2;
            pfd[poll_index].fd     = clients[free_slot].sockfd;
            pfd[poll_index].events = POLLIN | POLLHUP | POLLERR;
        }
    }
    
    /*Client events */
    int sender_client = SOCKET_CLOSED;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        int poll_index = i + 2;
        if (pfd[poll_index].fd == SOCKET_CLOSED) continue;

        if (pfd[poll_index].revents & (POLLERR | POLLHUP)) {
            printf("Client disconnected (slot %d)\n", i);
            close(clients[i].sockfd);
            clients[i].sockfd = SOCKET_CLOSED;
            pfd[poll_index].fd = SOCKET_CLOSED;
            pfd[poll_index].events = 0;
            continue;
        }

        if (pfd[poll_index].revents & POLLIN) {
            ssize_t bytes_read = read_message(clients[i], buffer, sizeof(buffer));
            sender_client = i;
            if (bytes_read <= 0) {
                printf("Client closed connection (slot %d)\n", i);
                close(clients[i].sockfd);
                clients[i].sockfd = SOCKET_CLOSED;
                pfd[poll_index].fd = SOCKET_CLOSED;
                pfd[poll_index].events = 0;
                continue;
            }

            fprintf(stdout, "\n%s\n", buffer);
            // Broadcast server message to all clients
            broadcast_message(clients, sender_client, buffer);
        }
    }
}


void handle_server_commands(Socket clients[], struct pollfd pfd[], int* running) {

    char buffer[BUFFER_SIZE] = {0};

    if (pfd[1].revents & POLLIN) {
    if (!fgets(buffer, sizeof(buffer), stdin)) {
        printf("Console closed, shutting down.\n");
        *running = 0;
        return;
    }
    
    size_t len = strlen(buffer);
    
    if (len > 0 && buffer[len - 1] == '\n') buffer[len - 1] = '\0';

    if (strcmp(buffer, "/exit") == 0) {
        printf("Server shutdown!\n");
        *running = 0;
        return;
    }
    // Broadcast server message to all clients
    broadcast_message(clients, -1, buffer);
    
    }

}


void remove_clients(Socket clients[], struct pollfd pfd[]) {
        for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].sockfd != SOCKET_CLOSED) {

            close_socket(&clients[i]);
            int poll_id = i + 2;
            pfd[poll_id].fd = SOCKET_CLOSED;
            pfd[poll_id].events = 0;
        }   
    }
}


int main(int argc, char* argv[]) {
    
    Socket listen_sock = {0};
    
    char buffer[BUFFER_SIZE] = {0};

    init_socket(&listen_sock);
    start_server(&listen_sock, PORT);

    Socket clients[MAX_CLIENTS];

    struct pollfd pfd[POLL_SIZE]; // 0: listen, 1: stdin, 2..: clients


    set_pollfds(&listen_sock, clients, pfd);

    int running = 1;

    while (running) {
        
        printf("> "); fflush(stdout);

        int ready = poll(pfd, POLL_SIZE, -1);
        
        if (ready < 0) {
            perror("poll");
            running = 0;
            //break;
        }

        handle_clients(listen_sock, clients, pfd, &running);

        handle_server_commands(clients, pfd, &running);

    }

    // Cleanup

    remove_clients(clients, pfd);

    close_socket(&listen_sock);

    return 0;
}
