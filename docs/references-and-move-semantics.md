# References and move semantics, taught with the `Fd` class

Every example uses the RAII file descriptor class from `src/fd.hpp`. Section 4 adds the move constructor it needs:

```cpp
class Fd {
public:
    explicit Fd(int fd = -1) noexcept;
    ~Fd();                                  // closes fd_ if it's >= 0

    Fd(const Fd&) = delete;                 // no copying: two copies would close the same fd twice
    Fd& operator=(const Fd&) = delete;

    Fd(Fd&& other) noexcept;                // moving is allowed (section 4)
    Fd& operator=(Fd&& other) noexcept;

    int get() const noexcept { return fd_; }

private:
    int fd_;
};
```

## 1. Two separate ideas

People mix these up because they usually line up, but they describe different things:

| Idea | Describes | The two sides |
|---|---|---|
| **Named variable vs. temporary** | The **object**: does it have a name, and how long does it live? | `Fd server(...);` vs. `Fd(5)` |
| **Lvalue vs. rvalue** | The **expression** that refers to an object: may the code take from it? | `server` vs. `std::move(server)` |

To decide whether something can be moved from, you only need the second one.

## 2. Named variables and temporaries

| | Named variable | Temporary |
|---|---|---|
| Example | `Fd server(socket(...));` | `Fd(5)`, `a + b`, a function result returned by value |
| Has a name? | Yes | No |
| Lives until | The end of its scope (`}`) | The end of the full expression, usually the `;` |

```cpp
print_fd(Fd(5));  // the temporary Fd is destroyed, closing fd 5, at this ;
```

Binding a temporary to a `const T&` or `T&&` **local variable** extends its lifetime to the end of that variable's scope:

```cpp
const Fd& r = Fd(5);  // the temporary now lives until the end of this block
```

## 3. Lvalues and rvalues (value categories)

Every expression has a **value category**. C++11 defines three basic ones:

| Category | Meaning | Examples |
|---|---|---|
| **lvalue** | Refers to an object with an identity that may be used again | `server`, `buf[0]`, `*ptr`, `"abc"` |
| **xvalue** ("expiring") | Refers to an object with an identity, marked as OK to take from | `std::move(server)` |
| **prvalue** ("pure") | A value with no identity yet; it's a recipe for an object | `5`, `a + b`, `Fd(5)`, `make_server()` |

**rvalue** means **xvalue or prvalue**. A rough test: if you can take its address with `&`, it's an lvalue.

### Where objects and categories line up

- A named variable used by its name is an **lvalue**: `server`.
- An expression that creates a temporary is a **prvalue**: `Fd(5)`.

### Where they don't

| Expression | The object | Category | Why |
|---|---|---|---|
| `std::move(server)` | Named variable | **rvalue** (xvalue) | The cast marks it as OK to take from. |
| `f` inside `void take(Fd&& f)` | Often a caller's temporary | **lvalue** | The expression `f` is a name, so it can be used again. |
| `*ptr`, `vec[0]` | An object without its own name | **lvalue** | It lasts beyond this expression. |
| `"abc"` | A string literal | **lvalue** | It lives for the whole program. |

## 4. The three kinds of reference

| Declaration | Binds to | Can modify? | Typical use |
|---|---|---|---|
| `T&` | lvalues only | Yes | Change the caller's object: `void reset(Fd& f)` |
| `const T&` | lvalues **and** rvalues | No | Read without copying: `void print_fd(const Fd& f)` |
| `T&&` | rvalues only | Yes | Take the resources of something about to be destroyed |

```cpp
Fd a(socket(AF_INET, SOCK_STREAM, 0));

Fd& r1 = a;              // OK: a is an lvalue
Fd& r2 = Fd(5);          // error: a T& can't bind to a temporary
const Fd& r3 = Fd(5);    // OK: const T& accepts temporaries too
Fd&& r4 = Fd(5);         // OK: Fd(5) is an rvalue
Fd&& r5 = a;             // error: a is an lvalue
Fd&& r6 = std::move(a);  // OK: std::move(a) is an rvalue
```

### Why `T&&` exists: moving

Before C++11, a constructor couldn't tell a temporary from a named object, so it had to copy both. `T&&` lets a class provide a separate constructor for objects nobody will use again:

```cpp
// src/fd.cpp (needs #include <utility>)
Fd::Fd(Fd&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}

Fd& Fd::operator=(Fd&& other) noexcept {
    if (this != &other) {
        if (fd_ >= 0) {
            ::close(fd_);
        }
        fd_ = std::exchange(other.fd_, -1);
    }
    return *this;
}
```

`std::exchange(other.fd_, -1)` returns the old value of `other.fd_` and sets it to `-1`. The new object takes the fd, and the moved-from object's destructor sees `-1` and closes nothing.

The compiler picks a constructor based on the argument's value category:

