#pragma once

#include "cams/bytes.h"

#include <cstdint>
#include <filesystem>
#include <string_view>

namespace cams {

inline constexpr std::string_view kDefaultAdminKeyLine = "03 010203040506070801020304050607080102030405060708";

// The card management key (9B) and its algorithm, from config\card-admin-key.txt.
struct AdminKey {
    std::uint8_t algorithm = 0;
    Bytes key;
};

// "<algorithm as two hex digits> <key as hex>". Throws cams::Error on a malformed line,
// an unsupported algorithm or a key of the wrong length.
AdminKey parseAdminKey(std::string_view line);

// Reads the file; if it is missing, first creates it with kDefaultAdminKeyLine.
// An existing file is never overwritten.
AdminKey loadOrCreateAdminKey(const std::filesystem::path& file);

} // namespace cams
