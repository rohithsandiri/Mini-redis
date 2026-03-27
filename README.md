# Mini Redis – In-Memory Key-Value Store

A lightweight Redis-like TCP server implemented in **C (C11)** that supports basic key-value operations, TTL key expiry, LRU eviction, persistence, and multiple concurrent clients.

---

## Architecture

```
MiniRedis
│
├── Server Module          TCP socket, accept loop, signal handling
│
├── Client Handler         Per-connection thread, reads/writes socket
│
├── Command Parser         Tokenises raw text → ParsedCommand
│
├── Command Executor       Routes commands to the database engine
│
└── Database Engine        Thread-safe KV store (pthread_rwlock_t)
                           TTL expiry · LRU eviction · Persistence
```

**Source layout:**

```
mini-redis/
├── Makefile
├── README.md
├── include/
│   ├── server.h
│   ├── client_handler.h
│   ├── command_parser.h
│   ├── command_executor.h
│   └── database.h
└── src/
    ├── main.c
    ├── server.c
    ├── client_handler.c
    ├── command_parser.c
    ├── command_executor.c
    └── database.c
```

---

## Build Instructions

**Prerequisites:** C11 compiler (gcc or clang), make, POSIX threads (available on macOS/Linux)

```bash
make          # build
make clean    # remove object files and binary
```

---

## Usage

### Start the server

```bash
./mini-redis                # default port 6379
./mini-redis --port 7379    # custom port
# or:
make run                    # build & run on default port
```

### Connect with telnet or netcat

```bash
telnet localhost 6379
# or
nc localhost 6379
```

---

## Supported Commands

| Command | Syntax | Response |
|---------|--------|----------|
| **SET** | `SET key value` | `OK` |
| **SET with TTL** | `SET key value EX seconds` | `OK` |
| **GET** | `GET key` | value or `NULL` |
| **DEL** | `DEL key` | `1` (deleted) or `0` (not found) |
| **EXISTS** | `EXISTS key` | `1` or `0` |
| **KEYS** | `KEYS` | space-separated list or `(empty)` |
| **SAVE** | `SAVE` | `OK` (persists to `dump.rdb`) |

---

## Example Session

```
> SET name Rohith
OK
> GET name
Rohith
> SET temp hello EX 5
OK
> GET temp
hello
> (wait 6 seconds)
> GET temp
NULL
> DEL name
1
> GET name
NULL
> KEYS
(empty)
> SAVE
OK
```

---

## Features

- **Concurrency** — Thread-per-connection model with `pthread_rwlock_t` for safe concurrent reads
- **TTL Expiry** — `SET key value EX seconds` with lazy expiry on access
- **LRU Eviction** — Configurable max key limit (default 10,000); evicts least recently used keys
- **Persistence** — `SAVE` writes all data to `dump.rdb`; auto-loads on server startup
- **Error Handling** — Returns clear error messages for unknown commands and invalid arguments
- **Graceful Shutdown** — Ctrl+C triggers clean shutdown via signal handling
- **Security** — 4 KB command size limit to prevent abuse

---

## Design Decisions

| Decision | Rationale |
|----------|-----------|
| Thread-per-connection | Simple to implement and debug; sufficient for this scope |
| `pthread_rwlock_t` | Concurrent reads, exclusive writes — POSIX-portable |
| Custom chained hash table (FNV-1a) | No dependency on external libraries; O(1) average lookup |
| Doubly-linked list for LRU | O(1) eviction and access-order updates |
| Text protocol (not RESP) | Compatible with telnet/nc for easy testing |
| Lazy TTL expiry | Checked on access — simple and efficient |

---

## Tech Stack

- **Language:** C (C11)
- **Concurrency:** POSIX Threads (`pthread`)
- **Networking:** BSD Sockets (TCP/IPv4)
- **Build:** GNU Make + GCC/Clang

---

## License

MIT
