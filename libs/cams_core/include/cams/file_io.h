#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace cams {

// Whole file as bytes. Throws cams::Error if it cannot be read.
std::string readFile(const std::filesystem::path& file);

// Writes to "<file>.tmp" and renames it over `file`. Throws cams::Error on failure.
void writeFile(const std::filesystem::path& file, std::string_view content);

} // namespace cams
