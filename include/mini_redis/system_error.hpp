// if a.cpp includes util.hpp twice, directly or through other headers, #pragma once makes the
// compiler past it only once. Otherwise a.cpp would define the same function twice, which is a
// compiler error
#pragma once

#include <cerrno>
#include <system_error>

// [[noreturn]]          :  tell the compiler that this function never returns.
//      That prevents false warnings such as "control reaches end of non-void function"
// std::system_error     :  the standard exception type for OS erros. It stores the error code and
// turns it into a message errno                 :  the error code the failed system call just set
// std::generic_category :  says the code is a standard POSIX errno value, so it knows to turn 98
// into "Address already in use" what                  :  your context, for example "bind"
//
// NOTE: call it immediately after the failing call, as errno is overwritten by the next system call
// that fails, and some library functions (even printf) may chagne it too.
//
// inline lets several .cpp files each contain the same definition without the linker reporting
// multiple definition it says this function may be defined in more than one .cpp file, provided
// every definition is identical
[[noreturn]] inline void throw_errno(const char* what) {
    throw std::system_error(errno, std::generic_category(), what);
}