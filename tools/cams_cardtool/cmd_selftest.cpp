#include "args.h"
#include "commands.h"

#include "cams/card_selftest.h"
#include "cams/crypto_key.h"
#include "cams/error.h"
#include "cams/paths.h"
#include "cams/pcsc.h"
#include "cams/pem.h"
#include "cams/piv.h"
#include "cams/root_store.h"
#include "cams/x509_info.h"

#include <format>
#include <iostream>

namespace cardtool {

namespace {

int fail(cams::Logger& logger, const std::string& reader, const std::string& reason)
{
    std::cout << "FAIL: " << reason << "\n";
    logger.warn("cardtool", std::format("selftest reader=\"{}\" FAIL: {}", reader, reason));
    return 1;
}

} // namespace

int runSelfTest(const std::vector<std::string>& args, cams::Logger& logger)
{
    const Args parsed(args, {"--reader", "--pin"}, {"--verbose"});
    logger.setEcho(parsed.flag("--verbose"));
    const std::optional<std::string> pin = parsed.value("--pin");
    if (!pin) throw UsageError("selftest needs --pin");
    cams::padPin(*pin); // rejects a malformed PIN before touching the card

    const cams::RootCa root = cams::loadRoot(cams::DataLayout::standard());
    const cams::pcsc::Context context;
    const std::string reader = cams::selectReader(context.listReaders(), parsed.value("--reader"));

    try {
        cams::pcsc::Card card(context, reader);
        const cams::pcsc::Transaction transaction(card);
        cams::ApduChannel channel(card, [&logger](const std::string& line) { logger.debug("apdu", line); });
        cams::PivCard piv(channel);
        piv.select();

        const std::optional<cams::Bytes> certificate = piv.readCertificate9A();
        if (!certificate) return fail(logger, reader, "no certificate in slot 9A");

        const cams::PinStatus pinStatus = piv.pinStatus();
        if (pinStatus.state == cams::PinState::Blocked ||
            (pinStatus.state == cams::PinState::TriesLeft && pinStatus.triesLeft == 0)) {
            return fail(logger, reader, "the PIN is blocked");
        }

        const cams::SelfTestResult result = cams::runCardSelfTest(piv, root.cert.get(), *certificate, *pin);
        if (!result.passed) return fail(logger, reader, result.detail);

        const cams::ossl::X509Ptr cert = cams::certificateFromDer(*certificate);
        const cams::CertSummary summary = cams::summarizeCertificate(cert.get());
        const std::string cardId = cams::cardIdFor(X509_get0_pubkey(cert.get()));
        std::cout << "Reader:   " << reader << "\n"
                  << "Subject:  " << summary.subject << "\n"
                  << "Serial:   " << summary.serialHex << "\n"
                  << "Card ID:  " << cardId << "\n"
                  << "PASS: " << result.detail << "\n";
        logger.info("cardtool", std::format("selftest reader=\"{}\" cardId={} PASS", reader, cardId));
        return 0;
    } catch (const cams::Error& e) {
        return fail(logger, reader, e.what());
    }
}

} // namespace cardtool
