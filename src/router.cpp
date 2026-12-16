#include "router.hpp"

#include <algorithm>

namespace tern {

void Router::add(const std::string& method, const std::string& path, Handler handler) {
    routes_.push_back({method, path, false, std::move(handler)});
}

void Router::add_prefix(const std::string& method, const std::string& prefix, Handler handler) {
    routes_.push_back({method, prefix, true, std::move(handler)});
}

void Router::set_fallback(Handler handler) { fallback_ = std::move(handler); }

bool Router::matches(const Route& route, const std::string& path) {
    if (!route.prefix) return path == route.pattern;
    return path.compare(0, route.pattern.size(), route.pattern) == 0;
}

static std::string join(const std::vector<std::string>& items) {
    std::string out;
    for (const auto& s : items) {
        if (!out.empty()) out += ", ";
        out += s;
    }
    return out;
}

Response Router::dispatch(const Request& request) const {
    const std::string method = (request.method == "HEAD") ? "GET" : request.method;

    std::vector<std::string> allowed;
    for (const Route& route : routes_) {
        if (!matches(route, request.path)) continue;
        if (route.method == method) return route.handler(request);
        if (std::find(allowed.begin(), allowed.end(), route.method) == allowed.end()) {
            allowed.push_back(route.method);
        }
    }

    if (!allowed.empty()) {
        if (std::find(allowed.begin(), allowed.end(), "GET") != allowed.end()) {
            allowed.push_back("HEAD");
        }
        Response r = Response::error(405);
        r.set_header("Allow", join(allowed));
        return r;
    }

    if (fallback_) {
        if (method == "GET") return fallback_(request);
        Response r = Response::error(405);
        r.set_header("Allow", "GET, HEAD");
        return r;
    }
    return Response::error(404);
}

}  // namespace tern
