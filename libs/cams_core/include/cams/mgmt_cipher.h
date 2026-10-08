#pragma once

#include "cams/bytes.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace cams {

// Card management key ciphers (ECB, no padding): 03 = 3DES (24-byte key, 8-byte blocks),
// 08 = AES-128 (16-byte key), 0A = AES-192 (24-byte key), both with 16-byte blocks.
// All functions throw cams::Error for any other algorithm.
std::size_t mgmtBlockSize(std::uint8_t algorithm);
std::size_t mgmtKeySize(std::uint8_t algorithm);

// One block in, one block out. Throws cams::Error on wrong key or block length.
Bytes mgmtEncrypt(std::uint8_t algorithm, std::span<const std::uint8_t> key, std::span<const std::uint8_t> block);
Bytes mgmtDecrypt(std::uint8_t algorithm, std::span<const std::uint8_t> key, std::span<const std::uint8_t> block);

} // namespace cams
