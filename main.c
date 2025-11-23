#include <stdio.h>
#include <errno.h>
#include "server.h"

int main(int argc, char* argv[]) {
    
    Socket listen_sock = {0};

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
            if (errno == EINTR) continue;
            perror("poll");
            running = 0;
            continue;
        }

        handle_clients(listen_sock, clients, pfd, &running);

        handle_server_commands(clients, pfd, &running);

    }
    // Cleanup

    remove_clients(clients, pfd);

    close_socket(&listen_sock);

    return 0;
}
