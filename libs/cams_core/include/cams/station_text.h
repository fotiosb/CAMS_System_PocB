#pragma once

#include "cams/station.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace cams {

// The plain-language reason shown under "Failed login Attempt" (M5), e.g. "Wrong PIN. 2 tries left.".
std::string loginFailureText(const LoginResult& result);

struct DatacenterAddress {
    std::string host;
    std::uint16_t port = 0;
};

// "<host>:<port>", surrounding spaces ignored; nullopt if malformed.
std::optional<DatacenterAddress> parseDatacenterAddress(std::string_view text);

} // namespace cams
