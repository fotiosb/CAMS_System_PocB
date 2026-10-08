#include "fake_card.h"
#include "testing.h"

#include "cams/admin_key.h"
#include "cams/error.h"
#include "cams/file_io.h"
#include "cams/paths.h"
#include "cams/piv.h"
#include "cams/records.h"
#include "cams/root_store.h"
#include "cams/x509_info.h"

#include <filesystem>
#include <string>

namespace cams_test {

using cams::Bytes;

namespace {

cams::ClinicianRecord sampleRecord(const std::string& cardIdDigit, const std::string& username)
{
    cams::ClinicianRecord r;
    r.cardId = std::string(64, cardIdDigit.at(0));
    r.name = "Jane Doe";
    r.username = username;
    r.password = "secret";
    r.certSerial = "40aa";
    r.notBefore = "2026-10-08T10:00:00Z";
    r.notAfter = "2027-10-08T10:05:00Z";
    r.issuedAt = "2026-10-08T10:05:00Z";
    r.reader = "HID Global OMNIKEY 3x21 Smart Card Reader 0";
    return r;
}

} // namespace

void addRecordsTests(Runner& runner)
{
    runner.add("records: save and load round trip", [] {
        const TempDir dir;
        const cams::DataLayout layout = cams::DataLayout::under(dir.path());
        layout.ensureDirectories();
        const cams::RecordStore store(layout.cliniciansDir, layout.certsDir);

        cams::ClinicianRecord record = sampleRecord("a", "jdoe");
        record.name = "Ελένη \"Quote\" Doe";
        store.save(record);
        const auto loaded = store.load(record.cardId);
        CHECK(loaded.has_value());
        CHECK_EQ(loaded->schema, 1);
        CHECK_EQ(loaded->cardId, record.cardId);
        CHECK_EQ(loaded->name, record.name);
        CHECK_EQ(loaded->username, "jdoe");
        CHECK_EQ(loaded->password, "secret");
        CHECK_EQ(loaded->clinic, "CLINIC-DEMO-01");
        CHECK_EQ(loaded->certSerial, "40aa");
        CHECK_EQ(loaded->notAfter, record.notAfter);
        CHECK_EQ(loaded->reader, record.reader);
        CHECK_EQ(loaded->status, "active");
        CHECK(!store.load(std::string(64, 'b')).has_value());
        CHECK_THROWS(store.load("../escape"), cams::Error);

        const std::string json = cams::readFile(store.recordFile(record.cardId));
        CHECK(json.find("\n    \"cardId\": ") != std::string::npos); // indented
    });

    runner.add("records: username uniqueness and superseding", [] {
        const TempDir dir;
        const cams::DataLayout layout = cams::DataLayout::under(dir.path());
        layout.ensureDirectories();
        const cams::RecordStore store(layout.cliniciansDir, layout.certsDir);

        store.save(sampleRecord("a", "jdoe"));
        cams::ClinicianRecord revoked = sampleRecord("c", "msmith");
        revoked.status = "revoked";
        store.save(revoked);

        const auto found = store.findActiveByUsername("JDoe");
        CHECK(found.has_value());
        CHECK_EQ(found->cardId, std::string(64, 'a'));
        CHECK(!store.findActiveByUsername("msmith").has_value());
        CHECK(!store.findActiveByUsername("nobody").has_value());

        store.markSuperseded(std::string(64, 'a'));
        CHECK_EQ(store.load(std::string(64, 'a'))->status, "superseded");
        CHECK(!store.findActiveByUsername("jdoe").has_value());
        CHECK_EQ(store.loadAll().size(), 2);
    });

    runner.add("records: a malformed record file is an error", [] {
        const TempDir dir;
        const cams::DataLayout layout = cams::DataLayout::under(dir.path());
        layout.ensureDirectories();
        cams::writeFile(layout.cliniciansDir / (std::string(64, 'd') + ".json"), "{ not json");
        const cams::RecordStore store(layout.cliniciansDir, layout.certsDir);
        CHECK_THROWS(store.findActiveByUsername("jdoe"), cams::Error);
    });

    runner.add("admin key: missing file is created with the default line", [] {
        const TempDir dir;
        const std::filesystem::path file = dir.path() / "card-admin-key.txt";
        const cams::AdminKey key = cams::loadOrCreateAdminKey(file);
        CHECK_EQ(key.algorithm, cams::kAlg3Des);
        CHECK_EQ(key.key, h("010203040506070801020304050607080102030405060708"));
        CHECK(cams::readFile(file).starts_with(cams::kDefaultAdminKeyLine));
    });

    runner.add("admin key: an existing file is read and never overwritten", [] {
        const TempDir dir;
        const std::filesystem::path file = dir.path() / "card-admin-key.txt";
        const std::string content = "08 01020304050607080102030405060708\r\n";
        cams::writeFile(file, content);
        const cams::AdminKey key = cams::loadOrCreateAdminKey(file);
        CHECK_EQ(key.algorithm, cams::kAlgAes128);
        CHECK_EQ(key.key.size(), 16);
        CHECK_EQ(cams::readFile(file), content);

        cams::writeFile(file, "garbage");
        CHECK_THROWS(cams::loadOrCreateAdminKey(file), cams::Error);
        CHECK_EQ(cams::readFile(file), "garbage");
    });

    runner.add("admin key: parsing", [] {
        CHECK_EQ(cams::parseAdminKey("0A 010203040506070801020304050607080102030405060708").algorithm,
                 cams::kAlgAes192);
        CHECK_EQ(cams::parseAdminKey("\xEF\xBB\xBF" "03 010203040506070801020304050607080102030405060708\n").algorithm,
                 cams::kAlg3Des);
        CHECK_THROWS(cams::parseAdminKey(""), cams::Error);
        CHECK_THROWS(cams::parseAdminKey("03"), cams::Error);
        CHECK_THROWS(cams::parseAdminKey("03 0102030405060708"), cams::Error);
        CHECK_THROWS(cams::parseAdminKey("08 010203040506070801020304050607080102030405060708"), cams::Error);
        CHECK_THROWS(cams::parseAdminKey("07 010203040506070801020304050607080102030405060708"), cams::Error);
        CHECK_THROWS(cams::parseAdminKey("3 010203040506070801020304050607080102030405060708"), cams::Error);
        CHECK_THROWS(cams::parseAdminKey("03 01020304 05060708 0102030405060708"), cams::Error);
    });

    runner.add("root store: create, refuse to overwrite, load, force", [] {
        const TempDir dir;
        const cams::DataLayout layout = cams::DataLayout::under(dir.path());
        try {
            cams::loadRoot(layout);
            CHECK(false);
        } catch (const cams::Error& e) {
            CHECK(std::string(e.what()).find("run rootinit first") != std::string::npos);
        }

        const cams::RootCa created = cams::createRoot(layout, false);
        CHECK(std::filesystem::exists(layout.rootKeyFile()));
        CHECK(std::filesystem::exists(layout.rootCertFile()));
        CHECK_EQ(cams::readFile(layout.backupRootKeyFile()), cams::readFile(layout.rootKeyFile()));
        CHECK_EQ(cams::readFile(layout.backupRootCertFile()), cams::readFile(layout.rootCertFile()));
        CHECK(cams::readFile(layout.rootKeyFile()).starts_with("-----BEGIN PRIVATE KEY-----"));

        const cams::RootCa loaded = cams::loadRoot(layout);
        CHECK(X509_cmp(loaded.cert.get(), created.cert.get()) == 0);
        CHECK(EVP_PKEY_eq(loaded.key.get(), created.key.get()) == 1);

        const std::string before = cams::readFile(layout.rootCertFile());
        CHECK_THROWS(cams::createRoot(layout, false), cams::Error);
        CHECK_EQ(cams::readFile(layout.rootCertFile()), before);

        const cams::RootCa replaced = cams::createRoot(layout, true);
        CHECK(cams::readFile(layout.rootCertFile()) != before);
        CHECK(cams::summarizeCertificate(replaced.cert.get()).serialHex !=
              cams::summarizeCertificate(created.cert.get()).serialHex);
    });

    runner.add("root store: mismatched key and certificate are refused", [] {
        const TempDir dir;
        const cams::DataLayout a = cams::DataLayout::under(dir.path() / "a");
        const cams::DataLayout b = cams::DataLayout::under(dir.path() / "b");
        cams::createRoot(a, false);
        cams::createRoot(b, false);
        cams::writeFile(a.rootCertFile(), cams::readFile(b.rootCertFile()));
        CHECK_THROWS(cams::loadRoot(a), cams::CryptoError);
    });
}

} // namespace cams_test
