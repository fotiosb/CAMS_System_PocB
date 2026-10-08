#include "cams/crypto_hash.h"

#include "cams/error.h"
#include "cams/ossl.h"
#include "cams/piv.h"

#include <array>

namespace cams {

namespace {

constexpr std::array<std::uint8_t, 19> kSha256DigestInfo = {0x30, 0x31, 0x30, 0x0D, 0x06, 0x09, 0x60,
                                                            0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02,
                                                            0x01, 0x05, 0x00, 0x04, 0x20};
constexpr std::size_t kSha256Bytes = 32;

} // namespace

Bytes sha256(std::span<const std::uint8_t> data)
{
    Bytes digest(kSha256Bytes);
    std::size_t size = 0;
    if (EVP_Q_digest(nullptr, "SHA256", nullptr, data.data(), data.size(), digest.data(), &size) != 1 ||
        size != kSha256Bytes) {
        throw CryptoError("SHA-256 failed: " + ossl::takeErrors());
    }
    return digest;
}

Bytes buildEmSha256(std::span<const std::uint8_t> message)
{
    const Bytes digest = sha256(message);
    const std::size_t padding = kRsa2048Bytes - 3 - kSha256DigestInfo.size() - digest.size(); // 202
    Bytes em{0x00, 0x01};
    em.insert(em.end(), padding, 0xFF);
    em.push_back(0x00);
    em.insert(em.end(), kSha256DigestInfo.begin(), kSha256DigestInfo.end());
    em.insert(em.end(), digest.begin(), digest.end());
    return em;
}

} // namespace cams
