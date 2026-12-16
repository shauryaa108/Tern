#pragma once

#include <string>
#include <unordered_map>

namespace tern {

struct Request {
    std::string method;   // "GET", "POST", ...
    std::string target;   // raw request target, e.g. "/a%20b?x=1"
    std::string path;     // percent-decoded path part, e.g. "/a b"
    std::string query;    // raw query string without '?'
    std::string version;  // "HTTP/1.1" or "HTTP/1.0"

    // Header names are stored lower-case.
    std::unordered_map<std::string, std::string> headers;
    std::string body;
    std::string peer;     // client address, filled in by the server

    bool has_header(const std::string& lower_name) const {
        return headers.find(lower_name) != headers.end();
    }

    std::string header(const std::string& lower_name) const {
        auto it = headers.find(lower_name);
        return it == headers.end() ? std::string() : it->second;
    }

    // HTTP/1.1 defaults to keep-alive, HTTP/1.0 to close.
    bool keep_alive() const {
        std::string conn = header("connection");
        for (char& c : conn) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        if (version == "HTTP/1.0") return conn.find("keep-alive") != std::string::npos;
        return conn.find("close") == std::string::npos;
    }
};

}  // namespace tern
