#pragma once

#include "cams/bytes.h"

#include <string>

namespace cams {

struct CertSummary {
    std::string subject;   // e.g. "CN=Jane Doe, O=CLINIC-DEMO-01, UID=jdoe"
    std::string serialHex; // lowercase
};

// Throws cams::CryptoError if `der` is not an X.509 certificate.
CertSummary summarizeCertificate(const Bytes& der);

} // namespace cams
