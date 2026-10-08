#include "cams/crypto_cardcert.h"

#include "cams/error.h"
#include "x509_build.h"

#include <chrono>

namespace cams {

namespace {

constexpr int kCardValidityDays = 365;

} // namespace

ossl::X509Ptr issueCardCertificate(const RootCa& root, EVP_PKEY* cardKey, const CardSubject& subject)
{
    if (subject.name.empty() || subject.clinic.empty() || subject.username.empty()) {
        throw CryptoError("card certificate: name, clinic and username must not be empty");
    }

    ossl::X509Ptr certificate = x509build::newCertificate();
    X509* cert = certificate.get();
    x509build::setName(X509_get_subject_name(cert),
                       {{"CN", subject.name}, {"O", subject.clinic}, {"UID", subject.username}});
    if (X509_set_issuer_name(cert, X509_get_subject_name(root.cert.get())) != 1 ||
        X509_set_pubkey(cert, cardKey) != 1) {
        throw CryptoError("cannot set card certificate issuer or key: " + ossl::takeErrors());
    }
    x509build::setValidity(cert, std::chrono::system_clock::now() + std::chrono::days(kCardValidityDays));

    X509* issuer = root.cert.get();
    x509build::addExtension(cert, issuer, NID_basic_constraints, "critical,CA:FALSE");
    x509build::addExtension(cert, issuer, NID_key_usage, "critical,digitalSignature");
    x509build::addExtension(cert, issuer, NID_ext_key_usage, "clientAuth");
    x509build::addExtension(cert, issuer, NID_subject_key_identifier, "hash");
    x509build::addExtension(cert, issuer, NID_authority_key_identifier, "keyid:always");
    x509build::sign(cert, root.key.get());
    return certificate;
}

} // namespace cams
