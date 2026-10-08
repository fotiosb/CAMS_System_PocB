#pragma once

#include "cams/ossl.h"

namespace cams {

inline constexpr char kRootCommonName[] = "CAMS Demo Root CA";
inline constexpr char kRootOrganization[] = "CAMS Demo";

struct RootCa {
    ossl::PkeyPtr key;
    ossl::X509Ptr cert;
};

// RSA-3072 key and self-signed certificate (section 8.1). Throws cams::CryptoError.
RootCa generateRoot();

} // namespace cams
