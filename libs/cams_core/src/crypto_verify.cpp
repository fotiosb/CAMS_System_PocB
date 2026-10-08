#include "cams/crypto_verify.h"

#include "cams/error.h"

#include <openssl/err.h>

namespace cams {

namespace {

using StorePtr = ossl::Ptr<X509_STORE, X509_STORE_free>;
using StoreCtxPtr = ossl::Ptr<X509_STORE_CTX, X509_STORE_CTX_free>;

} // namespace

std::optional<std::string> certificateProblem(X509* root, X509* cert, std::optional<std::time_t> at)
{
    const StorePtr store(X509_STORE_new());
    const StoreCtxPtr ctx(X509_STORE_CTX_new());
    if (!store || !ctx || X509_STORE_add_cert(store.get(), root) != 1 ||
        X509_STORE_CTX_init(ctx.get(), store.get(), cert, nullptr) != 1) {
        throw CryptoError("cannot set up certificate verification: " + ossl::takeErrors());
    }
    if (at) X509_STORE_CTX_set_time(ctx.get(), 0, *at);

    const int rc = X509_verify_cert(ctx.get());
    ERR_clear_error();
    if (rc == 1) return std::nullopt;
    return std::string(X509_verify_cert_error_string(X509_STORE_CTX_get_error(ctx.get())));
}

bool signatureValid(X509* cert, std::span<const std::uint8_t> message, std::span<const std::uint8_t> signature)
{
    EVP_PKEY* key = X509_get0_pubkey(cert);
    if (!key) throw CryptoError("certificate has no usable public key: " + ossl::takeErrors());

    const ossl::MdCtxPtr ctx(EVP_MD_CTX_new());
    if (!ctx || EVP_DigestVerifyInit_ex(ctx.get(), nullptr, "SHA256", nullptr, nullptr, key, nullptr) != 1) {
        throw CryptoError("cannot set up signature verification: " + ossl::takeErrors());
    }
    const int rc = EVP_DigestVerify(ctx.get(), signature.data(), signature.size(), message.data(), message.size());
    ERR_clear_error();
    return rc == 1;
}

} // namespace cams
