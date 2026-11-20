
#include "filesystem/StaticFileServer.h"

#include <fstream>
#include <sstream>
#include <unordered_map>
#include <stdexcept>
#include <system_error>
#include <iterator>
#include <cctype>

// Constructor: validate and canonicalize document root.
StaticFileServer::StaticFileServer(const std::string& root) {

    std::error_code error;

    documentRoot = std::filesystem::canonical(root, error);

    if (error) {
        throw std::runtime_error(
            "Invalid document root: " + root +
            " (" + error.message() + ")"
        );
    }

    if (!std::filesystem::is_directory(documentRoot, error) || error) {
        throw std::runtime_error(
            "Document root is not a valid directory: " + root
        );
    }
}


// Decode percent-encoded URL paths.
bool StaticFileServer::decodeUrlPath(
    const std::string& urlPath,
    std::string& decodedPath
) const {

    decodedPath.clear();

    for (size_t i = 0; i < urlPath.size(); i++) {

        if (urlPath[i] == '%') {

            if (i + 2 >= urlPath.size())
                return false;

            auto hexValue = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };

            int high = hexValue(urlPath[i + 1]);
            int low = hexValue(urlPath[i + 2]);

            if (high == -1 || low == -1)
                return false;

            char decoded = static_cast<char>(
                high * 16 + low
            );

            // Reject null bytes and Windows-style separators.
            if (decoded == '\0' || decoded == '\\')
                return false;

            decodedPath += decoded;
            i += 2;
        }
        else {
            decodedPath += urlPath[i];
        }
    }

    return true;
}


// Check whether a resolved path is inside document root.
bool StaticFileServer::isInsideDocumentRoot(
    const std::filesystem::path& filePath
) const {

    std::error_code error;

    auto relativePath = std::filesystem::relative(
        filePath,
        documentRoot,
        error
    );

    if (error || relativePath.is_absolute())
        return false;

    for (const auto& component : relativePath) {
        if (component == "..")
            return false;
    }

    return true;
}


// Determine MIME type using file extension.
std::string StaticFileServer::getMimeType(
    const std::filesystem::path& filePath
) const {

    static const std::unordered_map<std::string, std::string> mimeTypes = {
        {".html", "text/html"},
        {".htm",  "text/html"},
        {".css",  "text/css"},
        {".js",   "application/javascript"},
        {".json", "application/json"},
        {".txt",  "text/plain"},
        {".xml",  "application/xml"},

        {".png",  "image/png"},
        {".jpg",  "image/jpeg"},
        {".jpeg", "image/jpeg"},
        {".gif",  "image/gif"},
        {".svg",  "image/svg+xml"},
        {".ico",  "image/x-icon"},
        {".webp", "image/webp"},

        {".pdf",  "application/pdf"},
        {".mp3",  "audio/mpeg"},
        {".mp4",  "video/mp4"},
        {".woff", "font/woff"},
        {".woff2","font/woff2"}
    };

    std::string extension = filePath.extension().string();

    // Make extension case-insensitive.
    for (char& c : extension) {
        c = static_cast<char>(
            std::tolower(static_cast<unsigned char>(c))
        );
    }

    auto it = mimeTypes.find(extension);

    if (it != mimeTypes.end())
        return it->second;

    return "application/octet-stream";
}


// Main function: locate and serve a requested file.
StaticFileResult StaticFileServer::serve(
    const std::string& urlPath
) const {

    StaticFileResult result{
        404,
        "text/plain",
        "404 Not Found\n"
    };

    // 1. Remove query string and fragment.
    std::string path = urlPath;

    size_t queryPosition = path.find_first_of("?#");

    if (queryPosition != std::string::npos)
        path = path.substr(0, queryPosition);

    // 2. Decode URL encoding.
    std::string decodedPath;

    if (!decodeUrlPath(path, decodedPath)) {
        result.statusCode = 400;
        result.body = "400 Bad Request\n";
        return result;
    }

    // 3. URL paths should start with '/'.
    if (decodedPath.empty() || decodedPath[0] != '/') {
        result.statusCode = 400;
        result.body = "400 Bad Request\n";
        return result;
    }

    // 4. Reject directory traversal attempts.
    std::filesystem::path relativePath(
        decodedPath.substr(1)
    );

    relativePath = relativePath.lexically_normal();

    for (const auto& component : relativePath) {
        if (component == "..") {
            result.statusCode = 403;
            result.body = "403 Forbidden\n";
            return result;
        }
    }

    // 5. Map URL path to filesystem path.
    std::filesystem::path requestedPath =
        documentRoot / relativePath;

    std::error_code error;

    auto resolvedPath = std::filesystem::canonical(
        requestedPath,
        error
    );

    if (error) {
        if (error == std::errc::permission_denied) {
            result.statusCode = 403;
            result.body = "403 Forbidden\n";
        }

        return result;
    }

    // 6. Ensure symlinks cannot escape document root.
    if (!isInsideDocumentRoot(resolvedPath)) {
        result.statusCode = 403;
        result.body = "403 Forbidden\n";
        return result;
    }

    // 7. If directory requested, serve index.html.
    if (std::filesystem::is_directory(resolvedPath, error)) {

        resolvedPath /= "index.html";

        resolvedPath = std::filesystem::canonical(
            resolvedPath,
            error
        );

        if (error)
            return result;

        if (!isInsideDocumentRoot(resolvedPath)) {
            result.statusCode = 403;
            result.body = "403 Forbidden\n";
            return result;
        }
    }

    // 8. Only regular files can be served.
    if (error || !std::filesystem::is_regular_file(resolvedPath, error)) {
        if (error && error == std::errc::permission_denied) {
            result.statusCode = 403;
            result.body = "403 Forbidden\n";
        }

        return result;
    }

    // 9. Read file in binary mode.
    std::ifstream file(
        resolvedPath,
        std::ios::binary
    );

    if (!file.is_open()) {
        result.statusCode = 403;
        result.body = "403 Forbidden\n";
        return result;
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();

    if (file.bad()) {
        result.statusCode = 500;
        result.body = "500 Internal Server Error\n";
        return result;
    }

    // 10. Successful response.
    result.statusCode = 200;
    result.contentType = getMimeType(resolvedPath);
    result.body = buffer.str();

    return result;
}
