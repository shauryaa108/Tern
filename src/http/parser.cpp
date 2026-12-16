#include "http/parser.hpp"

#include <cctype>
#include <cstring>

namespace tern {
namespace {

constexpr size_t kMaxHeaderCount = 100;

bool is_token_char(unsigned char c) {
    if (c == 0) return false;
    return std::isalnum(c) || std::strchr("!#$%&'*+-.^_`|~", c) != nullptr;
}

std::string trim(std::string_view s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) --e;
    return std::string(s.substr(b, e - b));
}

std::string to_lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Decodes %XX sequences. Rejects truncated/invalid escapes and NUL bytes.
bool percent_decode(std::string_view in, std::string& out) {
    out.clear();
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        char c = in[i];
        if (c == '%') {
            if (i + 2 >= in.size()) return false;  // truncated escape
            int hi = hex_value(in[i + 1]);
            int lo = hex_value(in[i + 2]);
            if (hi < 0 || lo < 0) return false;
            char decoded = static_cast<char>(hi * 16 + lo);
            if (decoded == '\0') return false;
            out.push_back(decoded);
            i += 2;
        } else {
            if (c == '\0') return false;
            out.push_back(c);
        }
    }
    return true;
}

bool is_body_method(const std::string& m) {
    return m == "POST" || m == "PUT" || m == "PATCH";
}

}  // namespace

Parser::Parser(ParserLimits limits) : limits_(limits) {}

ParseStatus Parser::fail(int status, std::string message) {
    error_status_ = status;
    error_message_ = std::move(message);
    return ParseStatus::Error;
}

ParseStatus Parser::feed(std::string_view data) {
    if (error_status_ != 0) return ParseStatus::Error;
    buffer_.append(data.data(), data.size());
    if (complete_) return ParseStatus::Complete;

    if (!head_done_) {
        // RFC 9112: ignore empty lines before the request line.
        size_t skip = 0;
        while (skip < buffer_.size() && (buffer_[skip] == '\r' || buffer_[skip] == '\n')) ++skip;
        if (skip > 0) buffer_.erase(0, skip);

        size_t end = buffer_.find("\r\n\r\n");
        if (end == std::string::npos) {
            if (buffer_.size() > limits_.max_header_bytes) {
                return fail(431, "Request header fields too large");
            }
            return ParseStatus::Incomplete;
        }
        if (end + 4 > limits_.max_header_bytes) {
            return fail(431, "Request header fields too large");
        }
        if (!parse_head(end)) return ParseStatus::Error;
        head_done_ = true;
        body_start_ = end + 4;
    }

    if (buffer_.size() - body_start_ < content_length_) return ParseStatus::Incomplete;

    request_.body.assign(buffer_, body_start_, content_length_);
    complete_ = true;
    return ParseStatus::Complete;
}

bool Parser::parse_head(size_t end) {
    std::string_view head(buffer_.data(), end);
    size_t pos = 0;
    bool first = true;

    while (pos <= head.size()) {
        size_t eol = head.find("\r\n", pos);
        std::string_view line =
            head.substr(pos, eol == std::string_view::npos ? std::string_view::npos : eol - pos);
        pos = (eol == std::string_view::npos) ? head.size() + 1 : eol + 2;

        for (char c : line) {
            if (c == '\r' || c == '\n' || c == '\0') {
                fail(400, "Invalid control character in request head");
                return false;
            }
        }

        if (first) {
            if (!parse_request_line(line)) return false;
            first = false;
        } else {
            if (!parse_header_line(line)) return false;
        }
    }
    return finish_head();
}

