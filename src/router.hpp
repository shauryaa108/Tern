#pragma once

#include <functional>
#include <string>
#include <vector>

#include "http/request.hpp"
#include "http/response.hpp"

namespace tern {

using Handler = std::function<Response(const Request&)>;

// Maps (method, path) to handlers.
//   add()         exact path match
//   add_prefix()  match any path under a prefix
//   set_fallback  used for GET/HEAD requests nothing else matched (static files)
//
// Rules: HEAD is served by the GET handler; a known path with an unsupported
// method gives 405 plus an Allow header; an unknown path gives 404.
// Register all routes before the server starts; dispatch() is read-only.
class Router {
public:
    void add(const std::string& method, const std::string& path, Handler handler);
    void add_prefix(const std::string& method, const std::string& prefix, Handler handler);
    void set_fallback(Handler handler);

    Response dispatch(const Request& request) const;

private:
    struct Route {
        std::string method;
        std::string pattern;
        bool prefix;
        Handler handler;
    };

    static bool matches(const Route& route, const std::string& path);

    std::vector<Route> routes_;
    Handler fallback_;
};

}  // namespace tern
