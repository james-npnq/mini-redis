# `#pragma once` vs. `inline`

Both stop "the same code defined twice" errors, but they fix problems at **different stages** of the build.

## 1. How a build runs

```
a.cpp ──(1. preprocessor pastes headers in)──(2. compile)──▶ a.o ─┐
                                                                    ├─(3. linker)──▶ mini-redis
main.cpp ──(1. preprocessor pastes headers in)──(2. compile)──▶ main.o ─┘
```

- `#include` simply **pastes** the header's text into the `.cpp` file, in step 1.
- Each `.cpp` file goes through steps 1 and 2 **on its own**. The compiler never sees two `.cpp` files at once.
- Only the **linker**, in step 3, sees every object file together.

The examples below use this header, included by both `a.cpp` and `main.cpp`:

```cpp
// util.hpp
int twice(int x) { return x * 2; }
```

## 2. Problem 1: pasted twice into the same file. `#pragma once` fixes it.

```cpp
// a.cpp
#include "util.hpp"
#include "other.hpp"   // other.hpp also includes util.hpp
```

Without `#pragma once`, `a.cpp` gets `twice` pasted in **twice**, and compiling it fails:

```
error: redefinition of 'int twice(int)'
```

With `#pragma once` at the top of `util.hpp`, the preprocessor skips the second paste, so `a.cpp` has one copy and compiles.

## 3. Problem 2: one copy in each file. `inline` fixes it.

Now `a.cpp` has one `twice`, and `main.cpp` has one `twice`. Each file compiles, because each one sees only its own copy. `#pragma once` can't help: it works inside **one** file and doesn't know `main.cpp` exists.

The linker then finds `twice` in both `a.o` and `main.o`:

```
multiple definition of `twice(int)'
```

Marking the function `inline` tells the linker these are the same function on purpose, so it keeps one copy:

```cpp
// util.hpp
#pragma once
inline int twice(int x) { return x * 2; }
```

This links.

## 4. Side by side

| | `#pragma once` | `inline` |
|---|---|---|
| Works at | Step 1, the preprocessor | Step 3, the linker |
| Scope | Inside **one** `.cpp` file | **Across** `.cpp` files |
| Prevents | Pasting the header twice into the same file | A `multiple definition` link error |
| Error without it | Compile error: `redefinition of ...` | Link error: `multiple definition of ...` |

A header that defines a function outside a class needs **both**. A header that only **declares** functions, like `int twice(int x);`, needs only `#pragma once`, because the single definition lives in one `.cpp` file.

## 5. What `inline` actually means

`inline` is a language rule: this function may be **defined in more than one `.cpp` file**, as long as every definition is identical. All of those definitions are one function, with one address.

GCC implements it by marking the function as a weak symbol (`W` in `nm -C a.o`), and the linker keeps one copy instead of reporting an error.

Despite the name, `inline` doesn't control whether calls get replaced by the function's body. The compiler decides that on its own, whether or not a function is marked `inline`.

If two `.cpp` files see **different** versions of the same `inline` function, for example because of different `#define`s, the program has undefined behavior. The linker doesn't check that the copies match.

## 6. Which header definitions need `inline`

| Definition in a header | Needs `inline`? | Why |
|---|---|---|
| Member function defined inside the class body, like `int get() const noexcept { return fd_; }` | No | It's implicitly inline. |
| `constexpr` function | No | It's implicitly inline. |
| Function template | No | Template rules already allow the definition in many `.cpp` files. |
| Ordinary free function (outside any class) | **Yes** | Otherwise: `multiple definition`. |
| `const int kPort = 6379;` or `constexpr int kPort = 6379;` at namespace scope | No | Each `.cpp` file gets its own private copy, so the linker never compares them. |
| `int counter = 0;` (not `const`) | **Yes** | Otherwise: `multiple definition`. Write `inline int counter = 0;` (C++17). |

Write `inline constexpr int kPort = 6379;` when you want **one** shared constant across the program, with the same address everywhere.
