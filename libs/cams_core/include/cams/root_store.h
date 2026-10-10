#pragma once

#include "cams/crypto_root.h"
#include "cams/paths.h"
#include "cams/x509_info.h"

#include <optional>
#include <string>

namespace cams {

bool rootExists(const DataLayout& layout);

struct RootStatus {
    bool present = false;                   // either root file exists
    std::optional<CertSummary> certificate; // set when the root loads and its key matches
    std::string problem;                    // set when present but unusable
};

// Never throws for a missing or broken root; that is reported in the result.
RootStatus rootStatus(const DataLayout& layout);

// Generates a root, writes root-key.pem and root-cert.pem and copies both to the backup directory.
// Refuses (cams::Error) if either root file exists, unless `force`.
RootCa createRoot(const DataLayout& layout, bool force);

// Loads root-cert.pem only (no private key), for verification.
// Throws cams::Error "... run rootinit first" if it is missing.
ossl::X509Ptr loadRootCertificate(const DataLayout& layout);

// Loads the root and checks that key and certificate belong together.
// Throws cams::Error "... run rootinit first" if the files are missing.
RootCa loadRoot(const DataLayout& layout);

} // namespace cams
