#pragma once

// A Data Center layout with a test root and one clinician whose "card" is a software RSA key.

#include "soft_key.h"
#include "testing.h"

#include "cams/crypto_cardcert.h"
#include "cams/crypto_key.h"
#include "cams/crypto_root.h"
#include "cams/file_io.h"
#include "cams/log.h"
#include "cams/paths.h"
#include "cams/pem.h"
#include "cams/records.h"

#include <string>

namespace cams_test {

// Keys and certificates are generated once per test run (RSA-3072 generation is slow).
struct LoginMaterial {
    cams::RootCa root = cams::generateRoot();
    cams::RootCa otherRoot = cams::generateRoot();
    cams::ossl::PkeyPtr cardKey = generateRsa2048();
    cams::ossl::PkeyPtr otherKey = generateRsa2048();
    cams::Bytes certDer;
    cams::Bytes foreignCertDer; // the same card key, certified by otherRoot
    std::string cardId;

    LoginMaterial()
    {
        const cams::ossl::PkeyPtr publicKey =
            cams::publicKeyFromModulus(bignumParam(cardKey.get(), "n", 256), bignumParam(cardKey.get(), "e"));
        const cams::CardSubject subject{"Jane Doe", "CLINIC-DEMO-01", "jdoe"};
        certDer = cams::certificateToDer(cams::issueCardCertificate(root, publicKey.get(), subject).get());
        foreignCertDer = cams::certificateToDer(cams::issueCardCertificate(otherRoot, publicKey.get(), subject).get());
        cardId = cams::cardIdFor(publicKey.get());
    }
};

inline const LoginMaterial& loginMaterial()
{
    static const LoginMaterial material;
    return material;
}

// A fresh Data Center layout in a temporary directory: root certificate and an active record.
struct LoginFixture {
    const LoginMaterial& material = loginMaterial();
    TempDir dir;
    cams::DataLayout layout = cams::DataLayout::under(dir.path());
    cams::Logger logger{layout.logFile()};
    cams::RecordStore store{layout.cliniciansDir, layout.certsDir};

    LoginFixture()
    {
        layout.ensureDirectories();
        cams::writeFile(layout.rootCertFile(), cams::certificateToPem(material.root.cert.get()));
        store.save(record(cams::kStatusActive));
    }

    cams::ClinicianRecord record(const std::string& status) const
    {
        cams::ClinicianRecord r;
        r.cardId = material.cardId;
        r.name = "Jane Doe";
        r.username = "jdoe";
        r.password = "secret";
        r.certSerial = "01";
        r.notBefore = "2026-10-10T00:00:00Z";
        r.notAfter = "2027-10-10T00:00:00Z";
        r.issuedAt = "2026-10-10T00:00:00Z";
        r.reader = "soft";
        r.status = status;
        return r;
    }

    std::string log() const { return cams::readFile(layout.logFile()); }
};

} // namespace cams_test
