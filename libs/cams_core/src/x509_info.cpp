#include "cams/x509_info.h"

#include "cams/error.h"
#include "cams/ossl.h"
#include "cams/pem.h"

#include <ctime>
#include <format>

namespace cams {

namespace {

// "CN=Jane Doe, O=Clinic, UID=jdoe" in certificate order, UTF-8 kept as is.
constexpr unsigned long kNameFlags =
    (XN_FLAG_SEP_CPLUS_SPC | XN_FLAG_FN_SN | ASN1_STRFLGS_RFC2253) & ~ASN1_STRFLGS_ESC_MSB;

std::string isoTime(const ASN1_TIME* time)
{
    std::tm tm{};
    if (!time || ASN1_TIME_to_tm(time, &tm) != 1) throw CryptoError("cannot read certificate time: " + ossl::takeErrors());
    return std::format("{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                       tm.tm_hour, tm.tm_min, tm.tm_sec);
}

} // namespace

CertSummary summarizeCertificate(const Bytes& der)
{
    return summarizeCertificate(certificateFromDer(der).get());
}

CertSummary summarizeCertificate(const X509* cert)
{
    CertSummary summary;

    const ossl::BioPtr bio(BIO_new(BIO_s_mem()));
    if (!bio || X509_NAME_print_ex(bio.get(), X509_get_subject_name(cert), 0, kNameFlags) < 0) {
        throw CryptoError("cannot print certificate subject: " + ossl::takeErrors());
    }
    char* text = nullptr;
    const long length = BIO_get_mem_data(bio.get(), &text);
    summary.subject.assign(text, static_cast<std::size_t>(length));

    const ossl::BignumPtr serial(ASN1_INTEGER_to_BN(X509_get0_serialNumber(cert), nullptr));
    const ossl::CharPtr hex(serial ? BN_bn2hex(serial.get()) : nullptr);
    if (!hex) throw CryptoError("cannot read certificate serial: " + ossl::takeErrors());
    summary.serialHex = toLowerAscii(hex.get());

    summary.notBefore = isoTime(X509_get0_notBefore(cert));
    summary.notAfter = isoTime(X509_get0_notAfter(cert));
    return summary;
}

} // namespace cams
