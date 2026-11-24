# MiniStore

**MiniStore** is an evolving systems-engineering project written in C++. The long-term goal is to build a lightweight object storage service that accepts files over HTTP, stores them reliably, manages object metadata, and eventually supports concurrent access and multi-node distribution.

The project is being developed incrementally. Its current foundation is a custom HTTP server; the object-storage and distributed-system components are planned work, not completed features.

> **Status:** In development — HTTP server foundation implemented; object-storage functionality is the next major milestone.

---

## Project goals

MiniStore is intended to explore the engineering problems behind a small storage service:

- Building an HTTP server directly on TCP sockets in C++.
- Managing client connections and resources safely with RAII.
- Handling multiple requests and concurrent clients.
- Storing and retrieving objects from the local filesystem.
- Maintaining object metadata in a database.
- Protecting stored data with checksums and safe write operations.
- Exploring replication and multi-node storage as later milestones.
- Measuring performance and making the system observable.

The emphasis is on understanding the underlying systems concepts, not hiding them behind a large framework.

## Current implementation

The current implementation is the HTTP server foundation that will be extended into MiniStore.

### Implemented

- TCP server capable of accepting client connections.
- HTTP request parsing, including request-line and header handling.
- Request-body handling using `Content-Length` and accumulated receive data.
- Handling for `GET`, `POST`, and `HEAD` requests.
- HTTP response construction and error responses for supported cases.
- Client socket ownership through a `ClientConnection` RAII abstraction.
- Receive-timeout handling and connection cleanup.
- Static-file serving for HTML, CSS, JavaScript, and image assets.
- Configurable website/document-root serving, with path handling intended to prevent traversal outside the configured root.
- Basic performance experiments using tools such as `hey` and ApacheBench.

The server has been used to serve a static portfolio website.

### Not implemented yet

The following are part of the intended MiniStore scope, but should not be considered available functionality yet:

- Object upload, download, and deletion endpoints.
- Persistent object metadata in PostgreSQL.
- Checksums and atomic object writes.
- A production-ready concurrent request-handling architecture or thread pool.
- Multi-node replication and distributed storage.
- Prometheus metrics, containerized deployment, and production observability.

---

## Intended architecture

The architecture below describes the target direction, not the current implementation.

```text
                    Client
                      |
                  HTTP API
                      |
               C++ HTTP Server
                      |
              Request / Routing
                      |
              Object Operations
                 /         \
                /           \
       Filesystem Store   Metadata Store
          (Object Data)    (PostgreSQL)
                |
       Checksums / Safe Writes

        Future: Multiple Storage Nodes
             Replication / Recovery
```

### Planned responsibilities

| Component | Intended responsibility |
|---|---|
| HTTP server | Accept connections, parse requests, and construct responses |
| Request routing | Map HTTP endpoints to object operations |
| Object operations | Coordinate upload, retrieval, and deletion |
| Filesystem storage | Persist the actual object bytes |
| PostgreSQL | Store object identifiers, paths, sizes, checksums, and timestamps |
| Integrity layer | Verify checksums and protect writes from partial updates |
| Concurrency layer | Safely handle multiple client operations |
| Replication layer | Explore copying objects between storage nodes |
| Observability | Expose logs, metrics, and operational information |

---

## Development roadmap

The roadmap is deliberately incremental. Each milestone should be tested and documented before moving to the next.

### 1. HTTP server foundation — implemented

- [x] TCP server and client connection handling
- [x] HTTP request parsing
- [x] `GET`, `POST`, and `HEAD` handling
- [x] Response construction and basic error handling
- [x] RAII-based client socket ownership
- [x] Receive timeouts and connection cleanup
- [x] Static website serving

### 2. Concurrency and server reliability — in progress / next milestone

- [ ] Review and document the existing codebase
- [ ] Establish a repeatable baseline benchmark
- [ ] Implement a thread-per-connection model as an intermediate step
- [ ] Move to a bounded thread-pool architecture
- [ ] Test concurrent clients and connection cleanup
- [ ] Measure throughput and latency under different concurrency levels
- [ ] Document synchronization and shared-state decisions

### 3. Local object-storage MVP — planned

- [ ] Define object identifiers and storage-path conventions
- [ ] Implement object upload
- [ ] Implement object download
- [ ] Implement object deletion
- [ ] Store object bytes on the local filesystem
- [ ] Add request validation and meaningful error responses
- [ ] Add integration tests for object operations

### 4. Metadata and data integrity — planned

