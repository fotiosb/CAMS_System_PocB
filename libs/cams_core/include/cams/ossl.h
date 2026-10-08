#pragma once

#include <openssl/bio.h>
#include <openssl/bn.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/x509.h>

#include <memory>
#include <string>

namespace cams::ossl {

template <auto FreeFn>
struct Deleter {
    template <class T>
    void operator()(T* p) const noexcept { FreeFn(p); }
};

// std::unique_ptr owning an OpenSSL object, e.g. Ptr<X509, X509_free>.
template <class T, auto FreeFn>
using Ptr = std::unique_ptr<T, Deleter<FreeFn>>;

// OPENSSL_free is a macro; this wrapper can be used as a deleter.
inline void freeMemory(void* p) noexcept { OPENSSL_free(p); }

using PkeyPtr = Ptr<EVP_PKEY, EVP_PKEY_free>;
using PkeyCtxPtr = Ptr<EVP_PKEY_CTX, EVP_PKEY_CTX_free>;
using MdCtxPtr = Ptr<EVP_MD_CTX, EVP_MD_CTX_free>;
using X509Ptr = Ptr<X509, X509_free>;
using BioPtr = Ptr<BIO, BIO_free>;
using BignumPtr = Ptr<BIGNUM, BN_free>;
using CharPtr = Ptr<char, freeMemory>;

// Text of the queued OpenSSL errors; clears the queue.
std::string takeErrors();

} // namespace cams::ossl
