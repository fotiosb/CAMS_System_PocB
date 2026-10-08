#include "cams/x509_info.h"

#include "cams/error.h"
#include "cams/ossl.h"

#include <openssl/bio.h>
#include <openssl/bn.h>
#include <openssl/x509.h>

namespace cams {

namespace {

using X509Ptr = ossl::Ptr<X509, X509_free>;
using BioPtr = ossl::Ptr<BIO, BIO_free>;
using BignumPtr = ossl::Ptr<BIGNUM, BN_free>;
using CharPtr = ossl::Ptr<char, ossl::freeMemory>;

// "CN=Jane Doe, O=Clinic, UID=jdoe" in certificate order, UTF-8 kept as is.
constexpr unsigned long kNameFlags =
    (XN_FLAG_SEP_CPLUS_SPC | XN_FLAG_FN_SN | ASN1_STRFLGS_RFC2253) & ~ASN1_STRFLGS_ESC_MSB;

} // namespace

CertSummary summarizeCertificate(const Bytes& der)
{
    const unsigned char* p = der.data();
    const X509Ptr cert(d2i_X509(nullptr, &p, static_cast<long>(der.size())));
    if (!cert) throw CryptoError("not an X.509 certificate: " + ossl::takeErrors());

    CertSummary summary;

    const BioPtr bio(BIO_new(BIO_s_mem()));
    if (!bio || X509_NAME_print_ex(bio.get(), X509_get_subject_name(cert.get()), 0, kNameFlags) < 0) {
        throw CryptoError("cannot print certificate subject: " + ossl::takeErrors());
    }
    char* text = nullptr;
    const long length = BIO_get_mem_data(bio.get(), &text);
    summary.subject.assign(text, static_cast<std::size_t>(length));

    const BignumPtr serial(ASN1_INTEGER_to_BN(X509_get0_serialNumber(cert.get()), nullptr));
    const CharPtr hex(serial ? BN_bn2hex(serial.get()) : nullptr);
    if (!hex) throw CryptoError("cannot read certificate serial: " + ossl::takeErrors());
    summary.serialHex = toLowerAscii(hex.get());

    return summary;
}

} // namespace cams