bool Parser::parse_request_line(std::string_view line) {
    size_t s1 = line.find(' ');
    size_t s2 = line.rfind(' ');
    if (s1 == std::string_view::npos || s1 == s2) {
        fail(400, "Malformed request line");
        return false;
    }

    std::string_view method = line.substr(0, s1);
    std::string_view target = line.substr(s1 + 1, s2 - s1 - 1);
    std::string_view version = line.substr(s2 + 1);

    if (method.empty()) { fail(400, "Missing method"); return false; }
    for (char c : method) {
        if (c < 'A' || c > 'Z') { fail(400, "Invalid method"); return false; }
    }
    if (target.empty() || target.find(' ') != std::string_view::npos) {
        fail(400, "Invalid request target");
        return false;
    }
    if (version != "HTTP/1.1" && version != "HTTP/1.0") {
        if (version.substr(0, 5) == "HTTP/") fail(505, "HTTP version not supported");
        else fail(400, "Malformed request line");
        return false;
    }
    if (target[0] != '/') { fail(400, "Request target must start with '/'"); return false; }

    request_.method.assign(method);
    request_.target.assign(target);
    request_.version.assign(version);

    std::string_view t = target;
    size_t hash = t.find('#');
    if (hash != std::string_view::npos) t = t.substr(0, hash);
    size_t q = t.find('?');
    std::string_view raw_path = t.substr(0, q);
    request_.query = (q == std::string_view::npos) ? std::string() : std::string(t.substr(q + 1));

    if (!percent_decode(raw_path, request_.path)) {
        fail(400, "Invalid percent-encoding in path");
        return false;
    }
    return true;
}

bool Parser::parse_header_line(std::string_view line) {
    if (line.empty() || line[0] == ' ' || line[0] == '\t') {
        fail(400, "Malformed header line");
        return false;
    }
    if (++header_count_ > kMaxHeaderCount) {
        fail(431, "Too many header fields");
        return false;
    }
    size_t colon = line.find(':');
    if (colon == std::string_view::npos || colon == 0) {
        fail(400, "Header line without name or colon");
        return false;
    }
    std::string_view raw_name = line.substr(0, colon);
    for (char c : raw_name) {
        if (!is_token_char(static_cast<unsigned char>(c))) {
            fail(400, "Invalid header name");
            return false;
        }
    }
    std::string name = to_lower(std::string(raw_name));
    std::string value = trim(line.substr(colon + 1));

    auto it = request_.headers.find(name);
    if (it == request_.headers.end()) {
        request_.headers.emplace(std::move(name), std::move(value));
        return true;
    }
    if (name == "content-length" || name == "host") {
        if (it->second != value || name == "host") {
            fail(400, "Duplicate " + name + " header");
            return false;
        }
        return true;
    }
    it->second += ", " + value;
    return true;
}

bool Parser::finish_head() {
    if (request_.version == "HTTP/1.1" && !request_.has_header("host")) {
        fail(400, "Missing Host header");
        return false;
    }
    if (request_.has_header("transfer-encoding")) {
        fail(501, "Transfer-Encoding is not supported");
        return false;
    }

    content_length_ = 0;
    if (request_.has_header("content-length")) {
        const std::string& v = request_.headers["content-length"];
        if (v.empty() || v.size() > 18) { fail(400, "Invalid Content-Length"); return false; }
        unsigned long long n = 0;
        for (char c : v) {
            if (c < '0' || c > '9') { fail(400, "Invalid Content-Length"); return false; }
            n = n * 10 + static_cast<unsigned>(c - '0');
        }
        if (n > limits_.max_body_bytes) { fail(413, "Request body too large"); return false; }
        content_length_ = static_cast<size_t>(n);
    } else if (is_body_method(request_.method)) {
        fail(411, "Content-Length required");
        return false;
    }
    return true;
}

void Parser::next() {
    if (!complete_) return;
    buffer_.erase(0, body_start_ + content_length_);
    request_ = Request();
    head_done_ = false;
    complete_ = false;
    body_start_ = 0;
    content_length_ = 0;
    header_count_ = 0;
}

Request Parser::take() {
    Request out = std::move(request_);
    next();
    return out;
}

}  // namespace tern