```cpp
Fd b = std::move(a);  // rvalue: move constructor
Fd c = b;             // lvalue: copy constructor, which is deleted, so a compile error
```

Mark move operations `noexcept`. Standard containers such as `std::vector` rely on it to give their strongest guarantees when they move elements.

## 5. `std::move` doesn't move anything

`std::move(a)` is only a cast to `Fd&&`. It means "treat `a` as something you may take from." The move itself happens in the move constructor or move assignment operator that receives it.

After a move, `a` is still a valid object, but its contents are unspecified unless the class documents them. For `Fd`, `a.get()` returns `-1`. Only assign it a new value or let it be destroyed.

### You can't move from a `const` object

```cpp
const Fd r(5);
Fd other = std::move(r);  // error
```

`std::move(r)` gives a `const Fd&&`. The move constructor takes a non-`const` `Fd&&` because it has to set the source's `fd_` to `-1`. The compiler falls back to the copy constructor, which is deleted for `Fd`.

### A named rvalue reference is an lvalue

```cpp
void take(Fd&& f) {
    Fd mine = f;             // error: the expression f is an lvalue, so this tries to copy
    Fd mine = std::move(f);  // OK
}
```

The **type** of `f` is `Fd&&`, but the **expression** `f` is an lvalue, because it has a name and could be used again. C++ doesn't move from a name unless you write `std::move`. The exception is `return f;` (section 7).

## 6. Initializing a variable: `Fd a = Fd(5);`

Since C++17, `Fd(5)` in this position isn't an object yet. It's a prvalue, a recipe, and `a` is where the object gets built. There is **one** object, one constructor call, and one destructor call. No temporary exists and nothing is copied or moved.

You can check this by deleting both the copy and the move constructor:

| Standard | `Fd a = Fd(5);` with copy and move deleted |
|---|---|
| C++14 | Compile error: `use of deleted function 'Fd::Fd(Fd&&)'` |
| C++17 and later | Compiles; prints one `ctor(5)` and one `dtor(5)` |

Before C++17, the rules required a temporary followed by a move, which the compiler was allowed to skip. The move constructor still had to exist.

### `Fd r = Fd(5);` vs. `const Fd& r = Fd(5);`

| | `Fd r = Fd(5);` | `const Fd& r = Fd(5);` |
|---|---|---|
| What is `r`? | The object itself | A reference to a temporary |
| Temporary created? | No | Yes, with its lifetime extended to `r`'s scope |
| Non-`const` methods? | Yes | No |
| Can be moved from? | Yes | No, see section 5 |
| fd 5 closed | Once, at the end of the scope | Once, at the end of the scope |

Prefer `Fd r(5);` or `Fd r = Fd(5);`. You'll mostly see the `const Fd&` form as a function parameter, which is what lets `print_fd(Fd(5))` accept a temporary.

## 7. Returning objects from functions

Returning by value doesn't mean copying. The compiler tries three options in order:

1. **No constructor at all (copy elision).** The object is built directly in the caller's variable.
2. **Move constructor**, if elision doesn't happen.
3. **Copy constructor**, only if the type can't be moved.

Results with GCC and `-std=c++20`. The last column turns off optional elision with `-fno-elide-constructors`:

| Code | Default build | Optional elision off |
|---|---|---|
| `return T();` | Nothing | Nothing (guaranteed since C++17) |
| `T t; return t;` | Nothing (named return value optimization) | Move |
| `if (b) return a; return c;` | Move | Move |
| `T t; return t;`, type with no move constructor | Nothing | **Copy** |

So returning an `Fd` works even though copying is deleted:

```cpp
Fd make_server() {
    Fd server(socket(AF_INET, SOCK_STREAM, 0));
    // ... setsockopt, bind, listen ...
    return server;  // elided or moved, never copied
}
```

Don't write `return std::move(server);`. It prevents elision, so you always get a move where there might have been none. GCC's `-Wall` includes `-Wpessimizing-move`, which warns about it.

## 8. Forwarding references (templates only)

In a template, `T&&` where `T` is deduced means something different:

```cpp
template <typename T>
void wrapper(T&& arg) {
    target(std::forward<T>(arg));
}
```

This **forwarding reference** accepts lvalues and rvalues. `std::forward<T>(arg)` passes the argument on in its original category: an lvalue stays an lvalue, and an rvalue stays an rvalue. `auto&&` works the same way.

Only a deduced `T&&` gets this behavior. In `Fd(Fd&&)`, `&&` is an ordinary rvalue reference.

## 9. Summary

| Tool | Use it to |
|---|---|
| `T&` | Modify the caller's object |
| `const T&` | Read without copying; also accepts temporaries |
| `T&&` | Take the resources of an rvalue (move constructor, move assignment) |
| `std::move(x)` | Mark a named object as OK to take from |
| `std::forward<T>(x)` | Pass a forwarding reference on unchanged, inside templates |
| `return local;` | Return by value; elided or moved automatically |
