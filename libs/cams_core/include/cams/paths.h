#pragma once

#include <filesystem>

namespace cams::paths {

std::filesystem::path dataRoot(); // C:\CAMS
std::filesystem::path logFile();  // C:\CAMS\log\datacenter.log

} // namespace cams::paths
