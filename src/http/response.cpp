#include "http/response.hpp"

#include <utility>

namespace tern {

const char* Response::status_text(int status) {
    switch (status) {
        case 100: return "Continue";
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 301: return "Moved Permanently";
        case 304: return "Not Modified";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 408: return "Request Timeout";
        case 411: return "Length Required";
        case 413: return "Payload Too Large";
        case 414: return "URI Too Long";
        case 431: return "Request Header Fields Too Large";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 503: return "Service Unavailable";
        case 505: return "HTTP Version Not Supported";
        default:  return "Unknown";
    }
}

std::string Response::http_date(std::time_t t) {
    std::tm tm{};
    gmtime_r(&t, &tm);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%a, %d %b %Y %H:%M:%S GMT", &tm);
    return buf;
}

std::string Response::serialize_head(bool keep_alive) const {
    std::string out;
    out.reserve(256);
    out += "HTTP/1.1 ";
    out += std::to_string(status);
    out += ' ';
    out += status_text(status);
    out += "\r\n";

    for (const auto& [name, value] : headers) {
        out += name;
        out += ": ";
        out += value;
        out += "\r\n";
    }

    out += "Date: " + http_date(std::time(nullptr)) + "\r\n";
    out += "Server: tern/1.0\r\n";
    if (status != 204 && status != 304 && status >= 200) {
        out += "Content-Length: " + std::to_string(content_length()) + "\r\n";
    }
    out += keep_alive ? "Connection: keep-alive\r\n" : "Connection: close\r\n";
    out += "\r\n";
    return out;
}

Response Response::text(int status, std::string body, const std::string& content_type) {
    Response r;
    r.status = status;
    r.headers["Content-Type"] = content_type;
    r.body = std::move(body);
    return r;
}

Response Response::json(int status, std::string body) {
    return text(status, std::move(body), "application/json");
}

Response Response::error(int status, const std::string& detail) {
    std::string body = std::to_string(status) + " " + status_text(status) + "\n";
    if (!detail.empty()) body += detail + "\n";
    return text(status, std::move(body));
}

}  // namespace tern
