#include <unistd.h>
#include <utility>

#include "mini_redis/fd.hpp"


Fd::Fd(int fd) noexcept : fd_(fd) {}

// std::exchange(x, new_value) sets x to new_value and returns the old value
Fd::Fd(Fd&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}

Fd& Fd::operator=(Fd&& other) noexcept {
    if (this != &other) {
        reset();
        fd_ = std::exchange(other.fd_, -1);
    }
    return *this;
}

void Fd::reset() noexcept {
    if (fd_ >= 0) {
        // :: here makes it explicit that the global close() from <unistd.h> is used
        // without it, the Fd will still call same close() as above but it would confuse the compiler
        // if we later add a close() method to the Fd() class
        ::close(fd_);
        fd_ = -1;
    }
}

Fd::~Fd() { reset(); }