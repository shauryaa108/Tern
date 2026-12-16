#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "http/parser.hpp"
#include "net/socket.hpp"
#include "router.hpp"
#include "thread_pool.hpp"

namespace tern {

struct Config {
    int port = 8080;
    std::string root = "./www";
    size_t threads = 0;                 // 0 = hardware_concurrency()
    size_t queue = 128;                 // max connections waiting for a worker
    size_t max_body = 10 * 1024 * 1024; // bytes
    int idle_timeout_sec = 5;           // keep-alive: wait for next request
    int request_timeout_sec = 15;       // total time to receive one request
    int send_timeout_sec = 10;
    size_t max_requests_per_conn = 100;
};

struct Stats {
    std::atomic<uint64_t> total_requests{0};
    std::atomic<uint64_t> active_connections{0};
    std::atomic<uint64_t> rejected_overload{0};
    std::atomic<uint64_t> status_2xx{0};
    std::atomic<uint64_t> status_3xx{0};
    std::atomic<uint64_t> status_4xx{0};
    std::atomic<uint64_t> status_5xx{0};
    std::atomic<uint64_t> bytes_sent{0};
};

// Accept loop + bounded thread pool + keep-alive connection handler.
class Server {
public:
    // Registers GET /stats on the router.
    Server(Config config, Router& router);
    ~Server();

    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    // Binds and listens. Throws std::runtime_error on failure.
    void start();
    // Blocks until request_stop() is called, then drains the pool.
    void run();
    // Async-signal-safe: only sets an atomic flag.
    void request_stop() noexcept { stop_.store(true); }

    const Config& config() const { return config_; }
    const Stats& stats() const { return stats_; }
    std::string stats_json() const;

private:
    void handle_connection(Socket& socket);
    bool send_response(Socket& socket, Response& response, bool head_only, bool keep_alive,
                       uint64_t& bytes_out);
    void count_status(int status);

    Config config_;
    Router& router_;
    Stats stats_;
    Socket listener_;
    std::unique_ptr<ThreadPool> pool_;
    std::atomic<bool> stop_{false};
};

}  // namespace tern
