#include "cams/crypto_key.h"

#include "cams/crypto_hash.h"
#include "cams/error.h"

#include <openssl/core_names.h>
#include <openssl/param_build.h>

namespace cams {

namespace {

using ParamBldPtr = ossl::Ptr<OSSL_PARAM_BLD, OSSL_PARAM_BLD_free>;
using ParamPtr = ossl::Ptr<OSSL_PARAM, OSSL_PARAM_free>;

ossl::BignumPtr toBignum(const Bytes& value)
{
    ossl::BignumPtr bn(BN_bin2bn(value.data(), static_cast<int>(value.size()), nullptr));
    if (!bn) throw CryptoError("BN_bin2bn failed: " + ossl::takeErrors());
    return bn;
}

} // namespace

ossl::PkeyPtr publicKeyFromModulus(const Bytes& modulus, const Bytes& exponent)
{
    if (modulus.empty() || exponent.empty()) throw CryptoError("RSA public key: empty modulus or exponent");
    const ossl::BignumPtr n = toBignum(modulus);
    const ossl::BignumPtr e = toBignum(exponent);

    const ParamBldPtr builder(OSSL_PARAM_BLD_new());
    if (!builder || OSSL_PARAM_BLD_push_BN(builder.get(), OSSL_PKEY_PARAM_RSA_N, n.get()) != 1 ||
        OSSL_PARAM_BLD_push_BN(builder.get(), OSSL_PKEY_PARAM_RSA_E, e.get()) != 1) {
        throw CryptoError("RSA public key parameters: " + ossl::takeErrors());
    }
    const ParamPtr params(OSSL_PARAM_BLD_to_param(builder.get()));
    const ossl::PkeyCtxPtr ctx(EVP_PKEY_CTX_new_from_name(nullptr, "RSA", nullptr));
    EVP_PKEY* raw = nullptr;
    if (!params || !ctx || EVP_PKEY_fromdata_init(ctx.get()) != 1 ||
        EVP_PKEY_fromdata(ctx.get(), &raw, EVP_PKEY_PUBLIC_KEY, params.get()) != 1) {
        throw CryptoError("cannot build RSA public key: " + ossl::takeErrors());
    }
    return ossl::PkeyPtr(raw);
}

Bytes spkiDer(const EVP_PKEY* key)
{
    const int size = i2d_PUBKEY(key, nullptr);
    if (size <= 0) throw CryptoError("cannot encode public key: " + ossl::takeErrors());
    Bytes der(static_cast<std::size_t>(size));
    unsigned char* p = der.data();
    if (i2d_PUBKEY(key, &p) != size) throw CryptoError("cannot encode public key: " + ossl::takeErrors());
    return der;
}

std::string cardIdFor(const EVP_PKEY* key)
{
    return toLowerAscii(toHex(sha256(spkiDer(key))));
}

} // namespace cams
