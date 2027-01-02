cmake_minimum_required(VERSION 3.20)   # oldest CMake that may build this; also selects modern behaviour
project(mini_redis LANGUAGES CXX)      # names the project; CXX = C++ (skips checking for a C compiler)

set(CMAKE_CXX_STANDARD 20)             # -std=c++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)    # fail instead of silently using an older standard
set(CMAKE_CXX_EXTENSIONS OFF)          # -std=c++20, not -std=gnu++20
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # write build/compile_commands.json for clangd

if(NOT CMAKE_BUILD_TYPE)               # default to Debug: -g, no optimisation
  set(CMAKE_BUILD_TYPE Debug)
endif()

# ---- Shared flags ----
# An INTERFACE library has no code, only settings. Every target that links it gets the same flags.
# INTERFACE means the flags aren't used by this target itself, only passed on to targets that link it
add_library(project_options INTERFACE)

# -W... options mean warning options, which don't stop the build but will point out code that is legal C++ but probably wrong
target_compile_options(project_options INTERFACE
  -Wall -Wextra -Wpedantic -Wshadow -Wconversion)

# option() declares an on/off setting that we can change from the command line
# AddressSanitizer (memory bugs) + UndefinedBehaviorSanitizer, Debug builds only
option(ENABLE_SANITIZERS "Enable ASan + UBSan in Debug" ON)
if(ENABLE_SANITIZERS AND CMAKE_BUILD_TYPE STREQUAL "Debug")
  target_compile_options(project_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(project_options INTERFACE -fsanitize=address,undefined)
endif()

# ---- Core library: all the real code ----
# main.cpp and (later) the unit tests both link against this, so the code is compiled once
add_library(mini_redis_core
  src/fd.cpp
  src/connection.cpp
  src/tcp_listener.cpp
)
# PUBLIC: the library uses include/ itself, and anything linking it can #include "mini_redis/..." too
target_include_directories(mini_redis_core PUBLIC include)
# PUBLIC: the warning/sanitizer flags also pass on to anything linking the library
target_link_libraries(mini_redis_core PUBLIC project_options)

# ---- Server executable: just main() ----
# PRIVATE means the setting is for this target only and isn't passed on to anything that links against it
add_executable(mini-redis src/main.cpp)
target_link_libraries(mini-redis PRIVATE mini_redis_core)