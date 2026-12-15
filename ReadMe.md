# Tern

**A lightweight HTTP server built from scratch in C++**

Tern is a systems programming project focused on understanding and implementing the fundamentals of HTTP servers, TCP networking, request processing, concurrency, and static file delivery.

Instead of relying on high-level web frameworks, MiniHttp is built directly on top of TCP sockets using C++. It aims to provide a modular, lightweight server architecture with explicit resource management, structured request handling, and support for concurrent client connections.

The project is developed incrementally, with an emphasis on understanding the underlying engineering decisions, testing correctness, and measuring performance.

> **Project Status:** Active Development

---

## Table of Contents

- [Overview](#overview)
- [Features](#features)
- [Architecture](#architecture)
- [Project Structure](#project-structure)
- [Technology Stack](#technology-stack)
- [Getting Started](#getting-started)
- [Configuration](#configuration)
- [Testing](#testing)
- [Benchmarking](#benchmarking)
- [Design Decisions](#design-decisions)
- [Development Roadmap](#development-roadmap)
- [Documentation](#documentation)
- [Limitations](#limitations)
- [Author](#author)

---

## Overview

An HTTP server sits between clients and application resources. It accepts incoming TCP connections, interprets HTTP requests, determines how those requests should be handled, and sends appropriate responses.

Tern implements this workflow from the ground up.

The project explores several important systems engineering concepts:

- TCP socket programming and connection management.
- HTTP request parsing and response construction.
- Incremental parsing of incoming network data.
- Resource management using RAII in C++.
- HTTP request routing using method and path matching.
- Static file serving and filesystem path safety.
- Concurrent request processing using a thread pool.
- Performance measurement through throughput and latency benchmarks.
- Structured logging and error handling.

The primary objective is to build a functional HTTP server while developing a deeper understanding of how network servers work internally.

## Features

### HTTP Protocol Handling
- TCP-based client-server communication.
- HTTP request parsing.
- Incremental request parsing.
- HTTP request and response abstractions.
- HTTP status codes and corresponding status messages.
- Request method and path extraction.
- MIME type detection based on file extensions.

### Networking
- RAII-based socket management.
- TCP socket creation and binding.
- Listening for incoming connections.
- Accepting client connections.
- Reading data from client sockets.
- Reliable response transmission using `write_all`.
- Connection and resource lifecycle management.

### Request Routing
- Method-based request matching.
- Path-based request matching.
- Handler-based request processing.
- Separation of networking and application logic.

### Static File Serving
- Configurable document root.
- HTML, CSS, JavaScript, and other static asset delivery.
- File extension to MIME type mapping.
- Safe filesystem path resolution.
- Protection against directory traversal.
- File streaming for serving static content.

### Concurrency
- Thread-based request processing.
- Thread-pool architecture.
- Controlled worker-thread management.
- Concurrent client handling.

### Reliability and Observability
- Input validation and error handling.
- Graceful resource cleanup.
- Signal handling for server shutdown.
- Structured server logging.
- Unit and integration testing.

*Note: Features are being implemented incrementally. Refer to the project roadmap and source code for the current implementation status.*

---

## Architecture

Tern follows a modular architecture in which networking, HTTP processing, routing, static file handling, and concurrency are maintained as separate components.

### Request Processing Flow

```text
                 HTTP Client
                      |
                      |
                TCP Connection
                      |
                      v
               Socket Listener
                      |
                      v
               Client Connection
                      |
                      v
               HTTP Request Parser
                      |
                      v
                Request Object
                      |
                      v
                   Router
                      |
             +--------+--------+
             |                 |
             v                 v
        Route Handler     Static File Handler
             |                 |
             +--------+--------+
                      |
                      v
                HTTP Response
                      |
                      v
                Socket Write
                      |
                      v
                   Client
```

### Concurrency Architecture

The concurrency layer is designed around a thread pool to avoid creating an unrestricted number of threads for incoming connections.

```text
                 Main Thread
                      |
                      v
                Socket Listener
                      |
                      v
               Accept Connection
                      |
                      v
                  Task Queue
                      |
          +-----------+-----------+
          |           |           |
          v           v           v
       Worker 1    Worker 2    Worker N
          |           |           |
          v           v           v
       Client      Client      Client
       Handler     Handler     Handler
          |           |           |
          +-----------+-----------+
                      |
                      v
               HTTP Processing
```

The thread pool separates connection acceptance from request processing, allowing multiple clients to be served concurrently using a bounded number of worker threads.

---

## Project Structure
- Currently reorganizing directory structure into the below format.
```text
Tern/
│
├── CMakeLists.txt
│
├── src/
│   ├── main.cpp
│   │
│   ├── net/
│   │   ├── socket.hpp
│   │   └── socket.cpp
│   │
│   ├── http/
│   │   ├── request.hpp
│   │   ├── parser.cpp
│   │   ├── response.cpp
│   │   └── mime.cpp
│   │
│   ├── router.cpp
│   ├── static_files.cpp
│   ├── thread_pool.cpp
│   └── logger.cpp
│
├── tests/
│   ├── parser tests
│   ├── router tests
│   ├── path-safety tests
│   └── integration script
│
├── www/
│   └── Sample static website
│
├── docs/
│   ├── benchmarks.md
│   └── design.md
│
└── Dockerfile
```

### Component Responsibilities

| Component | Responsibility |
|---|---|
| `main.cpp` | Server configuration, initialization, startup, and signal handling. |
| `net/socket` | TCP socket creation, binding, listening, accepting connections, reading, and writing. |
| `http/request.hpp` | HTTP request data structure. |
| `http/parser.cpp` | Incremental parsing of incoming HTTP requests. |
| `http/response.cpp` | HTTP response construction and status messages. |
| `http/mime.cpp` | Mapping file extensions to MIME types. |
| `router.cpp` | Mapping HTTP methods and paths to request handlers. |
| `static_files.cpp` | Safe file path resolution and static file streaming. |
| `thread_pool.cpp` | Worker threads and task execution. |
| `logger.cpp` | Server logging and diagnostic information. |
| `tests/` | Unit tests and integration tests. |
| `www/` | Sample website served by MiniHttp. |
| `docs/` | Architecture, design decisions, and benchmark documentation. |

---

## Technology Stack

| Category | Technology |
|---|---|
| Programming Language | C++17 |
| Networking | TCP Sockets |
| Protocol | HTTP |
| Build System | CMake |
| Compilation | GCC / G++ |
| Concurrency | C++ Threads |
| Testing | CTest / Custom Test Scripts |
| Version Control | Git and GitHub |
| Containerization | Docker |
| Benchmarking | ApacheBench (`ab`), `hey`, `curl` |
| Development Environment | Linux / WSL |

---

## Getting Started

### Prerequisites

Make sure the following tools are installed:

- C++17 compatible compiler (GCC or Clang).
- CMake 3.16 or later.
- Git.
- Linux or WSL environment.

Optional tools:

- `curl` for HTTP request testing.
- `hey` for load testing.
- ApacheBench for benchmarking.
- Docker for containerized execution.

### 1. Clone the Repository

```bash
git clone https://github.com/shauryaa108/Tern.git

cd Tern
```

### 2. Configure the Project

Create a build directory and configure the project using CMake.

```bash
cmake -S . -B build
```

### 3. Build

```bash
cmake --build build -j$(nproc)
```

### 4. Run the Server

Run the generated executable from the build directory.

```bash
./build/<server-executable>
```

The server's listening port and document root depend on the configured server options.

### 5. Access the Server

Once the server starts, access it through a browser or use curl:

```bash
curl http://localhost:4221/
```

If the document root is configured to use the sample website, the server should return the corresponding static resource.

---

## Configuration

Tern supports the concept of a configurable document root.

The document root defines the directory from which static resources are served.

For example:

```text
Tern/
├── www/
│   ├── index.html
│   ├── style.css
│   └── script.js
│
└── build/
```

When `www/` is configured as the document root, a request for:

```http
GET /index.html HTTP/1.1
Host: localhost
```

should resolve to:

```text
www/index.html
```

The server must ensure that requests cannot access files outside the configured document root.

This is particularly important when handling paths containing traversal sequences such as:

```text
/../../etc/passwd
```

Such requests must be rejected rather than allowing access to arbitrary filesystem locations.

---

## Testing

Testing is an important part of Tern's development process.

The project separates testing into multiple layers.

### Unit Testing

Unit tests validate individual components independently.

Examples include:

- HTTP request parsing.
- Request method and path extraction.
- Response construction.
- Route matching.
- MIME type detection.
- Filesystem path validation.

### Integration Testing

Integration tests validate the interaction between different server components.

Examples include:

- Establishing TCP connections.
- Sending HTTP requests.
- Receiving valid HTTP responses.
- Serving static resources.
- Handling invalid routes.
- Handling malformed requests.
- Verifying error responses.
- Testing concurrent client connections.

### Running Tests

```bash
cd build

ctest --output-on-failure
```

---

## Benchmarking

Tern includes a performance evaluation component to understand how the server behaves under different client loads.

The goal is not just to measure requests per second, but also to understand how concurrency affects latency, throughput, and resource utilization.

### Benchmarking Tools

**ApacheBench**

```bash
ab -n 10000 -c 10 http://localhost:4221/
```

Where:

- `-n` specifies the total number of requests.
- `-c` specifies the number of concurrent requests.

**hey**

```bash
hey -n 10000 -c 50 http://localhost:4221/
```

### Performance Metrics

| Metric | Description |
|---|---|
| Throughput | Number of requests processed per second. |
| Average Latency | Average time required to process a request. |
| P50 Latency | Median request latency. |
| P90 Latency | Latency below which 90% of requests complete. |
| P99 Latency | Latency below which 99% of requests complete. |
| CPU Utilization | CPU resources consumed during execution. |
| Memory Usage | Memory consumed by the server. |
| Concurrent Connections | Number of simultaneously active client connections. |

Benchmark results and testing conditions are documented in:

[`docs/benchmarks.md`](docs/benchmarks.md)

---

## Design Decisions

Tern is being developed around a few important engineering principles.

### 1. RAII-Based Resource Management

Socket resources should have clear ownership and predictable lifetimes.

RAII is used to ensure that sockets are released automatically when their owning objects are destroyed, reducing the possibility of resource leaks.

### 2. Separation of Concerns

Networking, HTTP parsing, routing, static file handling, and concurrency are separated into independent modules.

This makes the codebase easier to understand, test, debug, and extend.

### 3. Incremental HTTP Parsing

Network data does not necessarily arrive as a complete HTTP request in one read operation.

The parser is designed to handle incoming data incrementally, accounting for incomplete requests and accumulated network data.

### 4. Safe Filesystem Access

Static file serving must not expose arbitrary filesystem resources.

Path resolution and validation are important parts of the file-serving implementation.

### 5. Bounded Concurrency

Unrestricted thread creation is not a scalable approach to handling client connections.

A thread-pool architecture provides a controlled number of worker threads and a mechanism for managing incoming tasks.

### 6. Measure Before Optimizing

Performance improvements should be based on repeatable benchmarks rather than assumptions.

Throughput, latency percentiles, and resource consumption are considered when evaluating architectural changes.

---

## Development Roadmap

Tern is being developed through incremental milestones.

### Phase 1 — HTTP Server Foundation

- [x] TCP socket creation and connection handling.
- [x] HTTP request parsing foundation.
- [x] HTTP response construction.
- [x] Basic request method handling.
- [x] RAII-based socket management.
- [x] Error handling and connection cleanup.
- [x] Static website serving.
- [x] Configurable document root.

### Phase 2 — Concurrency

- [ ] Review and document the existing codebase.
- [ ] Establish a sequential server benchmark.
- [ ] Understand thread-per-connection architecture.
- [ ] Implement concurrent connection handling.
- [ ] Implement a bounded thread pool.
- [ ] Add task queue management.
- [ ] Test multiple simultaneous clients.
- [ ] Handle worker shutdown and resource cleanup.
- [ ] Benchmark concurrent workloads.

### Phase 3 — Reliability and Performance

- [ ] Improve request validation.
- [ ] Improve error handling and logging.
- [ ] Test malformed and incomplete requests.
- [ ] Test connection timeouts.
- [ ] Measure latency percentiles.
- [ ] Measure throughput under different concurrency levels.
- [ ] Evaluate CPU and memory consumption.
- [ ] Document performance bottlenecks.

### Phase 4 — Networking Improvements

- [ ] Review blocking and non-blocking socket operations.
- [ ] Explore `epoll` for Linux-based I/O multiplexing.
- [ ] Investigate event-driven connection handling.
- [ ] Compare thread-pool and event-driven architectures.
- [ ] Evaluate high-concurrency workloads.

### Phase 5 — Deployment and Documentation

- [ ] Finalize the CMake build configuration.
- [ ] Add Docker-based execution.
- [ ] Improve structured logging.
- [ ] Document architecture and design decisions.
- [ ] Document benchmark methodology and results.
- [ ] Add complete setup and usage instructions.

---

## Documentation

Detailed technical documentation is maintained separately from the main README.

| Document | Description |
|---|---|
| [`docs/design.md`](docs/design.md) | Architecture, component responsibilities, and engineering decisions. |
| [`docs/benchmarks.md`](docs/benchmarks.md) | Benchmark methodology, performance results, and comparisons. |

---

## Limitations

Tern is an educational and systems-engineering project under active development. It is not intended to be a production-ready replacement for mature HTTP servers.

Areas requiring further development and validation include:

- Comprehensive HTTP protocol compliance.
- Persistent connections and HTTP keep-alive.
- Advanced request and response handling.
- Robust concurrency under heavy workloads.
- Production-grade security and resource limits.
- High-concurrency I/O handling.
- Extensive reliability and stress testing.

The implementation and documentation will evolve as these capabilities are developed and tested.

---

## Author

**Yash Goyal**

Computer Science and Engineering

GitHub: [@shauryaa108](https://github.com/shauryaa108)

---

## Repository

[https://github.com/shauryaa108/MiniHttp](https://github.com/shauryaa108/Tern)

---
