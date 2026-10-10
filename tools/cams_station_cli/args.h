#pragma once

#include "cams/error.h"

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace station_cli {

// Bad command line; reported with usage and exit code 2.
class UsageError : public cams::Error {
public:
    using cams::Error::Error;
};

// Parses "--name value" options and "--flag" switches for one command.
class Args {
public:
    Args(const std::vector<std::string>& tokens, const std::set<std::string>& valued,
         const std::set<std::string>& flags);

    std::optional<std::string> value(const std::string& name) const;
    bool flag(const std::string& name) const;

private:
    std::map<std::string, std::string> values_;
    std::set<std::string> flags_;
};

} // namespace station_cli
