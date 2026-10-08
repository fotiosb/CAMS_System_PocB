#pragma once

#include "cams/bytes.h"

#include <cstddef>

namespace cams {

// Cryptographically strong random bytes (RAND_bytes). Throws cams::CryptoError on failure.
Bytes randomBytes(std::size_t count);

} // namespace cams
