#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cams {

using Bytes = std::vector<std::uint8_t>;

// Uppercase hex, bytes joined by `separator` (e.g. "" or " ").
std::string toHex(std::span<const std::uint8_t> data, std::string_view separator = "");

// Parses hex digits; spaces are ignored. Throws cams::Error on odd length or bad digits.
Bytes fromHex(std::string_view hex);

std::string toLowerAscii(std::string_view text);

} // namespace cams
