#include "cams/crypto_root.h"

#include "cams/error.h"
#include "x509_build.h"

#include <chrono>

namespace cams {

namespace {

constexpr std::size_t kRootKeyBits = 3072;
constexpr int kRootValidityYears = 10;

std::chrono::system_clock::time_point tenYearsFromNow()
{
    using namespace std::chrono;
    const auto now = system_clock::now();
    const sys_days today = floor<days>(now);
    year_month_day date = year_month_day(today) + years(kRootValidityYears);
    if (!date.ok()) date = date.year() / date.month() / last; // from 29 February
    return sys_days(date) + (now - today);
}

} // namespace

RootCa generateRoot()
{
    RootCa root;
    root.key.reset(EVP_PKEY_Q_keygen(nullptr, nullptr, "RSA", kRootKeyBits));
    if (!root.key) throw CryptoError("RSA-3072 key generation failed: " + ossl::takeErrors());

    root.cert = x509build::newCertificate();
    X509* cert = root.cert.get();
    const std::vector<std::pair<std::string, std::string>> name = {{"CN", kRootCommonName}, {"O", kRootOrganization}};
    x509build::setName(X509_get_subject_name(cert), name);
    x509build::setName(X509_get_issuer_name(cert), name);
    x509build::setValidity(cert, tenYearsFromNow());
    if (X509_set_pubkey(cert, root.key.get()) != 1) throw CryptoError("cannot set root public key: " + ossl::takeErrors());

    x509build::addExtension(cert, cert, NID_basic_constraints, "critical,CA:TRUE");
    x509build::addExtension(cert, cert, NID_key_usage, "critical,keyCertSign,cRLSign");
    x509build::addExtension(cert, cert, NID_subject_key_identifier, "hash");
    x509build::sign(cert, root.key.get());
    return root;
}

} // namespace cams
