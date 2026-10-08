#pragma once

#include <openssl/crypto.h>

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

// Text of the queued OpenSSL errors; clears the queue.
std::string takeErrors();

} // namespace cams::ossl
