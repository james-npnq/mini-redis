# mini-redis

A small, in-memory Redis-compatible server written in C++17 for POSIX systems.

## Build and run

Requires CMake 3.16 or newer and a C++17 compiler.

```sh
cmake -S . -B build
cmake --build build
./build/mini-redis          # listens on 127.0.0.1:6379
./build/mini-redis 6380     # optional port
```

Connect using a Redis client, for example `redis-cli -p 6379`. Stop the server
with Ctrl+C.

## Supported commands

The server accepts RESP arrays of bulk strings and supports `PING [message]`,
`ECHO message`, `SET key value`, `GET key`, `DEL key [key ...]`, and `QUIT`.
Keys and values are binary-safe. Requests may be pipelined and multiple clients
share the same data.

Data is held in memory and is lost when the server stops. Persistence,
authentication, expiration, and other Redis commands and options are not
implemented. The server listens only on localhost, accepts up to 64 concurrent
clients, and limits each request to 1 MiB and 1024 arguments.
