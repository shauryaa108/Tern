#include "net/socket.hpp"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <cerrno>
#include<chrono>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace tern {

void Socket::close() noexcept {
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

Socket Socket::listen_on(int port, int backlog) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    addrinfo* result = nullptr;
    const std::string port_str = std::to_string(port);
    int status = getaddrinfo(nullptr, port_str.c_str(), &hints, &result);
    if (status != 0) {
        throw std::runtime_error(std::string("getaddrinfo failed: ") +
                                 gai_strerror(status));
    }

    Socket listener;
    std::string last_error = "no usable address";

    for (addrinfo* ai = result; ai != nullptr; ai = ai->ai_next) {
        int fd = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) {
            last_error = std::string("socket: ") + std::strerror(errno);
            continue;
        }
        Socket candidate(fd);  // closes automatically on any `continue`

        int yes = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        if (ai->ai_family == AF_INET6) {
            int no = 0;  // accept IPv4 clients as well
            setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &no, sizeof(no));
        }

        if (::bind(fd, ai->ai_addr, ai->ai_addrlen) != 0) {
            last_error = std::string("bind: ") + std::strerror(errno);
            continue;
        }
        if (::listen(fd, backlog) != 0) {
            last_error = std::string("listen: ") + std::strerror(errno);
            continue;
        }
        listener = std::move(candidate);
        break;
    }
    freeaddrinfo(result);

    if (!listener.valid()) {
        throw std::runtime_error("could not listen on port " + port_str +
                                 " (" + last_error + ")");
    }
    return listener;
}

Socket Socket::accept_client(int timeout_ms) {
    pollfd pfd{fd_, POLLIN, 0};
    int ready = ::poll(&pfd, 1, timeout_ms);
    if (ready <= 0) {
        if (ready == 0) errno = 0;  // plain timeout
        return Socket();
    }

    sockaddr_storage addr{};
    socklen_t len = sizeof(addr);
    int cfd = ::accept(fd_, reinterpret_cast<sockaddr*>(&addr), &len);
    if (cfd < 0) return Socket();

    Socket client(cfd);
    int yes = 1;
    setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));

    char host[NI_MAXHOST];
    if (getnameinfo(reinterpret_cast<sockaddr*>(&addr), len, host, sizeof(host),
                    nullptr, 0, NI_NUMERICHOST) == 0) {
        client.peer_ = host;
    }
    return client;
}

static bool set_timeout(int fd, int option, int seconds) noexcept {
    if (fd < 0 || seconds < 0) return false;
    timeval tv{seconds, 0};
    return setsockopt(fd, SOL_SOCKET, option, &tv, sizeof(tv)) == 0;
}

bool Socket::set_send_timeout(int seconds) noexcept {
    return set_timeout(fd_, SO_SNDTIMEO, seconds);
}

bool Socket::set_recv_timeout(int seconds) noexcept {
    return set_timeout(fd_, SO_RCVTIMEO, seconds);
}

bool Socket::wait_readable(int timeout_ms) noexcept {
    if (fd_ < 0) return false;
    pollfd pfd{fd_, POLLIN, 0};
    int ready = ::poll(&pfd, 1, timeout_ms);
    return ready > 0;
}

ssize_t Socket::read_some(char* buffer, size_t size) noexcept {
    if (fd_ < 0) {
        errno = EBADF;
        return -1;
    }
    return ::recv(fd_, buffer, size, 0);
}

void Socket::shutdown_write() noexcept {
    if (fd_ >= 0) ::shutdown(fd_, SHUT_WR);
}

void Socket::drain(int timeout_ms, size_t max_bytes) noexcept {
    if (fd_ < 0) return;
    char buf[8192];
    size_t total = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (total < max_bytes) {
        auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                        deadline - std::chrono::steady_clock::now()).count();
        if (left <= 0 || !wait_readable(static_cast<int>(left))) return;
        ssize_t n = ::recv(fd_, buf, sizeof(buf), 0);
        if (n == 0) return;                       // client finished: clean close
        if (n < 0) {
            if (errno == EINTR) continue;
            return;
        }
        total += static_cast<size_t>(n);
    }
}

bool Socket::write_all(const char* data, size_t size) noexcept {
    if (fd_ < 0) {
        errno = EBADF;
        return false;
    }
    size_t sent_total = 0;
    while (sent_total < size) {
        ssize_t n = ::send(fd_, data + sent_total, size - sent_total, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;  // EPIPE, ECONNRESET, EAGAIN (send timeout), ...
        }
        if (n == 0) return false;
        sent_total += static_cast<size_t>(n);
    }
    return true;
}

}  // namespace tern
