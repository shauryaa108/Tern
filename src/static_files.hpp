#pragma once

#include <filesystem>
#include <string>

#include "http/request.hpp"
#include "http/response.hpp"

namespace tern {

// Serves files from a document root. Handles GET/HEAD semantics only;
// the server drops the body for HEAD.
//
// Safety rules (see docs/design.md):
//   * the decoded path may not contain '\' or ".." components
//   * the canonical (symlink-resolved) file must stay inside the root
//   * directories resolve to index.html
//   * ETag / Last-Modified / If-None-Match / If-Modified-Since -> 304
class StaticFiles {
public:
    // Throws std::runtime_error if root is not an existing directory.
    explicit StaticFiles(const std::string& root);

    Response serve(const Request& request) const;
    const std::filesystem::path& root() const { return root_; }

private:
    bool inside_root(const std::filesystem::path& p) const;

    std::filesystem::path root_;
};

}  // namespace tern
