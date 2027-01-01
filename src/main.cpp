#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "fd.hpp"
#include "tcp_listener.hpp"

int main() {
    try {
        TcpListener a{6380};
        std::printf("a listening on fd %d\n", a.fd());
        TcpListener b{6380};
        std::printf("should not get here\n");
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
    }
    std::system("ls /proc/self/fd");   // <cstdlib>

    // 1. Create a socket
    // AF_INET means IPv4.
    // SOCK_STREAM means TCP, a reliable, ordered byte stream
    // returns -1 on error
    Fd server_fd{socket(AF_INET, SOCK_STREAM, 0)};
    if (server_fd.get() < 0) {
        std::perror("socket");
        return 1;
    }
    std::printf("Socket FD: %d\n", server_fd.get());


    // 2. Allow quick restarts
    // setsockopt use 4 arguments to decide which setting to change and what value to give it
    // SOL_SOCKET:      look for the option at the general socket setting level, rather than in a protocol such as TCP
    // SO_REUSEADDR:    the option to change
    // &yes:            the address of the variable yes, expects an int: 1 enables it, 0 disables it
    // sizeof(yes):     the size of that variable in bytes, as setsockopt receives a generic pointer, so it needs the size separately
    // ==> This lets the server to bind to the same address when the server is stopped and started again straight away (QUICK RESTART)
    int yes = 1;
    int sockset_result = setsockopt(server_fd.get(), SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (sockset_result < 0) {
        std::perror("socksetopt");
        return 1;
    }


    // 3. Bind to a port
    // Describe where the server should listen: port 6379 on all local IPv4 addresses
    sockaddr_in addr{};  // {} zero initialize every field
    addr.sin_family = AF_INET;
    addr.sin_port = htons(6379);  // host-to-network byte order
    addr.sin_addr.s_addr = htonl(INADDR_ANY);  // accept connections on any interface

    // bind to the address
    int bind_result = bind(server_fd.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (bind_result < 0) {
        std::perror("bind");
        return 1;
    }
    std::printf("Binding value: %d\n", bind_result);


    // 4. Start listening
    // SOMAXCONN sets the size of the backlog, the queue of clients waiting to be accepted
    int listen_result = listen(server_fd.get(), SOMAXCONN);
    if (listen_result < 0) {
        std::perror("listen");
        return 1;
    }


    while (true) {
        // 5. Accept a client
        // accept blocks until a client connects, returns a new fd for that client
        // server_fd keeps listening for more connections, client_fd is used to talk to this one client
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        Fd client_fd{accept(server_fd.get(), reinterpret_cast<sockaddr*>(&client_addr), &client_len)};
        if (client_fd.get() < 0) {
            std::perror("accept");
            // the server should continue, not shutdown if one accept() fails
            continue;
        }
        std::printf("Client FD: %d\n", client_fd.get());
        std::printf("Client port: %d\n", ntohs(client_addr.sin_port));
    
        
        char buf[1024];
        ssize_t n;
        bool client_ok = true;
        // 6. Read from the client
        while (client_ok && (n = read(client_fd.get(), buf, sizeof(buf))) > 0) {
            for (ssize_t sent = 0; sent < n;) {
                // 7. Echo it back
                const ssize_t count = send(client_fd.get(), buf + sent, static_cast<size_t>(n - sent), MSG_NOSIGNAL);
                
                if (count < 0) {
                    std::perror("send");
                    client_ok = false;
                    break;
                }
                sent += count;
            }
        }
        if (n < 0) {
            std::perror("read");
        }
    }

    return 0;
}
