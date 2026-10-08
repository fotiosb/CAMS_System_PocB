#include "cams/mgmt_cipher.h"

#include "cams/error.h"
#include "cams/ossl.h"
#include "cams/piv.h"

#include <format>

namespace cams {

namespace {

using CipherPtr = ossl::Ptr<EVP_CIPHER, EVP_CIPHER_free>;
using CipherCtxPtr = ossl::Ptr<EVP_CIPHER_CTX, EVP_CIPHER_CTX_free>;

const char* cipherName(std::uint8_t algorithm)
{
    switch (algorithm) {
    case kAlg3Des: return "DES-EDE3-ECB";
    case kAlgAes128: return "AES-128-ECB";
    case kAlgAes192: return "AES-192-ECB";
    default: throw Error(std::format("unsupported card management key algorithm {:02X}", algorithm));
    }
}

Bytes crypt(std::uint8_t algorithm, std::span<const std::uint8_t> key, std::span<const std::uint8_t> block,
            bool encrypt)
{
    const char* name = cipherName(algorithm);
    if (key.size() != mgmtKeySize(algorithm)) {
        throw Error(std::format("card management key for algorithm {:02X} must be {} bytes, got {}", algorithm,
                                mgmtKeySize(algorithm), key.size()));
    }
    if (block.size() != mgmtBlockSize(algorithm)) {
        throw Error(std::format("cipher block must be {} bytes, got {}", mgmtBlockSize(algorithm), block.size()));
    }

    const CipherPtr cipher(EVP_CIPHER_fetch(nullptr, name, nullptr));
    const CipherCtxPtr ctx(EVP_CIPHER_CTX_new());
    if (!cipher || !ctx ||
        EVP_CipherInit_ex2(ctx.get(), cipher.get(), key.data(), nullptr, encrypt ? 1 : 0, nullptr) != 1 ||
        EVP_CIPHER_CTX_set_padding(ctx.get(), 0) != 1) {
        throw CryptoError(std::format("{} setup failed: {}", name, ossl::takeErrors()));
    }

    Bytes out(block.size() + 32);
    int written = 0;
    int final = 0;
    if (EVP_CipherUpdate(ctx.get(), out.data(), &written, block.data(), static_cast<int>(block.size())) != 1 ||
        EVP_CipherFinal_ex(ctx.get(), out.data() + written, &final) != 1) {
        throw CryptoError(std::format("{} failed: {}", name, ossl::takeErrors()));
    }
    out.resize(static_cast<std::size_t>(written + final));
    return out;
}

} // namespace

std::size_t mgmtBlockSize(std::uint8_t algorithm)
{
    switch (algorithm) {
    case kAlg3Des: return 8;
    case kAlgAes128:
    case kAlgAes192: return 16;
    default: throw Error(std::format("unsupported card management key algorithm {:02X}", algorithm));
    }
}

std::size_t mgmtKeySize(std::uint8_t algorithm)
{
    switch (algorithm) {
    case kAlg3Des:
    case kAlgAes192: return 24;
    case kAlgAes128: return 16;
    default: throw Error(std::format("unsupported card management key algorithm {:02X}", algorithm));
    }
}

Bytes mgmtEncrypt(std::uint8_t algorithm, std::span<const std::uint8_t> key, std::span<const std::uint8_t> block)
{
    return crypt(algorithm, key, block, true);
}

Bytes mgmtDecrypt(std::uint8_t algorithm, std::span<const std::uint8_t> key, std::span<const std::uint8_t> block)
{
    return crypt(algorithm, key, block, false);
}

} // namespace cams
