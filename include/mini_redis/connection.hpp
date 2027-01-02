#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "mini_redis/fd.hpp"

class Connection {
public:
    // since this constructor takes an Fd by value, and Fd is a move-only type, 
    // this means the Connection is taking ownership of the Fd object. 
    // In this case, it is called a "sink parameter"
    //  
    // At call site, we would need to do either: 
    //      Connection{listener.accept()}
    //      Connection{std::move(some_fd)}
    // since there is actually 2 underly handovers happening here:
    // caller's Fd  ──(1)──>  parameter fd  ──(2)──>  member fd_
    explicit Connection(Fd fd) noexcept;

    // std::span<char> is a view of a buffer
    // an std::span<char> bundles pointer + length into one object. It doesn't own the memory, 
    // it just refers to memory that belongs to someone else.
    // However, it can modify the underlying characters
    [[nodiscard]] std::size_t read_some(std::span<char> buffer);

    // std::string_view is a read-only view of characters
    // bundles the data + the length, only for char
    void write_all(std::string_view data);

    [[nodiscard]] int fd() const noexcept { return fd_.get(); }

private:
    Fd fd_;
};