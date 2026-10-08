#include "x509_build.h"

#include "cams/error.h"
#include "cams/random.h"

#include <openssl/x509v3.h>

#include <ctime>

namespace cams::x509build {

namespace {

using Asn1IntegerPtr = ossl::Ptr<ASN1_INTEGER, ASN1_INTEGER_free>;
using ExtensionPtr = ossl::Ptr<X509_EXTENSION, X509_EXTENSION_free>;

constexpr std::size_t kSerialBytes = 16;
constexpr long kBackdateSeconds = 5 * 60;

} // namespace

ossl::X509Ptr newCertificate()
{
    ossl::X509Ptr cert(X509_new());
    if (!cert || X509_set_version(cert.get(), X509_VERSION_3) != 1) {
        throw CryptoError("X509_new failed: " + ossl::takeErrors());
    }

    // Top bit clear keeps the serial positive; the next bit set keeps it at 16 bytes.
    Bytes serial = randomBytes(kSerialBytes);
    serial[0] = static_cast<std::uint8_t>((serial[0] & 0x7F) | 0x40);
    const ossl::BignumPtr bn(BN_bin2bn(serial.data(), static_cast<int>(serial.size()), nullptr));
    const Asn1IntegerPtr integer(bn ? BN_to_ASN1_INTEGER(bn.get(), nullptr) : nullptr);
    if (!integer || X509_set_serialNumber(cert.get(), integer.get()) != 1) {
        throw CryptoError("cannot set certificate serial: " + ossl::takeErrors());
    }
    return cert;
}

void setName(X509_NAME* name, const std::vector<std::pair<std::string, std::string>>& entries)
{
    for (const auto& [field, value] : entries) {
        if (X509_NAME_add_entry_by_txt(name, field.c_str(), MBSTRING_UTF8,
                                       reinterpret_cast<const unsigned char*>(value.data()),
                                       static_cast<int>(value.size()), -1, 0) != 1) {
            throw CryptoError("cannot set name entry " + field + ": " + ossl::takeErrors());
        }
    }
}

void setValidity(X509* cert, std::chrono::system_clock::time_point notAfter)
{
    const std::time_t end = std::chrono::system_clock::to_time_t(notAfter);
    if (!X509_gmtime_adj(X509_getm_notBefore(cert), -kBackdateSeconds) ||
        !ASN1_TIME_set(X509_getm_notAfter(cert), end)) {
        throw CryptoError("cannot set certificate validity: " + ossl::takeErrors());
    }
}

void addExtension(X509* cert, X509* issuer, int nid, const char* value)
{
    X509V3_CTX ctx;
    X509V3_set_ctx_nodb(&ctx);
    X509V3_set_ctx(&ctx, issuer, cert, nullptr, nullptr, 0);
    const ExtensionPtr extension(X509V3_EXT_nconf_nid(nullptr, &ctx, nid, value));
    if (!extension || X509_add_ext(cert, extension.get(), -1) != 1) {
        throw CryptoError(std::string("cannot add extension ") + OBJ_nid2sn(nid) + ": " + ossl::takeErrors());
    }
}

void sign(X509* cert, EVP_PKEY* key)
{
    if (X509_sign(cert, key, EVP_sha256()) <= 0) throw CryptoError("cannot sign certificate: " + ossl::takeErrors());
}

} // namespace cams::x509build
