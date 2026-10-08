#pragma once

// Helpers for building X.509 v3 certificates; private to cams_core.

#include "cams/ossl.h"

#include <chrono>
#include <string>
#include <utility>
#include <vector>

namespace cams::x509build {

// A new v3 certificate with a 16-byte random positive serial.
ossl::X509Ptr newCertificate();

// Name entries such as "CN", "O", "UID", in order, UTF-8.
void setName(X509_NAME* name, const std::vector<std::pair<std::string, std::string>>& entries);

// notBefore = now - 5 minutes, notAfter = `notAfter`.
void setValidity(X509* cert, std::chrono::system_clock::time_point notAfter);

// Adds one extension from its OpenSSL config text, e.g. (NID_basic_constraints, "critical,CA:TRUE").
void addExtension(X509* cert, X509* issuer, int nid, const char* value);

// Signs with SHA-256.
void sign(X509* cert, EVP_PKEY* key);

} // namespace cams::x509build
