#include "cams/issuance.h"

#include "cams/admin_key.h"
#include "cams/apdu.h"
#include "cams/card_selftest.h"
#include "cams/crypto_cardcert.h"
#include "cams/crypto_key.h"
#include "cams/pcsc.h"
#include "cams/pem.h"
#include "cams/piv.h"
#include "cams/root_store.h"
#include "cams/x509_info.h"

#include <format>
#include <type_traits>

namespace cams {

namespace {

constexpr char kComponent[] = "issuance";

enum class Change { No, Yes, Unknown };

// What issuance has done to the card so far, for the failure report.
struct CardChanges {
    Change key = Change::No;
    Change certificate = Change::No;
    Change pin = Change::No;

    std::string describe() const
    {
        if (key == Change::No) return "the card was not changed";
        std::string text;
        if (key == Change::Unknown) {
            text = "slot 9A may hold a NEW key pair (GENERATE did not complete normally)";
        } else if (certificate == Change::Yes) {
            text = "slot 9A holds a NEW key pair and the NEW certificate";
        } else if (certificate == Change::Unknown) {
            text = "slot 9A holds a NEW key pair; the NEW certificate may or may not have been written";
        } else {
            text = "slot 9A holds a NEW key pair; the new certificate was NOT written (any older certificate "
                   "there no longer matches the key)";
        }
        switch (pin) {
        case Change::No: text += "; the PIN was NOT changed (it is still the current PIN)"; break;
        case Change::Yes: text += "; the PIN WAS changed to the new PIN"; break;
        case Change::Unknown: text += "; it is UNKNOWN whether the PIN was changed"; break;
        }
        return text;
    }
};

// Runs a card-changing step. A clean card refusal means the change did not happen; any other
// failure (e.g. a lost connection) leaves it unknown.
template <class Fn>
auto tracked(Change& change, Fn&& fn)
{
    change = Change::Unknown;
    try {
        if constexpr (std::is_void_v<decltype(fn())>) {
            fn();
            change = Change::Yes;
        } else {
            auto result = fn();
            change = Change::Yes;
            return result;
        }
    } catch (const CardError&) {
        change = Change::No;
        throw;
    }
}

void requireNonEmpty(const std::string& value, const char* what)
{
    if (value.find_first_not_of(" \t") == std::string::npos) throw Error(std::string(what) + " must not be empty");
}

void requirePinFormat(const std::string& pin, const char* what)
{
    try {
        padPin(pin);
    } catch (const Error&) {
        throw Error(std::string(what) + " must be 6 to 8 digits");
    }
}

} // namespace

IssuanceService::IssuanceService(DataLayout layout, Logger& logger) : layout_(std::move(layout)), logger_(logger)
{
}

IssueResult IssuanceService::issue(const IssueRequest& request, const ProgressFn& progress) const
{
    const auto step = [&](int number, const std::string& text) {
        const std::string line = std::format("step {}: {}", number, text);
        logger_.info(kComponent, line);
        if (progress) progress(line);
    };

    // 1. Root.
    step(1, "load the root");
    const RootCa root = loadRoot(layout_);
    layout_.ensureDirectories();
    const AdminKey adminKey = loadOrCreateAdminKey(layout_.adminKeyFile());

    // 2. Inputs.
    step(2, "validate inputs");
    requireNonEmpty(request.reader, "reader");
    requireNonEmpty(request.name, "name");
    requireNonEmpty(request.username, "username");
    requireNonEmpty(request.password, "password");
    requireNonEmpty(request.clinic, "clinic");
    requirePinFormat(request.currentPin, "current PIN");
    requirePinFormat(request.newPin, "new PIN");
    const RecordStore store(layout_.cliniciansDir, layout_.certsDir);
    const std::optional<ClinicianRecord> previous = store.findActiveByUsername(request.username);
    if (previous && !request.replace) {
        throw Error(std::format("username '{}' already has an active card (card ID {}); use --replace (in the window: \"Replace the "
                                "active card\") to supersede it",
                                previous->username, previous->cardId));
    }

    // 3. Connect, transaction, SELECT.
    step(3, "connect to \"" + request.reader + "\" and select the PIV applet");
    const pcsc::Context context;
    pcsc::Card card(context, request.reader);
    const pcsc::Transaction transaction(card);
    ApduChannel channel(card, [this](const std::string& line) { logger_.debug("apdu", line); });
    PivCard piv(channel);
    piv.select();

    // 4. PIN state, without sending a PIN.
    step(4, "query PIN tries");
    const PinStatus pin = piv.pinStatus();
    if (pin.state == PinState::Blocked || (pin.state == PinState::TriesLeft && pin.triesLeft == 0)) {
        throw Error("the card's PIN is blocked; issuance aborted");
    }

    // 5. Card management key.
    step(5, std::format("authenticate with the card management key (algorithm {:02X})", adminKey.algorithm));
    piv.authenticateManagementKey(adminKey.algorithm, adminKey.key);

    CardChanges changes;
    try {
        // 6. Key pair on the card.
        step(6, "generate an RSA-2048 key pair in slot 9A (may take up to a minute)");
        const RsaPublicKey cardKey = tracked(changes.key, [&] { return piv.generateRsa2048In9A(); });

        // 7. Public key, card ID, certificate.
        step(7, "build the certificate");
        const ossl::PkeyPtr publicKey = publicKeyFromModulus(cardKey.modulus, cardKey.exponent);
        const std::string cardId = cardIdFor(publicKey.get());
        const ossl::X509Ptr cert =
            issueCardCertificate(root, publicKey.get(), {request.name, request.clinic, request.username});
        const Bytes certDer = certificateToDer(cert.get());
        const CertSummary summary = summarizeCertificate(cert.get());

        // 8. Certificate on the card.
        step(8, "write the certificate to the card");
        tracked(changes.certificate, [&] { piv.writeCertificate9A(certDer); });

        // 9. PIN change.
        step(9, "verify the current PIN and change it to the new PIN");
        piv.verifyPin(request.currentPin);
        tracked(changes.pin, [&] { piv.changePin(request.currentPin, request.newPin); });

        // 10. Self-test with the new PIN.
        step(10, "self-test: sign a fresh nonce with the new PIN");
        const SelfTestResult selfTest = runCardSelfTest(piv, root.cert.get(), certDer, request.newPin);
        if (!selfTest.passed) throw Error("self-test failed: " + selfTest.detail);

        // 11. Read back.
        step(11, "read the certificate back");
        const std::optional<Bytes> readBack = piv.readCertificate9A();
        if (!readBack || *readBack != certDer) throw Error("the certificate read back differs from the one issued");

        // 12. Files.
        step(12, "write the certificate and the clinician record");
        ClinicianRecord record;
        record.cardId = cardId;
        record.name = request.name;
        record.username = request.username;
        record.password = request.password;
        record.clinic = request.clinic;
        record.certSerial = summary.serialHex;
        record.notBefore = summary.notBefore;
        record.notAfter = summary.notAfter;
        record.issuedAt = isoUtcNow();
        record.reader = request.reader;
        store.writeCertificatePem(cardId, certificateToPem(cert.get()));
        store.save(record);

        IssueResult result{cardId,           summary.subject,
                           summary.serialHex, summary.notBefore,
                           summary.notAfter,  store.certificateFile(cardId),
                           store.recordFile(cardId), std::nullopt};
        if (previous && previous->cardId != cardId) {
            store.markSuperseded(previous->cardId);
            result.supersededCardId = previous->cardId;
            logger_.info(kComponent, "record " + previous->cardId + " marked superseded");
        }

        logger_.info(kComponent, std::format("issued card {} to username={} serial={} reader=\"{}\"", cardId,
                                             request.username, summary.serialHex, request.reader));
        return result; // 13. The transaction ends here.
    } catch (const std::exception& e) {
        const std::string message = std::string(e.what()) + ". Card state: " + changes.describe() + ".";
        logger_.error(kComponent, "issuance failed: " + message);
        throw IssuanceError(message);
    }
}

} // namespace cams
