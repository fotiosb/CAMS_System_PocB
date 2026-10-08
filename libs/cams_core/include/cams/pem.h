#pragma once

#include "cams/bytes.h"
#include "cams/ossl.h"

#include <string>
#include <string_view>

namespace cams {

// All functions throw cams::CryptoError on malformed input.
std::string certificateToPem(const X509* cert);
std::string privateKeyToPem(const EVP_PKEY* key); // unencrypted PKCS#8
ossl::X509Ptr certificateFromPem(std::string_view pem);
ossl::PkeyPtr privateKeyFromPem(std::string_view pem);

Bytes certificateToDer(const X509* cert);
ossl::X509Ptr certificateFromDer(const Bytes& der);

} // namespace cams
