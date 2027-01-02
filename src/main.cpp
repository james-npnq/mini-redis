#include <cstddef>
#include <cstdio>
#include <exception>
#include <sys/socket.h>
#include <unistd.h>
#include <stdio.h>

#include "mini_redis/fd.hpp"
#include "mini_redis/tcp_listener.hpp"

int main() {
    try {
        TcpListener listener{6379};
        std::printf("mini-redis listening on port 6379\n");

        while (true) {
            Fd client;
            try {
                client = listener.accept();
            } catch (const std::exception& e) {
                std::fprintf(stderr, "accept failed: %s\n", e.what());
                continue;
            }
            std::printf("client connected (fd %d)\n", client.get());

            // echo loop:
            char buf[1024];
            ssize_t n;
            bool client_ok = true;
            // 6. Read from the client
            while (client_ok && (n = read(client.get(), buf, sizeof(buf))) > 0) {
                for (ssize_t sent = 0; sent < n;) {
                    // 7. Echo it back
                    const ssize_t count = send(client.get(), buf + sent, static_cast<size_t>(n - sent), MSG_NOSIGNAL);
                    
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

            std::printf("client disconnected \n");
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "fatal: %s\n", e.what());
        return 1;
    }
    return 0;
}
