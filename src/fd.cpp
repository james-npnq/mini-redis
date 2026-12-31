#include <unistd.h>

#include "fd.hpp"


Fd::Fd(int fd) noexcept : fd_(fd) {}

Fd::~Fd() {
    if (fd_ >= 0) {
        // :: here makes it explicit that the global close() from <unistd.h> is used
        // without it, the Fd will still call same close() as above but it would confuse the compiler
        // if we later add a close() method to the Fd() class
        ::close(fd_);
    }
}