- [ ] Design the object metadata schema
- [ ] Integrate PostgreSQL
- [ ] Persist object identifiers, storage locations, sizes, and timestamps
- [ ] Calculate and verify checksums
- [ ] Implement safe/atomic write behavior
- [ ] Handle failures between file writes and metadata updates
- [ ] Test recovery and consistency scenarios

### 5. Multi-node storage — future scope

- [ ] Define storage-node responsibilities and communication
- [ ] Explore basic two-node replication
- [ ] Handle node and network failures
- [ ] Define consistency expectations
- [ ] Test replication and recovery behavior

### 6. Deployment and observability — planned

- [ ] Add structured logging
- [ ] Add useful operational metrics
- [ ] Integrate Prometheus
- [ ] Containerize the service with Docker
- [ ] Document deployment and configuration
- [ ] Run repeatable load and reliability tests

---

## Technology stack

| Area | Technology |
|---|---|
| Language | C++ |
| Networking | TCP sockets, HTTP |
| Concurrency | C++ threads and synchronization primitives (planned) |
| Object storage | Local filesystem (planned) |
| Metadata | PostgreSQL (planned) |
| Testing and benchmarking | Project tests, `curl`, `hey`, ApacheBench |
| Deployment | Docker (planned) |
| Observability | Prometheus (planned) |

The stack reflects both the current foundation and intended components. A technology marked as planned is not yet an implemented dependency.

---

## Engineering principles

The project is being developed with the following principles in mind:

- **Resource ownership:** Use RAII to make socket and resource lifetimes explicit.
- **Correctness before optimization:** Establish functional and failure-case tests before tuning performance.
- **Bounded concurrency:** Avoid unbounded thread creation when moving to concurrent request handling.
- **Data integrity:** Use checksums and safe write strategies when object persistence is implemented.
- **Explicit failure handling:** Treat malformed requests, timeouts, missing objects, and storage failures as first-class cases.
- **Measure, then optimize:** Record benchmark conditions and compare results under repeatable workloads.
- **Incremental design:** Keep implemented behavior separate from future architectural goals.

---

## Learning resources

These references support the networking, concurrency, storage, and distributed-systems concepts being explored. They are study resources, not claims that every concept in them has already been implemented.

### Networking

- **James F. Kurose and Keith W. Ross — _Computer Networking: A Top-Down Approach_**  
  Primary networking reference for the project. Particularly useful topics include the application layer, HTTP, transport-layer services, TCP, reliable data transfer, and socket programming.  
  [Publisher page — Pearson](https://www.pearson.com/en-us/subject-catalog/p/computer-networking-a-top-down-approach/P200000013385)

### C++ and concurrency

- **Anthony Williams — _C++ Concurrency in Action_**  
  Reference for threads, mutexes, condition variables, futures, atomic operations, and concurrent-program design.

- **cppreference — Multithreading library**  
  Practical reference for C++ threading and synchronization facilities.  
  https://en.cppreference.com/w/cpp/thread

### Storage and distributed systems

- **Martin Kleppmann — _Designing Data-Intensive Applications_**  
  Useful for later milestones involving storage engines, data models, replication, consistency, partitioning, and distributed-system trade-offs.

### Systems programming

- **W. Richard Stevens, Bill Fenner, and Andrew M. Rudoff — _UNIX Network Programming, Volume 1: The Sockets Networking API_**  
  A deeper reference for socket APIs, connection handling, and network-server design.

---

## Development and testing

The exact build and run commands depend on the current CMake configuration. Keep this section synchronized with the repository as the build process evolves.

Useful tools during development:

- `curl` for inspecting HTTP requests and responses.
- `hey` for repeatable HTTP load tests.
- ApacheBench (`ab`) for basic HTTP benchmarking.
- CMake for configuring and building the C++ project.

When recording benchmark results, include the machine, build configuration, request target, payload size, duration, and concurrency level. Results without test conditions are difficult to compare.

---

## Project status

MiniStore is an active learning and engineering project. The HTTP server foundation is implemented and has been used to serve a static website. The next focus is to strengthen the server's concurrency model and testing, then build the object-storage MVP on top of that foundation.

The longer-term distributed-storage direction will be approached only after the single-node storage workflow is reliable.

---

## Repository

Source code: [github.com/shauryaa108](https://github.com/shauryaa108)

*This README will evolve alongside the implementation. Sections describing planned functionality should be updated only when the corresponding feature has been implemented and tested.*
