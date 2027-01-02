#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "fd.hpp"

class Connection {
public:
    explicit Connection(Fd fd) noexcept;

    std::size_t read_some(std::span<char> buffer);

    void write_all(std::string_view data);

    [[nodiscard]] int fd() const noexcept { return fd_.get(); }

private:
    Fd fd_;
};