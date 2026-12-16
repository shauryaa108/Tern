#pragma once

#include <cstdint>
#include <ctime>
#include <fstream>
#include <map>
#include <memory>
#include <string>

namespace tern {

// An HTTP response. The body is either an in-memory string or an open file
// that the server streams in chunks (so large files never sit in memory).
class Response {
public:
    int status = 200;
    std::map<std::string, std::string> headers;  // Content-Type, ETag, ...
    std::string body;

    std::unique_ptr<std::ifstream> file;  // when set, takes precedence over body
    uint64_t file_size = 0;

    Response() = default;
    Response(Response&&) noexcept = default;
    Response& operator=(Response&&) noexcept = default;
    Response(const Response&) = delete;
    Response& operator=(const Response&) = delete;

    Response& set_header(const std::string& name, const std::string& value) {
        headers[name] = value;
        return *this;
    }

    uint64_t content_length() const { return file ? file_size : body.size(); }

    // Status line + headers (adds Date, Server, Content-Length, Connection).
    std::string serialize_head(bool keep_alive) const;

    static Response text(int status, std::string body,
                         const std::string& content_type = "text/plain; charset=utf-8");
    static Response json(int status, std::string body);
    // Standard error page, e.g. "404 Not Found\n".
    static Response error(int status, const std::string& detail = "");

    static const char* status_text(int status);
    static std::string http_date(std::time_t t);
};

}  // namespace tern
