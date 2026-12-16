#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "http/request.hpp"

namespace tern {

struct ParserLimits {
    size_t max_header_bytes = 8 * 1024;          // request line + headers
    size_t max_body_bytes = 10 * 1024 * 1024;    // Content-Length ceiling
};

enum class ParseStatus { Incomplete, Complete, Error };

// Incremental HTTP/1.x request parser. It never touches a socket: callers
// feed it bytes and ask what happened, which keeps it easy to unit-test.
//
//   Incomplete -> feed more bytes
//   Complete   -> request() is ready; call take()/next() to move on
//   Error      -> error_status() / error_message() describe the response to send
//
// Bytes that belong to a following (pipelined) request stay buffered;
// call feed({}) after take()/next() to examine them.
class Parser {
public:
    explicit Parser(ParserLimits limits = ParserLimits{});

    ParseStatus feed(std::string_view data);

    const Request& request() const { return request_; }
    bool headers_complete() const { return head_done_; }
    bool has_buffered() const { return !buffer_.empty(); }

    int error_status() const { return error_status_; }
    const std::string& error_message() const { return error_message_; }

    // Drop the completed request and keep any leftover bytes.
    void next();
    // Move the completed request out, then behave like next().
    Request take();

private:
    ParseStatus fail(int status, std::string message);
    bool parse_head(size_t head_end);
    bool parse_request_line(std::string_view line);
    bool parse_header_line(std::string_view line);
    bool finish_head();

    ParserLimits limits_;
    std::string buffer_;
    Request request_;

    bool head_done_ = false;
    bool complete_ = false;
    size_t body_start_ = 0;
    size_t content_length_ = 0;
    size_t header_count_ = 0;
    int error_status_ = 0;
    std::string error_message_;
};

}  // namespace tern
