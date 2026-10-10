#pragma once

#include "cams/log.h"

#include <string>
#include <vector>

namespace cardtool {

// Each command receives the arguments after its name and returns the process exit code.
int runReaders(const std::vector<std::string>& args, cams::Logger& logger);
int runStatus(const std::vector<std::string>& args, cams::Logger& logger);
int runRootInit(const std::vector<std::string>& args, cams::Logger& logger);
int runIssue(const std::vector<std::string>& args, cams::Logger& logger);
int runSelfTest(const std::vector<std::string>& args, cams::Logger& logger);
int runServe(const std::vector<std::string>& args, cams::Logger& logger);

} // namespace cardtool
