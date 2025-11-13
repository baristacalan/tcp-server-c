#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>


#define BUFFER_SIZE 4096
#define PORT 4040


// typedef struct Socket{

//     int sockfd; //Socket file descriptor.
//     struct sockaddr_in sock_info;

// }Socket;


// typedef struct Client {

//     struct Socket socket;
//     char ip_v4_address[16];
//     uint16_t port;
//     //char username[21];

// }Client;

int main() {

    int sockfd = 0;
    struct sockaddr_in server;

    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);
    server.sin_addr.s_addr = INADDR_ANY;

    if(sockfd = socket(AF_INET, SOCK_STREAM, 0) < 0) {
        perror("socket()");
        exit(EXIT_FAILURE);
    }

    if(bind(sockfd, (struct sockaddr*)&server, sizeof(server))) {
        printf("Yes\n");
    }


    return 0;
}