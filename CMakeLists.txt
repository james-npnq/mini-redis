cmake_minimum_required(VERSION 3.16)
project(mini_redis LANGUAGES CXX)

find_package(Threads REQUIRED)

add_executable(mini-redis src/main.cpp)
target_compile_features(mini-redis PRIVATE cxx_std_17)
target_link_libraries(mini-redis PRIVATE Threads::Threads)
