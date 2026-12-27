# CMake, taught on your mini-redis project

## 1. The mental model

CMake works in **two phases**:

```
CMakeLists.txt ──(configure)──▶ build/build.ninja ──(build)──▶ ./build/mini-redis
                  cmake -S . -B build                cmake --build build
```

| Phase | Command | What happens | How often |
|---|---|---|---|
| **Configure** | `cmake -S . -B build -G Ninja` | Reads `CMakeLists.txt`, finds your compiler, writes `build/` | Once, then rarely |
| **Build** | `cmake --build build` | Ninja compiles whatever changed | Every time you change code |

- `-S .` means the source directory, where `CMakeLists.txt` lives.
- `-B build` means the build directory, where all generated output goes.
- `-G Ninja` chooses Ninja as the generator.

Keeping all generated output in `build/` is called an **out-of-source build**. Your `src/` stays clean, and `rm -rf build` resets everything.

You don't need to re-run configure after editing `CMakeLists.txt`. `cmake --build` notices the change and reconfigures automatically.

## 2. Your current `CMakeLists.txt`, line by line

```cmake
cmake_minimum_required(VERSION 3.20)   # oldest CMake that may build this; also selects modern behaviour
project(mini_redis LANGUAGES CXX)      # names the project; CXX = C++ (skips checking for a C compiler)

set(CMAKE_CXX_STANDARD 20)             # -std=c++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)    # fail instead of silently using an older standard
set(CMAKE_CXX_EXTENSIONS OFF)          # -std=c++20, not -std=gnu++20
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # write build/compile_commands.json for clangd

add_executable(mini-redis src/main.cpp)            # a TARGET named mini-redis
target_compile_options(mini-redis PRIVATE -Wall …) # flags for that target only
```

`set(VAR value)` creates a variable, and `${VAR}` reads it. Variables starting with `CMAKE_` are built-in settings that CMake reads.

## 3. The core idea: targets

Modern CMake is built around **targets**. A target is something that gets built, and properties attach to it:

```cmake
add_executable(name files...)   # a program
add_library(name files...)      # a library (code that other targets use)

target_sources(name PRIVATE ...)             # add .cpp files
target_include_directories(name PUBLIC ...)  # where headers are found (-I)
target_compile_options(name PRIVATE ...)     # compiler flags
target_compile_definitions(name PRIVATE ...) # -DFOO=1
target_link_libraries(name PRIVATE ...)      # link against another target or library
```

Old tutorials use global commands such as `include_directories()` or `add_compile_options()`. Avoid them and always use the `target_*` versions.

## 4. PRIVATE / PUBLIC / INTERFACE

These keywords decide whether a setting also applies to targets that link against yours:

| Keyword | Applies to this target | Passed on to targets that link it |
|---|---|---|
| `PRIVATE` | ✅ | ❌ |
| `PUBLIC` | ✅ | ✅ |
| `INTERFACE` | ❌ | ✅ |

Rule of thumb: if it shows up in your **headers**, make it `PUBLIC`. If it's only used inside your `.cpp` files, make it `PRIVATE`.

## 5. Structuring mini-redis: library, executable, tests

The standard pattern is to put almost all the code in a **library**. The executable then becomes just a thin `main.cpp`, and tests link the same library:

```
mini-redis/
├── CMakeLists.txt
├── include/mini_redis/
│   └── resp.hpp
├── src/
│   ├── main.cpp
│   └── resp.cpp
└── tests/
    └── resp_test.cpp
```

```cmake
cmake_minimum_required(VERSION 3.20)
project(mini_redis LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

# ---- Shared warning/sanitizer flags as an INTERFACE target ----
add_library(project_options INTERFACE)
target_compile_options(project_options INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)

option(ENABLE_SANITIZERS "Enable ASan + UBSan in Debug" ON)
if(ENABLE_SANITIZERS AND CMAKE_BUILD_TYPE STREQUAL "Debug")
  target_compile_options(project_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(project_options INTERFACE -fsanitize=address,undefined)
endif()

# ---- Core library: all the real code ----
add_library(mini_redis_core
  src/resp.cpp
)
target_include_directories(mini_redis_core PUBLIC include)
target_link_libraries(mini_redis_core PUBLIC project_options)

# ---- Server executable ----
add_executable(mini-redis src/main.cpp)
target_link_libraries(mini-redis PRIVATE mini_redis_core)

# ---- Tests ----
include(FetchContent)
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_executable(unit_tests tests/resp_test.cpp)
target_link_libraries(unit_tests PRIVATE mini_redis_core GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(unit_tests)
```

Things to notice:

- `project_options` is an **INTERFACE library**. It contains no code, only flags. Linking it gives every target the same flags.
- `mini_redis_core` makes `include` `PUBLIC`, so `main.cpp` and the tests can `#include "mini_redis/resp.hpp"` automatically.
- **FetchContent** downloads GoogleTest during configure and builds it along with your project, so you don't install it system-wide.

## 6. Build types

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug       # -g, no optimisation (default here)
cmake -S . -B build-rel -G Ninja -DCMAKE_BUILD_TYPE=Release # -O3, no debug info
```

`-DNAME=value` sets a **cache variable** from the command line. Cache variables are stored in `build/CMakeCache.txt` and kept between runs. The same syntax toggles your own `option()` settings:

```bash
cmake -S . -B build -DENABLE_SANITIZERS=OFF
```

Use a separate build directory for each configuration (`build/`, `build-rel/`). They don't interfere with each other.

## 7. Everyday commands

```bash
cmake -S . -B build -G Ninja                # configure (once)
cmake --build build                         # build everything
cmake --build build --target mini-redis     # build one target
cmake --build build -v                      # show the actual g++ commands (great for learning!)
ctest --test-dir build --output-on-failure  # run tests
rm -rf build                                # nuke and start fresh when confused
```

Try `-v` once. Seeing the exact `g++` commands CMake produces makes everything else easier to understand.

## 8. Common mistakes

1. **Forgetting to add a new `.cpp` file** to `add_library` or `add_executable`. The build then fails with an "undefined reference" linker error. List source files explicitly. Tutorials sometimes use `file(GLOB ...)` to pick them up automatically, but CMake doesn't notice new files that way.
2. **Configuring inside the source directory** (`cmake .`) scatters build files everywhere. Always use `-B build`.
3. **Stale cache**: if a setting seems to be ignored, `rm -rf build` and configure again.
4. **Mixing up variables and targets**: `${VAR}` reads a variable, while target names are used without `${}`.

## 9. Exercises

1. Run `cmake --build build -v` and find `-std=c++20` and `-fsanitize` in the output.
2. Configure a Release build in `build-rel/` and confirm the binary is smaller: `ls -lh build*/mini-redis`.
3. Move to the library, executable and tests structure from section 5:
   - Create `include/mini_redis/greet.hpp` declaring `std::string greet();`.
   - Implement it in `src/greet.cpp`, and call it from `main.cpp`.
   - Write `tests/greet_test.cpp`:

     ```cpp
     #include <gtest/gtest.h>
     #include "mini_redis/greet.hpp"

     TEST(Greet, ReturnsBanner) { EXPECT_EQ(greet(), "mini-redis starting..."); }
     ```

   - Run `ctest --test-dir build --output-on-failure` and see it pass.
4. Turn the sanitizers off with `-DENABLE_SANITIZERS=OFF`, then check with `-v` that the flags are gone.

After exercise 3 you'll have the structure the whole mini-redis project will use, and you're ready to start on the TCP server.
