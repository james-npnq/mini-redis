#include "mini_redis/tcp_listener.hpp"

#include <netinet/in.h>
#include <sys/socket.h>

#include <cerrno>
#include <cstdint>
#include <system_error>

#include "mini_redis/fd.hpp"

namespace {
// [[noreturn]]          :  tell the compiler that this function never returns.
//      That prevents false warnings such as "control reaches end of non-void function"
// std::system_error     :  the standard exception type for OS erros. It stores the error code and
// turns it into a message errno                 :  the error code the failed system call just set
// std::generic_category :  says the code is a standard POSIX errno value, so it knows to turn 98
// into "Address already in use" what                  :  your context, for example "bind"
//
// NOTE: call it immediately after the failing call, as errno is overwritten by the next system call
// that fails, and some library functions (even printf) may chagne it too.
[[noreturn]] void throw_errno(const char* what) {
    // If TcpListener throws during initialization, its destructor does not run.
    // However, any member which is fully constructed will get its destructor called.
    throw std::system_error(errno, std::generic_category(), what);
}

}  // namespace

// fd_{...} below is the first step
// 1. Create a socket
// AF_INET means IPv4.
// SOCK_STREAM means TCP, a reliable, ordered byte stream
// returns -1 on error
TcpListener::TcpListener(std::uint16_t port) : fd_{::socket(AF_INET, SOCK_STREAM, 0)} {
    if (fd_.get() < 0) {
        throw_errno("socket");
    }

    // 2. Allow quick restarts
    // setsockopt use 4 arguments to decide which setting to change and what value to give it
    // SOL_SOCKET:      look for the option at the general socket setting level, rather than in a
    // protocol such as TCP SO_REUSEADDR:    the option to change &yes:            the address of
    // the variable yes, expects an int: 1 enables it, 0 disables it sizeof(yes):     the size of
    // that variable in bytes, as setsockopt receives a generic pointer, so it needs the size
    // separately
    // ==> This lets the server to bind to the same address when the server is stopped and started
    // again straight away (QUICK RESTART)
    int yes = 1;
    int sockset_result = ::setsockopt(fd_.get(), SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (sockset_result < 0) {
        throw_errno("setsockopt");
    }

    // 3. Bind to a port
    // Describe where the server should listen: port 6379 on all local IPv4 addresses
    sockaddr_in addr{};  // {} zero initialize every field
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);               // host-to-network byte order
    addr.sin_addr.s_addr = htonl(INADDR_ANY);  // accept connections on any interface

    // bind to the address
    int bind_result = ::bind(fd_.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (bind_result < 0) {
        throw_errno("bind");
    }

    // 4. Start listening
    // SOMAXCONN sets the size of the backlog, the queue of clients waiting to be accepted
    int listen_result = ::listen(fd_.get(), SOMAXCONN);
    if (listen_result < 0) {
        throw_errno("listen");
    }
}

Fd TcpListener::accept() {
    while (true) {
        // 5. Accept a client
        // accept blocks until a client connects, returns a new fd for that client
        // fd_ keeps listening for more connections, client is used to talk to this one client
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        int client = ::accept(fd_.get(), reinterpret_cast<sockaddr*>(&client_addr), &client_len);

        if (client >= 0) {
            return Fd{client};
        }

        // EINTR: interrupted syscall
        // ECONNABORTED: the client gave up before it is accepted
        if (errno == EINTR || errno == ECONNABORTED) {
            continue;
        }

        throw_errno("accept");
    }
}