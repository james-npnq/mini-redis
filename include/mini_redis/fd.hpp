// tells the compiler if this header file has already been included in this .cpp file, skip it the
// next time. multiple .cpp file can import this .hpp file, and therefore leads to redefinition of
// the same class which will trigger a compile error
#pragma once

class Fd {
public:
    // explicit here prevents the compiler from converting an int into an Fd, where an Fd is
    // expected but an int is given without it:
    //      void handle_client(Fd client_fd) {...}
    //      handle_client(client_fd)
    //
    // would compile, since the file descriptor is silently converted into an Fd object
    // after handle_client returns, client_fd would be destroy based on RAII, and becomes useless
    //
    // RULE OF THUMB: use explicit for single-argument constructors unless the conversion is
    // harmless or obvious
    //
    // noexcept promises that the function never throws a C++ exception
    explicit Fd(int fd = -1) noexcept;

    ~Fd();

    // copy constructor: creates a new Fd from an existing one
    // called when [Fb b = a;] or passing an Fd to a function by value
    // [= delete] tells the compiler not to generate this function, and to make any use of it a
    // compile error
    Fd(const Fd&) = delete;

    // copy assignment: overwrites an existing Fd with another
    // called when [b = a;] where b already exists
    // [= delete] tells the compiler not to generate this function, and to make any use of it a
    // compile error
    Fd& operator=(const Fd&) = delete;

    // Fd&& (two &) is an rvalue reference. It binds to objects that are allowed to be take from:
    // temporaries and anything wrapped in std::move
    Fd(Fd&& other) noexcept;
    Fd& operator=(Fd&& other) noexcept;

    void reset() noexcept;

    // const here promise that fd_ will not be changed by get()
    // a const argument in a function, in reverse, promise that the argument will not be changed by
    // iself Example:
    //      print_fd(const Fd& f)
    [[nodiscard]] int get() const noexcept { return fd_; }

private:
    int fd_;
};