#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>

#include "logger.hpp"
#include "router.hpp"
#include "server.hpp"
#include "static_files.hpp"

using namespace tern;

namespace {

Server* g_server = nullptr;

void on_signal(int) {
    if (g_server) g_server->request_stop();
}

void usage(const char* prog) {
    std::cout <<
        "Usage: " << prog << " [options]\n"
        "  --port N               listen port                 (env TERN_PORT, default 8080)\n"
        "  --root DIR             document root               (env TERN_ROOT, default ./www)\n"
        "  --threads N            worker threads, 0 = auto    (env TERN_THREADS)\n"
        "  --queue N              max queued connections      (env TERN_QUEUE, default 128)\n"
        "  --max-body BYTES       max request body            (env TERN_MAX_BODY, default 10485760)\n"
        "  --idle-timeout SEC     keep-alive idle timeout     (default 5)\n"
        "  --request-timeout SEC  time to receive one request (default 15)\n"
        "  --max-requests N       requests per connection     (default 100)\n"
        "  --log-level LEVEL      debug|info|warn|error       (default info)\n"
        "  --help\n";
}

const char* env_or(const char* name, const char* fallback) {
    const char* v = std::getenv(name);
    return (v && *v) ? v : fallback;
}

bool parse_number(const std::string& text, long long min_value, long long& out) {
    try {
        size_t pos = 0;
        long long v = std::stoll(text, &pos);
        if (pos != text.size() || v < min_value) return false;
        out = v;
        return true;
    } catch (...) {
        return false;
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    Config cfg;
    std::string level = "info";

    // Environment first, command-line flags override.
    long long n = 0;
    if (parse_number(env_or("TERN_PORT", "8080"), 1, n)) cfg.port = static_cast<int>(n);
    cfg.root = env_or("TERN_ROOT", "./www");
    if (parse_number(env_or("TERN_THREADS", "0"), 0, n)) cfg.threads = static_cast<size_t>(n);
    if (parse_number(env_or("TERN_QUEUE", "128"), 1, n)) cfg.queue = static_cast<size_t>(n);
    if (parse_number(env_or("TERN_MAX_BODY", "10485760"), 0, n)) cfg.max_body = static_cast<size_t>(n);

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto value = [&](const char* flag) -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "missing value for " << flag << "\n";
                std::exit(2);
            }
            return argv[++i];
        };
        auto number = [&](const char* flag, long long min_value) -> long long {
            std::string text = value(flag);
            long long v = 0;
            if (!parse_number(text, min_value, v)) {
                std::cerr << "invalid value for " << flag << ": " << text << "\n";
                std::exit(2);
            }
            return v;
        };

        if (arg == "--help" || arg == "-h") { usage(argv[0]); return 0; }
        else if (arg == "--port") cfg.port = static_cast<int>(number("--port", 1));
        else if (arg == "--root") cfg.root = value("--root");
        else if (arg == "--threads") cfg.threads = static_cast<size_t>(number("--threads", 0));
        else if (arg == "--queue") cfg.queue = static_cast<size_t>(number("--queue", 1));
        else if (arg == "--max-body") cfg.max_body = static_cast<size_t>(number("--max-body", 0));
        else if (arg == "--idle-timeout") cfg.idle_timeout_sec = static_cast<int>(number("--idle-timeout", 1));
        else if (arg == "--request-timeout") cfg.request_timeout_sec = static_cast<int>(number("--request-timeout", 1));
        else if (arg == "--max-requests") cfg.max_requests_per_conn = static_cast<size_t>(number("--max-requests", 1));
        else if (arg == "--log-level") level = value("--log-level");
        else { std::cerr << "unknown option: " << arg << "\n"; usage(argv[0]); return 2; }
    }

    if (level == "debug") Logger::set_level(LogLevel::Debug);
    else if (level == "warn") Logger::set_level(LogLevel::Warn);
    else if (level == "error") Logger::set_level(LogLevel::Error);
    else Logger::set_level(LogLevel::Info);

    try {
        StaticFiles files(cfg.root);

        Router router;
        router.add("GET", "/health", [](const Request&) { return Response::text(200, "ok\n"); });
        router.add("GET", "/hello", [](const Request&) {
            return Response::text(200, "Hello from the HTTP server!\n");
        });
        router.add("POST", "/hello", [](const Request& r) {
            return Response::text(200, "POST received: " + r.body);
        });
        router.add("POST", "/echo", [](const Request& r) {
            std::string type = r.header("content-type");
            return Response::text(200, r.body, type.empty() ? "application/octet-stream" : type);
        });
        router.set_fallback([&files](const Request& r) { return files.serve(r); });

        Server server(cfg, router);
        g_server = &server;

        std::signal(SIGPIPE, SIG_IGN);
        struct sigaction sa{};
        sa.sa_handler = on_signal;
        sigemptyset(&sa.sa_mask);
        sigaction(SIGINT, &sa, nullptr);
        sigaction(SIGTERM, &sa, nullptr);

        server.start();
        server.run();
        g_server = nullptr;
    } catch (const std::exception& e) {
        Logger::error(e.what());
        return 1;
    }
    return 0;
}
