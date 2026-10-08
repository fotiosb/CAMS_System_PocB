#pragma once

#include "cams/bytes.h"

#include <cstdint>
#include <span>

namespace cams {

Bytes sha256(std::span<const std::uint8_t> data);

// EMSA-PKCS1-v1_5 with SHA-256 for a 2048-bit key: 00 01 FF..FF 00 DigestInfo SHA-256(message), 256 bytes.
Bytes buildEmSha256(std::span<const std::uint8_t> message);

} // namespace cams
