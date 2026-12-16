#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <sys/types.h>

namespace tern {

// RAII owner of a single socket file descriptor.
// Exactly one Socket owns a given fd: copying is disabled, moving transfers ownership.
class Socket {
public:
    Socket() noexcept = default;
    explicit Socket(int fd) noexcept : fd_(fd) {}
    ~Socket() { close(); }

    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    Socket(Socket&& other) noexcept
        : fd_(other.fd_), peer_(std::move(other.peer_)) {
        other.fd_ = -1;
    }
    Socket& operator=(Socket&& other) noexcept {
        if (this != &other) {
            close();
            fd_ = other.fd_;
            peer_ = std::move(other.peer_);
            other.fd_ = -1;
        }
        return *this;
    }

    bool valid() const noexcept { return fd_ >= 0; }
    int get() const noexcept { return fd_; }
    int release() noexcept { int fd = fd_; fd_ = -1; return fd; }
    void close() noexcept;

    // Remote address of an accepted connection (numeric host), or "" if unknown.
    const std::string& peer() const noexcept { return peer_; }

    // ---- server side ----------------------------------------------------
    // Create, bind and listen. Throws std::runtime_error on failure.
    static Socket listen_on(int port, int backlog = 128);

    // Wait up to timeout_ms for a client. Returns an invalid Socket on
    // timeout or error (errno is preserved, e.g. EMFILE).
    Socket accept_client(int timeout_ms);

    // ---- connection I/O -------------------------------------------------
    bool set_send_timeout(int seconds) noexcept;
    bool set_recv_timeout(int seconds) noexcept;

    // true if the socket is readable (data, EOF or error) within timeout_ms.
    bool wait_readable(int timeout_ms) noexcept;

    ssize_t read_some(char* buffer, size_t size) noexcept;

        // Half-close: tell the peer we are done sending (FIN) but keep the fd open.
    void shutdown_write() noexcept;

    // Read and discard incoming bytes until EOF, timeout or max_bytes.
    // Used before closing after an early error response: closing a socket that
    // still has unread request data makes the OS send a TCP RST, which can
    // destroy the response before the client has read it.
    void drain(int timeout_ms, size_t max_bytes) noexcept;
    // Sends every byte, handling partial writes and EINTR. false on failure.
    bool write_all(const char* data, size_t size) noexcept;
    bool write_all(std::string_view data) noexcept {
        return write_all(data.data(), data.size());
    }

private:
    int fd_ = -1;
    std::string peer_;
};

}  // namespace tern
