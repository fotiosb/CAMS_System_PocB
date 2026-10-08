#include "cams/card_selftest.h"

#include "cams/crypto_hash.h"
#include "cams/crypto_verify.h"
#include "cams/error.h"
#include "cams/pem.h"
#include "cams/random.h"

namespace cams {

namespace {

constexpr std::size_t kNonceBytes = 32;

} // namespace

SelfTestResult runCardSelfTest(PivCard& piv, X509* rootCert, const Bytes& certDer, std::string_view pin)
{
    ossl::X509Ptr cert;
    try {
        cert = certificateFromDer(certDer);
    } catch (const CryptoError& e) {
        return {false, std::string("certificate on the card is unreadable: ") + e.what()};
    }
    if (const auto problem = certificateProblem(rootCert, cert.get())) {
        return {false, "certificate is not trusted by the root: " + *problem};
    }

    piv.verifyPin(pin);
    const Bytes nonce = randomBytes(kNonceBytes);
    const Bytes signature = piv.sign9A(buildEmSha256(nonce));
    if (!signatureValid(cert.get(), nonce, signature)) {
        return {false, "the card's signature does not verify with the certificate's public key"};
    }
    return {true, "certificate trusted, nonce signature valid"};
}

} // namespace cams
