#include "static_files.hpp"

#include <sys/stat.h>

#include <cstdio>
#include <ctime>
#include <stdexcept>
#include <system_error>

#include "http/mime.hpp"

namespace fs = std::filesystem;

namespace tern {
namespace {

std::string make_etag(uint64_t size, time_t mtime) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "\"%llx-%llx\"",
                  static_cast<unsigned long long>(size),
                  static_cast<unsigned long long>(mtime));
    return buf;
}

// True if If-None-Match lists our ETag (or "*").
bool etag_matches(const std::string& header, const std::string& etag) {
    if (header.empty()) return false;
    if (header.find('*') != std::string::npos) return true;
    return header.find(etag) != std::string::npos;
}

bool not_modified_since(const std::string& header, time_t mtime) {
    if (header.empty()) return false;
    std::tm tm{};
    if (!strptime(header.c_str(), "%a, %d %b %Y %H:%M:%S GMT", &tm)) return false;
    return mtime <= timegm(&tm);
}

}  // namespace

StaticFiles::StaticFiles(const std::string& root) {
    std::error_code ec;
    root_ = fs::canonical(root, ec);
    if (ec) {
        throw std::runtime_error("invalid document root '" + root + "': " + ec.message());
    }
    if (!fs::is_directory(root_, ec) || ec) {
        throw std::runtime_error("document root is not a directory: " + root);
    }
}

bool StaticFiles::inside_root(const fs::path& p) const {
    auto r = root_.begin();
    auto q = p.begin();
    for (; r != root_.end(); ++r, ++q) {
        if (q == p.end() || *q != *r) return false;
    }
    return true;
}

Response StaticFiles::serve(const Request& request) const {
    const std::string& url_path = request.path;

    if (url_path.empty() || url_path[0] != '/' || url_path.find('\\') != std::string::npos) {
        return Response::error(400);
    }

    fs::path relative = fs::path(url_path.substr(1)).lexically_normal();
    for (const auto& part : relative) {
        if (part == "..") return Response::error(403);
    }

    std::error_code ec;
    fs::path resolved = fs::canonical(root_ / relative, ec);
    if (ec) {
        return Response::error(ec == std::errc::permission_denied ? 403 : 404);
    }
    if (!inside_root(resolved)) return Response::error(403);  // symlink escape

    if (fs::is_directory(resolved, ec)) {
        resolved = fs::canonical(resolved / "index.html", ec);
        if (ec) return Response::error(404);
        if (!inside_root(resolved)) return Response::error(403);
    }
    if (!fs::is_regular_file(resolved, ec) || ec) return Response::error(404);

    struct stat st{};
    if (::stat(resolved.c_str(), &st) != 0) return Response::error(404);

    const std::string etag = make_etag(static_cast<uint64_t>(st.st_size), st.st_mtime);
    const std::string last_modified = Response::http_date(st.st_mtime);

    const std::string inm = request.header("if-none-match");
    const bool revalidated =
        !inm.empty() ? etag_matches(inm, etag)
                     : not_modified_since(request.header("if-modified-since"), st.st_mtime);
    if (revalidated) {
        Response r;
        r.status = 304;
        r.set_header("ETag", etag).set_header("Last-Modified", last_modified);
        return r;
    }

    auto file = std::make_unique<std::ifstream>(resolved, std::ios::binary);
    if (!file->is_open()) return Response::error(403);

    Response r;
    r.status = 200;
    r.set_header("Content-Type", mime_type(resolved))
        .set_header("ETag", etag)
        .set_header("Last-Modified", last_modified)
        .set_header("Cache-Control", "no-cache");
    r.file_size = static_cast<uint64_t>(st.st_size);
    r.file = std::move(file);
    return r;
}

}  // namespace tern
