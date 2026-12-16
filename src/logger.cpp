#include "logger.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <functional>
#include <mutex>
#include <thread>

namespace tern {
namespace {

std::atomic<int> g_level{static_cast<int>(LogLevel::Info)};
std::mutex g_mutex;

std::string timestamp() {
    using namespace std::chrono;
    auto now = system_clock::now();
    std::time_t t = system_clock::to_time_t(now);
    int ms = static_cast<int>(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);
    std::tm tm{};
    gmtime_r(&t, &tm);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
                  tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                  tm.tm_hour, tm.tm_min, tm.tm_sec, ms);
    return buf;
}

unsigned thread_tag() {
    return static_cast<unsigned>(std::hash<std::thread::id>{}(std::this_thread::get_id()) % 10000);
}

const char* level_name(LogLevel l) {
    switch (l) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        default:              return "ERROR";
    }
}

}  // namespace

void Logger::set_level(LogLevel level) { g_level.store(static_cast<int>(level)); }
LogLevel Logger::level() { return static_cast<LogLevel>(g_level.load()); }

void Logger::log(LogLevel level, const std::string& message) {
    if (static_cast<int>(level) < g_level.load()) return;
    std::string ts = timestamp();
    std::lock_guard<std::mutex> lock(g_mutex);
    std::fprintf(stderr, "%s [%s] tid=%u %s\n", ts.c_str(), level_name(level),
                 thread_tag(), message.c_str());
}

void Logger::access(const std::string& peer, const std::string& method,
                    const std::string& target, int status, uint64_t bytes,
                    double duration_ms) {
    if (static_cast<int>(LogLevel::Info) < g_level.load()) return;
    std::string ts = timestamp();
    std::lock_guard<std::mutex> lock(g_mutex);
    std::fprintf(stdout, "%s %s \"%s %s\" %d %llu %.2fms tid=%u\n", ts.c_str(),
                 peer.empty() ? "-" : peer.c_str(), method.c_str(), target.c_str(),
                 status, static_cast<unsigned long long>(bytes), duration_ms, thread_tag());
    std::fflush(stdout);
}

}  // namespace tern
