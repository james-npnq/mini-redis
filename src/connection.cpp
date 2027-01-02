#include "mini_redis/connection.hpp"

#include <sys/socket.h>

#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <string_view>
#include <utility>

#include "mini_redis/system_error.hpp"

Connection::Connection(Fd fd) noexcept : fd_(std::move(fd)) {}

void Connection::write_all(std::string_view data) {
    while (!data.empty()) {
        // MSG_NOSIGNAL is a flag that means: if the other end of the connection is gone,
        // return an error instead of killing the process
        const ssize_t n = ::send(fd_.get(), data.data(), data.size(), MSG_NOSIGNAL);
        if (n < 0) {
            // interrupted by a signal, so retry, as in accept
            if (errno == EINTR) {
                continue;
            }
            throw_errno("send");
        }
        // shrink the span from the front
        data.remove_prefix(static_cast<std::size_t>(n));
    }
}
