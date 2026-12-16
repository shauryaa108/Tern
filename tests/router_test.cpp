#include "http/response.hpp"
#include "router.hpp"
#include "test_util.hpp"

using namespace tern;

static Request req(const std::string& method, const std::string& path) {
    Request r;
    r.method = method;
    r.path = path;
    r.target = path;
    r.version = "HTTP/1.1";
    return r;
}

static Router make() {
    Router r;
    r.add("GET", "/health", [](const Request&) { return Response::text(200, "ok"); });
    r.add("POST", "/echo", [](const Request& q) { return Response::text(200, q.body); });
    r.add("GET", "/echo", [](const Request&) { return Response::text(200, "use POST"); });
    r.add_prefix("GET", "/api/", [](const Request& q) { return Response::text(200, "api:" + q.path); });
    r.set_fallback([](const Request&) { return Response::text(200, "static"); });
    return r;
}

void exact_match() {
    Router r = make();
    Response a = r.dispatch(req("GET", "/health"));
    CHECK(a.status == 200 && a.body == "ok");
}

void head_uses_get_handler() {
    Router r = make();
    CHECK(r.dispatch(req("HEAD", "/health")).status == 200);
}

void prefix_match() {
    Router r = make();
    Response a = r.dispatch(req("GET", "/api/users/1"));
    CHECK(a.body == "api:/api/users/1");
}

void wrong_method_gives_405_with_allow() {
    Router r = make();
    Response a = r.dispatch(req("DELETE", "/health"));
    CHECK(a.status == 405);
    CHECK(a.headers["Allow"] == "GET, HEAD");
    Response b = r.dispatch(req("PUT", "/echo"));
    CHECK(b.status == 405);
    CHECK(b.headers["Allow"] == "POST, GET, HEAD");
}

void fallback_serves_unknown_get() {
    Router r = make();
    CHECK(r.dispatch(req("GET", "/index.html")).body == "static");
    CHECK(r.dispatch(req("POST", "/index.html")).status == 405);
}

void no_fallback_gives_404() {
    Router r;
    r.add("GET", "/x", [](const Request&) { return Response::text(200, "x"); });
    CHECK(r.dispatch(req("GET", "/nope")).status == 404);
}

void exact_route_is_not_a_prefix() {
    Router r = make();
    CHECK(r.dispatch(req("GET", "/health/extra")).body == "static");
}

void response_head_serialization() {
    Response a = Response::text(200, "hi");
    std::string head = a.serialize_head(true);
    CHECK(head.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
    CHECK(head.find("Content-Length: 2\r\n") != std::string::npos);
    CHECK(head.find("Connection: keep-alive\r\n") != std::string::npos);
    CHECK(head.find("Date: ") != std::string::npos);
    CHECK(head.find("Server: tern") != std::string::npos);
    CHECK(head.size() >= 4 && head.substr(head.size() - 4) == "\r\n\r\n");

    Response nm;
    nm.status = 304;
    CHECK(nm.serialize_head(false).find("Content-Length") == std::string::npos);
}

int main() {
    RUN(exact_match);
    RUN(head_uses_get_handler);
    RUN(prefix_match);
    RUN(wrong_method_gives_405_with_allow);
    RUN(fallback_serves_unknown_get);
    RUN(no_fallback_gives_404);
    RUN(exact_route_is_not_a_prefix);
    RUN(response_head_serialization);
    std::cout << "router_test: all passed\n";
    return 0;
}
