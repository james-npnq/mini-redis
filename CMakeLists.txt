cmake_minimum_required(VERSION 3.20)   # oldest CMake that may build this; also selects modern behaviour
project(mini_redis LANGUAGES CXX)      # names the project; CXX = C++ (skips checking for a C compiler)

set(CMAKE_CXX_STANDARD 20)             # -std=c++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)    # fail instead of silently using an older standard
set(CMAKE_CXX_EXTENSIONS OFF)          # -std=c++20, not -std=gnu++20
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # write build/compile_commands.json for clangd

add_executable(mini-redis src/main.cpp)            # a TARGET named mini-redis
target_compile_options(mini-redis PRIVATE -Wall …) # flags for that target only