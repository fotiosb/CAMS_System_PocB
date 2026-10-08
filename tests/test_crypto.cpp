#include "fake_card.h"
#include "soft_key.h"
#include "testing.h"

#include "cams/crypto_cardcert.h"
#include "cams/crypto_hash.h"
#include "cams/crypto_key.h"
#include "cams/crypto_root.h"
#include "cams/crypto_verify.h"
#include "cams/error.h"
#include "cams/mgmt_cipher.h"
#include "cams/pem.h"
#include "cams/piv.h"
#include "cams/x509_info.h"

#include <openssl/x509v3.h>

#include <chrono>
#include <ctime>
#include <string>

namespace cams_test {

using cams::Bytes;

namespace {

const Bytes kDefaultKey24 = h("010203040506070801020304050607080102030405060708");
const Bytes kDefaultKey16 = h("01020304050607080102030405060708");

bool isCritical(X509* cert, int nid)
{
    const int index = X509_get_ext_by_NID(cert, nid, -1);
    if (index < 0) throw Failure{std::string("missing extension ") + OBJ_nid2sn(nid)};
    return X509_EXTENSION_get_critical(X509_get_ext(cert, index)) == 1;
}

void checkSerial(X509* cert)
{
    const cams::ossl::BignumPtr serial(ASN1_INTEGER_to_BN(X509_get0_serialNumber(cert), nullptr));
    CHECK(serial != nullptr);
    CHECK(!BN_is_negative(serial.get()));
    CHECK_EQ(BN_num_bytes(serial.get()), 16);
}

void validitySpan(X509* cert, int& days, int& seconds)
{
    CHECK(ASN1_TIME_diff(&days, &seconds, X509_get0_notBefore(cert), X509_get0_notAfter(cert)) == 1);
}

Bytes bytesOf(const std::string& text)
{
    return Bytes(text.begin(), text.end());
}

std::time_t secondsFromNow(long long seconds)
{
    return std::chrono::system_clock::to_time_t(std::chrono::system_clock::now() + std::chrono::seconds(seconds));
}

// A "card": a software RSA-2048 key, rebuilt from its modulus and exponent as issuance does.
struct SoftCard {
    cams::ossl::PkeyPtr privateKey = generateRsa2048();
    cams::ossl::PkeyPtr publicKey = cams::publicKeyFromModulus(bignumParam(privateKey.get(), "n", 256),
                                                               bignumParam(privateKey.get(), "e"));
};

} // namespace

void addCryptoTests(Runner& runner)
{
    runner.add("crypto: EM for SHA-256(\"abc\")", [] {
        Bytes expected = h("00 01");
        expected.insert(expected.end(), 202, 0xFF);
        expected = concat(expected, h("00 30 31 30 0D 06 09 60 86 48 01 65 03 04 02 01 05 00 04 20"));
        expected = concat(expected, h("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
        CHECK_EQ(expected.size(), 256);
        CHECK_EQ(cams::buildEmSha256(bytesOf("abc")), expected);
    });

    runner.add("crypto: management key ciphers match openssl enc test vectors", [] {
        const Bytes plain8 = h("0011223344556677");
        const Bytes plain16 = h("00112233445566778899AABBCCDDEEFF");
        CHECK_EQ(cams::mgmtEncrypt(cams::kAlg3Des, kDefaultKey24, plain8), h("26604d88e55bd3e7"));
        CHECK_EQ(cams::mgmtDecrypt(cams::kAlg3Des, kDefaultKey24, h("26604d88e55bd3e7")), plain8);
        CHECK_EQ(cams::mgmtEncrypt(cams::kAlgAes128, kDefaultKey16, plain16), h("748a7cd2c60f936f20f5a1fc1c1e36e3"));
        CHECK_EQ(cams::mgmtDecrypt(cams::kAlgAes128, kDefaultKey16, h("748a7cd2c60f936f20f5a1fc1c1e36e3")), plain16);
        CHECK_EQ(cams::mgmtEncrypt(cams::kAlgAes192, kDefaultKey24, plain16), h("c53c74bb02939c2fd3d923078f3e757d"));
        CHECK_EQ(cams::mgmtDecrypt(cams::kAlgAes192, kDefaultKey24, h("c53c74bb02939c2fd3d923078f3e757d")), plain16);
    });

    runner.add("crypto: management key ciphers reject bad sizes and algorithms", [] {
        CHECK_EQ(cams::mgmtBlockSize(cams::kAlg3Des), 8);
        CHECK_EQ(cams::mgmtBlockSize(cams::kAlgAes128), 16);
        CHECK_EQ(cams::mgmtBlockSize(cams::kAlgAes192), 16);
        CHECK_THROWS(cams::mgmtEncrypt(cams::kAlg3Des, kDefaultKey16, h("0011223344556677")), cams::Error);
        CHECK_THROWS(cams::mgmtEncrypt(cams::kAlg3Des, kDefaultKey24, h("00112233")), cams::Error);
        CHECK_THROWS(cams::mgmtEncrypt(cams::kAlgAes128, kDefaultKey24, sequence(16)), cams::Error);
        CHECK_THROWS(cams::mgmtBlockSize(0x07), cams::Error);
    });

    runner.add("crypto: card ID is the SHA-256 of the SPKI and survives the modulus round trip", [] {
        const SoftCard card;
        CHECK(EVP_PKEY_eq(card.privateKey.get(), card.publicKey.get()) == 1);
        const std::string id = cams::cardIdFor(card.publicKey.get());
        CHECK_EQ(id.size(), 64);
        CHECK_EQ(id, cams::toLowerAscii(id));
        CHECK_EQ(id, cams::toLowerAscii(cams::toHex(cams::sha256(cams::spkiDer(card.privateKey.get())))));
    });

    runner.add("crypto: root certificate profile", [] {
        const cams::RootCa root = cams::generateRoot();
        X509* cert = root.cert.get();
        CHECK_EQ(EVP_PKEY_get_bits(root.key.get()), 3072);
        CHECK_EQ(X509_get_version(cert), X509_VERSION_3);
        CHECK_EQ(cams::summarizeCertificate(cert).subject, "CN=CAMS Demo Root CA, O=CAMS Demo");
        CHECK(X509_NAME_cmp(X509_get_subject_name(cert), X509_get_issuer_name(cert)) == 0);
        CHECK(X509_verify(cert, root.key.get()) == 1);
        CHECK_EQ(X509_get_signature_nid(cert), NID_sha256WithRSAEncryption);
        checkSerial(cert);
        int days = 0;
        int seconds = 0;
        validitySpan(cert, days, seconds);
        CHECK(days >= 3652 && days <= 3653); // ten calendar years plus 5 minutes
        CHECK(X509_check_ca(cert) == 1);
        CHECK(isCritical(cert, NID_basic_constraints));
        CHECK(isCritical(cert, NID_key_usage));
        CHECK_EQ(X509_get_key_usage(cert), static_cast<std::uint32_t>(KU_KEY_CERT_SIGN | KU_CRL_SIGN));
        CHECK(X509_get0_subject_key_id(cert) != nullptr);
    });

    runner.add("crypto: card certificate profile", [] {
        const cams::RootCa root = cams::generateRoot();
        const SoftCard card;
        const cams::ossl::X509Ptr certificate =
            cams::issueCardCertificate(root, card.publicKey.get(), {"Jane Doe", "CLINIC-DEMO-01", "jdoe"});
        X509* cert = certificate.get();

        CHECK_EQ(X509_get_version(cert), X509_VERSION_3);
        CHECK_EQ(cams::summarizeCertificate(cert).subject, "CN=Jane Doe, O=CLINIC-DEMO-01, UID=jdoe");
        CHECK(X509_NAME_cmp(X509_get_issuer_name(cert), X509_get_subject_name(root.cert.get())) == 0);
        CHECK(EVP_PKEY_eq(X509_get0_pubkey(cert), card.privateKey.get()) == 1);
        CHECK_EQ(X509_get_signature_nid(cert), NID_sha256WithRSAEncryption);
        checkSerial(cert);
        int days = 0;
        int seconds = 0;
        validitySpan(cert, days, seconds);
        CHECK_EQ(days, 365);
        CHECK(seconds >= 299 && seconds <= 301);

        CHECK(X509_check_ca(cert) == 0);
        CHECK(isCritical(cert, NID_basic_constraints));
        CHECK(isCritical(cert, NID_key_usage));
        CHECK(!isCritical(cert, NID_ext_key_usage));
        CHECK_EQ(X509_get_key_usage(cert), static_cast<std::uint32_t>(KU_DIGITAL_SIGNATURE));
        CHECK_EQ(X509_get_extended_key_usage(cert), static_cast<std::uint32_t>(XKU_SSL_CLIENT));
        CHECK(X509_get0_subject_key_id(cert) != nullptr);
        const ASN1_OCTET_STRING* aki = X509_get0_authority_key_id(cert);
        CHECK(aki != nullptr);
        CHECK(ASN1_OCTET_STRING_cmp(aki, X509_get0_subject_key_id(root.cert.get())) == 0);

        const cams::ossl::X509Ptr reread = cams::certificateFromDer(cams::certificateToDer(cert));
        CHECK(X509_cmp(reread.get(), cert) == 0);
    });

    runner.add("crypto: UTF-8 names are kept in the card certificate", [] {
        const cams::RootCa root = cams::generateRoot();
        const SoftCard card;
        const std::string name = "Ελένη Παπαδοπούλου";
        const cams::ossl::X509Ptr cert =
            cams::issueCardCertificate(root, card.publicKey.get(), {name, "CLINIC-DEMO-01", "epapa"});
        CHECK_EQ(cams::summarizeCertificate(cert.get()).subject, "CN=" + name + ", O=CLINIC-DEMO-01, UID=epapa");
    });

    runner.add("crypto: software round trip - card profile, raw-RSA signature over our EM, our verifier", [] {
        const cams::RootCa root = cams::generateRoot();
        const SoftCard card;
        const cams::ossl::X509Ptr cert =
            cams::issueCardCertificate(root, card.publicKey.get(), {"Jane Doe", "CLINIC-DEMO-01", "jdoe"});

        CHECK(!cams::certificateProblem(root.cert.get(), cert.get()).has_value());

        const Bytes nonce = sequence(32);
        const Bytes signature = rawRsaSign(card.privateKey.get(), cams::buildEmSha256(nonce));
        CHECK_EQ(signature.size(), 256);
        CHECK(cams::signatureValid(cert.get(), nonce, signature));
        // Our EM plus raw RSA is exactly a standard PKCS#1 v1.5 SHA-256 signature.
        CHECK_EQ(signature, standardSign(card.privateKey.get(), nonce));

        Bytes tampered = signature;
        tampered[100] ^= 0x01;
        CHECK(!cams::signatureValid(cert.get(), nonce, tampered));
        Bytes otherNonce = nonce;
        otherNonce[0] ^= 0x01;
        CHECK(!cams::signatureValid(cert.get(), otherNonce, signature));

        const SoftCard otherCard;
        const Bytes otherSignature = rawRsaSign(otherCard.privateKey.get(), cams::buildEmSha256(nonce));
        CHECK(!cams::signatureValid(cert.get(), nonce, otherSignature));
    });

    runner.add("crypto: certificate verification refuses other roots and expired certificates", [] {
        const cams::RootCa root = cams::generateRoot();
        const cams::RootCa otherRoot = cams::generateRoot();
        const SoftCard card;
        const cams::ossl::X509Ptr cert =
            cams::issueCardCertificate(root, card.publicKey.get(), {"Jane Doe", "CLINIC-DEMO-01", "jdoe"});
        const cams::ossl::X509Ptr foreign =
            cams::issueCardCertificate(otherRoot, card.publicKey.get(), {"Jane Doe", "CLINIC-DEMO-01", "jdoe"});

        CHECK(!cams::certificateProblem(root.cert.get(), cert.get()).has_value());
        CHECK(cams::certificateProblem(root.cert.get(), foreign.get()).has_value());
        CHECK(cams::certificateProblem(otherRoot.cert.get(), cert.get()).has_value());
        CHECK(cams::certificateProblem(root.cert.get(), cert.get(), secondsFromNow(400LL * 86400)).has_value());
        CHECK(cams::certificateProblem(root.cert.get(), cert.get(), secondsFromNow(-3600)).has_value());
        CHECK(!cams::certificateProblem(root.cert.get(), cert.get(), secondsFromNow(364LL * 86400)).has_value());
    });

    runner.add("crypto: PEM round trip of the root key and certificate", [] {
        const cams::RootCa root = cams::generateRoot();
        const std::string keyPem = cams::privateKeyToPem(root.key.get());
        const std::string certPem = cams::certificateToPem(root.cert.get());
        CHECK(keyPem.starts_with("-----BEGIN PRIVATE KEY-----"));
        CHECK(certPem.starts_with("-----BEGIN CERTIFICATE-----"));
        const cams::ossl::PkeyPtr key = cams::privateKeyFromPem(keyPem);
        const cams::ossl::X509Ptr cert = cams::certificateFromPem(certPem);
        CHECK(EVP_PKEY_eq(key.get(), root.key.get()) == 1);
        CHECK(X509_cmp(cert.get(), root.cert.get()) == 0);
        CHECK_THROWS(cams::certificateFromPem("not a certificate"), cams::CryptoError);
        CHECK_THROWS(cams::certificateFromDer(h("30 03 02 01 00")), cams::CryptoError);
    });
}

} // namespace cams_test
