#pragma once

#include "cams/bytes.h"
#include "cams/ossl.h"
#include "cams/piv.h"

#include <string>
#include <string_view>

namespace cams {

struct SelfTestResult {
    bool passed = false;
    std::string detail; // why it failed, or a short success note
};

// Checks `certDer` against the root first (no PIN is sent if that fails), then VERIFYs the PIN,
// signs a fresh 32-byte nonce with 9A and verifies the signature with the certificate's key.
// The PIV applet must already be selected, inside the caller's transaction.
// Card refusals (e.g. a wrong PIN) throw cams::CardError; cryptographic failures return passed = false.
SelfTestResult runCardSelfTest(PivCard& piv, X509* rootCert, const Bytes& certDer, std::string_view pin);

} // namespace cams
