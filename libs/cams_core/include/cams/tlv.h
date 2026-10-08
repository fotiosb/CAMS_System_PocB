#pragma once

#include "cams/bytes.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace cams {

// BER length: 0..127 as one byte, 128..255 as 81 LL, 256..65535 as 82 HH LL.
Bytes encodeBerLength(std::size_t length);

struct BerLength {
    std::size_t length;      // decoded value
    std::size_t encodedSize; // bytes occupied by the length field
};

// Throws cams::Error on truncated or unsupported length fields.
BerLength decodeBerLength(std::span<const std::uint8_t> data);

// Tags are kept as their raw bytes packed big-endian, e.g. 0x5FC105, 0x7F49, 0x53.
struct Tlv {
    std::uint32_t tag;
    Bytes value;
};

Bytes encodeTlv(std::uint32_t tag, std::span<const std::uint8_t> value);

// Parses a flat sequence of TLVs (no recursion). Throws cams::Error on malformed input.
std::vector<Tlv> parseTlv(std::span<const std::uint8_t> data);

// First TLV with the given tag, or nullptr.
const Tlv* findTlv(const std::vector<Tlv>& tlvs, std::uint32_t tag);

} // namespace cams
