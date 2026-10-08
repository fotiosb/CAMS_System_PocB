#pragma once

#include "cams/ossl.h"

#include <cstdint>
#include <ctime>
#include <optional>
#include <span>
#include <string>

namespace cams {

// Verifies `cert` against the root certificate, including the validity periods, at `at`
// (default: now). Returns nullopt if it is trusted, otherwise the reason.
std::optional<std::string> certificateProblem(X509* root, X509* cert, std::optional<std::time_t> at = std::nullopt);

// RSA PKCS#1 v1.5 with SHA-256 over `message`, checked with the certificate's public key.
bool signatureValid(X509* cert, std::span<const std::uint8_t> message, std::span<const std::uint8_t> signature);

} // namespace cams
