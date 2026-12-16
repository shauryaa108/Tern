#pragma once

#include <cstdint>
#include <string>

namespace tern {

enum class LogLevel { Debug = 0, Info = 1, Warn = 2, Error = 3 };

// Thread-safe logger. Diagnostics go to stderr, access lines to stdout.
class Logger {
public:
    static void set_level(LogLevel level);
    static LogLevel level();

    static void log(LogLevel level, const std::string& message);
    static void debug(const std::string& m) { log(LogLevel::Debug, m); }
    static void info(const std::string& m) { log(LogLevel::Info, m); }
    static void warn(const std::string& m) { log(LogLevel::Warn, m); }
    static void error(const std::string& m) { log(LogLevel::Error, m); }

    // One line per request:
    //   time peer "METHOD target" status bytes duration_ms tid=N
    static void access(const std::string& peer, const std::string& method,
                       const std::string& target, int status, uint64_t bytes,
                       double duration_ms);
};

}  // namespace tern
