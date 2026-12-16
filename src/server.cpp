#include "server.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <thread>

#include "logger.hpp"

namespace tern {
namespace {

constexpr size_t kFileChunk = 64 * 1024;
constexpr size_t kInlineBodyLimit = 64 * 1024;

std::string lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}
// Close politely after an early error response (see Socket::drain).
void linger_close(Socket& sock) {
    sock.shutdown_write();
    sock.drain(1000, 1024 * 1024);
}

struct ActiveGuard {
    std::atomic<uint64_t>& counter;
    explicit ActiveGuard(std::atomic<uint64_t>& c) : counter(c) { ++counter; }
    ~ActiveGuard() { --counter; }
};

}  // namespace

Server::Server(Config config, Router& router) : config_(std::move(config)), router_(router) {
    if (config_.threads == 0) {
        config_.threads = std::max<size_t>(2, std::thread::hardware_concurrency());
    }
    router_.add("GET", "/stats", [this](const Request&) {
        return Response::json(200, stats_json());
    });
}

Server::~Server() {
    if (pool_) pool_->shutdown();
}

void Server::start() {
    listener_ = Socket::listen_on(config_.port);
    pool_ = std::make_unique<ThreadPool>(config_.threads, config_.queue);
    Logger::info("listening on port " + std::to_string(config_.port) + " (root=" + config_.root +
                 ", threads=" + std::to_string(config_.threads) +
                 ", queue=" + std::to_string(config_.queue) + ")");
}

