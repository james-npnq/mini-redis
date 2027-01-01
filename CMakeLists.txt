cmake_minimum_required(VERSION 3.20)   # oldest CMake that may build this; also selects modern behaviour
project(mini_redis LANGUAGES CXX)      # names the project; CXX = C++ (skips checking for a C compiler)

set(CMAKE_CXX_STANDARD 20)             # -std=c++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)    # fail instead of silently using an older standard
set(CMAKE_CXX_EXTENSIONS OFF)          # -std=c++20, not -std=gnu++20
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # write build/compile_commands.json for clangd

if(NOT CMAKE_BUILD_TYPE)               # default to Debug: -g, no optimisation
  set(CMAKE_BUILD_TYPE Debug)
endif()

add_executable(
    mini-redis                         # a TARGET named mini-redis
    src/main.cpp
    src/fd.cpp
    src/tcp_listener.cpp
)

# PRIVATE means the flags for that target only and aren't passed on to anything that links against it
# -W... options mean warning options, which don't stop the build but will point out code that is legal C++ but probably wrong
target_compile_options(mini-redis PRIVATE          
  -Wall -Wextra -Wpedantic -Wshadow -Wconversion)

# option() declares an on/off setting that we can change from the command line
# AddressSanitizer (memory bugs) + UndefinedBehaviorSanitizer, Debug builds only
option(ENABLE_SANITIZERS "Enable ASan + UBSan in Debug" ON)
if(ENABLE_SANITIZERS AND CMAKE_BUILD_TYPE STREQUAL "Debug")
  target_compile_options(mini-redis PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(mini-redis PRIVATE -fsanitize=address,undefined)
endif()