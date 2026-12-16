#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "static_files.hpp"
#include "test_util.hpp"

namespace fs = std::filesystem;
using namespace tern;

static fs::path g_base;  // temp dir holding "root/" and "secret.txt"

static void write(const fs::path& p, const std::string& s) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << s;
}

static Request get(const std::string& decoded_path) {
    Request r;
    r.method = "GET";
    r.path = decoded_path;
    return r;
}

static void setup() {
    char tmpl[] = "/tmp/tern_test_XXXXXX";
    CHECK(mkdtemp(tmpl) != nullptr);
    g_base = tmpl;
    write(g_base / "root/index.html", "<h1>home</h1>");
    write(g_base / "root/style.css", "body{}");
    write(g_base / "root/sub/index.html", "sub");
    write(g_base / "root/empty_dir/.keep", "");
    write(g_base / "secret.txt", "TOP SECRET");
    fs::create_symlink(g_base / "secret.txt", g_base / "root/leak.txt");
    fs::create_directory_symlink(g_base, g_base / "root/escape");
}

void serves_file_with_headers() {
    StaticFiles s((g_base / "root").string());
    Response r = s.serve(get("/style.css"));
    CHECK(r.status == 200);
    CHECK(r.headers["Content-Type"] == "text/css; charset=utf-8");
    CHECK(r.file_size == 6 && r.file != nullptr);
    CHECK(!r.headers["ETag"].empty());
    CHECK(!r.headers["Last-Modified"].empty());
}

void root_and_directory_serve_index() {
    StaticFiles s((g_base / "root").string());
    CHECK(s.serve(get("/")).status == 200);
    Response sub = s.serve(get("/sub"));
    CHECK(sub.status == 200 && sub.file_size == 3);
    CHECK(s.serve(get("/empty_dir/")).status == 404);
}

void missing_file_is_404() {
    StaticFiles s((g_base / "root").string());
    CHECK(s.serve(get("/nope.txt")).status == 404);
}

void traversal_is_blocked() {
    StaticFiles s((g_base / "root").string());
    for (const char* p : {"/../secret.txt", "/../../etc/passwd", "/sub/../../secret.txt",
                          "//../secret.txt", "/./../secret.txt"}) {
        int st = s.serve(get(p)).status;
        CHECK(st == 403 || st == 404);
    }
}

void decoded_traversal_is_blocked() {
    StaticFiles s((g_base / "root").string());
    // The parser percent-decodes before this layer, so %2e%2e arrives as "..".
    CHECK(s.serve(get("/../secret.txt")).status == 403);
    CHECK(s.serve(get("/..\\secret.txt")).status == 400);
}

void symlink_escape_is_blocked() {
    StaticFiles s((g_base / "root").string());
    CHECK(s.serve(get("/leak.txt")).status == 403);
    CHECK(s.serve(get("/escape/secret.txt")).status == 403);
}

void conditional_requests() {
    StaticFiles s((g_base / "root").string());
    Response first = s.serve(get("/style.css"));
    std::string etag = first.headers["ETag"];

    Request r = get("/style.css");
    r.headers["if-none-match"] = etag;
    Response not_mod = s.serve(r);
    CHECK(not_mod.status == 304 && not_mod.file == nullptr);

    Request r2 = get("/style.css");
    r2.headers["if-none-match"] = "\"different\"";
    CHECK(s.serve(r2).status == 200);

    Request r3 = get("/style.css");
    r3.headers["if-modified-since"] = Response::http_date(time(nullptr) + 3600);
    CHECK(s.serve(r3).status == 304);
}

void bad_root_throws() {
    bool threw = false;
    try { StaticFiles s("/definitely/not/here"); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
}

int main() {
    setup();
    RUN(serves_file_with_headers);
    RUN(root_and_directory_serve_index);
    RUN(missing_file_is_404);
    RUN(traversal_is_blocked);
    RUN(decoded_traversal_is_blocked);
    RUN(symlink_escape_is_blocked);
    RUN(conditional_requests);
    RUN(bad_root_throws);
    fs::remove_all(g_base);
    std::cout << "static_files_test: all passed\n";
    return 0;
}
