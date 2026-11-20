
#pragma once

#include <filesystem>
#include <string>

struct StaticFileResult {
    int statusCode;
    std::string contentType;
    std::string body;
};

class StaticFileServer {
private:
    std::filesystem::path documentRoot;

    std::string getMimeType(
        const std::filesystem::path& filePath
    ) const;

    bool isInsideDocumentRoot(
        const std::filesystem::path& filePath
    ) const;

    bool decodeUrlPath(
        const std::string& urlPath,
        std::string& decodedPath
    ) const;

public:
    explicit StaticFileServer(
        const std::string& root
    );

    StaticFileResult serve(
        const std::string& urlPath
    ) const;
};
