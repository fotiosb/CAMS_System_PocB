#include "args.h"
#include "commands.h"

#include "cams/error.h"
#include "cams/pcsc.h"
#include "cams/piv.h"
#include "cams/x509_info.h"

#include <format>
#include <iostream>

namespace cardtool {

namespace {

std::string describePin(const cams::PinStatus& pin)
{
    switch (pin.state) {
    case cams::PinState::Verified: return "already verified";
    case cams::PinState::Blocked: return "BLOCKED";
    case cams::PinState::TriesLeft: return std::to_string(pin.triesLeft);
    }
    return "unknown";
}

} // namespace

int runStatus(const std::vector<std::string>& args, cams::Logger& logger)
{
    const Args parsed(args, {"--reader"}, {"--verbose"});
    logger.setEcho(parsed.flag("--verbose"));

    const cams::pcsc::Context context;
    const std::string reader = cams::selectReader(context.listReaders(), parsed.value("--reader"));

    cams::pcsc::Card card(context, reader);
    const cams::pcsc::Transaction transaction(card);
    cams::ApduChannel channel(card, [&logger](const std::string& line) { logger.debug("apdu", line); });
    cams::PivCard piv(channel);

    piv.select();
    const cams::PinStatus pin = piv.pinStatus();
    const std::optional<cams::Bytes> certificate = piv.readCertificate9A();

    std::cout << "Reader:          " << reader << "\n"
              << "Protocol:        " << card.protocolName() << "\n"
              << "ATR:             " << cams::toHex(card.atr(), " ") << "\n"
              << "PIV applet:      selected\n"
              << "PIN tries left:  " << describePin(pin) << "\n";

    std::string certText = "none";
    if (!certificate) {
        std::cout << "9A certificate:  none\n";
    } else {
        try {
            const cams::CertSummary summary = cams::summarizeCertificate(*certificate);
            std::cout << "9A certificate:  present (" << certificate->size() << " bytes)\n"
                      << "  Subject:       " << summary.subject << "\n"
                      << "  Serial:        " << summary.serialHex << "\n";
            certText = "serial=" + summary.serialHex;
        } catch (const cams::CryptoError& e) {
            std::cout << "9A certificate:  present (" << certificate->size()
                      << " bytes) but not a valid X.509 certificate: " << e.what() << "\n";
            certText = "unparseable";
        }
    }

    logger.info("cardtool",
                std::format("status reader=\"{}\" pinTries={} cert={}", reader, describePin(pin), certText));
    return 0;
}

} // namespace cardtool
