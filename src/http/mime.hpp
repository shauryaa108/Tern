#pragma once

#include <filesystem>
#include <string>

namespace tern {

// Content-Type for a file, chosen by (case-insensitive) extension.
// Unknown extensions map to application/octet-stream.
std::string mime_type(const std::filesystem::path& file);

}  // namespace tern
