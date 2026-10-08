#include "cams/pem.h"

#include "cams/error.h"

#include <openssl/pem.h>

#include <limits>

namespace cams {

namespace {

ossl::BioPtr newMemoryBio()
{
    ossl::BioPtr bio(BIO_new(BIO_s_mem()));
    if (!bio) throw CryptoError("BIO_new failed: " + ossl::takeErrors());
    return bio;
}

std::string bioText(BIO* bio)
{
    char* data = nullptr;
    const long size = BIO_get_mem_data(bio, &data);
    return std::string(data, static_cast<std::size_t>(size));
}

ossl::BioPtr readOnlyBio(std::string_view text)
{
    if (text.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) throw CryptoError("PEM too large");
    ossl::BioPtr bio(BIO_new_mem_buf(text.data(), static_cast<int>(text.size())));
    if (!bio) throw CryptoError("BIO_new_mem_buf failed: " + ossl::takeErrors());
    return bio;
}

} // namespace

std::string certificateToPem(const X509* cert)
{
    const ossl::BioPtr bio = newMemoryBio();
    if (PEM_write_bio_X509(bio.get(), cert) != 1) throw CryptoError("cannot write certificate PEM: " + ossl::takeErrors());
    return bioText(bio.get());
}

std::string privateKeyToPem(const EVP_PKEY* key)
{
    const ossl::BioPtr bio = newMemoryBio();
    if (PEM_write_bio_PrivateKey(bio.get(), key, nullptr, nullptr, 0, nullptr, nullptr) != 1) {
        throw CryptoError("cannot write private key PEM: " + ossl::takeErrors());
    }
    return bioText(bio.get());
}

ossl::X509Ptr certificateFromPem(std::string_view pem)
{
    const ossl::BioPtr bio = readOnlyBio(pem);
    ossl::X509Ptr cert(PEM_read_bio_X509(bio.get(), nullptr, nullptr, nullptr));
    if (!cert) throw CryptoError("not a PEM certificate: " + ossl::takeErrors());
    return cert;
}

ossl::PkeyPtr privateKeyFromPem(std::string_view pem)
{
    const ossl::BioPtr bio = readOnlyBio(pem);
    ossl::PkeyPtr key(PEM_read_bio_PrivateKey(bio.get(), nullptr, nullptr, nullptr));
    if (!key) throw CryptoError("not an unencrypted PEM private key: " + ossl::takeErrors());
    return key;
}

Bytes certificateToDer(const X509* cert)
{
    const int size = i2d_X509(cert, nullptr);
    if (size <= 0) throw CryptoError("cannot encode certificate: " + ossl::takeErrors());
    Bytes der(static_cast<std::size_t>(size));
    unsigned char* p = der.data();
    if (i2d_X509(cert, &p) != size) throw CryptoError("cannot encode certificate: " + ossl::takeErrors());
    return der;
}

ossl::X509Ptr certificateFromDer(const Bytes& der)
{
    const unsigned char* p = der.data();
    ossl::X509Ptr cert(d2i_X509(nullptr, &p, static_cast<long>(der.size())));
    if (!cert) throw CryptoError("not an X.509 certificate: " + ossl::takeErrors());
    if (p != der.data() + der.size()) throw CryptoError("trailing bytes after the certificate");
    return cert;
}

} // namespace cams
