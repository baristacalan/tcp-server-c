#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <poll.h>


#define BUFFER_SIZE 4096
#define PORT 4040
#define ANY_IP "0.0.0.0"

typedef struct Socket{

    int sockfd; //The file descriptor of the socket.
    struct sockaddr_in sa_in; // Socket address

}Socket;


int init_socket(Socket* listen_socket) {
    
    memset(&listen_socket->sa_in, 0, sizeof(listen_socket->sa_in));

    // sock->sockfd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0); //SOCK_NONBLOCK

    listen_socket->sockfd = socket(AF_INET, SOCK_STREAM, 0);

    int opt = 1;
    setsockopt(listen_socket->sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if(listen_socket->sockfd < 0) {
        perror("Socket failed to initialize!\n");
        exit(EXIT_FAILURE);
    }

    return listen_socket->sockfd;
}


int start_server(Socket* listen_socket, uint16_t port) {

    init_socket(listen_socket);

    listen_socket->sa_in.sin_family = AF_INET;
    listen_socket->sa_in.sin_port = htons(port);
    listen_socket->sa_in.sin_addr.s_addr = INADDR_ANY;


        //else inet_pton();
    
    if(bind(listen_socket->sockfd, (struct sockaddr*) &listen_socket->sa_in, sizeof(listen_socket->sa_in)) < 0) {
        perror("Failed to start server!\n");
        exit(EXIT_FAILURE);
    }

    if(listen(listen_socket->sockfd, SOMAXCONN) < 0) {
        perror("Server failed to listen!\n");
        exit(EXIT_FAILURE);
    }

    char server_ip[20] = {0};

    inet_ntop(AF_INET, &listen_socket->sa_in.sin_addr, server_ip, sizeof(server_ip));

    printf("Server listenning on %s:%d...\n", server_ip, port);

    return 0;
}

Socket* accept_client(Socket* listen_socket) {


    if(listen_socket == NULL) {
        perror("Socket not initialized!\n");
        exit(EXIT_FAILURE);
    }
    
    Socket* client_socket = (Socket*) malloc(sizeof(Socket));
    memset(client_socket, 0, sizeof(Socket));

    struct sockaddr_in client_addr = {0};

    socklen_t client_addr_len = sizeof(client_addr);

    client_socket->sockfd= accept(listen_socket->sockfd, (struct sockaddr*) &client_addr, &client_addr_len);

    if(client_socket->sockfd  < 0) {
        perror("Client failed to connect!\n");
        return NULL;
    }

    client_socket->sa_in = client_addr;

    char client_ip[16] = {0};
    uint16_t client_port = ntohs(client_addr.sin_port);

    if(inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip)) < 0) {
        perror("Failed to get ip of the client!\n");
        return NULL;
    }

    printf("%s:%d Connected to server!\n", client_ip, client_port);

    return client_socket;
}


size_t read_message(Socket* client_socket, char buffer[], size_t buf_len) {

    //ssize_t recvfrom(int sockfd, void *buf, size_t len, int flags, struct sockaddr *src_addr, socklen_t *addrlen);
    if(buf_len == 0) return 0;

    ssize_t bytes_read = recv(client_socket->sockfd, buffer, buf_len - 1, 0);
    if (bytes_read == 0) return 0;

    buffer[bytes_read] = '\0';

    return bytes_read;

}

int stop_server(Socket* listen_socket) {

    if(listen_socket == NULL) {
        fprintf(stderr, "Socket not initialized!\n");
        return -1;
    }

    if(close(listen_socket->sockfd) < 0) return -1;

}


int main() {

    Socket server_socket = {0};
    Socket* client_socket = NULL;

    char buffer[BUFFER_SIZE] = {0};

    if(start_server(&server_socket, PORT) < 0) {
        printf("Server failed to start.\n");
        exit(EXIT_FAILURE);
    }

    struct pollfd fds[2];


    fds[0].events = POLLIN | POLLHUP | POLLERR;
    fds[0].fd = server_socket.sockfd;


    fds[1].fd = STDIN_FILENO;
    fds[1].events = POLLIN;

    Socket* client_socket = NULL;

    while(1) {

        printf("> "); fflush(stdout);
        int ready = poll(fds, 2, -1);

        if(ready < 0) {
            perror("poll()");
            exit(EXIT_FAILURE);
        }

        if(fds[0].revents & (POLLERR | POLLHUP)) {

            printf("Client disconnected!\n");
            stop_server(&server_socket);
            break;
        }

        

        if(fds[0].revents & POLLIN) {

            if(client_socket == NULL) {
                client_socket = accept_client(&server_socket);
                fds[0].fd = client_socket->sockfd;
            }

            if(fds[0].revents & POLLIN) {

                ssize_t read_bytes = read_message(client_socket, buffer, sizeof(buffer));
                
                if(read_bytes == 0) break;
                printf("\n%s\n", buffer);
            }


        }



        if(fds[1].revents & POLLIN) {

            if(!fgets(buffer, sizeof(buffer), stdin)) break;
            if(strncmp(buffer, "/exit", 5) == 0) break;

        }
    }

    stop_server(&server_socket);
    return 0;
}