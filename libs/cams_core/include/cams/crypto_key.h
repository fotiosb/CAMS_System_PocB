#pragma once

#include "cams/bytes.h"
#include "cams/ossl.h"

#include <string>

namespace cams {

// An RSA public key from big-endian modulus and exponent (EVP_PKEY_fromdata).
ossl::PkeyPtr publicKeyFromModulus(const Bytes& modulus, const Bytes& exponent);

// DER SubjectPublicKeyInfo.
Bytes spkiDer(const EVP_PKEY* key);

// Card ID: lowercase hex SHA-256 of the DER SubjectPublicKeyInfo.
std::string cardIdFor(const EVP_PKEY* key);

} // namespace cams
