#pragma once

#include "cams/crypto_root.h"
#include "cams/ossl.h"

#include <string>

namespace cams {

struct CardSubject {
    std::string name;     // CN
    std::string clinic;   // O
    std::string username; // UID
};

// Card certificate (section 8.2) for `cardKey`, signed by the root. Throws cams::CryptoError.
ossl::X509Ptr issueCardCertificate(const RootCa& root, EVP_PKEY* cardKey, const CardSubject& subject);

} // namespace cams
