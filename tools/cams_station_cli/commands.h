#pragma once

#include "cams/log.h"

#include <string>
#include <vector>

namespace station_cli {

// Each command receives the arguments after its name and returns the process exit code.
int runReaders(const std::vector<std::string>& args, cams::Logger& logger);
int runLogin(const std::vector<std::string>& args, cams::Logger& logger);

} // namespace station_cli
