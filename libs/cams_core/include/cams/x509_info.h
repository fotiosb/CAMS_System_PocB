#pragma once

#include "cams/bytes.h"

#include <openssl/types.h>

#include <string>

namespace cams {

struct CertSummary {
    std::string subject;   // e.g. "CN=Jane Doe, O=CLINIC-DEMO-01, UID=jdoe"
    std::string serialHex; // lowercase
    std::string notBefore; // ISO-8601 UTC, "YYYY-MM-DDTHH:MM:SSZ"
    std::string notAfter;
};

// Throws cams::CryptoError if `der` is not an X.509 certificate.
CertSummary summarizeCertificate(const Bytes& der);
CertSummary summarizeCertificate(const X509* cert);

} // namespace cams
