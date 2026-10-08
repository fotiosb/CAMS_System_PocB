#include "cams/tlv.h"

#include "cams/error.h"

namespace cams {

namespace {

constexpr std::size_t kMaxTagBytes = 3;

} // namespace

Bytes encodeBerLength(std::size_t length)
{
    if (length < 0x80) return {static_cast<std::uint8_t>(length)};
    if (length <= 0xFF) return {0x81, static_cast<std::uint8_t>(length)};
    if (length <= 0xFFFF) {
        return {0x82, static_cast<std::uint8_t>(length >> 8), static_cast<std::uint8_t>(length & 0xFF)};
    }
    throw Error("BER length too large: " + std::to_string(length));
}

BerLength decodeBerLength(std::span<const std::uint8_t> data)
{
    if (data.empty()) throw Error("TLV: missing length");
    const std::uint8_t first = data[0];
    if (first < 0x80) return {first, 1};
    if (first == 0x81) {
        if (data.size() < 2) throw Error("TLV: truncated length");
        return {data[1], 2};
    }
    if (first == 0x82) {
        if (data.size() < 3) throw Error("TLV: truncated length");
        return {(static_cast<std::size_t>(data[1]) << 8) | data[2], 3};
    }
    throw Error("TLV: unsupported length byte " + toHex(data.first(1)));
}

Bytes encodeTlv(std::uint32_t tag, std::span<const std::uint8_t> value)
{
    Bytes out;
    if (tag > 0xFFFF) out.push_back(static_cast<std::uint8_t>(tag >> 16));
    if (tag > 0xFF) out.push_back(static_cast<std::uint8_t>(tag >> 8));
    out.push_back(static_cast<std::uint8_t>(tag & 0xFF));
    const Bytes length = encodeBerLength(value.size());
    out.insert(out.end(), length.begin(), length.end());
    out.insert(out.end(), value.begin(), value.end());
    return out;
}

std::vector<Tlv> parseTlv(std::span<const std::uint8_t> data)
{
    std::vector<Tlv> out;
    std::size_t pos = 0;
    while (pos < data.size()) {
        // Tag: one byte, or more when the low five bits are all set (then bit 8 marks continuation).
        std::uint32_t tag = data[pos];
        std::size_t tagBytes = 1;
        if ((data[pos] & 0x1F) == 0x1F) {
            std::uint8_t b = 0;
            do {
                if (pos + tagBytes >= data.size()) throw Error("TLV: truncated tag");
                if (tagBytes == kMaxTagBytes) throw Error("TLV: tag longer than 3 bytes");
                b = data[pos + tagBytes];
                tag = (tag << 8) | b;
                ++tagBytes;
            } while (b & 0x80);
        }
        pos += tagBytes;

        const BerLength length = decodeBerLength(data.subspan(pos));
        pos += length.encodedSize;
        if (length.length > data.size() - pos) throw Error("TLV: value runs past end of data");

        const auto value = data.subspan(pos, length.length);
        out.push_back({tag, Bytes(value.begin(), value.end())});
        pos += length.length;
    }
    return out;
}

const Tlv* findTlv(const std::vector<Tlv>& tlvs, std::uint32_t tag)
{
    for (const Tlv& tlv : tlvs) {
        if (tlv.tag == tag) return &tlv;
    }
    return nullptr;
}

} // namespace cams
