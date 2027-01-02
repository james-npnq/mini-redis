#pragma once

#include <cstdint>

#include "mini_redis/fd.hpp"

class TcpListener {
public:
    // a TCP port is a number from 0 to 65535, which is exactly the range of an unsigned 16-bit
    // integer it's also the type htons() expects
    explicit TcpListener(std::uint16_t port);

    Fd accept();

    [[nodiscard]] int fd() const noexcept { return fd_.get(); }

private:
    Fd fd_;
};