#pragma once

// A software RSA key that stands in for the card in tests.

#include "testing.h"

#include "cams/bytes.h"
#include "cams/ossl.h"

#include <openssl/core_names.h>
#include <openssl/rsa.h>

#include <string>

namespace cams_test {

inline cams::ossl::PkeyPtr generateRsa2048()
{
    cams::ossl::PkeyPtr key(EVP_PKEY_Q_keygen(nullptr, nullptr, "RSA", static_cast<std::size_t>(2048)));
    if (!key) throw Failure{"RSA-2048 key generation failed"};
    return key;
}

// A big-number parameter of the key ("n", "e"), big-endian, left-padded to `size` bytes if given.
inline cams::Bytes bignumParam(const EVP_PKEY* key, const char* name, int size = 0)
{
    BIGNUM* raw = nullptr;
    if (EVP_PKEY_get_bn_param(key, name, &raw) != 1) throw Failure{std::string("no RSA parameter ") + name};
    const cams::ossl::BignumPtr bn(raw);
    cams::Bytes out(static_cast<std::size_t>(size > 0 ? size : BN_num_bytes(bn.get())));
    if (BN_bn2binpad(bn.get(), out.data(), static_cast<int>(out.size())) < 0) throw Failure{"BN_bn2binpad failed"};
    return out;
}

// Raw RSA private-key operation on a 256-byte block, as the card does for GENERAL AUTHENTICATE.
inline cams::Bytes rawRsaSign(EVP_PKEY* key, const cams::Bytes& block)
{
    const cams::ossl::PkeyCtxPtr ctx(EVP_PKEY_CTX_new_from_pkey(nullptr, key, nullptr));
    cams::Bytes out(256);
    std::size_t size = out.size();
    if (!ctx || EVP_PKEY_sign_init(ctx.get()) != 1 || EVP_PKEY_CTX_set_rsa_padding(ctx.get(), RSA_NO_PADDING) != 1 ||
        EVP_PKEY_sign(ctx.get(), out.data(), &size, block.data(), block.size()) != 1) {
        throw Failure{"raw RSA signature failed"};
    }
    out.resize(size);
    return out;
}

// Standard RSA PKCS#1 v1.5 SHA-256 signature, for comparison.
inline cams::Bytes standardSign(EVP_PKEY* key, const cams::Bytes& message)
{
    const cams::ossl::MdCtxPtr ctx(EVP_MD_CTX_new());
    cams::Bytes out(256);
    std::size_t size = out.size();
    if (!ctx || EVP_DigestSignInit_ex(ctx.get(), nullptr, "SHA256", nullptr, nullptr, key, nullptr) != 1 ||
        EVP_DigestSign(ctx.get(), out.data(), &size, message.data(), message.size()) != 1) {
        throw Failure{"EVP_DigestSign failed"};
    }
    out.resize(size);
    return out;
}

} // namespace cams_test