void Server::run() {
    while (!stop_.load()) {
        Socket client = listener_.accept_client(200);
        if (!client.valid()) {
            if (errno == EMFILE || errno == ENFILE) {
                Logger::warn("out of file descriptors; backing off");
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            continue;
        }

        client.set_send_timeout(config_.send_timeout_sec);
        auto conn = std::make_shared<Socket>(std::move(client));

        bool queued = pool_->try_submit([this, conn] {
            ActiveGuard guard(stats_.active_connections);
            handle_connection(*conn);
        });

        if (!queued) {  // overloaded: shed load immediately
            ++stats_.rejected_overload;
            Response r = Response::error(503, "Server is overloaded, retry shortly");
            r.set_header("Retry-After", "1");
            uint64_t sent = 0;
            send_response(*conn, r, false, false, sent);
            count_status(503);
        }
    }

    Logger::info("shutting down: draining in-flight connections");
    pool_->shutdown();
    listener_.close();
    Logger::info("stopped");
}

void Server::count_status(int status) {
    ++stats_.total_requests;
    if (status >= 500) ++stats_.status_5xx;
    else if (status >= 400) ++stats_.status_4xx;
    else if (status >= 300) ++stats_.status_3xx;
    else ++stats_.status_2xx;
}

bool Server::send_response(Socket& socket, Response& response, bool head_only, bool keep_alive,
                           uint64_t& bytes_out) {
    std::string head = response.serialize_head(keep_alive);
    const bool has_body = !head_only && response.status != 204 && response.status != 304;
    bytes_out = 0;

    if (!has_body) {
        bool ok = socket.write_all(head);
        if (ok) bytes_out = head.size();
        stats_.bytes_sent += bytes_out;
        return ok;
    }

    if (!response.file) {
        if (response.body.size() <= kInlineBodyLimit) head += response.body;
        bool ok = socket.write_all(head);
        if (ok && response.body.size() > kInlineBodyLimit) ok = socket.write_all(response.body);
        if (ok) bytes_out = head.size() + (response.body.size() > kInlineBodyLimit ? response.body.size() : 0);
        stats_.bytes_sent += bytes_out;
        return ok;
    }

    // Stream the file in fixed-size chunks; never load it whole.
    if (!socket.write_all(head)) return false;
    bytes_out = head.size();
    std::string chunk(kFileChunk, '\0');
    uint64_t remaining = response.file_size;
    while (remaining > 0) {
        response.file->read(&chunk[0], static_cast<std::streamsize>(std::min<uint64_t>(remaining, kFileChunk)));
        std::streamsize got = response.file->gcount();
        if (got <= 0) break;  // file shrank: connection will be closed by caller
        if (!socket.write_all(chunk.data(), static_cast<size_t>(got))) {
            stats_.bytes_sent += bytes_out;
            return false;
        }
        bytes_out += static_cast<uint64_t>(got);
        remaining -= static_cast<uint64_t>(got);
    }
    stats_.bytes_sent += bytes_out;
    return remaining == 0;
}

void Server::handle_connection(Socket& sock) {
    using clock = std::chrono::steady_clock;
    using std::chrono::seconds;

    Parser parser(ParserLimits{8 * 1024, config_.max_body});
    char buf[16 * 1024];
    size_t served = 0;

    for (;;) {
        bool sent_continue = false;
        ParseStatus status = parser.feed({});  // pipelined leftovers, if any
        bool started = parser.has_buffered();
        auto deadline = clock::now() +
                        seconds(started ? config_.request_timeout_sec : config_.idle_timeout_sec);
        bool timed_out = false;

        while (status == ParseStatus::Incomplete) {
            auto now = clock::now();
            if (now >= deadline) { timed_out = true; break; }
            auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
            int slice = static_cast<int>(std::min<long long>(left, 500));

            if (!sock.wait_readable(slice)) {
                if (!started && stop_.load()) return;  // idle connection during shutdown
                continue;
            }
            ssize_t n = sock.read_some(buf, sizeof(buf));
            if (n == 0) return;  // client closed
            if (n < 0) {
                if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) continue;
                return;
            }
            if (!started) {
                started = true;
                deadline = clock::now() + seconds(config_.request_timeout_sec);
            }
            status = parser.feed(std::string_view(buf, static_cast<size_t>(n)));

            if (status == ParseStatus::Incomplete && !sent_continue && parser.headers_complete() &&
                lower(parser.request().header("expect")) == "100-continue") {
                sent_continue = true;
                sock.write_all("HTTP/1.1 100 Continue\r\n\r\n");
            }
        }

        uint64_t sent = 0;

        if (timed_out) {
            if (started) {  // half-received request: tell the client, then close
                Response r = Response::error(408);
                send_response(sock, r, false, false, sent);
                count_status(408);
                Logger::access(sock.peer(), "-", "-", 408, sent, 0);
            }
            return;
        }

        if (status == ParseStatus::Error) {
            Response r = Response::error(parser.error_status(), parser.error_message());
            send_response(sock, r, false, false, sent);
            count_status(parser.error_status());
            Logger::access(sock.peer(), "-", "-", parser.error_status(), sent, 0);
            return;  // stream state is untrustworthy after a parse error
        }

        // ---- complete request ----
        auto t0 = clock::now();
        Request request = parser.take();
        request.peer = sock.peer();

        Response response;
        try {
            response = router_.dispatch(request);
        } catch (const std::exception& e) {
            Logger::error(std::string("handler threw: ") + e.what());
            response = Response::error(500);
        } catch (...) {
            Logger::error("handler threw an unknown exception");
            response = Response::error(500);
        }

        ++served;
        const bool keep_alive = request.keep_alive() && served < config_.max_requests_per_conn &&
                                !stop_.load() && response.status < 500;
        if (keep_alive) {
            response.set_header("Keep-Alive",
                                "timeout=" + std::to_string(config_.idle_timeout_sec) +
                                    ", max=" + std::to_string(config_.max_requests_per_conn - served));
        }

        const bool ok = send_response(sock, response, request.method == "HEAD", keep_alive, sent);
        count_status(response.status);

        double ms = std::chrono::duration<double, std::milli>(clock::now() - t0).count();
        Logger::access(sock.peer(), request.method, request.target, response.status, sent, ms);

        if (!ok || !keep_alive) return;
    }
}

std::string Server::stats_json() const {
    auto v = [](const std::atomic<uint64_t>& a) { return std::to_string(a.load()); };
    std::string out = "{";
    out += "\"total_requests\":" + v(stats_.total_requests);
    out += ",\"active_connections\":" + v(stats_.active_connections);
    out += ",\"queue_depth\":" + std::to_string(pool_ ? pool_->queue_depth() : 0);
    out += ",\"workers\":" + std::to_string(config_.threads);
    out += ",\"rejected_overload\":" + v(stats_.rejected_overload);
    out += ",\"status_2xx\":" + v(stats_.status_2xx);
    out += ",\"status_3xx\":" + v(stats_.status_3xx);
    out += ",\"status_4xx\":" + v(stats_.status_4xx);
    out += ",\"status_5xx\":" + v(stats_.status_5xx);
    out += ",\"bytes_sent\":" + v(stats_.bytes_sent);
    out += "}\n";
    return out;
}

}  // namespace tern
